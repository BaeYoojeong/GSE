#include "RegionalMonsterGeometry.h"
#include "MonsterArchetypes.h"
#include "Facing.h"
#include <algorithm>
#include <array>

namespace Ashen::RegionalMonsterGeometry
{
    namespace
    {
        struct Point
        {
            float x, y, z;
        };

        struct Color
        {
            float r, g, b;
        };

        struct Face
        {
            std::array<Point, 4> points;
            Color color;
            float emission, depth;
        };

        class Mesh
        {
          public:
            explicit Mesh(int facing) : forward(Facing::Forward(facing)), right{forward.y, -forward.x}
            {
            }

            void Box(Point lo, Point hi, Color color, float emission = 1)
            {
                Add({{{lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, lo.y, hi.z}, {lo.x, lo.y, hi.z}}}, color,
                    .73f, emission);
                Add({{{lo.x, hi.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}}}, color,
                    .92f, emission);
                Add({{{lo.x, lo.y, lo.z}, {lo.x, hi.y, lo.z}, {lo.x, hi.y, hi.z}, {lo.x, lo.y, hi.z}}}, color,
                    .8f, emission);
                Add({{{hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z}, {hi.x, lo.y, hi.z}}}, color,
                    .87f, emission);
                Add({{{lo.x, lo.y, hi.z}, {hi.x, lo.y, hi.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}}}, color,
                    1.04f, emission);
                Add({{{lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {lo.x, hi.y, lo.z}}}, color,
                    .62f, emission);
            }

            void Finish(std::vector<MeshCache::Vertex>& out)
            {
                std::stable_sort(faces.begin(), faces.end(),
                                 [](const Face& a, const Face& b) { return a.depth < b.depth; });
                for (const auto& face : faces)
                {
                    for (const auto index : {0, 1, 2, 0, 2, 3})
                    {
                        const auto& p = face.points[index];
                        out.push_back({CameraCos * p.x - CameraSin * p.y,
                                       CameraDepth * (CameraSin * p.x + CameraCos * p.y) - p.z, face.color.r,
                                       face.color.g, face.color.b, 1, 0, 0, face.emission});
                    }
                }
            }

          private:
            Vec2 forward, right;
            std::vector<Face> faces;

            void Add(std::array<Point, 4> points, Color c, float light, float emission)
            {
                float depth = 0;
                for (auto& p : points)
                {
                    const float x = right.x * p.x + forward.x * p.y;
                    const float y = right.y * p.x + forward.y * p.y;
                    p.x = x;
                    p.y = y;
                    depth += (x + y) * .70710678f + p.z * .5f;
                }
                faces.push_back({points, {c.r * light, c.g * light, c.b * light}, emission, depth / 4});
            }
        };
    } // namespace

