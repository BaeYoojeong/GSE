#include "AcceptanceChecks.h"
#include "DarkAgeGame.h"
#include "TownBossActors.h"
#include "TownBossGeometry.h"
#include "WorldAtlas.h"
#include <cmath>
#include <algorithm>
#include <sstream>
#include <set>
#include <cstring>

namespace Ashen
{
    void AcceptanceChecks::TownBoss(Game& game, const std::function<void(bool, const char*)>& require)
    {
        constexpr unsigned town = TownBossWorld::Sanctuary;
        unsigned enabled = 0;
        for (const auto& region : TownBossWorld::Regions())
        {
            enabled += region.available ? 1 : 0;
        }
        require(enabled == TownWorld::Count && TownBossWorld::Available(town) &&
                    TownBossWorld::Regions().size() == TownWorld::Count,
                "town_boss_registry_enables_all_twelve_regions");
        std::set<BossForm> forms;
        std::set<std::array<BossPattern, 3>> spellSets;
        std::set<std::uint64_t> silhouettes;
        for (const auto& region : TownBossWorld::Regions())
        {
            forms.insert(region.form);
            spellSets.insert(region.patterns);
            require(region.town < TownWorld::Count && TownBossWorld::At(region.arena) == &region &&
                        TownWorld::At(region.arena) < 0 &&
                        TownWorld::Nearest(region.arena) == static_cast<int>(region.town),
                    "every_boss_arena_belongs_to_its_own_portal_region_without_occupying_a_home");
            require(region.strength >= 1 && region.strength <= 1.4f && region.coins > 0 &&
                        region.experience > 0,
                    "regional_strength_and_first_rewards_are_bounded");
            for (int phase = 0; phase < 2; ++phase)
            {
                for (int direction = 0; direction < 8; ++direction)
                {
                    std::vector<MeshCache::Vertex> mesh;
                    TownBossGeometry::Append(mesh, region.town, direction, phase != 0, false);
                    bool finite = !mesh.empty() && mesh.size() % 3 == 0 && mesh.size() < 16000;
                    std::uint64_t signature = 1469598103934665603ull;
                    for (const auto& v : mesh)
                    {
                        finite &= std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.emission);
                        for (float value : {v.x, v.y, v.r, v.g, v.b})
                        {
                            std::uint32_t bits = 0;
                            std::memcpy(&bits, &value, sizeof(bits));
                            signature = (signature ^ bits) * 1099511628211ull;
                        }
                    }
                    require(finite, "all_regional_boss_models_have_bounded_eight_way_volume_meshes");
                    if (phase == 0 && direction == 3)
                    {
                        silhouettes.insert(signature);
                    }
                }
                for (const auto pattern : region.patterns)
                {
                    for (const Vec2 target : {Vec2{384, 160}, Vec2{590, 440}, Vec2{200, 570}})
                    {
                        const auto plan = TownBossPatterns::Build(pattern, phase != 0, {384, 384}, target);
                        require(!plan.strikes.empty() && plan.strikes.size() <= 12 && plan.windup >= .8f,
                                "every_regional_spell_snapshots_a_bounded_warning_plan");
                        bool escape = false;
                        for (int y = 120; y <= 648; y += 24)
                        {
                            for (int x = 120; x <= 648; x += 24)
                            {
                                const Vec2 point = {static_cast<float>(x), static_cast<float>(y)};
                                if (DistanceSquared(point, {384, 384}) > 280 * 280)
                                {
                                    continue;
                                }
                                bool hit = false;
                                for (const auto& strike : plan.strikes)
                                {
                                    hit |= TownBossPatterns::Contains(strike, point);
                                }
                                escape |= !hit;
                            }
                        }
                        require(escape, "each_boss_pattern_leaves_a_safe_space_inside_the_retreat_boundary");
                    }
                }
            }
        }
        require(forms.size() == TownWorld::Count && spellSets.size() == TownWorld::Count &&
                    silhouettes.size() == TownWorld::Count,
                "all_twelve_bosses_have_distinct_forms_meshes_and_three_spell_sequences");
        const auto ring =
            TownBossPatterns::Build(BossPattern::MoonRing, false, {384, 384}, {384, 160}).strikes.front();
        require(!TownBossPatterns::Contains(ring, {384, 384}) &&
                    TownBossPatterns::Contains(ring, {584, 384}) &&
                    !TownBossPatterns::Contains(ring, {650, 384}),
                "moon_ring_preserves_its_inner_safe_hole_and_outer_safe_edge");
        const auto arena = TownBossWorld::Center(town);
        require(WorldAtlas::Traversable(arena.chunk) && TownBossWorld::Reserved(arena.chunk) &&
                    !game.EnemySlotEnabled(arena.chunk, 0) && !game.EnemySlotEnabled(arena.chunk, 1) &&
                    !TownBossWorld::Reserved(WorldAtlas::NearbyLand(arena.chunk)) &&
                    !TownBossWorld::MonsterExclusion(WorldAtlas::NearbyLand(arena.chunk, true)),
                "boss_arena_is_land_and_excluded_from_citizen_routes_and_monster_spawns");
        for (int phase = 0; phase < 2; ++phase)
        {
            for (int facing = 0; facing < 8; ++facing)
            {
                std::vector<MeshCache::Vertex> vertices;
                TownBossGeometry::Append(vertices, town, facing, phase != 0, true);
                bool valid = !vertices.empty() && vertices.size() % 3 == 0;
                for (const auto& vertex : vertices)
                {
                    valid &= std::isfinite(vertex.x) && std::isfinite(vertex.y) && vertex.emission <= 3;
                }
                require(valid, "both_boss_phases_have_finite_eight_direction_volume_geometry");
            }
        }
        std::istringstream invalid("TOWN_BOSSES_V1 4096");
        TownBosses rejected;
        require(!rejected.Read(invalid), "boss_save_rejects_bits_outside_registered_towns");

