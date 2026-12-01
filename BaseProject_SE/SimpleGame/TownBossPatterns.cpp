#include "TownBossPatterns.h"
#include "TownBossSequence.h"
#include <algorithm>
#include <cmath>

namespace Ashen::TownBossPatterns
{
    namespace
    {
        constexpr float Step = .785398163f, Turn = 6.283185307f;

        Vec2 Inside(Vec2 point)
        {
            const Vec2 delta = {point.x - 384, point.y - 384};
            const float distance = std::sqrt(delta.x * delta.x + delta.y * delta.y);
            if (distance > 270)
            {
                return {384 + delta.x * 270 / distance, 384 + delta.y * 270 / distance};
            }
            return point;
        }
    } // namespace

    const wchar_t* Name(BossPattern pattern)
    {
        static const wchar_t* names[] = {L"성륜 파동",        L"낙성",
                                         L"별의 십자",        L"가시 꽃잎",
                                         L"밀려오는 파도",    L"갈라지는 뿌리",
                                         L"수정 격자",        L"천둥 갈래",
                                         L"서리꽃 개화",      L"달의 고리",
                                         L"모래 분출",        L"바람의 바퀴",
                                         L"새벽 부채살",      L"혜성의 길",
                                         L"별갈기 연속 돌진", L"가시 왕좌 회전참",
                                         L"물결 굽이 돌진",   L"뿔 돌진과 휩쓸기",
                                         L"별자리 순간이동",  L"거인의 지진 행진",
                                         L"천둥날개 급강하",  L"서리 선회",
                                         L"달등껍질 구르기",  L"모래 잠복 기습",
                                         L"질풍 횡단",        L"여명의 숨결",
                                         L"꼬리 낫 휩쓸기"};
        static_assert(sizeof(names) / sizeof(names[0]) == static_cast<unsigned>(BossPattern::Count),
                      "Name every boss pattern.");
        const auto index = static_cast<unsigned>(pattern);
        return index < static_cast<unsigned>(BossPattern::Count) ? names[index] : L"공격";
    }

