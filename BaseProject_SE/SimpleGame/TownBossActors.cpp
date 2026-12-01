#include "TownBossActors.h"
#include "DarkAgeGame.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <utility>
#include <cmath>

namespace Ashen
{
    TownBossGateActor::TownBossGateActor(Game& game) : InteractiveActor(game, Kind::TownBossGate)
    {
    }

    bool TownBossGateActor::Interact()
    {
        return Owner().bosses.Start(Owner(), static_cast<unsigned>(slot));
    }

    std::wstring TownBossGateActor::InteractionPrompt() const
    {
        const auto town = static_cast<unsigned>(slot);
        const auto& definition = TownBossWorld::Regions()[town % TownWorld::Count];
        if (Owner().bosses.Active(town))
        {
            return L"E 도전 중단 · 보스 체력 초기화";
        }
        return L"E " + definition.bossName +
               (Owner().bosses.Defeated(town) ? L" 재도전 · 첫 보상 수령 완료"
                                              : L" 도전 · C 달리기 · 1 포션");
    }

    TownBossActor::TownBossActor(Game& game) : WorldActor(game, Kind::TownBoss)
    {
        strikes.reserve(24);
    }

    bool TownBossActor::Enraged() const
    {
        return health <= Owner().bosses.MaximumHealth() * .5f;
    }

    void TownBossActor::BeginDefeat()
    {
        windup = attackVisualSeconds = 0;
        executing = false;
        strikes.clear();
        plan.legs.clear();
        plan.pulses.clear();
        travel = {};
        travel.position = position;
    }

    const wchar_t* TownBossActor::ActionState() const
    {
        if (executing && !travel.targetable)
        {
            return travel.mode == BossTravel::Burrow  ? L"잠복"
                   : travel.mode == BossTravel::Blink ? L"순간이동"
                                                      : L"비상";
        }
        return windup > 0                    ? L"준비"
               : executing                   ? (travel.traveling ? L"이동 공격" : L"연속 공격")
               : cooldown > 0 && attacks > 0 ? L"빈틈"
                                             : L"대기";
    }

    void TownBossActor::OnUpdate(float seconds)
    {
        if (health > 0)
        {
            UpdateCombat(seconds);
        }
        if (!IsActive())
        {
            return;
        }
        animation.Advance(seconds, facing, Enraged(), windup, windupDuration, attackVisualSeconds,
                          health <= 0);
        if (animation.Pose().defeat >= 1)
        {
            Owner().scene.Destroy(Id());
        }
    }

    void TownBossActor::ApplyHit(float power, const char* type)
    {
        auto& game = Owner();
        const auto& definition = TownBossWorld::Regions()[static_cast<unsigned>(slot)];
        const bool damaged = game.ReceiveDamage(
            (std::max)(14.f, game.MaxHealth() * (attackPhase2 ? .19f : .14f) * definition.strength) * power,
            false, .8f);
        RenderProfiler::Event("town_boss_impact",
                              "town=" + std::to_string(slot) +
                                  " spell=" + std::to_string(static_cast<unsigned>(pattern)) +
                                  " type=" + type + " damaged=" + std::to_string(damaged));
    }

    void TownBossActor::UpdatePreviews(float time)
    {
        strikes.clear();
        for (const auto& pulse : plan.pulses)
        {
            if (time < pulse.at - pulse.warning || time > pulse.at + .28f)
            {
                continue;
            }
            for (auto strike : pulse.strikes)
            {
                strike.impact = time >= pulse.at;
                strike.progress =
                    (std::clamp)(1 - (pulse.at - time) / (std::max)(.01f, pulse.warning), 0.f, 1.f);
                strikes.push_back(strike);
            }
        }
        for (unsigned i = 0; i < plan.legs.size(); ++i)
        {
            const auto& leg = plan.legs[i];
            const float warning = i == 0 ? plan.windup : .8f;
            if (leg.contactRadius <= 0 || time < leg.start - warning || time > leg.start + leg.duration)
            {
                continue;
            }
            TownBossStrike route;
            route.shape = TownBossStrike::Shape::Capsule;
            route.center = leg.from;
            route.end = leg.to;
            route.radius = leg.contactRadius;
            route.impact = time >= leg.start;
            route.progress = (std::clamp)(1 - (leg.start - time) / warning, 0.f, 1.f);
            strikes.push_back(route);
        }
    }

