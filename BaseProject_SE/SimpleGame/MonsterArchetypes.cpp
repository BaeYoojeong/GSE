#include "MonsterArchetypes.h"
#include "WorldAtlas.h"
#include "TownWorld.h"
#include <algorithm>
#include <cmath>

namespace Ashen::Monsters
{
    const Profile& Get(unsigned variant)
    {
        static const Profile profiles[] = {
            {Type::Melee, L"잿빛 망자", 48, 240, 40, .65f, 1.2f, 0, 24},
            {Type::Archer, L"가시 궁수", 350, 440, 235, .7f, 1.9f, 260, 10},
            {Type::Hexer, L"재의 주술사", 410, 490, 275, .95f, 2.6f, 215, 14, 88, true},
            {Type::Melee, L"가시숲 정령", 50, 270, 42, .65f, 1.4f, 0, 15, 82},
            {Type::Melee, L"초원 방울토끼", 46, 260, 38, .5f, 1.1f, 0, 11, 110},
            {Type::Melee, L"수정 골렘", 60, 280, 46, 1.0f, 1.9f, 0, 21, 62},
            {Type::Hexer, L"서리 나방", 360, 440, 235, .85f, 2.2f, 240, 13, 82},
            {Type::Melee, L"모래 전갈", 48, 275, 38, .6f, 1.6f, 0, 10, 98, true},
            {Type::Hexer, L"달빛 해파리", 380, 450, 255, .9f, 2.4f, 200, 14, 76}};
        return profiles[variant < Count ? variant : 0];
    }

    unsigned RegionalVariant(ChunkKey chunk, int slot)
    {
        if (!WorldAtlas::Contains(chunk))
        {
            const auto value = chunk.x % 3 + chunk.y % 3 + slot;
            return static_cast<unsigned>((value % 3 + 3) % 3);
        }
        const auto terrain = WorldAtlas::Surface(chunk);
        unsigned regional = terrain == WorldAtlas::Terrain::Snow      ? 6u
                            : terrain == WorldAtlas::Terrain::Sand    ? 7u
                            : terrain == WorldAtlas::Terrain::Crystal ? 5u
                            : TownWorld::Nearest(chunk) == 8          ? 8u
                            : terrain == WorldAtlas::Terrain::Meadow  ? 4u
                                                                      : 3u;
        // Every region has its own species, with occasional familiar ranged monsters mixed in.
        return slot % 3 == 1 ? (regional == 5 || regional == 8 ? 2u : regional == 6 ? 6u : 1u) : regional;
    }

    Type QuarryType(ChunkKey village, int slot)
    {
        return Get(RegionalVariant(village, slot)).type;
    }

    std::array<float, 3> Palette(unsigned variant)
    {
        static const std::array<float, 3> colors[] = {
            {.70f, .34f, .37f}, {.94f, .66f, .27f}, {.72f, .42f, .95f},
            {.34f, .72f, .43f}, {.87f, .74f, .53f}, {.64f, .48f, .91f},
            {.55f, .86f, .98f}, {.88f, .56f, .29f}, {.64f, .72f, .98f}};
        return colors[variant < Count ? variant : 0];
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
