#include "WorldSociety.h"
#include "DarkAgeGame.h"
#include "MonsterArchetypes.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <cmath>

namespace Ashen
{
    bool WorldSociety::DefendAgainstMonsters(Game& game, CitizenRecord& npc, float dt)
    {
        if (npc.health < npc.maximumHealth * .30f || npc.reviveProtection > 0 || npc.hostileSeconds > 0 ||
            !game.chunks.count(Locate(npc.village, npc.position).chunk))
        {
            return false;
        }
        const Vec2 world = game.Relative({npc.village, npc.position});
        const bool expedition =
            npc.journeyKind == JourneyKind::None &&
            (npc.intention == Activity::Hunt ||
             (npc.profession == Profession::Hunter &&
              (npc.intention != Activity::Rest || npc.health >= npc.maximumHealth * .85f)));
        const float attackRange = npc.profession == Profession::Hunter ? 180.f : 115.f;
        const float noticeRange = expedition ? (npc.profession == Profession::Hunter ? 440.f : 300.f) : 75.f;
        float best = noticeRange * noticeRange;
        WorldActor* target = nullptr;
        for (WorldActor* enemy : nearbyEnemies)
        {
            if (!enemy->IsActive() || !enemy->IsVisible() || enemy->health <= 0)
            {
                continue;
            }
            const float distance = DistanceSquared(world, enemy->WorldPosition());
            if (distance <= best && game.ClearPath(world, enemy->WorldPosition()))
            {
                target = enemy;
                best = distance;
            }
        }
        if (!target)
        {
            return false;
        }
        npc.huntStallSeconds = 0;
        npc.huntBestDistance = 1e20f;
        npc.activity = Activity::Hunt;
        const Vec2 point = target->WorldPosition();
        const Vec2 targetPoint = {npc.position.x + point.x - world.x, npc.position.y + point.y - world.y};
        if (best > attackRange * attackRange)
        {
            const float distance = std::sqrt(best);
            const float standOff = attackRange * .75f;
            const Vec2 goal = {targetPoint.x + (npc.position.x - targetPoint.x) / distance * standOff,
                               targetPoint.y + (npc.position.y - targetPoint.y) / distance * standOff};
            // Pursue nearby real enemies without discarding the reserved hunting-ground expedition.
            Travel(game, npc, goal, dt);
            return true;
        }
        if (npc.attackTimer <= 0)
        {
            ShowAttack(npc, targetPoint);
            npc.attackTimer = CitizenCooldown(npc);
            target->health = (std::max)(0.f, target->health - CitizenDamage(npc));
            target->flash = .35f;
            if (target->health <= 0)
            {
                npc.goods = (std::min)(99, npc.goods + 2);
                npc.coins = (std::min)(1000000, npc.coins + 3);
                npc.insight = (std::min)(10000, npc.insight + 1);
                ++hunts;
                ++monsterKillsSinceReport;
                game.Defeat(*target, false);
                Log("hunt", npc.id, 0, 2, L"주민 #" + std::to_wstring(npc.id) + L" 야생 괴물 처치 · 물자 +2");
            }
        }
        return true;
    }

