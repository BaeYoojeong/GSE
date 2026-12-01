#pragma once

#include "SceneGraph.h"
#include "WorldActor.h"
#include "WorldSociety.h"
#include "WorldMonitor.h"
#include "ChapterTwo.h"
#include "RegionDatabase.h"
#include "PlanetWorld.h"
#include "FarSimulation.h"
#include "Inventory.h"
#include "Waypoints.h"
#include "MapExploration.h"
#include "CombatEffects.h"
#include "Stamina.h"
#include "TownBosses.h"
#include <memory>
#include <map>
#include <set>
#include <string>

namespace Ashen
{
    class FarSimulation;
    class AcceptanceChecks;

    class Game
    {
      public:
        bool Initialize(std::uint64_t initialSeed = 0, bool newGame = false);
        static bool HasSavedGame();
        bool headless = false;
        std::unique_ptr<FarSimulation> farSimulation;

        std::wstring PlanetStatus() const
        {
            return PlanetWorld::Describe(Absolute(hero->position));
        }

        std::size_t CachedRegionCount() const
        {
            return regions.size();
        }

        std::uint64_t StoredRegionCount() const
        {
            return regionDatabase.StoredRegions();
        }

        enum class PauseSource : unsigned
        {
            Inventory = 1,
            Overlay = 2
        };
        void SetPaused(PauseSource source, bool paused);

        bool Paused() const
        {
            return pauseSources != 0;
        }

        void Update(float seconds);
        void BenchmarkTraverse(unsigned frame);
        void Interact();
        void Give();
        void Respawn();
        void ClearInput();
        bool Save();
        bool CombatTarget(const WorldActor& actor) const;
        void Trade(bool buy);
        std::uint64_t Shopkeeper(ActorId shop) const;
        bool BuyItem(ActorId shop, ItemId item);
        bool SellSupplies(ActorId shop);
        bool UseItem(ItemId item);
        bool UnequipArmor(ArmorSlot slot);
        bool UseAppearance(ItemId item);
        bool ClearAppearance(ArmorSlot slot);
        void GrantDebugGold();
        float DamageForWeapon(ItemId item) const;
        Inventory inventory;
        Stamina stamina;
        ActorId requestedShop = 0;
        ActorId tradingMerchant = 0;
        int requestedMap = -1;
        Waypoints waypoints;
        MapExploration exploration;

        bool MapVisible(const Location& location) const
        {
            return waypoints.Revealed(location.chunk) || exploration.Visible(location);
        }

        bool ActivateWaypoint(unsigned town);
        bool TravelToWaypoint(unsigned town);

        Location PlayerLocation() const
        {
            return hero ? Absolute(hero->position) : Location{};
        }

        Vec2 ScenePosition(const Location& location) const
        {
            return Relative(location);
        }

        bool ReceiveDamage(float damage, bool poison = false, float immunitySeconds = .65f);

        const CombatEffects& PlayerEffects() const
        {
            return playerEffects;
        }

        float healingCooldown = 0;
        void TogglePK();
        WorldSociety society;
        ChapterTwo chapter;
        TownBosses bosses;
        bool LevelOneComplete() const;
        bool pkEnabled = false;
        bool inputBlocked = false;
        bool Load(bool newGame = false);
        void Shutdown();
        void Notify(const std::wstring& text);

        const SceneGraph& Scene() const
        {
            return scene;
        }

        const WorldActor& Hero() const
        {
            return *hero;
        }

        WorldActor* Nearest() const;
        WorldActor* AimTarget() const;
        float MaxHealth() const;
        float ShotDamage() const;
        float ShotCooldown() const;
        float PickupRange() const;
        int ExperienceNeeded() const;
        std::wstring Lesson() const;
        static constexpr float AttackRange = 360;
        static constexpr float EnemyRespawnSeconds = 6;
        static constexpr float EnemyMaximumHealth = 72;
        static constexpr int MaxLevel = 30;
        static constexpr int MaxWeapon = 20;
        const Region* RegionAt(ChunkKey key) const;
        const Memory* MemoryAt(std::uint64_t id) const;

