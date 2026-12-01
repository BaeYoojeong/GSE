#pragma once

#include "TownBosses.h"
#include <vector>

namespace Ashen
{
    struct TownBossStrike
    {
        enum class Shape
        {
            Circle,
            Beam,
            Ring,
            Capsule,
            Sector
        };
        Shape shape = Shape::Circle;
        Vec2 center;
        float radius = 60;
        unsigned heading = 0;
        float length = 560, width = 48;
        float innerRadius = 0;
        Vec2 end;
        float angle = 0, halfAngle = .65f;
        float progress = 0;
        bool impact = false;
    };

    enum class BossTravel
    {
        Rush,
        Leap,
        Step,
        Orbit,
        Burrow,
        Blink,
        Strafe,
        Roll
    };

    struct TownBossLeg
    {
        Vec2 from, to;
        float start = 0, duration = .5f, contactRadius = 0;
        BossTravel mode = BossTravel::Step;
        float arcStart = 0, arcEnd = 0, arcRadius = 160;
    };

    struct TownBossPulse
    {
        float at = 0, warning = .8f, power = 1;
        std::vector<TownBossStrike> strikes;
    };

    struct TownBossPlan
    {
        std::vector<TownBossStrike> strikes;
        float windup = 1.4f;
        Vec2 origin;
        std::vector<TownBossLeg> legs;
        std::vector<TownBossPulse> pulses;
        float execution = .3f, recovery = 1.5f;
    };

    namespace TownBossPatterns
    {
        // A plan snapshots the target and stage once. Timers never retarget its geometry.
        TownBossPlan Build(BossPattern pattern, bool enraged, Vec2 boss, Vec2 player);
        bool Contains(const TownBossStrike& strike, Vec2 point);
        const wchar_t* Name(BossPattern pattern);
    } // namespace TownBossPatterns
} // namespace Ashen
