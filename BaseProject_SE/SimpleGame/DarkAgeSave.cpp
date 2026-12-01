#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "DarkAgeGame.h"
#include "WorldAtlas.h"
#include <cmath>
#include <algorithm>
#include <iomanip>
#include <limits>
#include <sstream>
#include <filesystem>
#include "RenderProfiler.h"
#include <chrono>

namespace
{
    using namespace Ashen;

    bool ValidLocation(const Location& location)
    {
        const auto limit = (std::numeric_limits<std::int64_t>::max)() / 4;
        return location.chunk.x >= -limit && location.chunk.x <= limit && location.chunk.y >= -limit &&
               location.chunk.y <= limit && std::isfinite(location.local.x) &&
               std::isfinite(location.local.y) && location.local.x >= 0 && location.local.x < ChunkSize &&
               location.local.y >= 0 && location.local.y < ChunkSize;
    }

    bool ReadLocation(std::istream& in, Location& location)
    {
        return static_cast<bool>(in >> location.chunk.x >> location.chunk.y >> location.local.x >>
                                 location.local.y) &&
               ValidLocation(location);
    }

    void WriteLocation(std::ostream& out, const Location& location)
    {
        out << location.chunk.x << ' ' << location.chunk.y << ' ' << location.local.x << ' '
            << location.local.y << '\n';
    }

    bool ReadLife(std::istream& in, LifeRecord& life)
    {
        int reserved[4] = {};
        return static_cast<bool>(in >> life.id >> life.distance >> life.kills >> life.gifts >> reserved[0] >>
                                 reserved[1] >> reserved[2] >> reserved[3]) &&
               life.id > 0 && life.id < (std::numeric_limits<std::uint64_t>::max)() - 18 &&
               std::isfinite(life.distance) && life.distance >= 0 && life.kills >= 0 && life.gifts >= 0 &&
               reserved[0] >= 0 && reserved[1] >= 0 && reserved[2] >= 0 && reserved[3] >= 0;
    }

    void WriteLife(std::ostream& out, const LifeRecord& life)
    {
        out << life.id << ' ' << life.distance << ' ' << life.kills << ' ' << life.gifts << " 0 0 0 0\n";
    }

    bool PreparePath(std::wstring& path, bool create = true)
    {
        wchar_t explicitFolder[32768] = {};
        const DWORD overrideLength =
            GetEnvironmentVariableW(L"ASHEN_PROFILE_DIRECTORY", explicitFolder, 32768);
        std::wstring folder;
        if (overrideLength && overrideLength < 32768)
        {
            folder = explicitFolder;
            if (!std::filesystem::path(folder).is_absolute())
            {
                return false;
            }
        }
        else
        {
            wchar_t local[32768] = {};
            const auto length = GetEnvironmentVariableW(L"LOCALAPPDATA", local, 32768);
            if (!length || length >= 32768)
            {
                return false;
            }
            folder = std::wstring(local) + L"\\AshenInheritance";
        }
        std::error_code directoryError;
        if (create)
        {
            std::filesystem::create_directories(folder, directoryError);
        }
        if (directoryError)
        {
            return false;
        }

        path = folder + L"\\World_v1.txt";
        return true;
    }
} // namespace

bool Ashen::Game::HasSavedGame()
{
    std::wstring path;
    if (!PreparePath(path, false))
    {
        return false;
    }
    // An empty SQLite file from an interrupted first launch is not a saved game.
    if (RegionDatabase::ContainsCore(path + L".sqlite3"))
    {
        return true;
    }
    std::error_code error;
    return std::filesystem::is_regular_file(path, error) && std::filesystem::file_size(path, error) > 0 &&
           !error;
}

