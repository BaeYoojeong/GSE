#pragma once
#include "WorldTypes.h"
#include "ItemCatalog.h"
#include <array>
#include <vector>

namespace Ashen::WandAnimation
{
    constexpr float Duration = .36f;
    constexpr float ReleaseTime = .14f;
    constexpr unsigned FrameCount = 9;

    struct Point
    {
        float x, y, z;
    };

    struct Pose
    {
        Point shoulder, elbow, hand, axis;
    };

    struct Face
    {
        std::array<Point, 4> points;
        std::array<float, 4> color;
        float emission = 1;
    };

    unsigned Frame(float remaining);
    Pose Sample(unsigned walkFrame, unsigned castFrame, bool dead = false);
    Point Tip(const Pose& pose);
    Vec2 Ground(Point point, int facing);
    float UpperAngle(unsigned frame);
    float ForearmAngle(unsigned frame);
    std::vector<Face> Geometry(ItemId weapon, const Pose& pose, unsigned gloveTier = 0);
} // namespace Ashen::WandAnimation
