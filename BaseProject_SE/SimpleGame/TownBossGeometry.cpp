#include "TownBossGeometry.h"
#include "Facing.h"
#include "TownBosses.h"
#include <cmath>
#include <algorithm>
#include <array>

namespace Ashen::TownBossGeometry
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
            unsigned part;
        };

        class Mesh
        {
          public:
            explicit Mesh(int facing) : forward(Facing::Forward(facing)), right{forward.y, -forward.x}
            {
            }

            Mesh(int facing, BossForm form) : Mesh(facing)
            {
                rig = static_cast<int>(form);
            }

            void Part(unsigned value)
            {
                overridePart = static_cast<int>(value);
            }

            void Auto()
            {
                overridePart = -1;
            }

            void Box(Point lo, Point hi, Color color, float emission = 1)
            {
                Select({(lo.x + hi.x) * .5f, (lo.y + hi.y) * .5f, (lo.z + hi.z) * .5f});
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

            void Crystal(Point center, float radius, float height, Color color, float emission = 1.8f)
            {
                Select(center, 6);
                const Point ring[] = {{center.x - radius, center.y, center.z},
                                      {center.x, center.y - radius, center.z},
                                      {center.x + radius, center.y, center.z},
                                      {center.x, center.y + radius, center.z}};
                const Point top = {center.x, center.y, center.z + height / 2};
                const Point bottom = {center.x, center.y, center.z - height / 2};
                for (unsigned i = 0; i < 4; ++i)
                {
                    Add({{ring[i], ring[(i + 1) % 4], top, top}}, color, .85f + i * .06f, emission);
                    Add({{ring[(i + 1) % 4], ring[i], bottom, bottom}}, color, .68f + i * .05f, emission);
                }
            }

            void Plate(std::array<Point, 4> points, float thickness, Color color)
            {
                Point center = {};
                for (const auto& p : points)
                {
                    center.x += p.x * .25f;
                    center.y += p.y * .25f;
                    center.z += p.z * .25f;
                }
                Select(center, 2);
                auto lower = points;
                for (auto& p : lower)
                {
                    p.y -= thickness;
                }
                Add(points, color, 1, 1);
                Add(lower, color, .7f, 1);
                for (unsigned i = 0; i < 4; ++i)
                {
                    Add({{points[i], points[(i + 1) % 4], lower[(i + 1) % 4], lower[i]}}, color, .85f, 1);
                }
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
                                       face.color.g, face.color.b, 1,
                                       rig >= 0 ? 512 + p.x + face.part * 1024.f : 0.f, rig >= 0 ? p.y : 0.f,
                                       face.emission});
                    }
                }
            }

          private:
            Vec2 forward, right;
            int rig = -1, overridePart = -1;
            unsigned part = 0;

            void Select(Point p, int hint = -1)
            {
                if (overridePart >= 0)
                {
                    part = static_cast<unsigned>(overridePart);
                    return;
                }
                if (rig == static_cast<int>(BossForm::SunScorpion) && p.y < -30 && p.z > 40)
                {
                    part = 5;
                    return;
                }
                if ((rig == static_cast<int>(BossForm::TideSerpent) ||
                     rig == static_cast<int>(BossForm::DawnDragon)) &&
                    p.y < 54)
                {
                    part = 5;
                    return;
                }
                if (hint >= 0)
                {
                    part = static_cast<unsigned>(hint);
                    return;
                }
                part = 0;
                const auto form = static_cast<BossForm>(rig);
                if (form == BossForm::TideSerpent || form == BossForm::DawnDragon)
                {
                    part = p.y > 54 ? 1 : 5;
                    return;
                }
                if (form == BossForm::SunScorpion)
                {
                    if (p.y < -30 && p.z > 40)
                    {
                        part = 5;
                    }
                    else if (std::fabs(p.x) > 30)
                    {
                        part = p.z < 20 ? 3 : 4;
                    }
                    return;
                }
                if (form == BossForm::LunarTurtle)
                {
                    if (p.y > 45)
                    {
                        part = 1;
                    }
                    else if (std::fabs(p.x) > 40 && p.z < 30)
                    {
                        part = 3;
                    }
                    return;
                }
                if (p.z > 106)
                {
                    part = 1;
                }
                else if ((form == BossForm::RoseQueen || form == BossForm::SanctuaryGuardian ||
                          form == BossForm::AmethystGolem) &&
                         std::fabs(p.x) > 29 && p.z > 45)
                {
                    part = 4;
                }
                else if (p.z < 42 && std::fabs(p.x) > 12)
                {
                    part = 3;
                }
                else if (p.y > 28 && p.z > 74)
                {
                    part = 1;
                }
                else if (p.y < -44)
                {
                    part = 5;
                }
            }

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
                faces.push_back({points, {c.r * light, c.g * light, c.b * light}, emission, depth / 4, part});
            }
        };
    } // namespace

    void Sanctuary(std::vector<MeshCache::Vertex>& out, int facing, bool enraged, bool casting)
    {
        Mesh mesh(facing, BossForm::SanctuaryGuardian);
        const Color ivory = {.90f, .90f, .96f}, gold = {.88f, .67f, .32f}, ink = {.13f, .16f, .30f};
        const Color crystal = enraged ? Color{.80f, .40f, .86f} : Color{.37f, .86f, .96f};
        const Color rose = {.95f, .49f, .70f};
        // Layered floating robe plates, a closed mask, and heavy shoulder armour.
        mesh.Box({-27, -15, 24}, {27, 15, 48}, ink);
        mesh.Box({-32, -18, 31}, {32, 18, 42}, gold);
        mesh.Box({-28, -16, 42}, {28, 16, 63}, ivory);
        for (int side : {-1, 1})
        {
            const float x = side * 19.f;
            mesh.Box({x - 10, -18, 26}, {x + 10, 21, 55}, ivory);
            mesh.Box({x - 9, 20, 29}, {x + 9, 23, 34}, gold);
            mesh.Box({x - 9, -12, 64}, {x + 9, 14, 99}, ivory);
            mesh.Box({side * 34.f - 10, -14, 81}, {side * 34.f + 10, 14, 99}, gold);
            const float raise = casting ? 13.f : 0.f;
            mesh.Box({side * 38.f - 7, -8, 55 + raise}, {side * 38.f + 7, 8, 82 + raise}, ivory);
            mesh.Box({side * 38.f - 8, -9, 54 + raise}, {side * 38.f + 8, 9, 62 + raise}, gold);
            mesh.Part(2);
            // Three faceted, detached wing plates on each side.
            for (int i = 0; i < 3; ++i)
            {
                const float spread = enraged ? 16.f : 0.f;
                const float wx = side * (48.f + i * 18 + spread);
                const float wz = 112.f - i * 17 + (casting ? 7.f : 0.f);
                mesh.Crystal({wx, -20.f - i * 3, wz}, 9.f - i, 42.f - i * 6, crystal, 1.65f);
                mesh.Box({wx - 3, -23 - i * 3.f, wz - 7}, {wx + 3, -18 - i * 3.f, wz + 7}, gold);
            }
            mesh.Auto();
        }
        mesh.Box({-20, -12, 67}, {20, 15, 99}, ivory);
        mesh.Box({-17, 14, 79}, {17, 19, 90}, gold);
        mesh.Crystal({0, 23, 85}, 8, 23, rose, 2.1f);
        mesh.Box({-18, -12, 99}, {18, 13, 125}, ivory);
        mesh.Box({-14, 13, 103}, {14, 16, 121}, ink);
        for (int side : {-1, 1})
        {
            mesh.Box({side * 7.f - 3, 16, 113}, {side * 7.f + 3, 18, 117}, crystal, 2.5f);
        }
        mesh.Box({-22, -15, 122}, {22, 17, 128}, gold);
        for (int i = -2; i <= 2; ++i)
        {
            // The missing right tip makes the broken crown readable from the front.
            const float z = 141.f - (i == 1 ? 8.f : 0.f);
            mesh.Box({i * 10.f - 3, -5, 128}, {i * 10.f + 3, 2, z}, gold);
            if (i != 1)
            {
                mesh.Crystal({i * 10.f, -1, z + 3}, 3, 10, crystal, 1.8f);
            }
        }
        mesh.Part(4);
        const float lift = casting ? 15.f : 0.f;
        mesh.Box({35, 9, 12 + lift}, {40, 14, 133 + lift}, gold);
        mesh.Box({31, 5, 127 + lift}, {44, 18, 135 + lift}, ivory);
        mesh.Crystal({37, 11, 148 + lift}, 10, 32, crystal, 2.1f);
        mesh.Box({19, 9, 145 + lift}, {55, 13, 150 + lift}, gold);
        mesh.Finish(out);
    }

    void Append(std::vector<MeshCache::Vertex>& out, unsigned town, int facing, bool enraged, bool casting)
    {
        const auto& definition = TownBossWorld::Regions()[town % TownWorld::Count];
        if (definition.form == BossForm::SanctuaryGuardian)
        {
            Sanctuary(out, facing, enraged, casting);
            return;
        }
        Mesh mesh(facing, definition.form);
        const auto c = [](const std::array<float, 3>& p) { return Color{p[0], p[1], p[2]}; };
        const Color body = c(definition.body), trim = c(definition.trim), dark = {.13f, .16f, .24f},
                    white = {.92f, .95f, 1};
        const Color light = enraged ? Color{(std::min)(1.f, definition.magic[0] * 1.2f + .12f),
                                            (std::min)(1.f, definition.magic[1] * .8f + .13f),
                                            (std::min)(1.f, definition.magic[2] * 1.15f + .12f)}
                                    : c(definition.magic);
        const float spread = enraged ? 16.f : 0.f, lift = casting ? 12.f : 0.f;
        const auto eyes = [&](float y, float z, float separation = 9.f)
        {
            for (int side : {-1, 1})
            {
                mesh.Box({side * separation - 3, y, z}, {side * separation + 3, y + 3, z + 5}, light, 2.2f);
            }
        };
        const auto legs = [&](Color color)
        {
            for (int side : {-1, 1})
            {
                for (int end : {-1, 1})
                {
                    mesh.Box({side * 25.f - 7, end * 27.f - 7, 2}, {side * 25.f + 7, end * 27.f + 7, 44},
                             color);
                }
            }
        };
        const auto wings = [&](Color color, float z, bool phaseOnly = false)
        {
            mesh.Part(phaseOnly ? 7 : 2);
            for (int side : {-1, 1})
            {
                const float s = static_cast<float>(side);
                mesh.Plate({{{s * 23, -15, z},
                             {s * (102 + spread), -28, z + 38 + lift},
                             {s * (90 + spread), 10, z + 9 + lift},
                             {s * 28, 14, z - 14}}},
                           5, color);
                for (int i = 0; i < 3; ++i)
                {
                    mesh.Crystal({s * (55 + i * 16 + spread * .5f), -5, z + 8 - i * 9 + lift}, 6, 25, light,
                                 1.6f);
                }
            }
            mesh.Auto();
        };
        switch (definition.form)
        {
        case BossForm::StarLion:
            legs(trim);
            mesh.Box({-35, -42, 35}, {35, 35, 75}, body);
            mesh.Box({-21, 28, 67}, {21, 64, 109}, body);
            for (int i = 0; i < 8; ++i)
            {
                const float a = i * .785398163f;
                mesh.Crystal({std::cos(a) * 35, 35, 89 + std::sin(a) * 30}, 9, 30 + spread, trim, 1.15f);
            }
            mesh.Box({-5, -85, 48}, {5, -40, 56}, trim);
            mesh.Crystal({0, -87, 60}, 10, 26, light, 1.8f);
            for (int i = -1; i <= 1; ++i)
            {
                mesh.Crystal({i * 14.f, 40, 122 + lift}, 5, 25 + spread, light);
            }
            eyes(65, 96);
            // Present in the immutable mesh; the shader unfolds these wings as phase increases.
            wings(trim, 68, true);
            break;
        case BossForm::RoseQueen:
            for (int layer = 0; layer < 3; ++layer)
            {
                const float width = 47 - layer * 10.f;
                mesh.Box({-width, -width * .48f, 13 + layer * 20.f}, {width, width * .48f, 31 + layer * 20.f},
                         body);
            }
            mesh.Box({-19, -12, 69}, {19, 15, 104}, trim);
            mesh.Box({-15, -9, 104}, {15, 12, 132}, dark);
            for (int i = -2; i <= 2; ++i)
            {
                mesh.Crystal({i * 11.f, 0, 139 + lift + (i % 2 ? 4 : 0)}, 6, 25 + spread, body, 1.3f);
            }
            for (int side : {-1, 1})
            {
                mesh.Box({side * 31.f - 7, -8, 63 + lift}, {side * 31.f + 7, 8, 99 + lift}, trim);
                mesh.Crystal({side * (36 + spread), -13, 77}, 15, 58, body, 1.1f);
            }
            mesh.Part(4);
            mesh.Box({38, 4, 12}, {42, 9, 141 + lift}, trim);
            mesh.Crystal({40, 6, 151 + lift}, 13, 29, light);
            mesh.Auto();
            eyes(13, 119);
            break;
        case BossForm::TideSerpent:
            for (int i = 0; i < 7; ++i)
            {
                const float y = -84 + i * 24.f, x = std::sin(i * .9f) * 22, z = 28 + i * 6.f;
                mesh.Box({x - 21, y - 17, z - 10}, {x + 21, y + 17, z + 16}, body);
                mesh.Crystal({x, y, z + 24}, 8, 22 + spread, trim, 1.25f);
            }
            mesh.Box({-21, 55, 63}, {21, 85, 99}, body);
            mesh.Box({-14, 82, 65}, {14, 101, 77}, trim);
            for (int side : {-1, 1})
            {
                mesh.Crystal({side * 23.f, 61, 104 + lift}, 6, 42 + spread, light);
            }
            eyes(86, 86);
            mesh.Crystal({0, -103, 37}, 16, 37, light);
            break;
        case BossForm::ForestStag:
            legs(body);
            mesh.Box({-27, -36, 37}, {27, 34, 76}, body);
            mesh.Box({-13, 19, 70}, {13, 41, 111}, trim);
            mesh.Box({-17, 35, 94}, {17, 64, 119}, body);
            for (int side : {-1, 1})
            {
                const float x = side * 20.f;
                mesh.Box({x - 4, 31, 110}, {x + 4, 39, 156 + spread}, trim);
                mesh.Box({side > 0 ? x : -50.f - spread, 31, 137}, {side > 0 ? 50.f + spread : x, 38, 144},
                         trim);
                mesh.Crystal({side * (47 + spread), 34, 153}, 5, 25 + lift, light);
                mesh.Crystal({side * 16.f, -12, 82}, 9, 25, light, 1.4f);
            }
            eyes(65, 108);
            break;
        case BossForm::AmethystGolem:
            for (int side : {-1, 1})
            {
                mesh.Box({side * 23.f - 13, -14, 0}, {side * 23.f + 13, 19, 45}, dark);
                mesh.Box({side * 46.f - 14, -14, 54 + lift}, {side * 46.f + 14, 17, 105 + lift}, body);
                mesh.Crystal({side * (42 + spread * .4f), 0, 120 + lift}, 20, 75 + spread, light, 1.6f);
            }
            mesh.Box({-34, -20, 39}, {34, 22, 107}, body);
            mesh.Box({-20, -15, 108}, {20, 16, 138}, trim);
            mesh.Crystal({0, 26, 84}, 14, 38 + spread, light, 2.1f);
            eyes(17, 124, 11);
            break;
        case BossForm::MeadowGryphon:
            legs(trim);
            mesh.Box({-30, -38, 36}, {30, 35, 74}, body);
            mesh.Box({-18, 24, 72}, {18, 56, 109}, white);
            mesh.Box({-10, 54, 80}, {10, 81, 92}, trim);
            mesh.Box({-5, -82, 45}, {5, -33, 53}, trim);
            wings(trim, 81);
            eyes(57, 97);
            break;
        case BossForm::FrostMoth:
            mesh.Box({-10, -12, 32}, {10, 12, 105}, body);
            mesh.Box({-14, -12, 100}, {14, 14, 126}, trim);
            for (int side : {-1, 1})
            {
                const float s = static_cast<float>(side);
                mesh.Plate({{{s * 12, -5, 83},
                             {s * (107 + spread), -12, 142 + lift},
                             {s * (95 + spread), 8, 61},
                             {s * 17, 8, 46}}},
                           5, body);
                mesh.Plate({{{s * 16, -4, 62},
                             {s * (85 + spread), -10, 61},
                             {s * (67 + spread), 10, 22},
                             {s * 15, 9, 38}}},
                           4, trim);
                mesh.Crystal({s * 61, 12, 87 + lift}, 14, 29, light, 1.5f);
                mesh.Box({s * 15 - 3, -2, 121}, {s * 15 + 3, 4, 154 + spread}, trim);
            }
            eyes(15, 113, 7);
            break;
        case BossForm::LunarTurtle:
            for (int side : {-1, 1})
            {
                for (int end : {-1, 1})
                {
                    mesh.Box({side * 56.f - 14, end * 33.f - 12, 10}, {side * 56.f + 14, end * 33.f + 12, 23},
                             trim);
                }
            }
            mesh.Box({-48, -47, 20}, {48, 47, 48}, body);
            mesh.Box({-39, -36, 48}, {39, 36, 67}, trim);
            mesh.Box({-25, -23, 67}, {25, 23, 78}, body);
            for (int i = 0; i < 5; ++i)
            {
                mesh.Crystal({(i - 2) * 15.f, -4, 85 + std::cos((i - 2) * .6f) * 8}, 5, 18 + spread, light,
                             1.8f);
            }
            mesh.Box({-17, 44, 24}, {17, 77, 48}, body);
            eyes(78, 37);
            break;
        case BossForm::SunScorpion:
            mesh.Box({-29, -39, 17}, {29, 39, 43}, body);
            for (int side : {-1, 1})
            {
                for (int row = 0; row < 4; ++row)
                {
                    mesh.Box({side > 0 ? 27.f : -60.f, -30 + row * 19.f, 7},
                             {side > 0 ? 60.f : -27.f, -24 + row * 19.f, 16}, trim);
                }
                mesh.Box({side * 46.f - 13, 33, 21}, {side * 46.f + 13, 69, 43}, body);
                mesh.Crystal({side * 46.f, 66, 46}, 9, 22 + spread, trim, 1.1f);
            }
            for (int i = 0; i < 4; ++i)
            {
                mesh.Box({-11, -44 - i * 14.f, 34 + i * 23.f}, {11, -22 - i * 14.f, 55 + i * 23.f}, body);
            }
            mesh.Crystal({0, -82, 132 + lift}, 10, 35 + spread, light);
            eyes(40, 32);
            break;
        case BossForm::WindOwl:
            mesh.Box({-26, -17, 27}, {26, 20, 91}, body);
            mesh.Box({-29, -17, 88}, {29, 19, 126}, trim);
            wings(body, 75);
            for (int side : {-1, 1})
            {
                mesh.Crystal({side * 15.f, 22, 107}, 12, 26, white, 1);
                mesh.Box({side * 23.f - 4, 0, 120}, {side * 23.f + 4, 8, 148 + spread}, body);
                mesh.Box({side * 16.f - 7, 9, 10}, {side * 16.f + 7, 28, 28}, trim);
            }
            mesh.Crystal({0, 27, 98}, 5, 14, trim, 1);
            eyes(35, 106, 15);
            break;
        case BossForm::DawnDragon:
            for (int i = 0; i < 6; ++i)
            {
                const float y = -100 + i * 31.f, x = std::sin(i * .7f) * 18;
                mesh.Box({x - 24, y - 19, 25 + i * 9.f}, {x + 24, y + 19, 53 + i * 9.f}, body);
                mesh.Crystal({x, y, 58 + i * 9.f}, 8, 25 + spread, trim, 1.2f);
            }
            mesh.Box({-23, 59, 79}, {23, 93, 118}, body);
            mesh.Box({-13, 90, 83}, {13, 113, 97}, trim);
            for (int side : {-1, 1})
            {
                mesh.Crystal({side * 25.f, 64, 135 + lift}, 7, 48 + spread, light);
            }
            wings(trim, 89);
            eyes(94, 106, 11);
            break;
        case BossForm::SanctuaryGuardian:
            break; // Handled by the original sanctuary mesh above.
        }
        mesh.Finish(out);
    }

    void Arena(std::vector<MeshCache::Vertex>& out, unsigned town)
    {
        const auto& definition = TownBossWorld::Regions()[town % TownWorld::Count];
        const Color stone = {definition.body[0] * .30f + .43f, definition.body[1] * .30f + .43f,
                             definition.body[2] * .30f + .43f};
        const Color trim = {definition.trim[0], definition.trim[1], definition.trim[2]};
        const Color dark = {stone.r * .55f, stone.g * .55f, stone.b * .55f};
        const auto tri = [&](Vec2 a, Vec2 b, Vec2 c, Color color)
        {
            for (const auto p : {a, b, c})
            {
                out.push_back({p.x, p.y, color.r, color.g, color.b, 1, 0, 0, 1});
            }
        };
        const auto rect = [&](float x, float y, float w, float h, Color color)
        {
            tri({x, y}, {x + w, y}, {x + w, y + h}, color);
            tri({x, y}, {x + w, y + h}, {x, y + h}, color);
        };
        const auto disc = [&](float x, float y, float radius, Color color)
        {
            for (int i = 0; i < 96; ++i)
            {
                const float a = i * .065449847f, b = (i + 1) * .065449847f;
                tri({x, y}, {x + std::cos(a) * radius, y + std::sin(a) * radius},
                    {x + std::cos(b) * radius, y + std::sin(b) * radius}, color);
            }
        };
        rect(0, 0, ChunkSize, ChunkSize, dark);
        rect(350, 0, 68, 170, stone);
        disc(384, 384, 316, dark);
        disc(384, 384, 303, trim);
        disc(384, 384, 296, stone);
        disc(384, 384, 258, dark);
        disc(384, 384, 252, stone);
        const int points =
            definition.form == BossForm::SanctuaryGuardian ? 16 : 6 + static_cast<int>(town % 4) * 2;
        for (int i = 0; i < points; ++i)
        {
            const float a = 6.283185307f * i / points, b = a + 3.14159265f / points,
                        c = a - 3.14159265f / points;
            const Vec2 tip = {384 + std::cos(a) * 138, 384 + std::sin(a) * 138};
            tri(tip, {384 + std::cos(b) * 45, 384 + std::sin(b) * 45},
                {384 + std::cos(c) * 45, 384 + std::sin(c) * 45}, trim);
            const float x = 384 + std::cos(a) * 278, y = 384 + std::sin(a) * 278;
            rect(x - 5, y - 5, 10, 10, trim);
            if (definition.form == BossForm::RoseQueen || definition.form == BossForm::FrostMoth)
            {
                disc(384 + std::cos(a) * 192, 384 + std::sin(a) * 192, 14, trim);
            }
        }
        disc(384, 384, 28, dark);
        disc(384, 384, 18, trim);
    }

    void Gate(std::vector<MeshCache::Vertex>& out, unsigned town)
    {
        Mesh mesh(3);
        const auto& definition = TownBossWorld::Regions()[town % TownWorld::Count];
        const Color stone = {definition.body[0] * .3f + .5f, definition.body[1] * .3f + .5f,
                             definition.body[2] * .3f + .5f};
        const Color gold = {definition.trim[0], definition.trim[1], definition.trim[2]};
        const Color magic = {definition.magic[0], definition.magic[1], definition.magic[2]};
        for (int side : {-1, 1})
        {
            const float x = side * 65.f;
            mesh.Box({x - 16, -15, 0}, {x + 16, 15, 9}, stone);
            mesh.Box({x - 10, -10, 9}, {x + 10, 10, 99}, stone);
            mesh.Box({x - 14, -14, 93}, {x + 14, 14, 103}, gold);
            mesh.Crystal({x, 0, 116}, 8, 25, magic, 1.5f);
        }
        mesh.Box({-72, -11, 100}, {72, 11, 111}, stone);
        mesh.Box({-49, -12, 111}, {49, 12, 118}, gold);
        mesh.Crystal({0, 0, 132}, 10, 31, magic, 1.6f);
        mesh.Finish(out);
    }
} // namespace Ashen::TownBossGeometry
