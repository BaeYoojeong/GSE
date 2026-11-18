#include "ChapterGeometry.h"
#include "BlenderAssets.h"
#include "DarkAgeGeometry.h"

namespace ChapterGeometry
{
    void Tower(std::vector<MeshCache::Vertex>& vertices, bool lit)
    {
        if (!BlenderAssets::Append(lit ? "tower_lit" : "tower_dark", vertices))
        {
            AshenGeometry::Building(vertices, true, lit, 0);
        }
    }

    void Keeper(std::vector<MeshCache::Vertex>& vertices, bool enraged)
    {
        if (!BlenderAssets::Append(enraged ? "keeper_enraged" : "keeper_dark", vertices))
        {
            const auto start = vertices.size();
            AshenGeometry::Character(vertices, AshenGeometry::CharacterRole::EnemyHexer, 0, 3, false,
                                     enraged);
            for (auto i = start; i < vertices.size(); ++i)
            {
                vertices[i].x *= 1.45f;
                vertices[i].y *= 1.45f;
            }
        }
    }

    void Residence(std::vector<MeshCache::Vertex>& vertices, unsigned style)
    {
        if (!BlenderAssets::Append("cottage_" + std::to_string(style % 4), vertices))
        {
            // Keep the smaller footprint, but preserve house height relative to the chibi inhabitants.
            AshenGeometry::Building(vertices, false, true, style % 4, .55f);
        }
    }
} // namespace ChapterGeometry
