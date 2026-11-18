#include "DarkAgeGame.h"
#include "WandPose.h"
#include "Facing.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <cmath>

namespace Ashen
{
    unsigned WorldActor::CastFrame() const
    {
        return WandAnimation::Frame(castRemaining);
    }

    void WorldActor::CancelCasting()
    {
        castRemaining = 0;
        castReleased = false;
        castDamage = 0;
    }

    void Game::Attack()
    {
        if (Paused() || !hero || Dead() || hero->castRemaining > 0)
        {
            return;
        }
        const auto* target = AimTarget();
        Vec2 goal;
        if (target)
        {
            goal = target->WorldPosition();
        }
        else
        {
            const Vec2 direction = Facing::Forward(hero->facing);
            const float length = std::sqrt(direction.x * direction.x + direction.y * direction.y);
            goal = {hero->position.x + direction.x / length * AttackRange,
                    hero->position.y + direction.y / length * AttackRange};
        }
        hero->castAim = Absolute(goal);
        hero->castDamage = ShotDamage();
        hero->castRemaining = WandAnimation::Duration;
        hero->castReleased = false;
        hero->FaceDirection({goal.x - hero->position.x, goal.y - hero->position.y});
        attackTimer = ShotCooldown();
    }

    void Game::AdvanceCasting(float seconds)
    {
        if (!hero)
        {
            return;
        }
        if (Paused() || Dead() || inputBlocked || !dialogue.empty() || playerEffects.Flinching())
        {
            hero->CancelCasting();
            return;
        }
        if (hero->castRemaining <= 0)
        {
            return;
        }
        const Vec2 goal = Relative(hero->castAim);
        hero->FaceDirection({goal.x - hero->position.x, goal.y - hero->position.y});
        hero->castRemaining = (std::max)(0.f, hero->castRemaining - seconds);
        if (hero->castReleased || WandAnimation::Duration - hero->castRemaining < WandAnimation::ReleaseTime)
        {
            return;
        }
        hero->castReleased = true;
        const auto pose =
            WandAnimation::Sample(hero->moving ? static_cast<unsigned>(hero->walkCycle) % 4 : 0,
                                  WandAnimation::Frame(WandAnimation::Duration - WandAnimation::ReleaseTime));
        const auto tip = WandAnimation::Tip(pose);
        const auto offset = WandAnimation::Ground(tip, hero->facing);
        Vec2 from = {hero->position.x + offset.x, hero->position.y + offset.y};
        const float shift = std::sqrt(DistanceSquared(from, hero->position));
        if (!Walkable(from, 4) || !ClearPath(hero->position, from) ||
            DistanceSquared(from, hero->position) > DistanceSquared(goal, hero->position) * .5f)
        {
            from = hero->position;
        }
        const float length = std::sqrt(DistanceSquared(from, goal));
        if (length < .001f)
        {
            return;
        }
        auto& projectile = Spawn(Kind::Projectile, origin, 0, from);
        projectile.velocity = {(goal.x - from.x) / length * 480, (goal.y - from.y) / length * 480};
        projectile.remainingRange =
            (std::max)(1.f, AttackRange -
                                (from.x == hero->position.x && from.y == hero->position.y ? 0.f : shift));
        projectile.damage = hero->castDamage;
        projectile.radius = 4;
        projectile.projectileHeight = tip.z;
        hero->flash = .10f;
        RenderProfiler::Event("player_wand_cast", "release_frame=" + std::to_string(hero->CastFrame()));
    }
} // namespace Ashen
