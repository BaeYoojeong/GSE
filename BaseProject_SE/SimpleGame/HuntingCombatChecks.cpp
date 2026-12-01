#include "AcceptanceChecks.h"
#include "DarkAgeGame.h"
#include "DarkAgeGeometry.h"
#include "MonsterArchetypes.h"
#include "MonsterCombat.h"
#include "RegionalMonsterGeometry.h"
#include "WorldActors.h"
#include <cmath>
#include <iomanip>
#include <sstream>

namespace Ashen
{
    void AcceptanceChecks::HuntingCombat(const std::function<void(bool, const char*)>& require)
    {
        Stamina stamina;
        for (unsigned step = 0; step < 100 && stamina.CanSprint(); ++step)
        {
            stamina.Update(.1f, true);
        }
        require(stamina.Exhausted() && !stamina.CanSprint() && stamina.Value() == 0,
                "sprint_exhaustion_locks_running");
        stamina.Update(.25f, false);
        require(stamina.Value() == 0, "stamina_waits_before_recovery");
        for (unsigned step = 0; step < 80; ++step)
        {
            stamina.Update(.1f, false);
        }
        require(stamina.CanSprint() && stamina.Value() == Stamina::Maximum,
                "walking_recovers_stamina_and_unlocks_sprinting");
        for (unsigned variant = 3; variant < Monsters::Count; ++variant)
        {
            std::vector<MeshCache::Vertex> mesh;
            RegionalMonsterGeometry::Append(mesh, variant, 1, 3, true);
            bool finite = !mesh.empty() && mesh.size() % 3 == 0;
            for (const auto& v : mesh)
            {
                finite &= std::isfinite(v.x) && std::isfinite(v.y);
            }
            require(finite, "regional_creature_volume_mesh_is_finite_and_triangulated");
        }
        require(Monsters::Get(6).type == Monsters::Type::Hexer && !Monsters::Get(6).poison &&
                    Monsters::Get(2).poison && Monsters::Get(7).poison,
                "ice_and_venom_are_independent_from_ranged_attack_behavior");
        float fraction = 0;
        require(Monsters::Sweep({0, 0}, {200, 0}, {100, 0}, 10, fraction) &&
                    std::fabs(fraction - .45f) < .001f &&
                    !Monsters::Sweep({0, 0}, {200, 0}, {100, 30}, 10, fraction),
                "monster_projectiles_sweep_the_whole_segment_without_tunneling");
        for (unsigned type = 1; type < 3; ++type)
        {
            const auto& profile = Monsters::Get(type);
            require(profile.windup >= .6f && profile.range <= 420 && profile.speed > 0 &&
                        profile.cooldown >= 1.8f,
                    "ranged_monsters_have_telegraphs_limited_range_and_a_cooldown");
        }
        std::vector<MeshCache::Vertex> archer, hexer;
        AshenGeometry::Character(archer, AshenGeometry::CharacterRole::EnemyArcher, 0, 2, false, true);
        AshenGeometry::Character(hexer, AshenGeometry::CharacterRole::EnemyHexer, 0, 2, false, true);
        require(!archer.empty() && !hexer.empty() && archer.size() != hexer.size(),
                "archer_and_hexer_have_distinct_native_volume_meshes");

        Game arena;
        arena.headless = true;
        arena.health = 100;
        arena.hero = &arena.scene.Create<PlayerActor>(0, arena);
        arena.hero->position = {3000, 3000};
        auto& root = arena.scene.Create<Actor>(0);
        arena.chunks.emplace(ChunkKey{}, root.Id());
        CitizenRecord hunter;
        hunter.id = 7;
        hunter.profession = Profession::Hunter;
        hunter.intention = hunter.activity = Activity::Hunt;
        hunter.position = {350, 600};
        hunter.activityGoal = {700, 600};
        hunter.quarrySlot = 2;
        arena.society.citizens.emplace(hunter.id, hunter);
        auto& npc = arena.society.citizens.at(hunter.id);
        HuntingGround ground;
        ground.slot = 2;
        ground.position = {500, 600};
        ground.placementPending = false;
        arena.society.hunting.emplace(std::make_pair(ChunkKey{}, 2), ground);
        auto& quarry = arena.society.hunting.at({{}, 2});
        arena.society.Hunt(arena, npc, .1f);
        require(quarry.health == 60 && npc.position.x == 350 && npc.attackVisualSeconds > 0,
                "hunters_shoot_in_range_before_reaching_the_exact_travel_goal");
        require(npc.health == hunter.health,
                "melee_quarry_cannot_retaliate_against_a_hunter_outside_its_attack_range");
        npc.attackTimer = 0;
        arena.society.Hunt(arena, npc, .1f);
        npc.attackTimer = 0;
        arena.society.Hunt(arena, npc, .1f);
        require(quarry.health == 0 && arena.society.hunts == 1 && npc.goods == hunter.goods + 2 &&
                    arena.growth.experience == 0,
                "npc_hunts_kill_monsters_and_award_only_the_hunter");
        for (int slot = 0; slot < 2; ++slot)
        {
            auto candidate = ground;
            candidate.slot = slot;
            candidate.position = {slot == 0 ? 550.f : 2000.f, 600};
            arena.society.hunting.emplace(std::make_pair(ChunkKey{}, slot), candidate);
        }
        require(arena.society.FindQuarry(npc, false)->slot == 0,
                "nearby_quarry_wins_over_a_far_preferred_spawn_slot");

        auto& enemy = arena.Spawn(Kind::Enemy, {}, root.Id(), {700, 600}, 0);
        enemy.variant = 1;
        enemy.health = Game::EnemyMaximumHealth;
        arena.society.nearbyEnemies.push_back(&enemy);
        const Vec2 before = npc.position;
        require(arena.society.DefendAgainstMonsters(arena, npc, .1f) && npc.position.x > before.x,
                "hunters_pursue_visible_wild_monsters_outside_their_attack_range");
        npc.position = {540, 600};
        auto& actor = arena.Spawn(Kind::Citizen, {}, root.Id(), npc.position);
        actor.memory = npc.id;
        arena.society.SyncActor(actor);
        MonsterCombat::Update(arena, enemy, .01f, false);
        require(enemy.windup > 0 && npc.health == hunter.health,
                "ranged_monster_aims_at_a_resident_before_dealing_damage");
        MonsterCombat::Update(arena, enemy, 1, false);
        WorldActor* shot = nullptr;
        for (Actor* base : arena.scene.Snapshot())
        {
            auto* world = dynamic_cast<WorldActor*>(base);
            if (world && world->kind == Kind::MonsterProjectile)
            {
                shot = world;
            }
        }
        require(shot && shot->remainingRange <= Monsters::Get(1).range && npc.health == hunter.health,
                "monster_releases_an_actual_projectile_after_the_warning");
        auto& wall = arena.Spawn(Kind::Rubble, {}, root.Id(), {620, 600});
        wall.solid = true;
        wall.radius = 20;
        arena.solids.push_back(wall.Id());
        shot->Update(1);
        require(!shot->IsActive() && npc.health == hunter.health,
                "obstacles_block_hostile_projectiles_before_a_resident");
        arena.solids.clear();
        auto& hit = arena.Spawn(Kind::MonsterProjectile, {}, 0, {700, 600});
        hit.velocity = {-260, 0};
        hit.remainingRange = 350;
        hit.radius = 3;
        hit.damage = 10;
        hit.Update(1);
        require(!hit.IsActive() && npc.health == hunter.health - 10 && arena.society.notoriety == 0 &&
                    npc.hostileSeconds == 0,
                "monster_projectiles_damage_residents_without_charging_the_player_with_a_crime");
        auto& shortShot = arena.Spawn(Kind::MonsterProjectile, {}, 0, {10, 10});
        shortShot.velocity = {1000, 0};
        shortShot.remainingRange = 5;
        shortShot.Update(.1f);
        require(!shortShot.IsActive() && shortShot.position.x <= 15.001f,
                "hostile_projectiles_expire_at_their_actual_travel_range");
        quarry.health = HuntingGround::MaximumHealth;
        quarry.attackTimer = 0;
        npc.position = {470, 600};
        npc.quarrySlot = 2;
        npc.attackTimer = 1;
        const float closeHealth = npc.health;
        arena.society.Hunt(arena, npc, .1f);
        require(npc.health < closeHealth && quarry.attackTimer > 0,
                "melee_quarry_still_retaliates_when_the_hunter_is_inside_its_attack_range");
        arena.society.nearbyEnemies.clear();

        WorldSociety clockFixture;
        clockFixture.Initialize({});
        unsigned variant = 0;
        for (auto& entry : clockFixture.hunting)
        {
            const auto& profile = Monsters::Get(variant++ % Monsters::Count);
            entry.second.attackTimer = profile.windup + profile.cooldown;
        }
        std::ostringstream encodedClocks;
        encodedClocks << std::setprecision(9);
        clockFixture.Write(encodedClocks);
        WorldSociety restoredClocks;
        std::istringstream clockInput(encodedClocks.str());
        require(restoredClocks.Read(clockInput, 1),
                "society_saves_accept_the_full_windup_and_cooldown_of_every_monster_profile");
        for (const auto& entry : clockFixture.hunting)
        {
            const auto* restored = restoredClocks.Quarry(entry.first.first, entry.first.second);
            require(restored && std::fabs(restored->attackTimer - entry.second.attackTimer) < .0001f,
                    "monster_attack_clocks_survive_society_save_roundtrip_without_clamping");
        }
        clockFixture.hunting.begin()->second.attackTimer = 60;
        std::ostringstream invalidClocks;
        clockFixture.Write(invalidClocks);
        WorldSociety rejectedClocks;
        std::istringstream invalidClockInput(invalidClocks.str());
        require(!rejectedClocks.Read(invalidClockInput, 1),
                "society_saves_still_reject_out_of_bounds_monster_attack_clocks");
    }
} // namespace Ashen