    TownBossPlan Build(BossPattern pattern, bool phase2, Vec2 boss, Vec2 player)
    {
        if (pattern >= BossPattern::LionRush)
        {
            return TownBossSequence::Signature(pattern, phase2, boss, player);
        }
        TownBossPlan plan;
        plan.origin = boss;
        plan.strikes.reserve(12);
        const Vec2 target = Inside(player);
        const Vec2 delta = {target.x - boss.x, target.y - boss.y};
        const float distance = std::sqrt(delta.x * delta.x + delta.y * delta.y);
        const Vec2 forward = distance > .01f ? Vec2{delta.x / distance, delta.y / distance} : Vec2{0, -1};
        const Vec2 right = {-forward.y, forward.x};
        const int aim = static_cast<int>(std::lround(std::atan2(forward.y, forward.x) / Step));
        const auto circle = [&](Vec2 center, float radius)
        {
            TownBossStrike strike;
            strike.center = Inside(center);
            strike.radius = radius;
            plan.strikes.push_back(strike);
        };
        const auto beam = [&](Vec2 center, int heading, float width, float length = 584.f)
        {
            TownBossStrike strike;
            strike.shape = TownBossStrike::Shape::Beam;
            strike.center = center;
            strike.heading = static_cast<unsigned>((heading % 8 + 8) % 8);
            strike.width = width;
            strike.length = length;
            plan.strikes.push_back(strike);
        };
        switch (pattern)
        {
        case BossPattern::Pulse:
            circle(boss, phase2 ? 200.f : 168.f);
            plan.windup = phase2 ? .9f : 1.25f;
            break;
        case BossPattern::Starfall:
        {
            const Vec2 offsets[] = {{0, 0}, {-88, 0}, {88, 0}, {0, -88}, {0, 88}};
            for (unsigned i = 0; i < (phase2 ? 5u : 3u); ++i)
            {
                circle({target.x + offsets[i].x, target.y + offsets[i].y}, phase2 ? 64.f : 55.f);
            }
            plan.windup = phase2 ? 1.f : 1.4f;
            break;
        }
        case BossPattern::Cross:
            for (int i = 0; i < 2; ++i)
            {
                beam(boss, i * 2 + (phase2 ? 1 : 0), phase2 ? 60.f : 46.f);
            }
            plan.windup = phase2 ? 1.1f : 1.5f;
            break;
        case BossPattern::PetalRing:
        case BossPattern::FrostGarden:
        {
            const bool frost = pattern == BossPattern::FrostGarden;
            const unsigned count = frost ? (phase2 ? 10 : 8) : (phase2 ? 8 : 6);
            const float radius = frost ? 230.f : (phase2 ? 182.f : 160.f);
            for (unsigned i = 0; i < count; ++i)
            {
                const float angle = Turn * i / count + (phase2 ? .23f : 0);
                circle({boss.x + std::cos(angle) * radius, boss.y + std::sin(angle) * radius},
                       phase2 ? 60.f : 49.f);
            }
            if (frost && phase2)
            {
                circle(target, 52);
            }
            plan.windup = phase2 ? 1.1f : 1.5f;
            break;
        }
        case BossPattern::ParallelWaves:
        {
            const int count = phase2 ? 4 : 3, heading = phase2 ? 1 : 0;
            const float angle = heading * Step;
            for (int i = 0; i < count; ++i)
            {
                const float offset = (i - (count - 1) * .5f) * (phase2 ? 120.f : 130.f);
                beam({boss.x - std::sin(angle) * offset, boss.y + std::cos(angle) * offset}, heading,
                     phase2 ? 52.f : 42.f, 600);
            }
            plan.windup = phase2 ? 1.15f : 1.55f;
            break;
        }
        case BossPattern::RootLine:
        {
            const int count = phase2 ? 4 : 3;
            for (int i = 1; i <= count; ++i)
            {
                for (int side : {-1, 1})
                {
                    circle({boss.x + forward.x * i * 65 + right.x * side * (35 + i * 12),
                            boss.y + forward.y * i * 65 + right.y * side * (35 + i * 12)},
                           phase2 ? 52.f : 43.f);
                }
            }
            plan.windup = phase2 ? 1.1f : 1.5f;
            break;
        }
        case BossPattern::CrystalGrid:
            for (int heading : {phase2 ? 1 : 0, phase2 ? 3 : 2})
            {
                for (int side : {-1, 1})
                {
                    beam({boss.x - std::sin(heading * Step) * side * 135,
                          boss.y + std::cos(heading * Step) * side * 135},
                         heading, phase2 ? 52.f : 40.f);
                }
            }
            plan.windup = phase2 ? 1.15f : 1.6f;
            break;
        case BossPattern::LightningFork:
        case BossPattern::DawnFan:
        {
            const bool fan = pattern == BossPattern::DawnFan;
            const int first = phase2 ? -2 : -1;
            // Full lines repeat after four headings; the one-sided fan can use five rays.
            const int last = phase2 && fan ? 2 : 1;
            for (int side = first; side <= last; ++side)
            {
                const int heading = aim + side;
                const Vec2 center = fan ? Vec2{boss.x + std::cos(heading * Step) * 150,
                                               boss.y + std::sin(heading * Step) * 150}
                                        : boss;
                beam(center, heading, phase2 ? 48.f : 36.f, fan ? 310.f : 560.f);
            }
            plan.windup = phase2 ? 1.2f : 1.6f;
            break;
        }
        case BossPattern::MoonRing:
        {
            TownBossStrike ring;
            ring.shape = TownBossStrike::Shape::Ring;
            ring.center = boss;
            ring.radius = phase2 ? 260.f : 245.f;
            ring.innerRadius = phase2 ? 100.f : 120.f;
            plan.strikes.push_back(ring);
            plan.windup = phase2 ? 1.1f : 1.5f;
            break;
        }
        case BossPattern::SandBursts:
        {
            circle(target, phase2 ? 60.f : 54.f);
            const int count = phase2 ? 5 : 3;
            for (int i = 0; i < count; ++i)
            {
                const float angle = Turn * i / count;
                circle({target.x + std::cos(angle) * 110, target.y + std::sin(angle) * 110},
                       phase2 ? 60.f : 50.f);
            }
            plan.windup = phase2 ? 1.1f : 1.45f;
            break;
        }
        case BossPattern::WindSpokes:
            for (int heading : {0, 1, 3})
            {
                beam(boss, heading + (phase2 ? 1 : 0), phase2 ? 46.f : 34.f, 600);
            }
            plan.windup = phase2 ? 1.2f : 1.6f;
            break;
        case BossPattern::CometLine:
        {
            const int count = phase2 ? 6 : 4;
            for (int i = 1; i <= count; ++i)
            {
                circle({boss.x + delta.x * i / count, boss.y + delta.y * i / count}, phase2 ? 70.f : 58.f);
            }
            plan.windup = phase2 ? 1.2f : 1.6f;
            break;
        }
        }
        TownBossSequence::ScheduleStatic(plan, pattern, phase2);
        return plan;
    }

    bool Contains(const TownBossStrike& strike, Vec2 point)
    {
        const Vec2 delta = {point.x - strike.center.x, point.y - strike.center.y};
        if (strike.shape == TownBossStrike::Shape::Capsule)
        {
            const Vec2 segment = {strike.end.x - strike.center.x, strike.end.y - strike.center.y};
            const float length = segment.x * segment.x + segment.y * segment.y;
            const float t = length > .001f
                                ? (std::clamp)((delta.x * segment.x + delta.y * segment.y) / length, 0.f, 1.f)
                                : 0.f;
            const float x = delta.x - segment.x * t, y = delta.y - segment.y * t;
            return x * x + y * y <= strike.radius * strike.radius;
        }
        if (strike.shape == TownBossStrike::Shape::Sector)
        {
            const float distance = delta.x * delta.x + delta.y * delta.y;
            if (distance > strike.radius * strike.radius)
            {
                return false;
            }
            if (distance < .01f)
            {
                return true;
            }
            return std::fabs(std::remainder(std::atan2(delta.y, delta.x) - strike.angle, 6.283185307f)) <=
                   strike.halfAngle;
        }
        if (strike.shape == TownBossStrike::Shape::Beam)
        {
            const float angle = strike.heading * Step;
            return std::fabs(delta.x * std::cos(angle) + delta.y * std::sin(angle)) <= strike.length / 2 &&
                   std::fabs(-delta.x * std::sin(angle) + delta.y * std::cos(angle)) <= strike.width / 2;
        }
        const float squared = delta.x * delta.x + delta.y * delta.y;
        return squared <= strike.radius * strike.radius &&
               (strike.shape != TownBossStrike::Shape::Ring ||
                squared >= strike.innerRadius * strike.innerRadius);
    }
} // namespace Ashen::TownBossPatterns