        const auto previous = game.PlayerLocation();
        const auto oldCamera = game.camera;
        const auto oldGrowth = game.growth;
        const auto oldLife = game.life;
        const auto oldBosses = game.bosses;
        const auto oldHealth = game.health;
        const auto oldImmunity = game.immunity;
        const int oldCoins = game.society.playerCoins;
        game.bosses = {};
        game.health = game.MaxHealth();
        game.immunity = 1000;
        game.origin = arena.chunk;
        game.hero->position = TownBossWorld::Entrance(town).local;
        game.camera = game.hero->position;
        game.Stream();
        bool clear = true;
        for (Actor* base : game.scene.Snapshot())
        {
            const auto* actor = dynamic_cast<const WorldActor*>(base);
            if (actor && actor->Parent() == game.chunks.at(arena.chunk))
            {
                clear &= !actor->solid && actor->kind != Kind::Enemy && actor->kind != Kind::Quarry &&
                         actor->kind != Kind::Citizen;
            }
        }
        require(clear && game.bosses.Start(game, town), "clear_arena_starts_with_no_tutorial_gate");
        auto* boss = dynamic_cast<TownBossActor*>(
            game.scene.Find(game.bosses.Boss(game) ? game.bosses.Boss(game)->Id() : 0));
        require(boss && game.CombatTarget(*boss), "sanctuary_boss_is_an_auto_aim_target");
        boss->Update(2.3f);
        require(boss->windup > 0 && boss->variant == 0 && boss->Pattern() == BossPattern::AstralWarp,
                "sanctuary_signature_starts_with_a_telegraphed_astral_relocation");
        const float windup = boss->windup;
        game.SetPaused(Game::PauseSource::Inventory, true);
        boss->Update(1);
        require(boss->windup == windup, "opening_an_inventory_freezes_boss_attacks");
        game.SetPaused(Game::PauseSource::Inventory, false);
        const Vec2 initial = boss->position;
        bool moved = false, executed = false;
        for (int i = 0; i < 100; ++i)
        {
            boss->Update(.05f);
            moved |= DistanceSquared(initial, boss->position) > 100;
            executed |= boss->Executing();
        }
        require(moved && executed,
                "sanctuary_warp_changes_actor_position_and_enters_a_timed_attack_sequence");
        const auto beforePause = boss->position;
        const auto clock = boss->ExecutionTime();
        game.SetPaused(Game::PauseSource::Inventory, true);
        boss->Update(.5f);
        require(DistanceSquared(beforePause, boss->position) == 0 && boss->ExecutionTime() == clock,
                "ui_pause_freezes_movement_and_pending_attack_events");
        game.SetPaused(Game::PauseSource::Inventory, false);
        game.hero->position = {40, 40};
        game.bosses.Update(game);
        require(!game.bosses.Boss(game), "leaving_the_arena_cancels_and_resets_the_battle");
        game.hero->position = TownBossWorld::Entrance(town).local;
        require(game.bosses.Start(game, town), "cancelled_boss_can_be_challenged_again");
        auto* target = dynamic_cast<WorldActor*>(game.scene.Find(game.bosses.Boss(game)->Id()));
        game.bosses.Damage(game, *target, game.bosses.MaximumHealth());
        const int rewarded = game.society.playerCoins;
        require(game.bosses.Defeated(town) && !game.bosses.Boss(game) && game.StorageHealthy() &&
                    rewarded == (std::min)(1000000, oldCoins + 150),
                "first_victory_persists_the_clear_and_its_reward_together");
        std::string core;
        bool found = false;
        require(game.regionDatabase.ReadCore(core, found) && found && core.find("ASHEN_WORLD_V12 ") == 0 &&
                    core.find("TOWN_BOSSES_V1 16\n") != std::string::npos,
                "atomic_database_core_contains_the_new_boss_clear_mask");
        std::ostringstream saved;
        game.bosses.Write(saved);
        TownBosses roundTrip;
        std::istringstream restored(saved.str());
        require(roundTrip.Read(restored) && roundTrip.Defeated(town) && roundTrip.ActiveTown() < 0,
                "boss_clear_roundtrip_keeps_rewards_and_discards_transient_battles");
        game.hero->position = TownBossWorld::Entrance(town).local;
        require(game.bosses.Start(game, town), "cleared_boss_supports_repeat_challenges");
        target = dynamic_cast<WorldActor*>(game.scene.Find(game.bosses.Boss(game)->Id()));
        game.bosses.Damage(game, *target, game.bosses.MaximumHealth());
        require(game.society.playerCoins == rewarded, "repeat_victory_does_not_duplicate_first_clear_gold");

