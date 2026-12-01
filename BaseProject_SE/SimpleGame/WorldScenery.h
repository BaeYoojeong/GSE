#pragma once

#include "MeshCache.h"

namespace Ashen::WorldScenery
{
    enum class Style : unsigned
    {
        FlowerBed,
        Lantern,
        Bench,
        Crystal,
        Pine,
        LilyPool,
        Palm,
        Blossom,
        Arch
    };

    // Pure geometry: one persistent cached mesh per style/palette, shared by all placed actors.
    void Append(std::vector<MeshCache::Vertex>& vertices, Style style, unsigned palette);
} // namespace Ashen::WorldScenery
