#include "TownBossSequence.h"
#include "MonsterArchetypes.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace Ashen::TownBossSequence
{
    namespace
    {
        constexpr float Pi = 3.141592654f, Turn = 6.283185307f;

        TownBossStrike Circle(Vec2 point, float radius)
        {
            TownBossStrike strike;
            strike.center = point;
            strike.radius = radius;
            return strike;
        }

        TownBossStrike Sector(Vec2 point, float angle, float half, float radius)
        {
            auto strike = Circle(point, radius);
            strike.shape = TownBossStrike::Shape::Sector;
            strike.angle = angle;
            strike.halfAngle = half;
            return strike;
        }

        void Pulse(TownBossPlan& plan, float at, TownBossStrike strike, float power = 1)
        {
            TownBossPulse pulse;
            pulse.at = at;
            pulse.warning = at == 0 ? plan.windup : .85f;
            pulse.power = power;
            pulse.strikes.push_back(strike);
            plan.pulses.push_back(std::move(pulse));
            plan.strikes.push_back(strike);
            plan.execution = (std::max)(plan.execution, at + .28f);
        }

        void Leg(TownBossPlan& plan, Vec2 from, Vec2 to, float at, float duration, BossTravel mode,
                 float radius = 0)
        {
            TownBossLeg leg;
            leg.from = from;
            leg.to = Inside(to);
            leg.start = at;
            leg.duration = duration;
            leg.mode = mode;
            leg.contactRadius = radius;
            plan.legs.push_back(leg);
            if (radius > 0)
            {
                auto strike = Circle(from, radius);
                strike.end = leg.to;
                strike.shape = TownBossStrike::Shape::Capsule;
                plan.strikes.push_back(strike);
            }
            plan.execution = (std::max)(plan.execution, at + duration + .12f);
        }
    } // namespace

    Vec2 Inside(Vec2 point, float radius)
    {
        const Vec2 delta = {point.x - 384, point.y - 384};
        const float length = std::hypot(delta.x, delta.y);
        return length > radius ? Vec2{384 + delta.x * radius / length, 384 + delta.y * radius / length}
                               : point;
    }

    void ScheduleStatic(TownBossPlan& plan, BossPattern pattern, bool phase2)
    {
        plan.recovery = phase2 ? 1.05f : 1.5f;
        const bool sequential = pattern == BossPattern::Starfall || pattern == BossPattern::ParallelWaves ||
                                pattern == BossPattern::CometLine;
        if (sequential)
        {
            const auto shapes = std::move(plan.strikes);
            plan.strikes.clear();
            const float gap = pattern == BossPattern::CometLine  ? .17f
                              : pattern == BossPattern::Starfall ? .32f
                                                                 : .4f;
            for (unsigned i = 0; i < shapes.size(); ++i)
            {
                Pulse(plan, i * gap, shapes[i], .8f);
            }
        }
        else
        {
            TownBossPulse pulse;
            pulse.warning = plan.windup;
            pulse.strikes = plan.strikes;
            plan.pulses.push_back(std::move(pulse));
        }
        if (pattern == BossPattern::Pulse)
        {
            plan.recovery = phase2 ? 1.8f : 2.2f;
        }
    }

    TownBossPlan Signature(BossPattern pattern, bool phase2, Vec2 boss, Vec2 player)
    {
        TownBossPlan plan;
        plan.origin = boss;
        plan.windup = phase2 ? .95f : 1.2f;
        plan.strikes.reserve(12);
        plan.legs.reserve(4);
        plan.pulses.reserve(12);
        const Vec2 target = Inside(player), delta = {target.x - boss.x, target.y - boss.y};
        const float distance = std::hypot(delta.x, delta.y);
        const Vec2 forward = distance > .01f ? Vec2{delta.x / distance, delta.y / distance} : Vec2{0, -1};
        const Vec2 right = {-forward.y, forward.x};
        const float aim = std::atan2(forward.y, forward.x);
        plan.recovery = phase2 ? 1.6f : 1.9f;
        switch (pattern)
        {
        case BossPattern::LionRush:
        case BossPattern::AntlerCharge:
        {
            const bool stag = pattern == BossPattern::AntlerCharge;
            Vec2 end = Inside({boss.x + forward.x * (distance + 110), boss.y + forward.y * (distance + 110)});
            if (DistanceSquared(end, boss) < 60 * 60)
            {
                end = Inside({384 - forward.x * 180, 384 - forward.y * 180});
            }
            const float duration = phase2 ? .36f : .48f;
            Leg(plan, boss, end, 0, duration, BossTravel::Rush, stag ? 48.f : 40.f);
            if (stag)
            {
                Pulse(plan, duration + .22f, Sector(end, aim, 1.05f, phase2 ? 185.f : 155.f), 1.1f);
            }
            else if (phase2)
            {
                const Vec2 second = Inside({target.x + right.x * 170, target.y + right.y * 170});
                Leg(plan, end, second, duration + .38f, .4f, BossTravel::Rush, 44);
                Pulse(plan, duration + .85f, Circle(second, 90), .8f);
            }
            plan.recovery = stag ? 2.1f : 1.8f;
            break;
        }
        case BossPattern::ThornCarousel:
            for (int i = 0; i < (phase2 ? 6 : 4); ++i)
            {
                Pulse(plan, i * .34f,
                      Sector(boss, aim + i * (phase2 ? Turn / 6 : Turn / 4), phase2 ? .48f : .42f, 245), .7f);
            }
            plan.recovery = 1.65f;
            break;
        case BossPattern::TidalRush:
        {
            const Vec2 left = Inside({target.x + right.x * 125, target.y + right.y * 125});
            const Vec2 finish = Inside({target.x - right.x * 160, target.y - right.y * 160});
            Leg(plan, boss, left, 0, .55f, BossTravel::Rush, 42);
            Leg(plan, left, finish, .78f, .6f, BossTravel::Rush, 42);
            Pulse(plan, .65f, Circle(left, 86), .75f);
            Pulse(plan, 1.48f, Circle(finish, phase2 ? 115.f : 92.f), .9f);
            if (phase2)
            {
                Leg(plan, finish, Inside({384 + forward.x * 170, 384 + forward.y * 170}), 1.8f, .45f,
                    BossTravel::Rush, 46);
            }
            break;
        }
        case BossPattern::AstralWarp:
        {
            const Vec2 flank = Inside({384 - forward.y * 170, 384 + forward.x * 170});
            Leg(plan, boss, flank, 0, .45f, BossTravel::Blink);
            const int count = phase2 ? 3 : 2;
            const float direction = std::atan2(target.y - flank.y, target.x - flank.x);
            for (int i = 0; i < count; ++i)
            {
                Pulse(plan, .7f + i * .38f,
                      Sector(flank, direction + (i - (count - 1) * .5f) * .5f, .45f, 315), .8f);
            }
            plan.recovery = 1.4f;
            break;
        }
        case BossPattern::SeismicMarch:
        {
            Vec2 from = boss;
            for (int i = 0; i < (phase2 ? 3 : 2); ++i)
            {
                const Vec2 end =
                    Inside({boss.x + forward.x * (i + 1) * 88, boss.y + forward.y * (i + 1) * 88});
                Leg(plan, from, end, i * .85f, .5f, BossTravel::Step);
                Pulse(plan, i * .85f + .56f, Circle(end, phase2 ? 125.f : 110.f), 1.1f);
                from = end;
            }
            plan.recovery = 2.4f;
            break;
        }
        case BossPattern::SkyDive:
        {
            Leg(plan, boss, target, 0, .85f, BossTravel::Leap);
            Pulse(plan, .85f, Circle(target, phase2 ? 116.f : 98.f), 1.2f);
            if (phase2)
            {
                const Vec2 second = Inside({target.x + right.x * 165, target.y + right.y * 165});
                Leg(plan, target, second, 1.2f, .7f, BossTravel::Leap);
                Pulse(plan, 1.9f, Circle(second, 105), 1.1f);
            }
            plan.recovery = 2.05f;
            break;
        }
        case BossPattern::BlizzardOrbit:
        {
            const float a = std::atan2(boss.y - 384, boss.x - 384);
            const Vec2 start = {384 + std::cos(a) * 160, 384 + std::sin(a) * 160};
            Leg(plan, boss, start, 0, .35f, BossTravel::Strafe);
            TownBossLeg arc;
            arc.from = start;
            arc.start = .35f;
            arc.duration = phase2 ? 1.65f : 2.1f;
            arc.arcStart = a;
            arc.arcEnd = a + (phase2 ? Turn : Pi * 1.5f);
            arc.mode = BossTravel::Orbit;
            arc.to = {384 + std::cos(arc.arcEnd) * 160, 384 + std::sin(arc.arcEnd) * 160};
            plan.legs.push_back(arc);
            plan.execution = arc.start + arc.duration + .3f;
            const int count = phase2 ? 6 : 4;
            for (int i = 1; i <= count; ++i)
            {
                const float angle = a + (arc.arcEnd - a) * i / count;
                Pulse(plan, arc.start + arc.duration * i / count,
                      Circle({384 + std::cos(angle) * 160, 384 + std::sin(angle) * 160}, 65), .7f);
            }
            break;
        }
        case BossPattern::MoonShellRoll:
        {
            Vec2 from = boss;
            const int count = phase2 ? 3 : 2;
            for (int i = 0; i < count; ++i)
            {
                Vec2 end = Inside({target.x + right.x * (i % 2 ? -180.f : 140.f),
                                   target.y + right.y * (i % 2 ? -180.f : 140.f)});
                if (DistanceSquared(end, from) < 40 * 40)
                {
                    end = Inside({768 - from.x, 768 - from.y});
                }
                Leg(plan, from, end, i * .72f, .5f, BossTravel::Roll, 54);
                from = end;
            }
            Pulse(plan, count * .72f, Circle(from, 100), .8f);
            plan.recovery = 2.2f;
            break;
        }
        case BossPattern::BurrowAmbush:
            Leg(plan, boss, target, 0, 1.05f, BossTravel::Burrow);
            Pulse(plan, 1.05f, Circle(target, phase2 ? 125.f : 105.f), 1.1f);
            if (phase2)
            {
                Pulse(plan, 1.5f, Sector(target, aim, 1.05f, 180), .8f);
            }
            plan.recovery = 2.1f;
            break;
        case BossPattern::GaleStrafe:
        {
            const Vec2 left = Inside({target.x + right.x * 180, target.y + right.y * 180});
            const Vec2 end = Inside({target.x - right.x * 180, target.y - right.y * 180});
            Leg(plan, boss, left, 0, .45f, BossTravel::Strafe);
            Leg(plan, left, end, .45f, 1.0f, BossTravel::Strafe);
            for (int i = 0; i < (phase2 ? 5 : 3); ++i)
            {
                const float t = i / static_cast<float>(phase2 ? 4 : 2);
                const Vec2 point = {left.x + (end.x - left.x) * t, left.y + (end.y - left.y) * t};
                const float direction = std::atan2(target.y - point.y, target.x - point.x);
                Pulse(plan, .65f + t * .8f, Sector(point, direction, .5f, 210), .7f);
            }
            plan.recovery = 1.5f;
            break;
        }
        case BossPattern::DawnBreath:
            for (int i = 0; i < (phase2 ? 6 : 4); ++i)
            {
                Pulse(plan, i * .32f,
                      Sector(boss, aim - .85f + i * (phase2 ? .34f : .55f), phase2 ? .48f : .42f, 285), .75f);
            }
            plan.recovery = 2.2f;
            break;
        case BossPattern::TailScythe:
            Pulse(plan, 0, Sector(boss, aim, phase2 ? 1.35f : 1.1f, 190), 1.05f);
            if (phase2)
            {
                Pulse(plan, .75f, Sector(boss, aim + Pi, 1.1f, 175), .85f);
            }
            plan.recovery = 1.75f;
            break;
        default:
            break;
        }
        // The first landing/step must be visible throughout the initial windup, not only near impact.
        if (!plan.pulses.empty())
        {
            plan.pulses.front().warning = plan.windup + plan.pulses.front().at;
        }
        return plan;
    }

    Sample At(const TownBossPlan& plan, float time)
    {
        Sample sample;
        sample.position = plan.origin;
        for (const auto& leg : plan.legs)
        {
            if (time < leg.start)
            {
                return sample;
            }
            if (time > leg.start + leg.duration)
            {
                sample.position = leg.to;
                continue;
            }
            const float t = (std::clamp)((time - leg.start) / leg.duration, 0.f, 1.f);
            const float u =
                leg.mode == BossTravel::Rush || leg.mode == BossTravel::Roll ? t : t * t * (3 - 2 * t);
            sample.position = {leg.from.x + (leg.to.x - leg.from.x) * u,
                               leg.from.y + (leg.to.y - leg.from.y) * u};
            sample.traveling = true;
            sample.mode = leg.mode;
            sample.rolling = leg.mode == BossTravel::Roll;
            if (leg.mode == BossTravel::Leap)
            {
                sample.height = std::sin(3.14159265f * t) * 165;
            }
            if (leg.mode == BossTravel::Strafe)
            {
                sample.height = std::sin(3.14159265f * t) * 45;
            }
            if (leg.mode == BossTravel::Orbit)
            {
                const float angle = leg.arcStart + (leg.arcEnd - leg.arcStart) * t;
                sample.position = {384 + std::cos(angle) * leg.arcRadius,
                                   384 + std::sin(angle) * leg.arcRadius};
                sample.height = std::sin(3.14159265f * t) * 40;
            }
            if (leg.mode == BossTravel::Burrow)
            {
                sample.height = -std::sin(3.14159265f * t) * 22;
                sample.opacity = .12f + .88f * std::fabs(2 * t - 1);
                sample.targetable = t > .94f;
            }
            if (leg.mode == BossTravel::Blink)
            {
                sample.opacity = 1 - .9f * std::sin(3.14159265f * t);
                sample.targetable = t < .08f || t > .92f;
            }
            sample.targetable = sample.targetable && sample.height <= 55;
            return sample;
        }
        return sample;
    }

    bool Contact(const TownBossPlan& plan, unsigned index, float before, float after, Vec2 player)
    {
        if (index >= plan.legs.size())
        {
            return false;
        }
        const auto& leg = plan.legs[index];
        if (leg.contactRadius <= 0)
        {
            return false;
        }
        const float first = (std::max)(before, leg.start), last = (std::min)(after, leg.start + leg.duration);
        if (last < first)
        {
            return false;
        }
        const int steps = (std::clamp)(static_cast<int>(std::ceil((last - first) / .016f)), 1, 96);
        Vec2 from = At(plan, first).position;
        for (int i = 1; i <= steps; ++i)
        {
            const Vec2 to = At(plan, first + (last - first) * i / steps).position;
            float fraction = 0;
            if (Monsters::Sweep(from, to, player, leg.contactRadius, fraction))
            {
                return true;
            }
            from = to;
        }
        return false;
    }
} // namespace Ashen::TownBossSequence