        for (const auto& region : TownBossWorld::Regions())
        {
            if (region.town == town)
            {
                continue;
            }
            game.origin = region.arena;
            game.hero->position = TownBossWorld::Entrance(region.town).local;
            game.camera = game.hero->position;
            game.Stream();
            require(game.bosses.Start(game, region.town), "every_other_town_has_a_playable_boss_gate");
            const auto* active = game.bosses.Boss(game);
            require(active && active->slot == static_cast<int>(region.town) && game.CombatTarget(*active),
                    "regional_gate_spawns_the_correct_auto_aim_boss");
            auto* actor = dynamic_cast<WorldActor*>(game.scene.Find(active->Id()));
            const int before = game.society.playerCoins;
            game.bosses.Damage(game, *actor, game.bosses.MaximumHealth());
            require(game.bosses.Defeated(region.town) && game.StorageHealthy() &&
                        game.society.playerCoins == (std::min)(1000000, before + region.coins),
                    "regional_first_clear_rewards_match_their_definition_and_persist");
        }
        std::ostringstream allSaved;
        game.bosses.Write(allSaved);
        TownBosses allRestored;
        std::istringstream allRead(allSaved.str());
        require(allRestored.Read(allRead) && allRestored.DefeatedMask() == (1u << TownWorld::Count) - 1,
                "all_twelve_independent_clear_bits_roundtrip_with_the_same_boss_record_format");
        game.bosses = oldBosses;
        game.growth = oldGrowth;
        game.life = oldLife;
        game.health = oldHealth;
        game.immunity = oldImmunity;
        game.society.playerCoins = oldCoins;
        game.origin = previous.chunk;
        game.hero->position = previous.local;
        game.Stream();
        game.camera = oldCamera;
        require(game.Save(), "boss_checks_restore_the_isolated_acceptance_profile");
    }
} // namespace Ashen
