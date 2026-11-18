#include "MonsterArchetypes.h"
#include <algorithm>
#include <cmath>

namespace Ashen::Monsters
{
    const Profile& Get(unsigned variant)
    {
        static const Profile profiles[] = {{Type::Melee, L"잿빛 망자", 48, 240, 40, .65f, 1.2f, 0, 24},
                                           {Type::Archer, L"가시 궁수", 350, 440, 235, .7f, 1.9f, 260, 10},
                                           {Type::Hexer, L"재의 주술사", 410, 490, 275, .95f, 2.6f, 215, 14}};
        return profiles[variant < 3 ? variant : 0];
    }

    Type QuarryType(ChunkKey village, int slot)
    {
        const int value = static_cast<int>(village.x % 3 + village.y % 3) + slot;
        return static_cast<Type>((value % 3 + 3) % 3);
    }

    bool Ranged(unsigned variant)
    {
        return Get(variant).type != Type::Melee;
    }

    bool Sweep(Vec2 from, Vec2 to, Vec2 center, float radius, float& fraction)
    {
        const Vec2 delta = {to.x - from.x, to.y - from.y};
        const Vec2 offset = {from.x - center.x, from.y - center.y};
        const float c = offset.x * offset.x + offset.y * offset.y - radius * radius;
        if (c <= 0)
        {
            fraction = 0;
            return true;
        }
        const float a = delta.x * delta.x + delta.y * delta.y;
        if (a <= .000001f)
        {
            return false;
        }
        const float b = offset.x * delta.x + offset.y * delta.y;
        const float discriminant = b * b - a * c;
        if (discriminant < 0)
        {
            return false;
        }
        const float t = (-b - std::sqrt(discriminant)) / a;
        if (t < 0 || t > 1)
        {
            return false;
        }
        fraction = t;
        return true;
    }
} // namespace Ashen::Monsters
