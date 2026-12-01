#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "targetver.h"
#include <windows.h>
#include <xaudio2.h>
#include "GameAudio.h"
#include "AudioWave.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <exception>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#pragma comment(lib, "xaudio2.lib")
#pragma comment(lib, "ole32.lib")

namespace GameAudio
{
    namespace
    {
        using Clock = std::chrono::steady_clock;
        constexpr int MusicCount = static_cast<int>(Music::Count);
        constexpr unsigned CueCount = static_cast<unsigned>(Cue::Count);
        constexpr std::size_t MusicBudget = 12 * 1024 * 1024;
        constexpr const char* MusicFiles[] = {"Music/title.wav",
                                              "Music/field.wav",
                                              "Music/town.wav",
                                              "Music/boss_00_star_lion.wav",
                                              "Music/boss_01_rose_queen.wav",
                                              "Music/boss_02_tide_serpent.wav",
                                              "Music/boss_03_forest_stag.wav",
                                              "Music/boss_04_sanctuary_guardian.wav",
                                              "Music/boss_05_amethyst_golem.wav",
                                              "Music/boss_06_meadow_gryphon.wav",
                                              "Music/boss_07_frost_moth.wav",
                                              "Music/boss_08_lunar_turtle.wav",
                                              "Music/boss_09_sun_scorpion.wav",
                                              "Music/boss_10_wind_owl.wav",
                                              "Music/boss_11_dawn_dragon.wav"};
        constexpr const char* CueFiles[] = {"Sfx/click.wav",   "Sfx/confirm.wav",  "Sfx/open.wav",
                                            "Sfx/close.wav",   "Sfx/purchase.wav", "Sfx/error.wav",
                                            "Sfx/victory.wav", "Sfx/defeat.wav"};
        static_assert(std::size(MusicFiles) == MusicCount && std::size(CueFiles) == CueCount);
        static_assert(CueCount < 32);
        static_assert(static_cast<int>(Music::DawnDragon) - static_cast<int>(Music::StarLion) == 11);

        std::atomic<bool> running = false, stop = false, focused = true, muted = false, ducked = false;
        std::atomic<bool> available = false;
        std::atomic<int> requested = static_cast<int>(Music::Silent), musicVolume = 45, effectsVolume = 70;
        std::atomic<unsigned> pending = 0, revision = 0;
        std::thread worker;
        std::mutex wakeMutex, diagnosticMutex;
        std::condition_variable wake;
        std::vector<std::pair<std::string, std::string>> diagnostics;

        void Log(const char* category, const std::string& detail)
        {
            std::lock_guard<std::mutex> lock(diagnosticMutex);
            if (diagnostics.size() < 64)
            {
                diagnostics.emplace_back(category, detail);
            }
        }

        std::filesystem::path AssetRoot()
        {
            wchar_t name[32768] = {};
            const auto length = GetModuleFileNameW(nullptr, name, static_cast<DWORD>(std::size(name)));
            return length && length < std::size(name)
                       ? std::filesystem::path(name).parent_path() / L"Assets" / L"Audio"
                       : std::filesystem::path();
        }

        void ReadSettings(const std::filesystem::path& path)
        {
            std::ifstream stream(path);
            std::string version;
            int music = 45, effects = 70, silence = 0;
            if (stream >> version >> music >> effects >> silence && version == "GEMDOKA_AUDIO_V1" &&
                music >= 0 && music <= 100 && effects >= 0 && effects <= 100 &&
                (silence == 0 || silence == 1))
            {
                musicVolume = music;
                effectsVolume = effects;
                muted = silence != 0;
            }
        }

