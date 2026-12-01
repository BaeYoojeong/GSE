#pragma once

#include "MeshCache.h"

namespace Ashen::RegionalMonsterGeometry
{
    void Append(std::vector<MeshCache::Vertex>& vertices, unsigned variant, unsigned frame, int facing,
                bool attacking);
} // namespace Ashen::RegionalMonsterGeometry
