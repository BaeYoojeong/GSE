#include "AcceptanceChecks.h"
#include "AudioWave.h"
#include "GameAudio.h"
#include <set>

namespace Ashen
{
    void AcceptanceChecks::AudioData(const std::function<void(bool, const char*)>& require)
    {
        const auto put32 = [](std::vector<std::uint8_t>& bytes, std::size_t at, std::uint32_t value)
        {
            for (unsigned i = 0; i < 4; ++i)
            {
                bytes[at + i] = static_cast<std::uint8_t>(value >> (i * 8));
            }
        };
        std::vector<std::uint8_t> bytes = {'R', 'I', 'F', 'F',  0, 0, 0, 0, 'W', 'A', 'V', 'E',  'f',
                                           'm', 't', ' ', 16,   0, 0, 0, 1, 0,   2,   0,   0xc0, 0x5d,
                                           0,   0,   0,   0x77, 1, 0, 4, 0, 16,  0,   'd', 'a',  't',
                                           'a', 8,   0,   0,    0, 0, 0, 0, 0,   1,   0,   1,    0};
        put32(bytes, 4, static_cast<std::uint32_t>(bytes.size() - 8));
        AudioWave::Clip clip;
        require(AudioWave::Decode(bytes, clip) && clip.pcm.size() == 8,
                "audio_pcm_reader_accepts_the_bundled_stereo_24000_hz_format");
        for (std::size_t length = 0; length < bytes.size(); ++length)
        {
            const std::vector<std::uint8_t> truncated(bytes.begin(), bytes.begin() + length);
            require(!AudioWave::Decode(truncated, clip) && clip.pcm.empty(),
                    "audio_reader_rejects_every_truncated_header_and_payload_without_stale_pcm");
        }
        auto corrupt = bytes;
        corrupt[20] = 3;
        require(!AudioWave::Decode(corrupt, clip), "audio_float_data_is_not_misread_as_pcm16");
        corrupt = bytes;
        corrupt[22] = 1;
        require(!AudioWave::Decode(corrupt, clip), "audio_pool_rejects_incompatible_channel_counts");
        corrupt = bytes;
        put32(corrupt, 40, 0xffffffffu);
        require(!AudioWave::Decode(corrupt, clip), "audio_chunk_length_cannot_overrun_the_file");
        corrupt = bytes;
        put32(corrupt, 40, 7);
        require(!AudioWave::Decode(corrupt, clip), "audio_payload_must_contain_complete_stereo_frames");
        auto padded = bytes;
        const std::vector<std::uint8_t> junk = {'J', 'U', 'N', 'K', 1, 0, 0, 0, 42, 0};
        padded.insert(padded.begin() + 12, junk.begin(), junk.end());
        put32(padded, 4, static_cast<std::uint32_t>(padded.size() - 8));
        require(AudioWave::Decode(padded, clip) && clip.pcm.size() == 8,
                "audio_reader_skips_padded_unknown_riff_chunks");
        auto duplicate = bytes;
        duplicate.insert(duplicate.end(), bytes.begin() + 36, bytes.end());
        put32(duplicate, 4, static_cast<std::uint32_t>(duplicate.size() - 8));
        require(!AudioWave::Decode(duplicate, clip), "audio_reader_rejects_duplicate_data_chunks");
        std::set<GameAudio::Music> themes;
        for (unsigned town = 0; town < 12; ++town)
        {
            themes.insert(GameAudio::BossMusic(town));
        }
        require(themes.size() == 12 && GameAudio::BossMusic(99) == GameAudio::Music::Field,
                "each_boss_has_its_own_music_and_invalid_regions_have_a_safe_fallback");
        // No audio engine/device is initialized by this opt-in data test.
    }
} // namespace Ashen
