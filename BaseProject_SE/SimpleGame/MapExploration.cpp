#include "MapExploration.h"
#include <cmath>
#include <istream>
#include <ostream>
#include <string>

namespace Ashen
{
    namespace
    {
        constexpr float CellSize = ChunkSize / MapExploration::CellsPerChunk;

        std::int64_t Divide(int value)
        {
            return value / MapExploration::CellsPerChunk -
                   (value % MapExploration::CellsPerChunk < 0 ? 1 : 0);
        }
    } // namespace

    bool MapExploration::Visit(const Location& location)
    {
        if (!std::isfinite(location.local.x) || !std::isfinite(location.local.y) || location.local.x < 0 ||
            location.local.x >= ChunkSize || location.local.y < 0 || location.local.y >= ChunkSize ||
            location.chunk.x <= INT64_MIN + 4 || location.chunk.x >= INT64_MAX - 4 ||
            location.chunk.y <= INT64_MIN + 4 || location.chunk.y >= INT64_MAX - 4)
        {
            return false;
        }
        bool changed = false;
        const int left = static_cast<int>(std::floor((location.local.x - SightRadius) / CellSize));
        const int top = static_cast<int>(std::floor((location.local.y - SightRadius) / CellSize));
        const int right = static_cast<int>(std::floor((location.local.x + SightRadius) / CellSize));
        const int bottom = static_cast<int>(std::floor((location.local.y + SightRadius) / CellSize));
        for (int y = top; y <= bottom; ++y)
        {
            for (int x = left; x <= right; ++x)
            {
                const float dx = (x + .5f) * CellSize - location.local.x;
                const float dy = (y + .5f) * CellSize - location.local.y;
                if (dx * dx + dy * dy > SightRadius * SightRadius)
                {
                    continue;
                }
                const auto cx = Divide(x), cy = Divide(y);
                const ChunkKey chunk = {location.chunk.x + cx, location.chunk.y + cy};
                const int ix = x - static_cast<int>(cx) * CellsPerChunk;
                const int iy = y - static_cast<int>(cy) * CellsPerChunk;
                const auto bit = std::uint64_t{1} << (iy * CellsPerChunk + ix);
                auto& bits = discovered[chunk];
                changed |= (bits & bit) == 0;
                bits |= bit;
            }
        }
        revision += changed ? 1 : 0;
        return changed;
    }

    bool MapExploration::Visible(const Location& location) const
    {
        if (!std::isfinite(location.local.x) || !std::isfinite(location.local.y) || location.local.x < 0 ||
            location.local.x >= ChunkSize || location.local.y < 0 || location.local.y >= ChunkSize)
        {
            return false;
        }
        const auto found = discovered.find(location.chunk);
        const int x = static_cast<int>(location.local.x / CellSize);
        const int y = static_cast<int>(location.local.y / CellSize);
        return found != discovered.end() &&
               (found->second & (std::uint64_t{1} << (y * CellsPerChunk + x))) != 0;
    }

    bool MapExploration::Read(std::istream& in)
    {
        std::string marker;
        std::size_t count = 0;
        if (!(in >> marker >> count) || marker != "MAP_EXPLORATION_V1" || count > 1000000)
        {
            return false;
        }
        decltype(discovered) candidate;
        constexpr auto limit = INT64_MAX / 4;
        for (std::size_t i = 0; i < count; ++i)
        {
            ChunkKey chunk;
            std::uint64_t bits = 0;
            if (!(in >> chunk.x >> chunk.y >> bits) || !bits || chunk.x < -limit || chunk.x > limit ||
                chunk.y < -limit || chunk.y > limit || !candidate.emplace(chunk, bits).second)
            {
                return false;
            }
        }
        discovered = std::move(candidate);
        ++revision;
        return true;
    }

    void MapExploration::Write(std::ostream& out) const
    {
        out << "MAP_EXPLORATION_V1 " << discovered.size() << '\n';
        for (const auto& pair : discovered)
        {
            out << pair.first.x << ' ' << pair.first.y << ' ' << pair.second << '\n';
        }
    }
} // namespace Ashen
