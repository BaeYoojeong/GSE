#pragma once

#include "MeshCache.h"
#include "WorldTypes.h"

namespace Ashen::TownBossGeometry
{
    // Fixed pose keys: phase, eight-way facing and casting; bob and glow are instance uniforms.
    void Append(std::vector<MeshCache::Vertex>& vertices, unsigned town, int facing, bool enraged,
                bool casting);
    void Gate(std::vector<MeshCache::Vertex>& vertices, unsigned town);
    void Arena(std::vector<MeshCache::Vertex>& vertices, unsigned town);
} // namespace Ashen::TownBossGeometry