bool Ashen::Game::Load(bool newGame)
{
    if (!PreparePath(savePath))
    {
        writable = storageHealthy = false;
        return false;
    }

    // Keep one writer per profile for the lifetime of this game instance.
    HANDLE lock = CreateFileW((savePath + L".lock").c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                              OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);

    if (lock == INVALID_HANDLE_VALUE)
    {
        writable = storageHealthy = false;
        return false;
    }

    profileLock = lock;
    std::string data;
    bool valid = true, fromDatabase = false;
    if (!regionDatabase.Open(savePath + L".sqlite3") || !regionDatabase.ReadCore(data, fromDatabase))
    {
        writable = storageHealthy = false;
        return false;
    }
    if (newGame)
    {
        FILETIME stamp;
        GetSystemTimeAsFileTime(&stamp);
        const auto ticks =
            (static_cast<unsigned long long>(stamp.dwHighDateTime) << 32) | stamp.dwLowDateTime;
        const auto suffix = L".before-new-" + std::to_wstring(ticks);
        const DWORD attributes = GetFileAttributesW(savePath.c_str());
        const bool legacy = attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
        // Hold the profile lock throughout both backups and the atomic SQL reset, including WAL data.
        if (((fromDatabase || regionDatabase.StoredRegions()) &&
             !regionDatabase.Backup(savePath + suffix + L".sqlite3")) ||
            (legacy && !CopyFileW(savePath.c_str(), (savePath + suffix + L".txt").c_str(), TRUE)) ||
            !regionDatabase.Reset())
        {
            writable = storageHealthy = false;
            return false;
        }
        RenderProfiler::Event("new_game", "previous_profile_backed_up; world_reset_transaction=1");
        return true;
    }
    if (!fromDatabase)
    {
        HANDLE file = CreateFileW(savePath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);

        if (file == INVALID_HANDLE_VALUE)
        {
            if (GetLastError() != ERROR_FILE_NOT_FOUND)
            {
                writable = storageHealthy = false;
            }

            return false;
        }

        LARGE_INTEGER size = {};
        valid = GetFileSizeEx(file, &size) && size.QuadPart > 0 && size.QuadPart <= 64 * 1024 * 1024;


        if (valid)
        {
            data.resize(static_cast<size_t>(size.QuadPart));
            DWORD read = 0;
            valid = ReadFile(file, &data[0], static_cast<DWORD>(data.size()), &read, nullptr) &&
                    read == data.size();
        }

        CloseHandle(file);
    }
    auto reject = [&]()
    {
        writable = storageHealthy = false;
        return false;
    };

    if (!valid)
    {
        return reject();
    }

    std::istringstream in(data);
    std::string magic;
    std::uint64_t candidateSeed = 0;
    float candidateHealth = 0;
    int candidateSupplies = 0;
    LifeRecord candidateLife;
    Location current;
    Location camp;

    if (!(in >> magic >> candidateSeed >> candidateHealth >> candidateSupplies) ||
        (magic != "ASHEN_WORLD_V1" && magic != "ASHEN_WORLD_V2" && magic != "ASHEN_WORLD_V3" &&
         magic != "ASHEN_WORLD_V4" && magic != "ASHEN_WORLD_V5" &&
         (magic != "ASHEN_WORLD_V6" &&
          (magic != "ASHEN_WORLD_V7" &&
           (magic != "ASHEN_WORLD_V8" &&
            (magic != "ASHEN_WORLD_V9" && (magic != "ASHEN_WORLD_V10" &&
                                           (magic != "ASHEN_WORLD_V11" && magic != "ASHEN_WORLD_V12"))))))) ||
        !std::isfinite(candidateHealth) || candidateHealth < 0 ||
        candidateHealth > 120 + (MaxLevel - 1) * 12 || candidateSupplies < 0 || candidateSupplies > 99 ||
        !ReadLife(in, candidateLife) || !ReadLocation(in, current) || !ReadLocation(in, camp))
    {
        return reject();
    }

    std::map<ChunkKey, Region> loadedRegions;
    std::map<std::uint64_t, Memory> loadedMemories;
    size_t count = 0;

    if (!(in >> count) || count > 1000000)
    {
        return reject();
    }

    for (size_t i = 0; i < count; ++i)
    {
        ChunkKey key;
        Region region;
        int lit = 0;

        if (!(in >> key.x >> key.y >> lit >> region.harvested >> region.defeated >> region.aid >>
              region.lastGiftLife >> region.lastTalkLife) ||
            !ValidLocation({key, {0, 0}}) || lit < 0 || lit > 1 || region.harvested > 63 ||
            region.defeated > 3 || region.aid < 0 || region.lastGiftLife > candidateLife.id ||
            region.lastTalkLife > candidateLife.id)
        {
            return reject();
        }

        if (magic != "ASHEN_WORLD_V1")
        {
            if (!(in >> region.layoutVersion >> region.lootCollected >> region.enemyLoot[0].x >>
                  region.enemyLoot[0].y >> region.enemyLoot[1].x >> region.enemyLoot[1].y) ||
                region.layoutVersion < 1 || region.layoutVersion > 2 ||
                !ValidLocation({key, region.enemyLoot[0]}) || !ValidLocation({key, region.enemyLoot[1]}))
            {
                return reject();
            }
        }
        else
        {
            region.layoutVersion = 1;

            // V1 rewards were already granted directly. Do not generate duplicate loot on migration.
            for (int source = 0; source < 8; ++source)
            {
                const bool cleared = source < 6 ? (region.harvested & (1u << source)) != 0
                                                : (region.defeated & (1u << (source - 6))) != 0;

                if (cleared)
                {
                    region.lootCollected |= std::uint32_t{15} << (source * 4);
                }
            }
        }

        if (magic == "ASHEN_WORLD_V4" || magic == "ASHEN_WORLD_V5" ||
            (magic == "ASHEN_WORLD_V6" ||
             (magic == "ASHEN_WORLD_V7" ||
              (magic == "ASHEN_WORLD_V8" ||
               (magic == "ASHEN_WORLD_V9" || (magic == "ASHEN_WORLD_V10" ||
                                              (magic == "ASHEN_WORLD_V11" || magic == "ASHEN_WORLD_V12")))))))
        {
            if (!(in >> region.enemyRespawn[0] >> region.enemyRespawn[1]))
            {
                return reject();
            }
        }
        for (int slot = 0; slot < 2; ++slot)
        {
            const bool defeated = (region.defeated & (1u << slot)) != 0;
            if (magic != "ASHEN_WORLD_V4" && magic != "ASHEN_WORLD_V5" &&
                (magic != "ASHEN_WORLD_V6" &&
                 (magic != "ASHEN_WORLD_V7" &&
                  (magic != "ASHEN_WORLD_V8" &&
                   (magic != "ASHEN_WORLD_V9" &&
                    (magic != "ASHEN_WORLD_V10" &&
                     (magic != "ASHEN_WORLD_V11" && magic != "ASHEN_WORLD_V12")))))))
            {
                region.enemyRespawn[slot] = defeated ? EnemyRespawnSeconds : 0;
            }
            if (!std::isfinite(region.enemyRespawn[slot]) || region.enemyRespawn[slot] < 0 ||
                region.enemyRespawn[slot] > (std::max)(12.0f, EnemyRespawnSeconds) ||
                (defeated != (region.enemyRespawn[slot] > 0)))
            {
                return reject();
            }
        }

        for (float& timer : region.enemyRespawn)
        {
            timer = (std::min)(timer, EnemyRespawnSeconds);
        }
        for (int source = 0; source < 8; ++source)
        {
            const bool cleared = source < 6 ? (region.harvested & (1u << source)) != 0
                                            : (region.defeated & (1u << (source - 6))) != 0;

            if (!cleared && (region.lootCollected & (std::uint32_t{15} << (source * 4))))
            {
                return reject();
            }
        }


        if (!loadedRegions.emplace(key, region).second)
        {
            return reject();
        }
    }

    auto checkpointState = loadedRegions.find(camp.chunk);

    if (checkpointState == loadedRegions.end() || !(in >> count) || count > 1000000)
    {
        return reject();
    }

    const std::uint64_t expected = candidateLife.id - (candidateHealth > 0 ? 1 : 0);

    if (magic == "ASHEN_WORLD_V12" ? count != 0 : count != expected)
    {
        return reject();
    }

    for (size_t i = 0; i < count; ++i)
    {
        Memory memory;
        int nature = 0;
        int emotion = 0;

        if (!ReadLife(in, memory.life) || !ReadLocation(in, memory.home) ||
            !(in >> nature >> emotion >> memory.bond >> memory.lastGiftLife >> memory.lastTalkLife) ||
            memory.life.id > expected || nature < 0 || nature > 3 || emotion < 0 || emotion > 2 ||
            memory.bond < 0 || memory.lastGiftLife > candidateLife.id ||
            memory.lastTalkLife > candidateLife.id)
        {
            return reject();
        }

        memory.nature = static_cast<Nature>(nature);

        if (!loadedMemories.emplace(memory.life.id, memory).second)
        {
            return reject();
        }
    }

    Progression candidateGrowth;

    if (magic != "ASHEN_WORLD_V1")
    {
        std::string marker;

        if (!(in >> marker >> candidateGrowth.level >> candidateGrowth.experience >> candidateGrowth.weapon >>
              candidateGrowth.magnetSeconds >> candidateGrowth.lessons >> candidateGrowth.itemsSeen) ||
            marker != "GROWTH" || candidateGrowth.level < 1 || candidateGrowth.level > MaxLevel ||
            candidateGrowth.experience < 0 ||
            candidateGrowth.experience >= 35 + (candidateGrowth.level - 1) * 15 ||
            (candidateGrowth.level == MaxLevel && candidateGrowth.experience != 0) ||
            candidateGrowth.weapon < 0 || candidateGrowth.weapon > MaxWeapon ||
            !std::isfinite(candidateGrowth.magnetSeconds) || candidateGrowth.magnetSeconds < 0 ||
            candidateGrowth.magnetSeconds > 60 || candidateGrowth.lessons > 7 ||
            candidateGrowth.itemsSeen > 15)
        {
            return reject();
        }
    }

    WorldSociety loadedSociety;
    if (magic == "ASHEN_WORLD_V3" || magic == "ASHEN_WORLD_V4" || magic == "ASHEN_WORLD_V5" ||
        (magic == "ASHEN_WORLD_V6" ||
         (magic == "ASHEN_WORLD_V7" ||
          (magic == "ASHEN_WORLD_V8" ||
           (magic == "ASHEN_WORLD_V9" ||
            (magic == "ASHEN_WORLD_V10" || (magic == "ASHEN_WORLD_V11" || magic == "ASHEN_WORLD_V12")))))))
    {
        if (!loadedSociety.Read(in, candidateLife.id))
        {
            return reject();
        }
        const auto legacyResidents = static_cast<std::size_t>(
            std::count_if(loadedSociety.citizens.begin(), loadedSociety.citizens.end(),
                          [](const auto& pair) { return pair.second.originLife != 0; }));
        const auto expectedResidents = loadedSociety.StoredFounders() +
                                       (magic == "ASHEN_WORLD_V12" ? legacyResidents : loadedMemories.size());
        if (loadedSociety.citizens.size() != expectedResidents)
        {
            return reject();
        }
        for (const auto& pair : loadedMemories)
        {
            const auto* citizen = loadedSociety.Find(18 + pair.first);
            if (!citizen || citizen->originLife != pair.first ||
                (!loadedSociety.ExpandedWorld() && !(citizen->village == pair.second.home.chunk)))
            {
                return reject();
            }
        }
    }

    ChapterTwo candidateChapter;
    if ((magic == "ASHEN_WORLD_V5" ||
         (magic == "ASHEN_WORLD_V6" ||
          (magic == "ASHEN_WORLD_V7" ||
           (magic == "ASHEN_WORLD_V8" ||
            (magic == "ASHEN_WORLD_V9" || (magic == "ASHEN_WORLD_V10" ||
                                           (magic == "ASHEN_WORLD_V11" || magic == "ASHEN_WORLD_V12"))))))) &&
        !candidateChapter.Read(in))
    {
        return reject();
    }
    if (candidateHealth > 100 + (candidateGrowth.level - 1) * 12 + (candidateChapter.Complete() ? 20 : 0))
    {
        return reject();
    }
    const auto stage = candidateChapter.CurrentStage();
    if (stage != ChapterTwo::Stage::Tutorial &&
        ((candidateGrowth.lessons & 7u) != 7u || candidateGrowth.itemsSeen != 15u))
    {
        return reject();
    }
    if (stage > ChapterTwo::Stage::PilgrimRoad)
    {
        const auto road = loadedRegions.find(ChapterTwo::Road().chunk);
        if (road == loadedRegions.end())
        {
            return reject();
        }
    }
    if (candidateChapter.Complete())
    {
        const auto tower = loadedRegions.find(ChapterTwo::Altar().chunk);
        if (tower == loadedRegions.end())
        {
            return reject();
        }
    }
    Inventory candidateInventory;
    if ((magic == "ASHEN_WORLD_V7" ||
         (magic == "ASHEN_WORLD_V8" ||
          (magic == "ASHEN_WORLD_V9" ||
           (magic == "ASHEN_WORLD_V10" || (magic == "ASHEN_WORLD_V11" || magic == "ASHEN_WORLD_V12"))))) &&
        !candidateInventory.Read(in))
    {
        return reject();
    }
    Waypoints candidateWaypoints;
    if ((magic == "ASHEN_WORLD_V8" ||
         (magic == "ASHEN_WORLD_V9" ||
          (magic == "ASHEN_WORLD_V10" || (magic == "ASHEN_WORLD_V11" || magic == "ASHEN_WORLD_V12")))) &&
        !candidateWaypoints.Read(in))
    {
        return reject();
    }
    if ((magic == "ASHEN_WORLD_V9" ||
         (magic == "ASHEN_WORLD_V10" || (magic == "ASHEN_WORLD_V11" || magic == "ASHEN_WORLD_V12"))) &&
        !loadedSociety.ReadEquipment(in))
    {
        return reject();
    }
    MapExploration candidateExploration;
    if ((magic == "ASHEN_WORLD_V10" || (magic == "ASHEN_WORLD_V11" || magic == "ASHEN_WORLD_V12")) &&
        !candidateExploration.Read(in))
    {
        return reject();
    }
    TownBosses candidateBosses;
    if ((magic == "ASHEN_WORLD_V11" || magic == "ASHEN_WORLD_V12") && !candidateBosses.Read(in))
    {
        return reject();
    }
    std::uint64_t candidateDeaths = candidateLife.id - 1 + (candidateHealth > 0 ? 0 : 1);
    if (magic == "ASHEN_WORLD_V12")
    {
        std::string marker;
        if (!(in >> marker >> candidateDeaths) || marker != "RESPAWN_V1" || candidateDeaths > MaximumDeaths)
        {
            return reject();
        }
    }
    std::string end;

    if (!(in >> end) || end != "END")
    {
        return reject();
    }

    in >> std::ws;

    if (!in.eof())
    {
        return reject();
    }

    if (!fromDatabase)
    {
        const std::wstring backup = savePath + L".pre-world-v7.bak";
        if (!CopyFileW(savePath.c_str(), backup.c_str(), TRUE) && GetLastError() != ERROR_FILE_EXISTS)
        {
            return reject();
        }
    }
    const int oldSpacing =
        (magic == "ASHEN_WORLD_V10" || (magic == "ASHEN_WORLD_V11" || magic == "ASHEN_WORLD_V12")) ? 0
        : magic == "ASHEN_WORLD_V5"                                                                ? 8
                                                                                                   : 5;
    if (oldSpacing)
    {
        if (fromDatabase && !regionDatabase.Backup(savePath + L".pre-atlas-v10.sqlite3"))
        {
            RenderProfiler::Event("atlas_migration_backup_failed", regionDatabase.Error());
            return reject();
        }
        // Relocate authored town districts as a snapshot; destination records are replaced by town state.
        auto relocated = loadedRegions;
        for (const auto& pair : loadedRegions)
        {
            const auto key = WorldAtlas::Migrate(pair.first, oldSpacing);
            if (!(key == pair.first))
            {
                relocated.erase(pair.first);
            }
        }
        for (const auto& pair : loadedRegions)
        {
            const auto key = WorldAtlas::Migrate(pair.first, oldSpacing);
            if (!(key == pair.first))
            {
                relocated[key] = pair.second;
            }
        }
        loadedRegions = std::move(relocated);
        current.chunk = WorldAtlas::Migrate(current.chunk, oldSpacing);
        camp.chunk = WorldAtlas::Migrate(camp.chunk, oldSpacing);
        for (auto& pair : loadedMemories)
        {
            pair.second.home.chunk = WorldAtlas::Migrate(pair.second.home.chunk, oldSpacing);
        }
        if (!WorldAtlas::Traversable(current.chunk))
        {
            current = {TownWorld::Towns()[TownWorld::StartingTown].center, {384, 656}};
        }
        RenderProfiler::Event("world_layout_migrated",
                              "atlas_towns=12 old_spacing=" + std::to_string(oldSpacing));
    }

    // Take a consistent SQLite backup once before committing the new inventory-bearing core format.
    if (fromDatabase &&
        (magic != "ASHEN_WORLD_V7" &&
         (magic != "ASHEN_WORLD_V8" &&
          (magic != "ASHEN_WORLD_V9" &&
           (magic != "ASHEN_WORLD_V10" && (magic != "ASHEN_WORLD_V11" && magic != "ASHEN_WORLD_V12"))))) &&
        !regionDatabase.Backup(savePath + L".pre-inventory-v7.sqlite3"))
    {
        RenderProfiler::Event("inventory_migration_backup_failed", regionDatabase.Error());
        return reject();
    }
    if (fromDatabase &&
        (magic != "ASHEN_WORLD_V8" &&
         (magic != "ASHEN_WORLD_V9" &&
          (magic != "ASHEN_WORLD_V10" && (magic != "ASHEN_WORLD_V11" && magic != "ASHEN_WORLD_V12")))) &&
        !regionDatabase.Backup(savePath + L".pre-waypoints-v8.sqlite3"))
    {
        RenderProfiler::Event("waypoint_migration_backup_failed", regionDatabase.Error());
        return reject();
    }
    if (fromDatabase &&
        (magic != "ASHEN_WORLD_V9" &&
         (magic != "ASHEN_WORLD_V10" && (magic != "ASHEN_WORLD_V11" && magic != "ASHEN_WORLD_V12"))) &&
        !regionDatabase.Backup(savePath + L".pre-equipment-v9.sqlite3"))
    {
        RenderProfiler::Event("equipment_migration_backup_failed", regionDatabase.Error());
        return reject();
    }
    if (fromDatabase && data.find("INVENTORY_V3 ") == std::string::npos &&
        data.find("INVENTORY_V4 ") == std::string::npos &&
        !regionDatabase.Backup(savePath + L".pre-appearance-v3.sqlite3"))
    {
        RenderProfiler::Event("appearance_migration_backup_failed", regionDatabase.Error());
        return reject();
    }
    if (fromDatabase && data.find("INVENTORY_V4 ") == std::string::npos &&
        !regionDatabase.Backup(savePath + L".pre-wardrobe-v4.sqlite3"))
    {
        RenderProfiler::Event("wardrobe_migration_backup_failed", regionDatabase.Error());
        return reject();
    }
    const auto inventoryAt = data.find("INVENTORY_V4 ");
    unsigned storedItemCount = 0, storedWeapon = 0;
    if (inventoryAt != std::string::npos)
    {
        std::istringstream inventoryHeader(data.substr(inventoryAt));
        std::string inventoryMarker;
        inventoryHeader >> inventoryMarker >> storedWeapon >> storedItemCount;
    }
    if (fromDatabase && storedItemCount < static_cast<unsigned>(ItemId::MadokaGloves) + 1 &&
        !regionDatabase.Backup(savePath + L".pre-madoka-outfit.sqlite3"))
    {
        RenderProfiler::Event("madoka_outfit_backup_failed", regionDatabase.Error());
        return reject();
    }
    if (fromDatabase && (magic != "ASHEN_WORLD_V11" && magic != "ASHEN_WORLD_V12") &&
        !regionDatabase.Backup(savePath + L".pre-town-bosses-v11.sqlite3"))
    {
        RenderProfiler::Event("town_boss_backup_failed", regionDatabase.Error());
        return reject();
    }
    if (magic != "ASHEN_WORLD_V12")
    {
        const bool backup =
            fromDatabase ? regionDatabase.Backup(savePath + L".pre-respawn-v12.sqlite3")
                         : CopyFileW(savePath.c_str(), (savePath + L".pre-respawn-v12.bak").c_str(), TRUE) ||
                               GetLastError() == ERROR_FILE_EXISTS;
        if (!backup)
        {
            RenderProfiler::Event("respawn_migration_backup_failed", regionDatabase.Error());
            return reject();
        }
    }
    pendingAtlasMigration = oldSpacing;
    bosses = std::move(candidateBosses);
    exploration = std::move(candidateExploration);
    waypoints = candidateWaypoints;
    inventory = candidateInventory;
    society = std::move(loadedSociety);
    chapter = candidateChapter;
    // Commit only a completely validated snapshot. Invalid files are never silently overwritten.
    growth = candidateGrowth;
    seed = candidateSeed;
    health = candidateHealth;
    supplies = candidateSupplies;
    life = candidateLife;
    deathCount = candidateDeaths;
    origin = current.chunk;
    hero->position = current.local;
    checkpoint = {TownWorld::Towns()[TownWorld::StartingTown].center, {384, 656}};
    regions = std::move(loadedRegions);
    memories.clear(); // Legacy memories were validated, then retired. Existing citizens are preserved.
    return true;
}

