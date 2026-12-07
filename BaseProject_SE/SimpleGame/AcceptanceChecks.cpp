#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "AcceptanceChecks.h"
#include "DarkAgeGame.h"
#include "AssetCatalog.h"
#include "RenderProfiler.h"
#include "DiskMeshCache.h"
#include <cstring>
#include "ThirdParty/json.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <cmath>

namespace Ashen
{
    int AcceptanceChecks::Run(const std::filesystem::path& directory, bool wardrobeOnly, bool openingOnly)
    {
        using Json = nlohmann::json;
        if (!directory.is_absolute() || std::filesystem::exists(directory))
        {
            std::cerr << "Self-test requires an absolute, new directory. Existing profiles are never used.\n";
            return 2;
        }
        std::filesystem::create_directories(directory);
        wchar_t previous[32768] = {};
        GetEnvironmentVariableW(L"ASHEN_PROFILE_DIRECTORY", previous, 32768);
        SetEnvironmentVariableW(L"ASHEN_PROFILE_DIRECTORY", directory.c_str());

        struct Restore
        {
            const wchar_t* value;

            ~Restore()
            {
                SetEnvironmentVariableW(L"ASHEN_PROFILE_DIRECTORY", *value ? value : nullptr);
            }
        } restore{previous};

        RenderProfiler::Initialize();
        Json report = {{"schema", "ashen_acceptance_1"},
                       {"checks", Json::array()},
                       {"passed", false},
                       {"renders_game", false}};
        auto require = [&](bool valid, const char* name)
        {
            report["checks"].push_back({{"name", name}, {"passed", valid}});
            if (!valid)
            {
                throw std::runtime_error(name);
            }
        };
        Game game;
        game.headless = true;
        try
        {
            if (openingOnly)
            {
                Opening(directory, require);
                report["passed"] = true;
                report["suite"] = "opening";
            }
            else if (wardrobeOnly)
            {
                Equipment(require);
                Wardrobe(require);
                ItemSections(require);
                FrameOptimization(require);
                report["passed"] = true;
                report["suite"] = "wardrobe";
            }
            else
            {
                if (RenderProfiler::Environment("ASHEN_MESH_DISK_CACHE") != "0")
                {
                    const MeshCache::Key cacheKey = {0x54455354, 1};
                    const std::vector<MeshCache::Vertex> expected = {{0, 0, 1, 0, 0, 1, 0, 0, 1},
                                                                     {1, 0, 0, 1, 0, 1, 0, 0, 1},
                                                                     {0, 1, 0, 0, 1, 1, 0, 0, 1}};
                    DiskMeshCache::Initialize();
                    DiskMeshCache::Save(cacheKey, expected);
                    DiskMeshCache::Shutdown();
                    const auto cacheFile = directory / L"MeshCache" /
                                           ("geometry-" + std::to_string(DiskMeshCache::GeometryRevision)) /
                                           (DiskMeshCache::KeyName(cacheKey) + ".mesh");
                    require(std::filesystem::is_regular_file(cacheFile), "async_mesh_shutdown_drains_writes");
                    DiskMeshCache::Initialize();
                    std::vector<MeshCache::Vertex> actual;
                    bool loaded = false;
                    for (unsigned attempt = 0;
                         attempt < 2000 && !(loaded = DiskMeshCache::Load(cacheKey, actual)); ++attempt)
                    {
                        Sleep(1);
                    }
                    require(loaded && actual.size() == expected.size() &&
                                std::memcmp(actual.data(), expected.data(),
                                            actual.size() * sizeof(actual[0])) == 0,
                            "async_mesh_roundtrip_exact");
                    DiskMeshCache::Shutdown();
                    {
                        std::fstream corrupt(cacheFile, std::ios::binary | std::ios::in | std::ios::out);
                        corrupt.seekp(64);
                        corrupt.put(1);
                    }
                    DiskMeshCache::Initialize();
                    require(!DiskMeshCache::Load(cacheKey, actual) && actual.empty(),
                            "pending_mesh_read_never_blocks_or_returns_unvalidated_data");
                    DiskMeshCache::Shutdown();
                    // An invalid file must not enter the ready cache, including startup prefetch.
                    DiskMeshCache::Initialize();
                    Sleep(20);
                    require(!DiskMeshCache::Load(cacheKey, actual) && actual.empty(),
                            "corrupt_mesh_rejected");
                    DiskMeshCache::Shutdown();
                }
                TitleFlow(directory, require);
                const auto savedGrowth = game.growth;
                const float startingDamage = game.ShotDamage();
                const float startingCooldown = game.ShotCooldown();
                bool combatBudget = true;
                for (int level = 1; level <= Game::MaxLevel; ++level)
                {
                    for (int weapon = 0; weapon <= Game::MaxWeapon; ++weapon)
                    {
                        game.growth.level = level;
                        game.growth.weapon = weapon;
                        const float damage = game.ShotDamage();
                        const float cooldown = game.ShotCooldown();
                        combatBudget &= std::isfinite(damage) && damage > 0 &&
                                        damage * 2 < Game::EnemyMaximumHealth &&
                                        damage * 2 < HuntingGround::MaximumHealth &&
                                        std::isfinite(cooldown) && cooldown >= .36f;
                    }
                }
                require(combatBudget, "all_progression_states_need_multiple_hits_and_have_bounded_fire_rate");
                require(game.ShotDamage() > startingDamage && game.ShotCooldown() < startingCooldown,
                        "level_and_weapon_growth_still_improve_attacks");
                ChapterTwo legacyBoss;
                std::istringstream oldBoss("CHAPTER_TWO_V1 7 20000");
                require(legacyBoss.Read(oldBoss) &&
                            legacyBoss.CurrentStage() == ChapterTwo::Stage::BellKeeper &&
                            legacyBoss.BossMaximumHealth() <= game.ShotDamage() / game.ShotCooldown() * 12,
                        "legacy_boss_hp_follows_rebalanced_combat_without_losing_stage");
                std::ostringstream bossSave;
                legacyBoss.Write(bossSave);
                ChapterTwo reloadedBoss;
                std::istringstream bossLoad(bossSave.str());
                require(reloadedBoss.Read(bossLoad) &&
                            reloadedBoss.BossMaximumHealth() == legacyBoss.BossMaximumHealth() &&
                            reloadedBoss.CurrentStage() == legacyBoss.CurrentStage(),
                        "rebalanced_boss_save_roundtrip");
                game.growth = savedGrowth;
                constexpr std::uint64_t testSeed = 20261201;
                report["seed"] = testSeed;
                require(game.Initialize(testSeed) && game.StorageHealthy(), "new_isolated_profile");
                require(game.society.citizens.size() == TownWorld::InitialPopulation,
                        "twelve_towns_360_residents");
                std::array<unsigned, TownWorld::Count> populations = {};
                std::set<std::pair<ChunkKey, unsigned>> plots;
                for (const auto& pair : game.society.citizens)
                {
                    const auto& npc = pair.second;
                    const int index = TownWorld::Index(npc.village);
                    require(index >= 0 && plots.emplace(npc.village, npc.houseLot).second &&
                                npc.houseLot != 35,
                            "unique_personal_house");
                    ++populations[index];
                }
                for (auto count : populations)
                {
                    require(count == 30, "thirty_residents_per_town");
                }
                const auto a = TownWorld::Towns()[TownWorld::StartingTown].center;
                const auto b = TownWorld::Towns()[0].center;
                const double travel =
                    std::hypot(static_cast<double>(a.x - b.x), static_cast<double>(a.y - b.y)) * ChunkSize /
                    TownWorld::PlayerSpeed;
                require(travel >= 19 && travel <= 21, "center_to_center_twenty_seconds");
                report["center_travel_seconds"] = travel;
                game.hero->Animate(.01f);
                require(game.hero->motion != WorldActor::Motion::Jump, "player_jump_action_disabled");
                game.hero->jumpRemaining = 0;
                game.hero->jumpCooldown = 0;
                game.hero->moving = false;
                game.hero->facing = 0;
                game.hero->Animate(.01f);
                require(game.hero->motion == WorldActor::Motion::TurnLeft ||
                            game.hero->motion == WorldActor::Motion::TurnRight,
                        "turn_clip_connected");
                for (const char* state : {"idle", "walk", "run", "jump", "turn_left", "turn_right"})
                {
                    AssetCatalog::Request request;
                    request.asset = AssetCatalog::RoleAsset("player", game.life.id);
                    request.parts = AssetCatalog::NpcParts(game.life.id, 2);
                    request.clip = AssetCatalog::ClipName(state);
                    request.seconds = AssetCatalog::ClipDuration(state) * .5f;
                    request.loop = false;
                    const auto model = AssetCatalog::Prepare(request);
                    require(model && model.pose.clip >= 0, "required_motion_asset_loads");
                    std::vector<MeshCache::Vertex> vertices;
                    require(GltfModel::Project(*model.model, model.pose, model.projection, vertices) &&
                                !vertices.empty(),
                            "skeletal_pose_projects_without_graphics_context");
                }
                // Run logical simulation only: no window, OpenGL context or monitoring socket.
                for (unsigned i = 0; i < 1200; ++i)
                {
                    game.immunity = 1000;
                    game.society.Update(game, .5f);
                    game.farSimulation->WaitReady(250);
                    game.society.Update(game, 0);
                }
                const auto worker = game.farSimulation->Stats();
                report["worker"] = {{"accepted", worker.accepted},
                                    {"rejected", worker.rejected},
                                    {"residents", worker.residents},
                                    {"cpu_ms", worker.workerMilliseconds}};
                require(worker.accepted > 0, "background_npc_results_committed");
                require(game.society.lettersDelivered > 0, "physical_courier_delivery");
                require(game.society.hunts > 0 && game.society.trades > 0 && game.society.raids > 0,
                        "hunting_trading_raiding_continue");
                const auto npcId = game.society.citizens.begin()->first;
                game.farSimulation->WaitReady(1000);
                game.farSimulation->Poll(game);
                game.farSimulation.reset();
                InventoryAndMarkets(game, require);
                MapAndWaypoints(game, require);
                OpenWorld(game, require);
                AudioData(require);
                Opening(directory, require);
                BossMovement(require);
                TownBoss(game, require);
                BossPresentation(require);
                RespawnRules(game, require);
                HuntingCombat(require);
                SocietyDynamics(require);
                CombatStatus(require);
                Equipment(require);
                Wardrobe(require);
                ItemSections(require);
                FrameOptimization(require);
                MenuPause(require);
                FacingDirections(require);
                WandCasting(require);
                const auto deaths = game.society.Find(npcId)->deaths;
                game.society.citizens.at(npcId).reviveProtection = 0;
                game.society.DamageCitizen(game, npcId, 10000);
                require(game.society.citizens.size() == TownWorld::InitialPopulation &&
                            game.society.Find(npcId)->health > 0 &&
                            game.society.Find(npcId)->deaths == deaths + 1,
                        "immediate_respawn_keeps_population");
                // Every previously visited region must survive cache eviction and restart.
                for (int i = 0; i < 200; ++i)
                {
                    const ChunkKey key = {PlanetWorld::LongitudeChunks + i, 10000};
                    require(game.RegionAt(key) != nullptr, "far_region_read");
                    game.regions.at(key).harvested = 1;
                }
                require(game.Save() && game.CachedRegionCount() <= 128 && game.StoredRegionCount() >= 200,
                        "sparse_database_and_bounded_cache");
                require(game.RegionAt({PlanetWorld::LongitudeChunks, 10000})->harvested == 1,
                        "evicted_progress_reloaded");
                const auto positive = PlanetWorld::Locate({{PlanetWorld::LongitudeChunks, 0}, {0, 0}});
                const auto negative = PlanetWorld::Locate({{-PlanetWorld::LongitudeChunks, 0}, {0, 0}});
                require(positive.planetX == 1 && negative.planetX == -1 && positive.surfaceX == 0 &&
                            negative.surfaceX == 0,
                        "signed_planet_partition_coordinates");
                // The twelve-town schema must preserve identities, wealth and homes on a round trip.
                std::ostringstream snapshot;
                snapshot << std::setprecision(9);
                game.society.Write(snapshot);
                WorldSociety restored;
                std::istringstream input(snapshot.str());
                require(restored.Read(input, game.life.id), "v7_twelve_town_society_roundtrip");
                for (const auto& pair : game.society.citizens)
                {
                    const auto* npc = restored.Find(pair.first);
                    require(npc && npc->coins == pair.second.coins && npc->houseLot == pair.second.houseLot &&
                                npc->village == pair.second.village,
                            "society_roundtrip_preserves_identity_wealth_house");
                }
                game.dirty = true;
                game.saveTimer = 6;
                game.Update(0);
                require(game.saveTimer == 0 && !game.dirty, "overdue_autosave_not_starved");
                require(game.Save(), "atomic_world_commit");
                const auto coins = game.society.Find(npcId)->coins;
                const bool portal = game.waypoints.Active(0);
                const auto playerDeathCountBeforeRestart = game.deathCount;
                const auto equipment = game.inventory.Equipped();
                const auto potions = game.inventory.Quantity(ItemId::HealingPotion);
                game.Shutdown();
                require(game.Initialize() && game.StorageHealthy(), "database_profile_restart");
                require(game.society.Find(npcId)->coins == coins &&
                            game.RegionAt({PlanetWorld::LongitudeChunks, 10000})->harvested == 1,
                        "restart_preserves_npc_and_far_progress");
                require(game.inventory.Equipped() == equipment &&
                            game.inventory.Quantity(ItemId::HealingPotion) == potions,
                        "inventory_and_equipment_persist_after_restart");
                require(portal && game.waypoints.Active(0), "activated_waypoint_persists_after_restart");
                require(game.deathCount == playerDeathCountBeforeRestart,
                        "ordinary_respawn_death_counter_persists_after_restart");
                report["letters_delivered"] = game.society.lettersDelivered;
                report["migrations"] = game.society.migrationsCompleted;
                report["stored_regions"] = game.StoredRegionCount();
                report["passed"] = true;
            }
        }
        catch (const std::exception& error)
        {
            report["error"] = error.what();
        }
        DiskMeshCache::Shutdown();
        game.Shutdown();
        AssetCatalog::Shutdown();
        RenderProfiler::Shutdown();
        std::ofstream out(directory / L"acceptance.json");
        out << report.dump(2);
        std::cout << "Acceptance " << (report["passed"].get<bool>() ? "passed" : "failed")
                  << ". See acceptance.json in the selected directory.\n";
        return report["passed"].get<bool>() ? 0 : 1;
    }
} // namespace Ashen
