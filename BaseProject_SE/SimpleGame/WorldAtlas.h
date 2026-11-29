#pragma once

#include "WorldTypes.h"
#include <vector>

namespace Ashen::WorldAtlas
{
    constexpr float ArtWidth = 1670, ArtHeight = 941, PixelsPerChunk = 48;
    constexpr float ArtOriginX = 817, ArtOriginY = 512;
    constexpr float MapLeft = .5f - ArtOriginX / PixelsPerChunk;
    constexpr float MapTop = 600.f / ChunkSize - ArtOriginY / PixelsPerChunk;
    constexpr float MapWidth = ArtWidth / PixelsPerChunk;
    constexpr float MapHeight = ArtHeight / PixelsPerChunk;

    enum class Terrain : unsigned
    {
        Forest,
        Meadow,
        Crystal,
        Snow,
        Sand,
        Water
    };

    struct RoadLink
    {
        unsigned from, to;
    };

    bool Contains(ChunkKey chunk);
    Vec2 ArtPoint(const Location& location);
    Location FromArt(Vec2 point);
    const std::vector<RoadLink>& Roads();
    bool Connected(unsigned from, unsigned to);
    bool RoadChunk(ChunkKey chunk);
    bool Traversable(ChunkKey chunk);
    ChunkKey NearbyLand(ChunkKey chunk, bool wilderness = false);
    Terrain Surface(ChunkKey chunk);
    bool Road(ChunkKey chunk, int column, int row);
    bool NextStep(ChunkKey from, ChunkKey to, ChunkKey& next);
    ChunkKey Migrate(ChunkKey chunk, int oldSpacing);
} // namespace Ashen::WorldAtlas
