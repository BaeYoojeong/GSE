#pragma once

#include "TownWorld.h"
#include <array>
#include <iosfwd>
#include <string>

namespace Ashen
{
    class Game;
    class WorldActor;

    enum class BossForm : unsigned
    {
        StarLion,
        RoseQueen,
        TideSerpent,
        ForestStag,
        SanctuaryGuardian,
        AmethystGolem,
        MeadowGryphon,
        FrostMoth,
        LunarTurtle,
        SunScorpion,
        WindOwl,
        DawnDragon
    };

    enum class BossPattern : unsigned
    {
        Pulse,
        Starfall,
        Cross,
        PetalRing,
        ParallelWaves,
        RootLine,
        CrystalGrid,
        LightningFork,
        FrostGarden,
        MoonRing,
        SandBursts,
        WindSpokes,
        DawnFan,
        CometLine,
        LionRush,
        ThornCarousel,
        TidalRush,
        AntlerCharge,
        AstralWarp,
        SeismicMarch,
        SkyDive,
        BlizzardOrbit,
        MoonShellRoll,
        BurrowAmbush,
        GaleStrafe,
        DawnBreath,
        TailScythe,
        Count
    };

    struct TownBossDefinition
    {
        unsigned town = 0;
        ChunkKey arena;
        std::wstring regionName, bossName;
        bool available = false;
        std::wstring mapName, phaseName;
        BossForm form = BossForm::SanctuaryGuardian;
        std::array<BossPattern, 3> patterns = {BossPattern::Pulse, BossPattern::Starfall, BossPattern::Cross};
        std::array<float, 3> body = {.90f, .90f, .96f}, trim = {.88f, .67f, .32f}, magic = {.37f, .86f, .96f};
        float strength = 1;
        int coins = 150, experience = 150;
        unsigned decorationA = 0, decorationB = 3;
        float hitRadius = 52;
    };

    namespace TownBossWorld
    {
        constexpr unsigned Sanctuary = 4;
        constexpr float ArenaRadius = 300;
        const std::array<TownBossDefinition, TownWorld::Count>& Regions();
        bool Available(unsigned town);
        bool Reserved(ChunkKey chunk);
        const TownBossDefinition* At(ChunkKey chunk);
        bool MonsterExclusion(ChunkKey chunk);
        Location Center(unsigned town);
        Location Entrance(unsigned town);
    } // namespace TownBossWorld

    class TownBosses
    {
      public:
        bool Defeated(unsigned town) const;

        bool Active(unsigned town) const
        {
            return town < TownWorld::Count && activeTown == static_cast<int>(town);
        }

        int ActiveTown() const
        {
            return activeTown;
        }

        float MaximumHealth() const
        {
            return maximumHealth;
        }

        std::uint32_t DefeatedMask() const
        {
            return defeated;
        }

        const WorldActor* Boss(const Game& game) const;
        std::wstring Direction(const Game& game) const;
        void Spawn(Game& game, ChunkKey chunk, ActorId parent);
        bool Start(Game& game, unsigned town);
        void Update(Game& game);
        void ResetBattle(Game& game, const char* reason);
        void Damage(Game& game, WorldActor& boss, float amount);
        bool Read(std::istream& in);
        void Write(std::ostream& out) const;

      private:
        std::uint32_t defeated = 0;
        int activeTown = -1;
        float maximumHealth = 900;
    };
} // namespace Ashen