    void TownBossActor::AdvanceExecution(float seconds)
    {
        auto& game = Owner();
        const float before = executionTime;
        executionTime = (std::min)(plan.execution, executionTime + seconds);
        const Vec2 previous = position;
        travel = TownBossSequence::At(plan, executionTime);
        position = travel.position;
        moving = travel.traveling && DistanceSquared(previous, position) > .01f;
        if (moving)
        {
            FaceDirection({position.x - previous.x, position.y - previous.y});
        }
        const auto player = game.PlayerLocation().local;
        for (unsigned i = 0; i < plan.legs.size(); ++i)
        {
            if (!(contactHits & (1u << i)) &&
                TownBossSequence::Contact(plan, i, before, executionTime, player) && game.immunity <= 0)
            {
                contactHits |= 1u << i;
                ApplyHit(1, "contact");
            }
        }
        for (unsigned i = 0; i < plan.pulses.size(); ++i)
        {
            const auto& pulse = plan.pulses[i];
            if ((pulsesDone & (1u << i)) || pulse.at > executionTime)
            {
                continue;
            }
            pulsesDone |= 1u << i;
            bool hit = false;
            for (const auto& strike : pulse.strikes)
            {
                hit |= TownBossPatterns::Contains(strike, player);
            }
            if (hit)
            {
                ApplyHit(pulse.power, "pulse");
            }
            if (!pulse.strikes.empty() && pulse.strikes.front().shape == TownBossStrike::Shape::Sector)
            {
                FaceDirection({std::cos(pulse.strikes.front().angle), std::sin(pulse.strikes.front().angle)});
            }
            attackVisualSeconds = .4f;
            RenderProfiler::Event("town_boss_pulse", "town=" + std::to_string(slot) +
                                                         " pulse=" + std::to_string(i) +
                                                         " inside=" + std::to_string(hit));
        }
        UpdatePreviews(executionTime);
        if (executionTime >= plan.execution)
        {
            executing = false;
            travel = {};
            travel.position = position;
            cooldown = plan.recovery;
            RenderProfiler::Event("town_boss_recovery",
                                  "town=" + std::to_string(slot) + " seconds=" + std::to_string(cooldown));
        }
    }

    void TownBossActor::UpdateCombat(float seconds)
    {
        auto& game = Owner();
        if (!game.bosses.Active(static_cast<unsigned>(slot)))
        {
            game.scene.Destroy(Id());
            return;
        }
        game.bosses.Update(game);
        if (!IsActive())
        {
            return;
        }
        attackVisualSeconds = (std::max)(0.f, attackVisualSeconds - seconds);
        if (executing)
        {
            AdvanceExecution(seconds);
            return;
        }
        if (windup > 0)
        {
            windup = (std::max)(0.f, windup - seconds);
            if (windup > 0)
            {
                UpdatePreviews(-windup);
                return;
            }
            executing = true;
            executionTime = 0;
            AdvanceExecution(0);
            RenderProfiler::Event("town_boss_execute", "town=" + std::to_string(slot) +
                                                           " legs=" + std::to_string(plan.legs.size()) +
                                                           " pulses=" + std::to_string(plan.pulses.size()));
            return;
        }
        UpdatePreviews(executionTime);
        if (cooldown > 0)
        {
            if (attackVisualSeconds <= 0)
            {
                strikes.clear();
                const auto player = game.PlayerLocation().local;
                FaceDirection({player.x - position.x, player.y - position.y});
            }
            return;
        }
        const Vec2 player = game.PlayerLocation().local;
        FaceDirection({player.x - position.x, player.y - position.y});
        attackPhase2 = Enraged();
        variant = attacks++ % 3;
        pattern = TownBossWorld::Regions()[static_cast<unsigned>(slot)].patterns[variant];
        plan = TownBossPatterns::Build(pattern, attackPhase2, position, player);
        pulsesDone = contactHits = 0;
        executionTime = -1;
        windupDuration = windup = plan.windup;
        UpdatePreviews(-windup);
        RenderProfiler::Event(
            "town_boss_windup",
            "town=" + std::to_string(slot) + " spell=" + std::to_string(static_cast<unsigned>(pattern)) +
                " phase=" + (attackPhase2 ? "2" : "1") + " legs=" + std::to_string(plan.legs.size()) +
                " pulses=" + std::to_string(plan.pulses.size()));
    }
} // namespace Ashen
