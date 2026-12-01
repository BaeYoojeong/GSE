#include "TownBosses.h"
#include "WorldAtlas.h"
#include "TownWorld.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <array>
#include <iterator>
#include <queue>

namespace Ashen::WorldAtlas
{
    namespace
    {
        bool Between(std::int64_t value, std::int64_t a, std::int64_t b)
        {
            return value >= (std::min)(a, b) && value <= (std::max)(a, b);
        }

        bool Land(Vec2 point)
        {
            // The approved atlas coastline, simplified for the prototype's chunk terrain.
            static constexpr Vec2 coast[] = {
                {100, 80},   {295, 25},   {510, 44},   {657, 90},   {770, 32},   {1050, 25},  {1318, 65},
                {1480, 190}, {1580, 220}, {1650, 415}, {1630, 600}, {1500, 720}, {1350, 825}, {1235, 915},
                {1050, 923}, {930, 842},  {770, 832},  {610, 895},  {400, 887},  {245, 830},  {255, 698},
                {122, 670},  {25, 560},   {30, 400},   {105, 313},  {28, 240}};
            bool inside = false;
            for (unsigned i = 0, j = static_cast<unsigned>(std::size(coast)) - 1; i < std::size(coast);
                 j = i++)
            {
                const auto a = coast[i], b = coast[j];
                if ((a.y > point.y) != (b.y > point.y) &&
                    point.x < (b.x - a.x) * (point.y - a.y) / (b.y - a.y) + a.x)
                {
                    inside = !inside;
                }
            }
            const float lakeX = (point.x - 883) / 104, lakeY = (point.y - 115) / 55;
            const float bayX = (point.x - 1088) / 80, bayY = (point.y - 259) / 47;
            return inside && lakeX * lakeX + lakeY * lakeY > 1 && bayX * bayX + bayY * bayY > 1;
        }
    } // namespace

    bool Contains(ChunkKey chunk)
    {
        return chunk.x >= -17 && chunk.x <= 18 && chunk.y >= -10 && chunk.y <= 10;
    }

    Vec2 ArtPoint(const Location& location)
    {
        if (!Contains(location.chunk))
        {
            return {-1, -1};
        }
        return {ArtOriginX + (static_cast<float>(location.chunk.x) + location.local.x / ChunkSize - .5f) *
                                 PixelsPerChunk,
                ArtOriginY + (static_cast<float>(location.chunk.y) + location.local.y / ChunkSize -
                              600.f / ChunkSize) *
                                 PixelsPerChunk};
    }

    Location FromArt(Vec2 point)
    {
        const float x = MapLeft + point.x / PixelsPerChunk;
        const float y = MapTop + point.y / PixelsPerChunk;
        const auto cx = static_cast<std::int64_t>(std::floor(x));
        const auto cy = static_cast<std::int64_t>(std::floor(y));
        return {{cx, cy}, {(x - cx) * ChunkSize, (y - cy) * ChunkSize}};
    }

    const std::vector<RoadLink>& Roads()
    {
        // The old seven-town links remain valid for saved couriers. Five new frontier links extend them.
        static const std::vector<RoadLink> roads = {{0, 1}, {1, 2},  {0, 3},  {1, 4}, {2, 5},
                                                    {3, 4}, {4, 5},  {4, 6},  {0, 7}, {1, 8},
                                                    {5, 9}, {3, 10}, {6, 11}, {5, 11}};
        return roads;
    }

    bool Connected(unsigned from, unsigned to)
    {
        for (const auto& road : Roads())
        {
            if ((road.from == from && road.to == to) || (road.from == to && road.to == from))
            {
                return true;
            }
        }
        return false;
    }

    bool RoadChunk(ChunkKey chunk)
    {
        for (const auto& road : Roads())
        {
            const auto a = TownWorld::Towns()[road.from].center;
            const auto b = TownWorld::Towns()[road.to].center;
            // A connected L-shaped path uses the same clear central lanes as local NPC navigation.
            if ((chunk.y == a.y && Between(chunk.x, a.x, b.x)) ||
                (chunk.x == b.x && Between(chunk.y, a.y, b.y)))
            {
                return true;
            }
        }
        return false;
    }

