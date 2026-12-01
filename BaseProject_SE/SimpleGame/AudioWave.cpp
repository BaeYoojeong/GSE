#include "AudioWave.h"
#include <cstring>

namespace AudioWave
{
    namespace
    {
        unsigned U16(const std::vector<std::uint8_t>& data, std::size_t at)
        {
            return data[at] | (static_cast<unsigned>(data[at + 1]) << 8);
        }

        std::uint32_t U32(const std::vector<std::uint8_t>& data, std::size_t at)
        {
            return U16(data, at) | (static_cast<std::uint32_t>(U16(data, at + 2)) << 16);
        }

        bool Tag(const std::vector<std::uint8_t>& data, std::size_t at, const char* text)
        {
            return std::memcmp(data.data() + at, text, 4) == 0;
        }
    } // namespace

    bool Decode(const std::vector<std::uint8_t>& bytes, Clip& clip)
    {
        clip.pcm.clear();
        if (bytes.size() < 44 || bytes.size() > MaximumBytes || !Tag(bytes, 0, "RIFF") ||
            !Tag(bytes, 8, "WAVE") || U32(bytes, 4) != bytes.size() - 8)
        {
            return false;
        }
        bool format = false, data = false;
        std::size_t pcmStart = 0, pcmBytes = 0;
        for (std::size_t at = 12; at < bytes.size();)
        {
            if (bytes.size() - at < 8)
            {
                return false;
            }
            const std::size_t count = U32(bytes, at + 4), start = at + 8;
            if (count > bytes.size() - start)
            {
                return false;
            }
            if (Tag(bytes, at, "fmt "))
            {
                if (format || count < 16 || U16(bytes, start) != 1 || U16(bytes, start + 2) != Channels ||
                    U32(bytes, start + 4) != SampleRate || U32(bytes, start + 8) != SampleRate * BlockAlign ||
                    U16(bytes, start + 12) != BlockAlign || U16(bytes, start + 14) != Bits)
                {
                    return false;
                }
                format = true;
            }
            else if (Tag(bytes, at, "data"))
            {
                if (data || !count || count % BlockAlign)
                {
                    return false;
                }
                data = true;
                pcmStart = start;
                pcmBytes = count;
            }
            const std::size_t padding = count & 1;
            if (padding > bytes.size() - start - count)
            {
                return false;
            }
            at = start + count + padding;
        }
        if (!format || !data)
        {
            return false;
        }
        clip.pcm.assign(bytes.begin() + pcmStart, bytes.begin() + pcmStart + pcmBytes);
        return true;
    }
} // namespace AudioWave