        Vec2 Camera() const
        {
            return camera;
        }

        bool Dead() const
        {
            return health <= 0;
        }

        bool StorageHealthy() const
        {
            return storageHealthy;
        }

        const std::wstring& StoragePath() const
        {
            return savePath;
        }

        std::uint64_t Hash(ChunkKey key, unsigned salt = 0) const;
        unsigned Biome(ChunkKey key) const;
        bool EnemySlotEnabled(ChunkKey key, int slot) const;
        std::wstring NatureName(Nature nature) const;
        std::wstring Description(const WorldActor& actor) const;

        std::wstring VillageDirection(int targetTown = -1) const;

        bool arrows[4] = {};
        bool attack = false;
        bool showAttackRange = false;
        bool sprint = false;
        float health = 100;
        float elapsed = 0;
        int supplies = 3;
        LifeRecord life; // Stable character identity and cumulative journey counters.
        static constexpr std::uint64_t MaximumDeaths = 1000000000;
        std::uint64_t deathCount = 0;
        Progression growth;
        std::map<std::uint64_t, Memory>
            memories; // Reserved compatibility container; never populated at runtime.
        std::wstring notice;
        std::wstring dialogue;
        ActorId conversation = 0;

      private:
        friend class FarSimulation;
        friend class AcceptanceChecks;
        friend class WorldActor;
        friend class WorldSociety;
        friend class ChapterTwo;
        friend class BellKeeperActor;
        friend class TownBosses;
        friend class TownBossActor;
        friend class WorldMonitor;
        friend class CitizenActor;
        friend class MarketStallActor;
        friend class HerbActor;
        friend class SettlerActor;
        friend class GraveActor;
        friend class PlayerActor;
        friend class EnemyActor;
        friend class HeirActor;
        friend class ProjectileActor;
        friend class MonsterCombat;
        friend class MonsterProjectileActor;
        friend class DropActor;
        void Stream();
        void BuildChunk(ChunkKey key, ActorId root);
        void SpawnSettlement(ChunkKey key, ActorId root);
        void DecorateChunk(ChunkKey key, ActorId root);
        WorldActor& Spawn(Kind kind, ChunkKey chunk, ActorId parent, Vec2 position, int slot = 0);

        void Die();
        void Attack();
        void AdvanceCasting(float seconds);
        void Defeat(WorldActor& enemy, bool playerReward = true);
        void UpdateEnemyRespawns(float seconds);
        void ClearProjectiles();
        void AddExperience(int amount);
        void SpawnLoot(ChunkKey key, int source);
        void CollectDrop(WorldActor& drop);
        Vec2 FarmingPosition(ChunkKey key, int slot) const;
        Vec2 EnemyPosition(ChunkKey key, int slot) const;
        bool Walkable(Vec2 point, float radius = 12) const;
        void Move(WorldActor& actor, Vec2 delta);
        bool ClearPath(Vec2 from, Vec2 to) const;
        Vec2 Relative(const Location& location) const;
        Location Absolute(Vec2 point) const;
        void Rebase();
        bool BeginConversation(WorldActor& target);
        void CloseDialogue();
        void CloseStorage();

        SceneGraph scene;
        WorldMonitor monitor;
        WorldActor* hero = nullptr;
        std::map<ChunkKey, ActorId> chunks;
        mutable std::map<ChunkKey, Region> regions;
        mutable RegionDatabase regionDatabase;
        void TrimRegions();
        std::vector<ActorId> solids;
        ChunkKey origin;
        Location checkpoint;
        Vec2 camera;
        std::uint64_t seed = 20260922;
        CombatEffects playerEffects;
        void AdvancePlayerEffects(float seconds);
        float attackTimer = 0;
        float immunity = 0;
        float saveTimer = 0;
        float noticeTimer = 0;
        bool storageHealthy = true;
        int pendingAtlasMigration = 0;
        mutable bool regionReadFailed = false;
        bool writable = true;
        bool initialized = false;
        bool deathHandled = false;
        unsigned pauseSources = 0;
        bool dirty = false;
        std::wstring savePath;
        void* profileLock = nullptr;
    };

} // namespace Ashen