    bool Traversable(ChunkKey chunk)
    {
        if (!Contains(chunk))
        {
            return true;
        }
        // Fixed, immutable terrain cache is shared safely by main and far-simulation workers.
        static const auto terrain = []
        {
            std::array<bool, 36 * 21> result = {};
            for (int y = -10; y <= 10; ++y)
            {
                for (int x = -17; x <= 18; ++x)
                {
                    const ChunkKey key = {x, y};
                    result[(y + 10) * 36 + x + 17] = TownBossWorld::Reserved(key) ||
                                                     TownWorld::At(key) >= 0 || RoadChunk(key) ||
                                                     Land(ArtPoint({key, {384, 384}}));
                }
            }
            return result;
        }();
        return terrain[static_cast<std::size_t>(chunk.y + 10) * 36 + static_cast<std::size_t>(chunk.x + 17)];
    }

    ChunkKey NearbyLand(ChunkKey chunk, bool wilderness)
    {
        const auto suitable = [wilderness](ChunkKey key)
        {
            return Traversable(key) && !TownBossWorld::Reserved(key) &&
                   (!wilderness || (TownWorld::At(key) < 0 && !TownBossWorld::MonsterExclusion(key)));
        };
        if (!Contains(chunk) || suitable(chunk))
        {
            return chunk;
        }
        for (int ring = 1; ring <= 6; ++ring)
        {
            for (int y = -ring; y <= ring; ++y)
            {
                for (int x = -ring; x <= ring; ++x)
                {
                    if (std::abs(x) != ring && std::abs(y) != ring)
                    {
                        continue;
                    }
                    const ChunkKey next = {chunk.x + x, chunk.y + y};
                    if (Contains(next) && suitable(next))
                    {
                        return next;
                    }
                }
            }
        }
        return TownWorld::Towns()[TownWorld::StartingTown].center;
    }

    Terrain Surface(ChunkKey chunk)
    {
        if (!Contains(chunk))
        {
            return Terrain::Forest;
        }
        if (!Traversable(chunk))
        {
            return Terrain::Water;
        }
        const auto point = ArtPoint({chunk, {384, 384}});
        if (point.x < 460 && point.y < 265)
        {
            return Terrain::Snow;
        }
        if (point.x > 1270 && point.y > 285 && point.y < 710)
        {
            return Terrain::Sand;
        }
        if (point.x > 955 && point.x < 1260 && point.y > 370 && point.y < 670)
        {
            return Terrain::Crystal;
        }
        return point.y > 620 ? Terrain::Meadow : Terrain::Forest;
    }

    bool Road(ChunkKey chunk, int column, int row)
    {
        return (TownWorld::At(chunk) >= 0 || RoadChunk(chunk)) &&
               ((column >= 10 && column <= 13) || (row >= 10 && row <= 13));
    }

    bool NextStep(ChunkKey from, ChunkKey to, ChunkKey& next)
    {
        if (!Contains(from) || !Contains(to) || from == to)
        {
            return false;
        }
        using Key = std::pair<ChunkKey, ChunkKey>;
        static thread_local std::map<Key, ChunkKey> cache;
        const Key key = {from, to};
        const auto found = cache.find(key);
        if (found != cache.end())
        {
            next = found->second;
            return !(next == from);
        }
        std::queue<ChunkKey> open;
        std::map<ChunkKey, ChunkKey> previous;
        previous.emplace(from, from);
        open.push(from);
        while (!open.empty() && !previous.count(to))
        {
            const auto here = open.front();
            open.pop();
            const ChunkKey adjacent[] = {
                {here.x + 1, here.y}, {here.x - 1, here.y}, {here.x, here.y + 1}, {here.x, here.y - 1}};
            for (const auto candidate : adjacent)
            {
                if (Contains(candidate) && Traversable(candidate) && !TownBossWorld::Reserved(candidate) &&
                    !previous.count(candidate))
                {
                    previous.emplace(candidate, here);
                    open.push(candidate);
                }
            }
        }
        next = from;
        if (previous.count(to))
        {
            next = to;
            while (!(previous.at(next) == from))
            {
                next = previous.at(next);
            }
        }
        if (cache.size() >= 4096)
        {
            cache.clear();
        }
        cache.emplace(key, next);
        return !(next == from);
    }

    ChunkKey Migrate(ChunkKey chunk, int oldSpacing)
    {
        for (unsigned town = 0; town < TownWorld::OriginalCount; ++town)
        {
            const auto old = TownWorld::PreviousCenter(town, oldSpacing);
            if (TownWorld::Contains(old, chunk))
            {
                const auto current = TownWorld::Towns()[town].center;
                return {chunk.x + current.x - old.x, chunk.y + current.y - old.y};
            }
        }
        return chunk;
    }
} // namespace Ashen::WorldAtlas
