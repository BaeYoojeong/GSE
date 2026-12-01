#include "TownBossAnimation.h"
#include "Facing.h"
#include <algorithm>
#include <cmath>

namespace Ashen
{
    void TownBossAnimation::Advance(float seconds, int facing, bool enraged, float windup,
                                    float windupDuration, float impactRemaining, bool defeated)
    {
        if (!std::isfinite(seconds) || seconds <= 0)
        {
            return;
        }
        // A whole number of 2*pi cycles avoids an animation seam after long sessions.
        pose.time = std::fmod(pose.time + seconds, 6.283185307f * 512);
        const float angle = std::remainder(Facing::Yaw(facing) - pose.yaw, 6.283185307f);
        pose.yaw = std::remainder(pose.yaw + angle * (1 - std::exp(-seconds * 8)), 6.283185307f);
        const float target = !defeated && windup > 0
                                 ? (std::clamp)(1 - windup / (std::max)(windupDuration, .01f), 0.f, 1.f)
                                 : 0.f;
        pose.charge +=
            (target - pose.charge) * (1 - std::exp(-seconds * (target > pose.charge ? 16.f : 11.f)));
        pose.strike = (std::clamp)(impactRemaining / .4f, 0.f, 1.f);
        if (enraged && !defeated)
        {
            pose.phase = 1 - (1 - pose.phase) * std::exp(-seconds * 3.8f);
            if (pose.phase > .999f)
            {
                pose.phase = 1;
            }
        }
        pose.transition = std::sin(pose.phase * 3.14159265f);
        if (defeated)
        {
            pose.defeat = (std::min)(1.f, pose.defeat + seconds / DefeatSeconds);
        }
    }

    int TownBossAnimation::MeshFacing() const
    {
        return Facing::FromWorld({std::sin(pose.yaw), -std::cos(pose.yaw)});
    }

    float TownBossAnimation::YawOffset() const
    {
        return std::remainder(pose.yaw - Facing::Yaw(MeshFacing()), 6.283185307f);
    }
} // namespace Ashen
