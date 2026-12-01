#pragma once
#include "TownBossPatterns.h"

namespace Ashen::TownBossSequence
{
    struct Sample
    {
        Vec2 position;
        float height = 0, opacity = 1;
        bool traveling = false, targetable = true, rolling = false;
        BossTravel mode = BossTravel::Step;
    };

    TownBossPlan Signature(BossPattern pattern, bool phase2, Vec2 boss, Vec2 target);
    void ScheduleStatic(TownBossPlan& plan, BossPattern pattern, bool phase2);
    Sample At(const TownBossPlan& plan, float time);
    bool Contact(const TownBossPlan& plan, unsigned leg, float before, float after, Vec2 player);
    Vec2 Inside(Vec2 point, float radius = 238);
} // namespace Ashen::TownBossSequence
