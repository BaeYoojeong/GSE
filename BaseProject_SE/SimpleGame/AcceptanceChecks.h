#pragma once
#include <filesystem>
#include <functional>

namespace Ashen
{
    class Game;

    class AcceptanceChecks
    {
      public:
        // Explicit opt-in; refuses an existing directory and never opens the normal game profile.
        static int Run(const std::filesystem::path& directory, bool wardrobeOnly = false, bool openingOnly = false);

      private:
        static void AudioData(const std::function<void(bool, const char*)>& require);
        static void Opening(const std::filesystem::path& directory,
                            const std::function<void(bool, const char*)>& require);
        static void SocietyDynamics(const std::function<void(bool, const char*)>& require);
        static void TitleFlow(const std::filesystem::path& directory,
                              const std::function<void(bool, const char*)>& require);
        static void WandCasting(const std::function<void(bool, const char*)>& require);
        static void FacingDirections(const std::function<void(bool, const char*)>& require);
        static void MenuPause(const std::function<void(bool, const char*)>& require);
        static void FrameOptimization(const std::function<void(bool, const char*)>& require);
        static void ItemSections(const std::function<void(bool, const char*)>& require);
        static void Wardrobe(const std::function<void(bool, const char*)>& require);
        static void Equipment(const std::function<void(bool, const char*)>& require);
        static void CombatStatus(const std::function<void(bool, const char*)>& require);
        static void HuntingCombat(const std::function<void(bool, const char*)>& require);
        static void BossPresentation(const std::function<void(bool, const char*)>& require);
        static void RespawnRules(Game& game, const std::function<void(bool, const char*)>& require);
        static void BossMovement(const std::function<void(bool, const char*)>& require);
        static void TownBoss(Game& game, const std::function<void(bool, const char*)>& require);
        static void OpenWorld(Game& game, const std::function<void(bool, const char*)>& require);
        static void MapAndWaypoints(Game& game, const std::function<void(bool, const char*)>& require);
        static void InventoryAndMarkets(Game& game, const std::function<void(bool, const char*)>& require);
    };
} // namespace Ashen
