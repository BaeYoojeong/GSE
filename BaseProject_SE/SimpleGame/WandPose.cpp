#include "WandPose.h"
#include "Facing.h"
#include <algorithm>
#include <cmath>

namespace Ashen::WandAnimation
{
    namespace
    {
        Point Add(Point a, Point b, float t = 1)
        {
            return {a.x + b.x * t, a.y + b.y * t, a.z + b.z * t};
        }

        Point Cross(Point a, Point b)
        {
            return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
        }

        Point Unit(Point p)
        {
            const float n = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
            return n > .00001f ? Point{p.x / n, p.y / n, p.z / n} : Point{0, 0, 1};
        }

        void Rod(std::vector<Face>& faces, Point a, Point b, float radius, std::array<float, 4> color,
                 float emission = 1)
        {
            const Point axis = Unit(Add(b, a, -1));
            Point right = Unit(Cross(axis, std::fabs(axis.x) > .9f ? Point{0, 1, 0} : Point{1, 0, 0}));
            Point up = Unit(Cross(axis, right));
            std::array<Point, 8> p;
            for (unsigned i = 0; i < 8; ++i)
            {
                p[i] = Add(Add(i < 4 ? a : b, right, (i % 4 == 0 || i % 4 == 3) ? -radius : radius), up,
                           (i % 4 < 2) ? -radius : radius);
            }
            const unsigned indices[6][4] = {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4},
                                            {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}};
            for (const auto& side : indices)
            {
                faces.push_back({{p[side[0]], p[side[1]], p[side[2]], p[side[3]]}, color, emission});
            }
        }
    } // namespace

    unsigned Frame(float remaining)
    {
        if (!std::isfinite(remaining) || remaining <= 0)
        {
            return 0;
        }
        return 1u + (std::min)(FrameCount - 2,
                               static_cast<unsigned>((Duration - (std::min)(remaining, Duration)) / Duration *
                                                     static_cast<float>(FrameCount - 1)));
    }

    Pose Sample(unsigned walkFrame, unsigned castFrame, bool dead)
    {
        const float steps[] = {0, 5, 0, -5};
        const float step = dead ? 0 : steps[walkFrame % 4];
        const float bob = !dead && walkFrame % 2 ? 2.f : 0.f;
        Pose pose = {{-13, 0, 44 + bob},
                     {-17, step * .5f, 36 + bob},
                     {-18, step, 27 + bob},
                     {0, .12f + step * .035f, 1}};
        static const Pose casts[] = {{{-13, 0, 44}, {-17, 0, 36}, {-18, 0, 27}, {0, .12f, 1}},
                                     {{-13, 0, 44}, {-18, -4, 39}, {-20, -7, 36}, {0, -.35f, 1}},
                                     {{-13, 0, 44}, {-18, -7, 42}, {-20, -10, 48}, {0, -.8f, .8f}},
                                     {{-13, 0, 44}, {-18, -5, 44}, {-19, -6, 51}, {0, -.55f, 1}},
                                     {{-13, 0, 44}, {-17, 9, 40}, {-18, 19, 42}, {0, 1, .18f}},
                                     {{-13, 0, 44}, {-17, 12, 35}, {-18, 24, 34}, {0, 1, -.20f}},
                                     {{-13, 0, 44}, {-17, 7, 34}, {-18, 14, 29}, {0, .72f, .65f}},
                                     {{-13, 0, 44}, {-17, 3, 35}, {-18, 5, 27}, {0, .32f, .95f}},
                                     {{-13, 0, 44}, {-17, 0, 36}, {-18, 0, 27}, {0, .12f, 1}}};
        if (!dead && castFrame > 0)
        {
            pose = casts[(std::min)(castFrame, FrameCount - 1)];
            pose.shoulder.z += bob;
            pose.elbow.z += bob;
            pose.hand.z += bob;
            const float recover =
                castFrame >= 6 ? (std::min)(1.f, static_cast<float>(castFrame - 5) / 3) : 0.f;
            pose.elbow.y += step * .5f * recover;
            pose.hand.y += step * recover;
            pose.axis.y += step * .035f * recover;
        }
        pose.axis = Unit(pose.axis);
        return pose;
    }

    Point Tip(const Pose& pose)
    {
        return Add(pose.hand, pose.axis, 46);
    }

    Vec2 Ground(Point point, int facing)
    {
        return Facing::Ground(point.x, point.y, facing);
    }

    float UpperAngle(unsigned frame)
    {
        const float angles[] = {0, -.35f, -.8f, -.6f, 1.1f, 1.f, .6f, .2f, 0};
        return angles[(std::min)(frame, FrameCount - 1)];
    }

    float ForearmAngle(unsigned frame)
    {
        const float angles[] = {0, .2f, .65f, .9f, .25f, .1f, 0, 0, 0};
        return angles[(std::min)(frame, FrameCount - 1)];
    }

    std::vector<Face> Geometry(ItemId weapon, const Pose& pose, unsigned gloveTier)
    {
        std::vector<Face> faces;
        const auto* item = FindItem(weapon);
        if (!item || item->category != ItemCategory::Weapon)
        {
            return faces;
        }
        const std::array<float, 4> shaft = weapon == ItemId::TravelerStaff
                                               ? std::array<float, 4>{.96f, .75f, .85f, 1}
                                               : std::array<float, 4>{.88f, .84f, .98f, 1};
        const std::array<float, 4> gem =
            weapon == ItemId::EmberStaff   ? std::array<float, 4>{.96f, .43f, .18f, 1}
            : weapon == ItemId::SteelStaff ? std::array<float, 4>{.35f, .87f, .91f, 1}
            : weapon == ItemId::IronStaff  ? std::array<float, 4>{.56f, .55f, .95f, 1}
                                           : std::array<float, 4>{.99f, .60f, .84f, 1};
        const float emission = weapon == ItemId::EmberStaff ? 3.2f : 2.2f;
        const auto along = [&](float length) { return Add(pose.hand, pose.axis, length); };
        Rod(faces, along(-14), along(34), 2, shaft);
        Rod(faces, along(29), along(33), 3, {.98f, .64f, .25f, 1});
        Rod(faces, along(34), along(43), 4, gem, emission);
        Rod(faces, along(42), along(46), 2, gem, emission);
        // A stepped star crown turns with the same held-hand pose; its tip stays at the launch socket.
        const Point right =
            Unit(Cross(pose.axis, std::fabs(pose.axis.x) > .9f ? Point{0, 1, 0} : Point{1, 0, 0}));
        Rod(faces, Add(along(39), right, -8), Add(along(39), right, 8), 1.5f, gem, emission);
        Rod(faces, Add(along(30), right, -5), Add(along(26), right, -9), 1.3f, {.96f, .49f, .73f, 1});
        Rod(faces, Add(along(30), right, 5), Add(along(25), right, 9), 1.3f, {.96f, .49f, .73f, 1});
        if (gloveTier)
        {
            Rod(faces, along(-4), along(3), 4,
                gloveTier == 2 ? std::array<float, 4>{.74f, .69f, .94f, 1}
                               : std::array<float, 4>{.94f, .72f, .84f, 1});
        }
        return faces;
    }
} // namespace Ashen::WandAnimation
