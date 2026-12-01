#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "AcceptanceChecks.h"
#include "DarkAgeGame.h"
#include "WorldActors.h"
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <windows.h>

namespace Ashen
{
    void AcceptanceChecks::RespawnRules(Game& game, const std::function<void(bool, const char*)>& require)
    {
        const auto previous = game.PlayerLocation();
        const auto camera = game.camera;
        const auto identity = game.life.id;
        const auto record = game.life;
        const auto population = game.society.citizens.size();
        const auto growth = game.growth;
        const auto weapon = game.inventory.Equipped();
        const auto potions = game.inventory.Quantity(ItemId::HealingPotion);
        const auto clearMask = game.bosses.DefeatedMask();
        const auto deaths = game.deathCount;
        const auto oldHealth = game.health;
        const auto oldImmunity = game.immunity;
        const auto coins = game.society.playerCoins;
        for (unsigned i = 0; i < 2; ++i)
        {
            game.Die();
            require(game.Dead() && game.deathCount == deaths + i + 1 && game.memories.empty() &&
                        game.society.citizens.size() == population,
                    "player_death_increments_only_the_death_counter_without_creating_memories_or_npcs");
            game.Die();
            require(game.deathCount == deaths + i + 1, "repeated_death_callbacks_do_not_double_count");
            game.Respawn();
            require(!game.Dead() && game.health == game.MaxHealth() && game.life.id == identity &&
                        game.PlayerLocation().chunk == game.checkpoint.chunk,
                    "respawn_restores_the_same_character_at_the_sanctuary");
            require(game.life.kills == record.kills && game.life.gifts == record.gifts &&
                        game.life.distance == record.distance && game.growth.level == growth.level &&
                        game.growth.weapon == growth.weapon && game.inventory.Equipped() == weapon &&
                        game.inventory.Quantity(ItemId::HealingPotion) == potions &&
                        game.society.playerCoins == coins && game.bosses.DefeatedMask() == clearMask,
                    "respawn_preserves_journey_stats_equipment_inventory_gold_and_boss_progress");
            const auto before = game.deathCount;
            game.Respawn();
            require(game.deathCount == before, "pressing_respawn_while_alive_does_not_change_state");
        }
        for (Actor* base : game.scene.Snapshot())
        {
            const auto* actor = dynamic_cast<const WorldActor*>(base);
            require(!actor || !actor->IsActive() || (actor->kind != Kind::Heir && actor->kind != Kind::Grave),
                    "ordinary_death_and_respawn_leave_no_inheritance_actor_or_death_memorial");
        }
        game.origin = previous.chunk;
        game.hero->position = previous.local;
        game.Stream();
        game.camera = camera;
        game.health = oldHealth;
        game.immunity = oldImmunity;
        require(game.Save(), "respawn_profile_saved_for_roundtrip_checks");
        std::string core;
        bool found = false;
        require(game.regionDatabase.ReadCore(core, found) && found && core.find("ASHEN_WORLD_V12 ") == 0 &&
                    core.find("RESPAWN_V1 " + std::to_string(deaths + 2) + "\n") != std::string::npos,
                "v12_core_persists_the_death_counter_and_normal_respawn_schema");

        // Build a V11 fixture only in the opt-in acceptance directory. Existing residents keep
        // IDs/possessions.
        require(identity == 1 && game.society.citizens.size() == TownWorld::InitialPopulation,
                "legacy_respawn_fixture_uses_only_the_new_isolated_acceptance_profile");
        WorldSociety legacySociety = game.society;
        CitizenRecord resident = legacySociety.citizens.begin()->second;
        resident.id = 19;
        resident.originLife = 1;
        resident.houseLot = legacySociety.VacantLot(resident.village);
        resident.position = TownWorld::Door(resident.houseLot);
        resident.health = resident.maximumHealth;
        resident.activity = resident.intention = Activity::Rest;
        resident.actionTimer = resident.attackTimer = resident.hostileSeconds = 0;
        resident.target = 0;
        resident.journeyKind = JourneyKind::None;
        resident.destinationTown = -1;
        resident.pendingLot = 0;
        resident.mailId = 0;
        resident.coins = 37;
        resident.goods = 3;
        legacySociety.citizens.emplace(resident.id, resident);
        std::ostringstream serialized;
        serialized << std::setprecision(9);
        legacySociety.Write(serialized);
        const auto start = core.find("SOCIETY_V7 "), end = core.find("CHAPTER_TWO_V1 ", start);
        require(start != std::string::npos && end != std::string::npos,
                "legacy_fixture_has_complete_society_section");
        core.replace(start, end - start, serialized.str());
        std::ostringstream gear;
        legacySociety.WriteEquipment(gear);
        const auto gearStart = core.find("GEAR_ECONOMY_V1 ");
        require(gearStart != std::string::npos, "legacy_fixture_has_an_equipment_section");
        core.replace(gearStart, core.find('\n', gearStart) - gearStart + 1, gear.str());
        core.replace(0, core.find(' '), "ASHEN_WORLD_V11");
        const auto lifeStart = core.find('\n') + 1;
        core.replace(lifeStart, core.find(' ', lifeStart) - lifeStart, "2");
        std::istringstream lines(core);
        std::string line;
        for (int i = 0; i < 5; ++i)
        {
            std::getline(lines, line);
        }
        const auto regions = static_cast<unsigned>(std::stoul(line));
        std::size_t countAt = 0;
        for (unsigned i = 0; i < 5 + regions; ++i)
        {
            countAt = core.find('\n', countAt) + 1;
        }
        const auto countEnd = core.find('\n', countAt);
        core.replace(countAt, countEnd - countAt + 1, "1\n1 48 1 2 0 0 0 0\n0 0 384 500\n2 0 3 0 0\n");
        const auto respawn = core.find("RESPAWN_V1 ");
        core.erase(respawn, core.find('\n', respawn) - respawn + 1);
        const auto directory =
            std::filesystem::path(game.StoragePath()).parent_path() / L"respawn-v11-migration";
        std::filesystem::create_directories(directory);
        const auto database = directory / L"World_v1.txt.sqlite3";
        require(game.regionDatabase.Backup(database.wstring()),
                "legacy_respawn_fixture_uses_a_database_copy");
        RegionDatabase fixture;
        require(fixture.Open(database.wstring()) && fixture.Commit(core, {}, game.society.simulationSeconds),
                "legacy_memory_and_resident_fixture_created");
        fixture.Close();
        wchar_t original[32768] = {};
        GetEnvironmentVariableW(L"ASHEN_PROFILE_DIRECTORY", original, 32768);

        struct Restore
        {
            const wchar_t* value;

            ~Restore()
            {
                SetEnvironmentVariableW(L"ASHEN_PROFILE_DIRECTORY", *value ? value : nullptr);
            }
        } restore{original};

        SetEnvironmentVariableW(L"ASHEN_PROFILE_DIRECTORY", directory.c_str());
        Game migrated;
        migrated.headless = true;

        struct StopMigrated
        {
            Game& game;

            ~StopMigrated()
            {
                game.Shutdown();
            }
        } stopMigrated{migrated};

        require(migrated.Initialize() && migrated.StorageHealthy() && migrated.memories.empty() &&
                    migrated.deathCount == 1,
                "legacy_v11_memories_migrate_to_a_normal_respawn_profile");
        const auto* preserved = migrated.society.Find(19);
        require(preserved && preserved->coins == 37 && preserved->goods == 3 &&
                    preserved->houseLot == resident.houseLot &&
                    migrated.society.citizens.size() == population + 1,
                "retired_inheritance_keeps_existing_resident_identity_home_and_possessions");
        require(std::filesystem::is_regular_file(directory / L"World_v1.txt.pre-respawn-v12.sqlite3"),
                "v11_profile_is_backed_up_before_retiring_memory_records");
        migrated.Shutdown();
        require(migrated.Initialize() && migrated.StorageHealthy() && migrated.memories.empty() &&
                    migrated.society.Find(19) && migrated.deathCount == 1,
                "converted_v12_profile_reopens_with_preserved_legacy_residents_and_no_inheritance");
        migrated.Shutdown();
    }
} // namespace Ashen