    void WorldSociety::Hunt(Game& game, CitizenRecord& npc, float dt)
    {
        npc.activity = Activity::Hunt;
        HuntingGround* ground = FindQuarry(npc);
        if (!ground)
        {
            npc.decisionTimer = 0;
            return;
        }
        const float range = npc.profession == Profession::Hunter ? 180.f : 115.f;
        const Location place = Locate(npc.village, npc.position);
        const bool loaded = game.chunks.count(place.chunk) != 0;
        const Vec2 world = game.Relative({npc.village, npc.position});
        const Vec2 target = game.Relative({ground->village, ground->position});
        const float distance = std::sqrt(DistanceSquared(npc.position, ground->position));
        const bool clear = !loaded || game.ClearPath(world, target);
        if (distance > range || !clear)
        {
            Vec2 goal = HuntingPosition(npc, *ground);
            if (loaded && (!game.Walkable(game.Relative({npc.village, goal}), 14) || !clear))
            {
                // An occupied firing mark must not prevent shooting from another clear approach.
                float best = 1e20f;
                for (int index = 0; index < 8; ++index)
                {
                    const float angle = index * .785398163f;
                    const Vec2 candidate = {ground->position.x + std::cos(angle) * range * .7f,
                                            ground->position.y + std::sin(angle) * range * .7f};
                    const Vec2 relative = game.Relative({npc.village, candidate});
                    const float cost = DistanceSquared(npc.position, candidate);
                    if (cost < best && game.Walkable(relative, 14) && game.ClearPath(relative, target))
                    {
                        best = cost;
                        goal = candidate;
                    }
                }
            }
            npc.activityGoal = goal;
            Travel(game, npc, goal, dt);
            if (distance + 12 < npc.huntBestDistance)
            {
                npc.huntBestDistance = distance;
                npc.huntStallSeconds = 0;
            }
            else
            {
                npc.huntStallSeconds += dt;
            }
            if (npc.huntStallSeconds >= 10)
            {
                RenderProfiler::Event("hunt_stalled", "npc=" + std::to_string(npc.id) +
                                                          " slot=" + std::to_string(ground->slot) +
                                                          " distance=" + std::to_string(distance));
                npc.huntAvoidSlot = ground->slot;
                npc.huntAvoidSeconds = 8;
                npc.quarrySlot = -1;
                npc.decisionTimer = 0;
                npc.travelCommitSeconds = 0;
                npc.huntStallSeconds = 0;
                npc.huntBestDistance = 1e20f;
            }
            return;
        }
        // Range + line of sight are sufficient. Never require exact arrival at a decorative mark.
        npc.huntStallSeconds = 0;
        npc.travelCommitSeconds = 0;
        if (npc.attackTimer <= 0)
        {
            npc.attackTimer = CitizenCooldown(npc);
            ShowAttack(npc, ground->position);
            ground->hitVisualSeconds = .35f;
            ground->health = (std::max)(0.f, ground->health - CitizenDamage(npc));
            if (ground->health <= 0)
            {
                npc.goods = (std::min)(99, npc.goods + 2);
                npc.coins = (std::min)(1000000, npc.coins + 3);
                npc.insight = (std::min)(10000, npc.insight + 1);
                ground->respawnSeconds = QuarryRespawnSeconds;
                ++npc.huntingTrip;
                npc.quarrySlot = -1;
                npc.decisionTimer = 0;
                ++hunts;
                ++monsterKillsSinceReport;
                Log("hunt", npc.id, static_cast<std::uint64_t>(ground->slot), 2,
                    L"주민 #" + std::to_wstring(npc.id) + L" 사냥 성공 · 물자 +2");
            }
        }
        const auto& profile = Monsters::Get(
            Monsters::RegionalVariant(Locate(ground->village, ground->position).chunk, ground->slot));
        const bool visibleRanged = loaded &&
                                   game.chunks.count(Locate(ground->village, ground->position).chunk) &&
                                   profile.type != Monsters::Type::Melee;
        if (ground->health > 0 && ground->attackTimer <= 0 && npc.reviveProtection <= 0 && !visibleRanged &&
            distance <= profile.range)
        {
            // Offscreen ranged combat is coarse; loaded ranged monsters use actual dodgeable projectiles.
            const bool ranged = profile.type != Monsters::Type::Melee;
            ground->attackTimer = ranged ? profile.cooldown + profile.windup : 1.6f;
            DamageByMonster(game, npc.id, ranged ? profile.damage : profile.damage * .3f, profile.poison);
        }
    }

    bool WorldSociety::DamageByMonster(Game& game, std::uint64_t id, float damage, bool poison,
                                       bool hitReaction)
    {
        if (game.Paused())
        {
            return false;
        }
        auto it = citizens.find(id);
        if (it == citizens.end() || it->second.health <= 0 || it->second.reviveProtection > 0 ||
            !std::isfinite(damage) || damage <= 0)
        {
            return false;
        }
        auto& npc = it->second;
        if (hitReaction)
        {
            damage = MitigatedDamage(damage, OutfitDefense(npc.outfit));
        }
        npc.health = (std::max)(0.f, npc.health - damage);
        npc.hitVisualSeconds = .35f;
        if (hitReaction)
        {
            npc.effects.Hit();
            npc.attackTimer = (std::max)(npc.attackTimer, .12f);
        }
        if (poison && npc.health > 0)
        {
            npc.effects.Poison();
        }
        npc.decisionTimer = 0;
        RenderProfiler::Event("monster_hit_citizen",
                              "npc=" + std::to_string(id) + " damage=" + std::to_string(damage));
        if (npc.health <= 0)
        {
            Kill(game, npc, nullptr, false);
        }
        // Monster damage must never grant player crime, anger or loot credit.
        game.dirty = true;
        return true;
    }
} // namespace Ashen
