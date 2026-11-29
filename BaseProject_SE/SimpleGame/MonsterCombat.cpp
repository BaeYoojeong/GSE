#include "MonsterCombat.h"
#include "DarkAgeGame.h"
#include "MonsterArchetypes.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <cmath>

namespace Ashen
{
    bool MonsterCombat::Targetable(const Game& game, const WorldActor& target)
    {
        if (!target.IsActive() || !target.IsVisible() || target.health <= 0)
        {
            return false;
        }
        if (target.kind == Kind::Player)
        {
            const Location place = game.PlayerLocation();
            return !game.Dead() &&
                   !(game.Lit(place.chunk) && DistanceSquared(place.local, {384, 384}) < 104 * 104);
        }
        const auto* npc = target.kind == Kind::Citizen ? game.society.Find(target.memory) : nullptr;
        return npc && npc->health > 0 && npc->reviveProtection <= 0;
    }

    void MonsterCombat::Fire(Game& game, WorldActor& monster)
    {
        const auto& profile = Monsters::Get(monster.variant);
        const Vec2 from = monster.WorldPosition();
        const Vec2 goal = game.Relative(monster.attackAim);
        const float length = std::sqrt(DistanceSquared(from, goal));
        if (length <= .001f || !game.ClearPath(from, goal))
        {
            return;
        }
        auto& shot = game.Spawn(Kind::MonsterProjectile, game.origin, 0, from);
        shot.variant = monster.variant;
        shot.velocity = {(goal.x - from.x) / length * profile.speed,
                         (goal.y - from.y) / length * profile.speed};
        shot.remainingRange = profile.range;
        shot.damage = profile.damage;
        shot.radius = profile.type == Monsters::Type::Archer ? 3.f : 6.f;
        RenderProfiler::Event("monster_ranged_shot", "kind=" + std::to_string(monster.variant) +
                                                         " actor=" + std::to_string(monster.Id()));
    }

    void MonsterCombat::Update(Game& game, WorldActor& monster, float seconds, bool stationary)
    {
        const auto& profile = Monsters::Get(monster.variant);
        const Vec2 from = monster.WorldPosition();
        const Vec2 home = stationary ? from : game.Relative({monster.chunk, monster.home});
        if (monster.windup > 0)
        {
            const auto* target = dynamic_cast<const WorldActor*>(game.scene.Find(monster.combatTarget));
            if (!target || !Targetable(game, *target) ||
                DistanceSquared(from, target->WorldPosition()) > profile.aggro * profile.aggro)
            {
                monster.windup = 0;
                monster.cooldown = .4f;
                return;
            }
            const Vec2 aim = game.Relative(monster.attackAim);
            monster.FaceDirection({aim.x - from.x, aim.y - from.y});
            monster.windup = (std::max)(0.f, monster.windup - seconds);
            if (monster.windup <= 0)
            {
                Fire(game, monster);
                monster.cooldown = profile.cooldown;
            }
            return;
        }
        auto* target = dynamic_cast<WorldActor*>(game.scene.Find(monster.combatTarget));
        float best = profile.aggro * profile.aggro;
        if (target && (!Targetable(game, *target) || DistanceSquared(home, target->WorldPosition()) > best ||
                       DistanceSquared(from, target->WorldPosition()) > best ||
                       !game.ClearPath(from, target->WorldPosition())))
        {
            target = nullptr;
        }
        if (target)
        {
            best = DistanceSquared(from, target->WorldPosition());
        }
        if (monster.combatSearchTimer <= 0)
        {
            monster.combatSearchTimer = .3f + static_cast<float>(monster.Id() % 5) * .03f;
            const auto actorQuery = game.scene.QueryActors();
            for (Actor* base : *actorQuery)
            {
                auto* candidate = dynamic_cast<WorldActor*>(base);
                if (!candidate || !Targetable(game, *candidate) ||
                    DistanceSquared(home, candidate->WorldPosition()) > profile.aggro * profile.aggro)
                {
                    continue;
                }
                const float distance = DistanceSquared(from, candidate->WorldPosition());
                if (distance < best && game.ClearPath(from, candidate->WorldPosition()))
                {
                    best = distance;
                    target = candidate;
                }
            }
            monster.combatTarget = target ? target->Id() : 0;
        }
        if (!target)
        {
            if (!stationary)
            {
                const float distance = std::sqrt(DistanceSquared(from, home));
                if (distance > 4)
                {
                    const float step = (std::min)(distance, seconds * 72);
                    game.Move(monster,
                              {(home.x - from.x) / distance * step, (home.y - from.y) / distance * step});
                }
            }
            return;
        }
        const Vec2 goal = target->WorldPosition();
        const float distance = std::sqrt(best);
        monster.FaceDirection({goal.x - from.x, goal.y - from.y});
        if (distance <= profile.range && monster.cooldown <= 0)
        {
            monster.combatTarget = target->Id();
            monster.attackAim = game.Absolute(goal);
            monster.windup = profile.windup;
        }
        else if (!stationary && distance > .001f)
        {
            const float direction = distance < profile.preferredDistance * .60f ? -1.f
                                    : distance > profile.preferredDistance      ? 1.f
                                                                                : 0.f;
            const float step = seconds * (direction < 0 ? 62 : 76) * direction;
            game.Move(monster, {(goal.x - from.x) / distance * step, (goal.y - from.y) / distance * step});
        }
        if (!stationary)
        {
            monster.position.x = (std::clamp)(monster.position.x, 24.f, 744.f);
            monster.position.y = (std::clamp)(monster.position.y, 24.f, 744.f);
        }
    }
} // namespace Ashen
