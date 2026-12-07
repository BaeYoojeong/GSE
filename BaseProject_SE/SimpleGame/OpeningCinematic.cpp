#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "OpeningCinematic.h"
#include "OpeningTimeline.h"
#include "CinematicMovie.h"
#include "DarkAgeRenderer.h"
#include "UiImage.h"
#include "MagicalTheme.h"
#include "RenderProfiler.h"
#include "GameAudio.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>

namespace OpeningCinematic
{
    namespace
    {
        Timeline timeline;
        std::unique_ptr<CinematicMovie> movie;
        CinematicMovie::Frame frame;
        unsigned texture = 0, poster = 0;
        std::uint64_t uploaded = 0;
        float loading = 0, reveal = 0;
        bool started = false, hovered = false;

        void Finish(const char* reason)
        {
            timeline.Finish();
            if (movie)
            {
                movie->Stop(); // No UI-thread join; the local decoder exits independently.
            }
            AshenRenderer::DeleteImage(texture);
            AshenRenderer::DeleteImage(poster);
            texture = 0;
            poster = 0;
            frame = {};
            reveal = .3f;
            RenderProfiler::Event("opening_finished", reason, uploaded);
        }

        const wchar_t* Caption(float time)
        {
            if (time >= .8f && time < 5.5f)
            {
                return L"별빛이 잠든 밤, 작은 마을에 새로운 바람이 불었다.";
            }
            if (time >= 6.5f && time < 11.5f)
            {
                return L"누군가는 나누고, 누군가는 빼앗는다.";
            }
            if (time >= 12.5f && time < 17.5f)
            {
                return L"작은 선택이 세계의 내일을 바꾼다.";
            }
            if (time >= 18.5f && time < 21.7f)
            {
                return L"당신의 마법으로, 새로운 이야기를 시작하세요.";
            }
            return L"";
        }
    } // namespace

    bool Start()
    {
        Shutdown();
        wchar_t executable[32768] = {};
        const DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
        if (!length || length >= 32768)
        {
            return false;
        }
        const auto path = std::filesystem::path(executable).parent_path() / L"Assets/Cinematics/Opening.mp4";
        std::error_code error;
        if (!std::filesystem::is_regular_file(path, error))
        {
            RenderProfiler::Event("opening_unavailable", "movie_missing; showing_title");
            return false;
        }
        poster = UiImage::Load(L"Assets/Cinematics/OpeningPoster.png");
        try
        {
            movie = std::make_unique<CinematicMovie>(path);
        }
        catch (...)
        {
            RenderProfiler::Event("opening_unavailable", "decoder_thread; showing_title");
            return false;
        }
        uploaded = 0;
        loading = reveal = 0;
        started = hovered = false;
        timeline.Start();
        RenderProfiler::Event("opening_started", "Blender original; 22s; asynchronous MP4");
        return true;
    }

    void Shutdown()
    {
        if (movie)
        {
            movie->Stop();
        }
        movie.reset();
        AshenRenderer::DeleteImage(texture);
        AshenRenderer::DeleteImage(poster);
        texture = poster = 0;
        frame = {};
        timeline.Finish();
        timeline.ClearInput();
    }

    void Update(float seconds)
    {
        const float dt = std::isfinite(seconds) ? (std::clamp)(seconds, 0.f, .1f) : 0;
        reveal = (std::max)(0.f, reveal - dt);
        if (!timeline.Active())
        {
            if (movie && movie->Inspect().finished)
            {
                movie.reset();
            }
            return;
        }
        if (movie->TakeFrame(frame))
        {
            if (!texture)
            {
                texture = AshenRenderer::CreateImage(frame.width, frame.height, frame.rgba);
            }
            else
            {
                AshenRenderer::UpdateImage(texture, frame.width, frame.height, frame.rgba);
            }
            ++uploaded;
            started = texture != 0;
        }
        const auto status = movie->Inspect();
        loading += dt;
        if (status.failed || (!started && loading > 3))
        {
            RenderProfiler::Event("opening_unavailable", status.failed ? status.error : "startup_timeout");
            Finish("video_unavailable_to_title");
            return;
        }
        if (started)
        {
            timeline.Advance(dt);
            movie->Request(timeline.Elapsed());
            if (!timeline.Active())
            {
                Finish("natural_end_to_title");
            }
        }
    }

    void Render()
    {
        using namespace AshenRenderer;
        using namespace MagicalTheme;
        BeginUiFrame();
        Panel(UiLeft, UiTop, Width, Height, Deep);
        Image(UiLeft, UiTop, Width, Height, texture ? texture : poster);
        const float time = timeline.Elapsed();
        float fade = (std::max)((std::clamp)(1 - time / .55f, 0.f, 1.f),
                                (std::clamp)((time - 21.45f) / .55f, 0.f, 1.f));
        for (float cut : {6.f, 12.f, 18.f})
        {
            fade = (std::max)(fade, (std::clamp)(1 - std::fabs(time - cut) / .18f, 0.f, 1.f));
        }
        Panel(UiLeft, UiTop, Width, Height, {0, 0, 0, fade});
        Panel(UiLeft, UiTop, Width, 46, {Deep.r, Deep.g, Deep.b, .94f});
        Panel(UiLeft, UiTop + Height - 84, Width, 84, {Deep.r, Deep.g, Deep.b, .94f});
        Text(UiLeft + 22, UiTop + 15, L"GEMDOKA  /  작은 별빛의 시작", 15, Paper);
        CenteredText(UiLeft + 80, UiTop + Height - 59, Width - 160, Caption(time), 22, Paper);
        Panel(UiLeft + 22, UiTop + Height - 13, Width - 44, 2, Border);
        Panel(UiLeft + 22, UiTop + Height - 13, (Width - 44) * timeline.Progress(), 2, Mint);
        Panel(Timeline::SkipX, Timeline::SkipY, Timeline::SkipWidth, Timeline::SkipHeight,
              hovered ? Border : Night);
        Panel(Timeline::SkipX + 2, Timeline::SkipY + 2, Timeline::SkipWidth - 4, Timeline::SkipHeight - 4,
              Deep);
        CenteredText(Timeline::SkipX, Timeline::SkipY + 13, Timeline::SkipWidth, L"건너뛰기  Esc / Space", 17,
                     hovered ? Mint : Paper);
        EndFrame();
    }

    bool Active()
    {
        return timeline.Active();
    }

    float RevealOpacity()
    {
        return (std::clamp)(reveal / .3f, 0.f, 1.f);
    }

    State Inspect()
    {
        return {timeline.Active(), started, timeline.Elapsed(), uploaded};
    }

    bool Key(unsigned char key, bool down)
    {
        const bool active = timeline.Active();
        const bool handled = timeline.Key(key, down);
        if (active && !timeline.Active())
        {
            Finish("keyboard_skip_to_title");
            GameAudio::Play(GameAudio::Cue::Confirm);
        }
        return handled;
    }

    bool PointerButton(float x, float y, bool down, bool valid)
    {
        const bool active = timeline.Active();
        const bool handled = timeline.PointerButton(x, y, down, valid);
        if (active && !timeline.Active())
        {
            Finish("pointer_skip_to_title");
            GameAudio::Play(GameAudio::Cue::Confirm);
        }
        return handled;
    }

    void PointerMove(float x, float y, bool valid)
    {
        hovered = Timeline::Hit(x, y, valid);
    }

    void ClearInput()
    {
        timeline.ClearInput();
        hovered = false;
    }
} // namespace OpeningCinematic
