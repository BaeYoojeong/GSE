#pragma once

#include "WorldTypes.h"
#include <array>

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
        float movement = 88;
        bool poison = false;
    };

    constexpr unsigned Count = 9;
    const Profile& Get(unsigned variant);
    unsigned RegionalVariant(ChunkKey chunk, int slot);
    std::array<float, 3> Palette(unsigned variant);
    Type QuarryType(ChunkKey village, int slot);
    bool Ranged(unsigned variant);
    bool Sweep(Vec2 from, Vec2 to, Vec2 center, float radius, float& fraction);
} // namespace Ashen::Monsters
