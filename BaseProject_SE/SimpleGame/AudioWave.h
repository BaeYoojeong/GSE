#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace AudioWave
{
    constexpr unsigned SampleRate = 24000, Channels = 2, Bits = 16, BlockAlign = 4;
    constexpr std::size_t MaximumBytes = 8 * 1024 * 1024;

    struct Clip
    {
        std::vector<std::uint8_t> pcm;
    };

    // Deliberately accepts the bundled, uniform PCM format. Never passes unvalidated RIFF data to a voice.
    bool Decode(const std::vector<std::uint8_t>& bytes, Clip& clip);
} // namespace AudioWave
