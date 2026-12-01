#pragma once

#include "WorldActors.h"
#include "TownBossPatterns.h"
#include "TownBossAnimation.h"
#include "TownBossSequence.h"

namespace Ashen
{
    class TownBossGateActor final : public InteractiveActor
    {
      public:
        explicit TownBossGateActor(Game& game);
        bool Interact() override;
        std::wstring InteractionPrompt() const override;
    };

    class TownBossActor final : public WorldActor
    {
      public:
        explicit TownBossActor(Game& game);

        const std::vector<TownBossStrike>& Strikes() const
        {
            return strikes;
        }

        float WindupDuration() const
        {
            return windupDuration;
        }

        bool Enraged() const;

        const TownBossAnimation& Animation() const
        {
            return animation;
        }

        void BeginDefeat();

        bool Targetable() const
        {
            return health > 0 && (!executing || travel.targetable);
        }

        bool Executing() const
        {
            return executing;
        }

        bool Traveling() const
        {
            return executing && travel.traveling;
        }

        bool Rolling() const
        {
            return executing && travel.rolling;
        }

        float VisualHeight() const
        {
            return travel.height;
        }

        float VisualOpacity() const
        {
            return travel.opacity;
        }

        float ExecutionTime() const
        {
            return executionTime;
        }

        const wchar_t* ActionState() const;

        BossPattern Pattern() const
        {
            return attacks == 0 && slot >= 0 && static_cast<unsigned>(slot) < TownWorld::Count
                       ? TownBossWorld::Regions()[static_cast<unsigned>(slot)].patterns[0]
                       : pattern;
        }

      protected:
        void OnUpdate(float seconds) override;

      private:
        void UpdateCombat(float seconds);
        void UpdatePreviews(float time);
        void AdvanceExecution(float seconds);
        void ApplyHit(float power, const char* type);
        TownBossPlan plan;
        TownBossSequence::Sample travel;
        bool executing = false;
        float executionTime = -1;
        std::uint32_t pulsesDone = 0, contactHits = 0;
        TownBossAnimation animation;
        std::vector<TownBossStrike> strikes;
        unsigned attacks = 0;
        BossPattern pattern = BossPattern::Pulse;
        bool attackPhase2 = false;
        float windupDuration = 1;
    };
} // namespace Ashen
