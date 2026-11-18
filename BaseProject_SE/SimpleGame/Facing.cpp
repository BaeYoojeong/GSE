#include "Facing.h"
#include <cmath>

namespace Ashen::Facing
{
    namespace
    {
        unsigned Index(int facing)
        {
            constexpr int count = static_cast<int>(Count);
            return static_cast<unsigned>((facing % count + count) % count);
        }
    } // namespace

    Vec2 Screen(int facing)
    {
        static constexpr Vec2 directions[] = {{-1, 0},  {0, -1}, {1, 0},  {0, 1},
                                              {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
        return directions[Index(facing)];
    }

    Vec2 Forward(int facing)
    {
        const Vec2 direction = ScreenToGround(Screen(facing));
        const float length = std::hypot(direction.x, direction.y);
        return {direction.x / length, direction.y / length};
    }

    Vec2 Ground(float localX, float localForward, int facing)
    {
        const Vec2 forward = Forward(facing);
        return {forward.y * localX + forward.x * localForward,
                -forward.x * localX + forward.y * localForward};
    }

    int FromWorld(Vec2 direction, int previous)
    {
        if (!std::isfinite(direction.x) || !std::isfinite(direction.y) ||
            direction.x * direction.x + direction.y * direction.y < .000001f)
        {
            return static_cast<int>(Index(previous));
        }
        const Vec2 screen = {CameraCos * direction.x - CameraSin * direction.y,
                             CameraDepth * (CameraSin * direction.x + CameraCos * direction.y)};
        constexpr float octant = .7853981633974483f;
        const int sector = static_cast<int>(std::lround(std::atan2(screen.y, screen.x) / octant));
        static constexpr int bySector[] = {Right, DownRight, Down, DownLeft, Left, UpLeft, Up, UpRight};
        return bySector[(sector + 8) % 8];
    }

    float Yaw(int facing)
    {
        const Vec2 forward = Forward(facing);
        return std::atan2(forward.x, -forward.y);
    }
} // namespace Ashen::Facing
