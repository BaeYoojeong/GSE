#pragma once

#include "WorldTypes.h"

namespace Ashen
{
    struct TownBossPose
    {
        float time = 0, yaw = 2.35619449f;
        float charge = 0, strike = 0, phase = 0, transition = 0, defeat = 0;
    };

    class TownBossAnimation
    {
      public:
        void Advance(float seconds, int facing, bool enraged, float windup, float windupDuration,
                     float impactRemaining, bool defeated);

        const TownBossPose& Pose() const
        {
            return pose;
        }

        int MeshFacing() const;
        float YawOffset() const;
        static constexpr float DefeatSeconds = .85f;

      private:
        TownBossPose pose;
    };
} // namespace Ashen
