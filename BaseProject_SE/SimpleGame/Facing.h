#pragma once

#include "WorldTypes.h"

namespace Ashen::Facing
{
    // Preserve existing cardinal IDs; add the diagonals after them.
    enum Direction : int
    {
        Left = 0,
        Up = 1,
        Right = 2,
        Down = 3,
        UpLeft = 4,
        UpRight = 5,
        DownLeft = 6,
        DownRight = 7
    };

    constexpr unsigned Count = 8;

    Vec2 Screen(int facing);
    Vec2 Forward(int facing);
    Vec2 Ground(float localX, float localForward, int facing);
    int FromWorld(Vec2 direction, int previous = Down);
    float Yaw(int facing);
} // namespace Ashen::Facing
