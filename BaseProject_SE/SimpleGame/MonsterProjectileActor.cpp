#include "WorldActors.h"
#include "DarkAgeGame.h"
#include "MonsterArchetypes.h"
#include <algorithm>
#include <cmath>

namespace Ashen
{
    MonsterProjectileActor::MonsterProjectileActor(Game& game) : WorldActor(game, Kind::MonsterProjectile)
    {
    }

    void MonsterProjectileActor::OnUpdate(float seconds)
    {
        auto& game = Owner();
        const float speed = std::sqrt(velocity.x * velocity.x + velocity.y * velocity.y);
        const float travel = (std::min)(remainingRange, speed * seconds);
        if (speed <= 0 || travel <= 0)
        {
            game.scene.Destroy(Id());
            return;
        }
        const Vec2 from = position;
        const Vec2 to = {from.x + velocity.x / speed * travel, from.y + velocity.y / speed * travel};
        float nearest = 2;
        WorldActor* victim = nullptr;
        for (ActorId id : game.solids)
        {
            const auto* obstacle = dynamic_cast<const WorldActor*>(game.scene.Find(id));
            float fraction = 0;
            if (obstacle && obstacle->solid && obstacle->IsActive() &&
                Monsters::Sweep(from, to, obstacle->WorldPosition(), obstacle->radius + radius, fraction) &&
                fraction < nearest)
            {
                nearest = fraction;
            }
        }
        const auto actorQuery = game.scene.QueryActors();
        for (Actor* base : *actorQuery)
        {
            auto* actor = dynamic_cast<WorldActor*>(base);
            if (!actor || !actor->IsActive() || !actor->IsVisible() ||
                (actor->kind != Kind::Player && actor->kind != Kind::Citizen))
            {
                continue;
            }
            const auto* npc = actor->kind == Kind::Citizen ? game.society.Find(actor->memory) : nullptr;
            if ((actor->kind == Kind::Player && game.Dead()) ||
                (actor->kind == Kind::Citizen && (!npc || npc->health <= 0 || npc->reviveProtection > 0)))
            {
                continue;
            }
            float fraction = 0;
            if (Monsters::Sweep(from, to, actor->WorldPosition(), 13 + radius, fraction) &&
                fraction < nearest)
            {
                nearest = fraction;
                victim = actor;
            }
        }
        if (nearest <= 1)
        {
            if (victim && victim->kind == Kind::Player)
            {
                const auto place = game.PlayerLocation();
                const bool protectedCamp =
                    game.Lit(place.chunk) && DistanceSquared(place.local, {384, 384}) < 104 * 104;
                if (game.immunity <= 0 && !protectedCamp)
                {
                    game.ReceiveDamage(damage, Monsters::Get(variant).type == Monsters::Type::Hexer);
                }
            }
            else if (victim)
            {
                game.society.DamageByMonster(game, victim->memory, damage,
                                             Monsters::Get(variant).type == Monsters::Type::Hexer);
            }
            game.scene.Destroy(Id());
            return;
        }
        position = to;
        remainingRange -= travel;
        if (remainingRange <= .001f)
        {
            game.scene.Destroy(Id());
        }
    }
} // namespace Ashen