    void Append(std::vector<MeshCache::Vertex>& out, unsigned variant, unsigned frame, int facing,
                bool attacking)
    {
        Mesh mesh(facing);
        const auto tint = Monsters::Palette(variant);
        const Color body = {tint[0], tint[1], tint[2]}, dark = {.13f, .15f, .22f}, white = {.96f, .97f, 1};
        const float bob = frame % 2 ? 3.f : 0.f, stride = frame % 2 ? 4.f : -4.f;
        if (variant == 3 || variant == 5)
        {
            const bool crystal = variant == 5;
            mesh.Box({-12, -10, 13 + bob}, {12, 10, 40 + bob}, body);
            mesh.Box({-15, -11, 40 + bob}, {15, 11, 62 + bob}, body);
            for (int side : {-1, 1})
            {
                mesh.Box({side * 8.f - 4, -5, 1 + (side > 0 ? stride : -stride) * .3f},
                         {side * 8.f + 4, 7, 18 + bob}, body);
                mesh.Box({side * 21.f - 5, -7, 24 + bob}, {side * 21.f + 5, 7, 44 + bob}, body);
                mesh.Box({side * 10.f - 3, -4, 62 + bob}, {side * 10.f + 3, 4, (crystal ? 83.f : 77.f) + bob},
                         crystal ? white : Color{.35f, .50f, .25f}, crystal ? 1.7f : 1);
            }
            if (!crystal)
            {
                mesh.Box({-24, -10, 55 + bob}, {24, 9, 63 + bob}, {.28f, .54f, .29f});
            }
            mesh.Box({-10, 11, 49 + bob}, {-5, 14, 53 + bob}, white);
            mesh.Box({5, 11, 49 + bob}, {10, 14, 53 + bob}, white);
        }
        else if (variant == 4)
        {
            mesh.Box({-16, -12, 6 + bob}, {16, 12, 32 + bob}, body);
            mesh.Box({-13, -10, 30 + bob}, {13, 11, 51 + bob}, white);
            mesh.Box({-11, -4, 51 + bob}, {-4, 5, 86 + bob}, white);
            mesh.Box({4, -4, 51 + bob}, {11, 5, 82 + bob}, white);
            mesh.Box({-9, 5, 58 + bob}, {-6, 6, 80 + bob}, {.98f, .59f, .72f});
            mesh.Box({6, 5, 58 + bob}, {9, 6, 77 + bob}, {.98f, .59f, .72f});
            mesh.Box({-9, 11, 40 + bob}, {-5, 13, 44 + bob}, dark);
            mesh.Box({5, 11, 40 + bob}, {9, 13, 44 + bob}, dark);
            mesh.Box({-18, 4, 0}, {-5, 19, 8 + bob}, white);
            mesh.Box({5, 4, 0}, {18, 19, 8 + bob}, white);
        }
        else if (variant == 6)
        {
            mesh.Box({-7, -8, 28 + bob}, {7, 8, 64 + bob}, white);
            for (int side : {-1, 1})
            {
                const float wing = attacking ? 5.f : stride;
                mesh.Box({side > 0 ? 8.f : -45.f, -4, 39 + bob + wing},
                         {side > 0 ? 45.f : -8.f, 4, 64 + bob + wing}, body, 1.2f);
                mesh.Box({side * 25.f - 7, 5, 48 + bob}, {side * 25.f + 7, 7, 56 + bob}, white, 1.5f);
            }
            mesh.Box({-5, 8, 53 + bob}, {-2, 10, 57 + bob}, dark);
            mesh.Box({2, 8, 53 + bob}, {5, 10, 57 + bob}, dark);
        }
        else if (variant == 7)
        {
            mesh.Box({-17, -17, 8}, {17, 17, 25}, body);
            for (int row = 0; row < 3; ++row)
            {
                const float y = -12.f + row * 12 + (row % 2 ? stride : -stride);
                mesh.Box({-34, y, 3}, {-15, y + 4, 7}, body);
                mesh.Box({15, y, 3}, {34, y + 4, 7}, body);
            }
            mesh.Box({-27, 18, 11}, {-12, 33, 21}, body);
            mesh.Box({12, 18, 11}, {27, 33, 21}, body);
            mesh.Box({-7, -28, 18}, {7, -16, 36}, body);
            mesh.Box({-5, -25, 35}, {5, -16, 53}, body);
            mesh.Box({-3, -16, 48}, {3, -7, 56}, {.55f, .25f, .57f}, 1.5f);
            mesh.Box({-9, 17, 21}, {-5, 19, 25}, dark);
            mesh.Box({5, 17, 21}, {9, 19, 25}, dark);
        }
        else
        {
            mesh.Box({-20, -17, 30 + bob}, {20, 17, 49 + bob}, body, 1.2f);
            mesh.Box({-14, -12, 49 + bob}, {14, 12, 60 + bob}, white, 1.1f);
            mesh.Box({-23, -19, 26 + bob}, {23, 19, 31 + bob}, body, 1.6f);
            for (int i = 0; i < 5; ++i)
            {
                mesh.Box({-18.f + i * 9, -2, 4 + (i % 2 ? stride : -stride)}, {-14.f + i * 9, 3, 29 + bob},
                         body, 1.1f);
            }
            mesh.Box({-10, 17, 38 + bob}, {-5, 19, 43 + bob}, dark);
            mesh.Box({5, 17, 38 + bob}, {10, 19, 43 + bob}, dark);
        }
        mesh.Finish(out);
    }
} // namespace Ashen::RegionalMonsterGeometry
