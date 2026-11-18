#pragma once

#include "WorldTypes.h"

namespace Ashen::Monsters
{
    enum class Type : unsigned
    {
        Melee,
        Archer,
        Hexer
    };

    struct Profile
    {
        Type type;
        const wchar_t* name;
        float range, aggro, preferredDistance, windup, cooldown, speed, damage;
    };

    const Profile& Get(unsigned variant);
    Type QuarryType(ChunkKey village, int slot);
    bool Ranged(unsigned variant);
    bool Sweep(Vec2 from, Vec2 to, Vec2 center, float radius, float& fraction);
} // namespace Ashen::Monsters