bool Ashen::Game::Save()
{
    const auto saveStarted = std::chrono::steady_clock::now();
    saveTimer = 0;

    if (!writable || regionReadFailed || savePath.empty() || !hero)
    {
        storageHealthy = false;
        return false;
    }

    std::ostringstream out;
    out << std::setprecision(9) << "ASHEN_WORLD_V12 " << seed << ' ' << health << ' ' << supplies << '\n';
    WriteLife(out, life);
    WriteLocation(out, Absolute(hero->position));
    WriteLocation(out, checkpoint);
    if (!RegionAt(checkpoint.chunk) || !RegionAt(ChapterTwo::Road().chunk) ||
        !RegionAt(ChapterTwo::Altar().chunk))
    {
        storageHealthy = false;
        return false;
    }
    std::map<ChunkKey, Region> snapshotRegions;
    for (const auto& pair : regions)
    {
        if (chunks.count(pair.first) || pair.first == checkpoint.chunk ||
            pair.first == ChapterTwo::Road().chunk || pair.first == ChapterTwo::Altar().chunk ||
            pair.first == ChunkKey{})
        {
            snapshotRegions.insert(pair);
        }
    }
    out << snapshotRegions.size() << '\n';

    for (const auto& pair : snapshotRegions)
    {
        const Region& region = pair.second;
        out << pair.first.x << ' ' << pair.first.y << ' ' << 0 << ' ' << region.harvested << ' '
            << region.defeated << ' ' << region.aid << ' ' << region.lastGiftLife << ' '
            << region.lastTalkLife << ' ' << region.layoutVersion << ' ' << region.lootCollected << ' '
            << region.enemyLoot[0].x << ' ' << region.enemyLoot[0].y << ' ' << region.enemyLoot[1].x << ' '
            << region.enemyLoot[1].y << ' ' << region.enemyRespawn[0] << ' ' << region.enemyRespawn[1]
            << '\n';
    }

    out << 0 << '\n'; // Reserved legacy memory-count slot. No inheritance records are written.

    out << "GROWTH " << growth.level << ' ' << growth.experience << ' ' << growth.weapon << ' '
        << growth.magnetSeconds << ' ' << growth.lessons << ' ' << growth.itemsSeen << '\n';
    society.Write(out);
    chapter.Write(out);
    inventory.Write(out);
    waypoints.Write(out);
    society.WriteEquipment(out);
    exploration.Write(out);
    bosses.Write(out);
    out << "RESPAWN_V1 " << deathCount << '\n';
    out << "END\n";
    const std::string data = out.str();
    RenderProfiler::Event("map_exploration_save", "chunks=" + std::to_string(exploration.Chunks()) +
                                                      " revision=" + std::to_string(exploration.Revision()) +
                                                      " portals=" + std::to_string(waypoints.ActiveMask()));

    if (data.size() > 64 * 1024 * 1024)
    {
        storageHealthy = false;
        return false;
    }

    const bool success =
        regionDatabase.IsOpen() &&
        regionDatabase.Commit(data, regions, society.simulationSeconds, pendingAtlasMigration);
    if (success)
    {
        pendingAtlasMigration = 0;
        TrimRegions();
    }

    storageHealthy = success;

    if (success)
    {
        dirty = false;
    }

    RenderProfiler::Event(
        "world_save", success ? "success" : "failed", data.size(),
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - saveStarted).count());
    return success;
}

void Ashen::Game::CloseStorage()
{
    regionDatabase.Close();
    if (profileLock)
    {
        CloseHandle(static_cast<HANDLE>(profileLock));
        profileLock = nullptr;
    }
}
