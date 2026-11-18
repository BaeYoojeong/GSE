#pragma once

#include "MeshCache.h"
#include "ItemCatalog.h"

namespace AshenGeometry
{
    enum class CharacterRole
    {
        Traveler,
        Enemy,
        Settler,
        Wanderer,
        Guardian,
        Giver,
        Cautious,
        Merchant,
        Hunter,
        Raider,
        EnemyArcher,
        EnemyHexer
    };

    // Project local X/Y ground coordinates and Z height into a cached upright mesh.
    // The renderer adds the projected actor anchor exactly once.
    void Building(std::vector<MeshCache::Vertex>& vertices, bool chapel, bool lit, unsigned variant,
                  float footprintScale = 1);
    void Rubble(std::vector<MeshCache::Vertex>& vertices);
    void Grave(std::vector<MeshCache::Vertex>& vertices);
    void Equipment(std::vector<MeshCache::Vertex>& vertices, unsigned armor, Ashen::ItemId weapon,
                   unsigned frame, int facing, bool dead, unsigned castFrame = 0, bool skeletonHand = false);
    void Player(std::vector<MeshCache::Vertex>& vertices, unsigned frame, int facing, bool dead,
                unsigned castFrame = 0, unsigned armor = 0, Ashen::ItemId weapon = Ashen::ItemId::Count);
    void Character(std::vector<MeshCache::Vertex>& vertices, CharacterRole role, unsigned frame, int facing,
                   bool dead = false, bool attacking = false, unsigned castFrame = 0, bool wandHeld = false,
                   unsigned armor = 0, Ashen::ItemId weapon = Ashen::ItemId::Count);
} // namespace AshenGeometry