        void SaveSettings(const std::filesystem::path& path)
        {
            if (path.empty())
            {
                return;
            }
            std::error_code error;
            std::filesystem::create_directories(path.parent_path(), error);
            auto temporary = path;
            temporary += L".tmp";
            std::ofstream stream(temporary, std::ios::trunc);
            stream << "GEMDOKA_AUDIO_V1 " << musicVolume.load() << ' ' << effectsVolume.load() << ' '
                   << muted.load() << '\n';
            stream.close();
            if (error || !stream ||
                !MoveFileExW(temporary.c_str(), path.c_str(),
                             MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            {
                Log("audio_settings_failed", "Could not persist user volume settings.");
            }
        }

        std::shared_ptr<AudioWave::Clip> Load(const std::filesystem::path& root, const char* name)
        {
            if (root.empty())
            {
                return {};
            }
            std::ifstream stream(root / name, std::ios::binary | std::ios::ate);
            const auto size = stream ? static_cast<std::streamoff>(stream.tellg()) : -1;
            if (size < 44 || size > static_cast<std::streamoff>(AudioWave::MaximumBytes))
            {
                Log("audio_asset_failed", std::string(name) + "; missing or invalid size");
                return {};
            }
            std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
            stream.seekg(0);
            auto clip = std::make_shared<AudioWave::Clip>();
            if (!stream.read(reinterpret_cast<char*>(bytes.data()), size) || !AudioWave::Decode(bytes, *clip))
            {
                Log("audio_asset_failed", std::string(name) + "; expected stereo 24000 Hz PCM16 RIFF/WAVE");
                return {};
            }
            Log("audio_asset_loaded", std::string(name) + "; bytes=" + std::to_string(clip->pcm.size()));
            return clip;
        }

        struct EngineEvents final : IXAudio2EngineCallback
        {
            std::atomic<HRESULT> error = S_OK;

            void STDMETHODCALLTYPE OnProcessingPassStart() override
            {
            }

            void STDMETHODCALLTYPE OnProcessingPassEnd() override
            {
            }

            void STDMETHODCALLTYPE OnCriticalError(HRESULT value) override
            {
                // The real-time callback never allocates, logs, locks, or changes the graph.
                error.store(value);
            }
        };

        struct Voice
        {
            IXAudio2SourceVoice* source = nullptr;
            std::shared_ptr<AudioWave::Clip> clip;
            int track = -1;
            float gain = 0;
            float volume = -1;

            void SetVolume(float value)
            {
                if (source && std::fabs(value - volume) > .0001f)
                {
                    source->SetVolume(value);
                    volume = value;
                }
            }

            void Clear()
            {
                if (source)
                {
                    source->DestroyVoice();
                    source = nullptr;
                }
                // DestroyVoice guarantees that no device thread still reads this PCM memory.
                clip.reset();
                track = -1;
                gain = 0;
                volume = -1;
            }
        };

        struct Backend
        {
            IXAudio2* engine = nullptr;
            IXAudio2MasteringVoice* master = nullptr;
            EngineEvents events;
            std::array<Voice, 2> music;
            std::array<Voice, 8> effects;
            std::array<std::shared_ptr<AudioWave::Clip>, MusicCount> cache;
            std::array<std::shared_ptr<AudioWave::Clip>, CueCount> cues;
            std::array<unsigned, MusicCount> recent = {};
            std::array<Clock::time_point, CueCount> lastCue = {};
            unsigned access = 0;
            int selected = -1;
            bool suspended = false;
            bool callbacks = false;
            float masterGain = 0, musicDuck = 1;
            float masterVolume = -1;
            WAVEFORMATEX format = {};

            Backend()
            {
                format.wFormatTag = WAVE_FORMAT_PCM;
                format.nChannels = AudioWave::Channels;
                format.nSamplesPerSec = AudioWave::SampleRate;
                format.nAvgBytesPerSec = AudioWave::SampleRate * AudioWave::BlockAlign;
                format.nBlockAlign = AudioWave::BlockAlign;
                format.wBitsPerSample = AudioWave::Bits;
            }

            ~Backend()
            {
                Clear();
            }

            void Clear()
            {
                available = false;
                if (engine)
                {
                    engine->StopEngine();
                }
                for (auto& voice : music)
                {
                    voice.Clear();
                }
                for (auto& voice : effects)
                {
                    voice.Clear();
                }
                if (master)
                {
                    master->DestroyVoice();
                    master = nullptr;
                }
                if (engine)
                {
                    if (callbacks)
                    {
                        engine->UnregisterForCallbacks(&events);
                    }
                    engine->Release();
                    engine = nullptr;
                }
                selected = -1;
                suspended = false;
                masterGain = 0;
                masterVolume = -1;
                callbacks = false;
                events.error = S_OK;
            }

            bool Open()
            {
                HRESULT result = XAudio2Create(&engine, 0, XAUDIO2_DEFAULT_PROCESSOR);
                if (SUCCEEDED(result))
                {
                    result = engine->RegisterForCallbacks(&events);
                    callbacks = SUCCEEDED(result);
                }
                if (SUCCEEDED(result))
                {
                    // Null device uses Windows' default endpoint and virtualized device switching.
                    result = engine->CreateMasteringVoice(&master);
                }
                if (SUCCEEDED(result))
                {
                    master->SetVolume(0);
                    masterVolume = 0;
                    for (auto& voice : effects)
                    {
                        result = engine->CreateSourceVoice(&voice.source, &format);
                        if (FAILED(result))
                        {
                            break;
                        }
                    }
                }
                if (FAILED(result))
                {
                    Log("audio_device_unavailable", "HRESULT=" + std::to_string(static_cast<long>(result)));
                    Clear();
                    return false;
                }
                available = true;
                Log("audio_ready",
                    "XAudio2; music crossfade voices=2; pooled effect voices=8; source=24000/stereo/PCM16");
                return true;
            }

            void TrimCache()
            {
                std::size_t bytes = 0;
                for (const auto& clip : cache)
                {
                    bytes += clip ? clip->pcm.size() : 0;
                }
                while (bytes > MusicBudget)
                {
                    int oldest = -1;
                    for (int i = 0; i < MusicCount; ++i)
                    {
                        if (cache[i] && cache[i].use_count() == 1 &&
                            (oldest < 0 || recent[i] < recent[oldest]))
                        {
                            oldest = i;
                        }
                    }
                    if (oldest < 0)
                    {
                        break;
                    }
                    bytes -= cache[oldest]->pcm.size();
                    cache[oldest].reset();
                    Log("audio_cache_evict", MusicFiles[oldest]);
                }
            }

            void SelectTrack(const std::filesystem::path& root, int track)
            {
                if (selected == track)
                {
                    return;
                }
                if (track < 0)
                {
                    selected = track;
                    return;
                }
                recent[track] = ++access;
                for (auto& voice : music)
                {
                    if (voice.track == track)
                    {
                        selected = track;
                        return; // Reverse the fade if a menu/region changes again quickly.
                    }
                }
                if (music[0].source && music[1].source)
                {
                    // Keep the newest request pending until the old fade frees a slot.
                    // A third rapid transition never cuts off a still-audible voice.
                    return;
                }
                selected = track;
                if (!cache[track])
                {
                    cache[track] = Load(root, MusicFiles[track]);
                }
                if (!cache[track])
                {
                    return;
                }
                auto& voice = music[!music[0].source ? 0 : 1];
                voice.Clear();
                voice.clip = cache[track];
                if (FAILED(engine->CreateSourceVoice(&voice.source, &format)))
                {
                    voice.Clear();
                    Log("audio_voice_failed", MusicFiles[track]);
                    return;
                }
                XAUDIO2_BUFFER buffer = {};
                buffer.AudioBytes = static_cast<UINT32>(voice.clip->pcm.size());
                buffer.pAudioData = voice.clip->pcm.data();
                buffer.LoopCount = XAUDIO2_LOOP_INFINITE;
                voice.SetVolume(0);
                if (FAILED(voice.source->SubmitSourceBuffer(&buffer)) || FAILED(voice.source->Start()))
                {
                    voice.Clear();
                    Log("audio_voice_failed", MusicFiles[track]);
                    return;
                }
                voice.track = track;
                Log("audio_music", MusicFiles[track]);
                TrimCache();
            }

            void PlayCues(unsigned mask, Clock::time_point now)
            {
                if (!focused || muted)
                {
                    return; // Do not accumulate a burst of old clicks while silent or unfocused.
                }
                for (unsigned i = 0; i < CueCount; ++i)
                {
                    if (!(mask & (1u << i)) || !cues[i] || now - lastCue[i] < std::chrono::milliseconds(45))
                    {
                        continue;
                    }
                    for (auto& voice : effects)
                    {
                        XAUDIO2_VOICE_STATE state = {};
                        voice.source->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
                        if (state.BuffersQueued)
                        {
                            continue;
                        }
                        voice.source->Stop();
                        voice.clip = cues[i];
                        XAUDIO2_BUFFER buffer = {};
                        buffer.Flags = XAUDIO2_END_OF_STREAM;
                        buffer.AudioBytes = static_cast<UINT32>(voice.clip->pcm.size());
                        buffer.pAudioData = voice.clip->pcm.data();
                        voice.SetVolume(effectsVolume.load() / 100.f * .85f);
                        if (SUCCEEDED(voice.source->SubmitSourceBuffer(&buffer)) &&
                            SUCCEEDED(voice.source->Start()))
                        {
                            lastCue[i] = now;
                            Log("audio_cue", CueFiles[i]);
                        }
                        break;
                    }
                }
            }

            void Step(float seconds)
            {
                const bool silent = muted || !focused;
                const float target = silent ? 0.f : .85f;
                masterGain += (target - masterGain) * (std::min)(1.f, seconds * 16);
                musicDuck += ((ducked ? .48f : 1.f) - musicDuck) * (std::min)(1.f, seconds * 6);
                if (suspended && !silent)
                {
                    if (FAILED(engine->StartEngine()))
                    {
                        events.error = XAUDIO2_E_DEVICE_INVALIDATED;
                        return;
                    }
                    suspended = false;
                }
                if (std::fabs(masterGain - masterVolume) > .0001f)
                {
                    master->SetVolume(masterGain);
                    masterVolume = masterGain;
                }
                for (auto& voice : music)
                {
                    if (!voice.source)
                    {
                        continue;
                    }
                    const float aim = voice.track == selected ? 1.f : 0.f;
                    voice.gain += (std::clamp)(aim - voice.gain, -seconds / 1.1f, seconds / 1.1f);
                    voice.SetVolume(voice.gain * musicVolume.load() / 100.f * musicDuck);
                    if (!aim && voice.gain <= .001f)
                    {
                        voice.Clear();
                    }
                }
                for (auto& voice : effects)
                {
                    voice.SetVolume(effectsVolume.load() / 100.f * .85f);
                }
                if (!suspended && silent && masterGain < .001f)
                {
                    engine->StopEngine();
                    suspended = true;
                }
                TrimCache();
            }
        };

        void Run(const std::filesystem::path& root, const std::filesystem::path& settings,
                 unsigned initialRevision)
        {
            const HRESULT apartment = CoInitializeEx(nullptr, COINIT_MULTITHREADED);

            struct Apartment
            {
                HRESULT result;

                ~Apartment()
                {
                    if (SUCCEEDED(result))
                    {
                        CoUninitialize();
                    }
                }
            } cleanup{apartment};

            if (FAILED(apartment))
            {
                Log("audio_worker_failed", "Could not initialize its COM apartment.");
                return;
            }
            Backend backend;
            for (unsigned i = 0; i < CueCount && !stop; ++i)
            {
                backend.cues[i] = Load(root, CueFiles[i]);
            }
            auto previous = Clock::now(), retry = previous, saveAt = previous;
            unsigned persisted = initialRevision, observed = persisted;
            while (!stop)
            {
                const auto now = Clock::now();
                if (backend.engine && FAILED(backend.events.error.load()))
                {
                    Log("audio_device_reset", "Device error; restarting the audio graph on its worker.");
                    backend.Clear();
                    retry = now + std::chrono::seconds(2);
                }
                if (!backend.engine && now >= retry)
                {
                    backend.Open();
                    retry = now + std::chrono::seconds(5);
                }
                if (backend.engine)
                {
                    backend.SelectTrack(root, requested.load());
                    backend.PlayCues(pending.exchange(0), now);
                    backend.Step(
                        (std::clamp)(std::chrono::duration<float>(now - previous).count(), 0.f, .1f));
                }
                else
                {
                    pending = 0;
                }
                const auto changed = revision.load();
                if (changed != observed)
                {
                    observed = changed;
                    saveAt = now + std::chrono::milliseconds(500);
                }
                if (observed != persisted && now >= saveAt)
                {
                    SaveSettings(settings);
                    persisted = observed;
                }
                previous = now;
                std::unique_lock<std::mutex> lock(wakeMutex);
                wake.wait_for(lock, std::chrono::milliseconds(10), [] { return stop.load(); });
            }
            if (revision.load() != persisted)
            {
                SaveSettings(settings);
            }
            // Backend is destroyed before its COM apartment, and before the thread joins.
        }
    } // namespace

    void Initialize()
    {
        if (running || RenderProfiler::Environment("ASHEN_AUDIO") == "0")
        {
            return;
        }
        const auto root = AssetRoot(), directory = RenderProfiler::DataDirectory();
        const auto settings =
            directory.empty() ? std::filesystem::path() : directory / L"audio_settings_v1.cfg";
        ReadSettings(settings);
        stop = false;
        pending = 0;
        ducked = false;
        requested = static_cast<int>(Music::Title);
        const unsigned initialRevision = revision.load();
        running = true;
        try
        {
            worker = std::thread(
                [root, settings, initialRevision]
                {
                    try
                    {
                        Run(root, settings, initialRevision);
                    }
                    catch (const std::exception& error)
                    {
                        available = false;
                        Log("audio_worker_failed", error.what());
                    }
                });
        }
        catch (const std::exception& error)
        {
            running = false;
            RenderProfiler::Event("audio_worker_failed", error.what());
        }
    }

    void Shutdown()
    {
        stop = true;
        wake.notify_one();
        if (worker.joinable())
        {
            worker.join();
        }
        running = false;
        available = false;
        pending = 0;
        Tick();
    }

    void Tick()
    {
        std::vector<std::pair<std::string, std::string>> events;
        {
            std::lock_guard<std::mutex> lock(diagnosticMutex);
            events.swap(diagnostics);
        }
        for (const auto& event : events)
        {
            RenderProfiler::Event(event.first.c_str(), event.second);
        }
    }

    void Select(Music music, bool duck)
    {
        const int value = static_cast<int>(music);
        if (value >= -1 && value < MusicCount)
        {
            requested = value;
            ducked = duck;
        }
    }

    Music BossMusic(unsigned town)
    {
        return town < 12 ? static_cast<Music>(static_cast<int>(Music::StarLion) + town) : Music::Field;
    }

    void Play(Cue cue)
    {
        const unsigned value = static_cast<unsigned>(cue);
        if (running && value < CueCount && !muted && focused)
        {
            pending.fetch_or(1u << value);
        }
    }

    void SetFocused(bool value)
    {
        focused = value;
        if (!value)
        {
            pending = 0;
        }
    }

    void ToggleMute()
    {
        muted = !muted.load();
        ++revision;
    }

    void AdjustMusic(int steps)
    {
        musicVolume = (std::clamp)(musicVolume.load() + steps * 5, 0, 100);
        ++revision;
    }

    void AdjustEffects(int steps)
    {
        effectsVolume = (std::clamp)(effectsVolume.load() + steps * 5, 0, 100);
        ++revision;
        Play(Cue::Click);
    }

    std::wstring Status()
    {
        return !running ? L"소리 꺼짐"
               : muted  ? L"전체 음소거 · F11로 켜기"
                        : L"배경음 " + std::to_wstring(musicVolume.load()) + L"% · 효과음 " +
                              std::to_wstring(effectsVolume.load()) + L"%" +
                              (available ? L"" : L" · 오디오 장치 연결 중");
    }
} // namespace GameAudio
