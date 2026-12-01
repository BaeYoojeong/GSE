#include "WorldScenery.h"
#include "DarkAgeGame.h"
#include "DarkAgeRenderer.h"
#include "WorldAtlas.h"
#include "WorldLayout.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace Ashen::WorldScenery
{
    namespace
    {
        using Color = AshenRenderer::Color;
        using Vertices = std::vector<MeshCache::Vertex>;

        struct Point
        {
            float x, y, z;
        };

        const Color Wood = {.37f, .24f, .28f, 1};
        const Color Stone = {.77f, .74f, .82f, 1};
        const Color Gold = {.96f, .78f, .46f, 1};
        const Color Leaf = {.22f, .49f, .36f, 1};
        const std::array<Color, 4> Petals = {
            {{.98f, .58f, .76f, 1}, {.65f, .53f, .95f, 1}, {1.f, .81f, .43f, 1}, {.94f, .95f, 1.f, 1}}};

        Color Shade(Color c, float value)
        {
            return {c.r * value, c.g * value, c.b * value, c.a};
        }

        MeshCache::Vertex Project(Point p, Color c, float emission)
        {
            return {CameraCos * p.x - CameraSin * p.y,
                    CameraDepth * (CameraSin * p.x + CameraCos * p.y) - p.z,
                    c.r,
                    c.g,
                    c.b,
                    c.a,
                    0,
                    0,
                    emission};
        }

        void Triangle(Vertices& out, Point a, Point b, Point c, Color color, float emission = 1)
        {
            out.push_back(Project(a, color, emission));
            out.push_back(Project(b, color, emission));
            out.push_back(Project(c, color, emission));
        }

        void Quad(Vertices& out, Point a, Point b, Point c, Point d, Color color, float emission = 1)
        {
            Triangle(out, a, b, c, color, emission);
            Triangle(out, a, c, d, color, emission);
        }

        void Box(Vertices& out, Point lo, Point hi, Color color, float emission = 1)
        {
            Quad(out, {hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z}, {hi.x, lo.y, hi.z},
                 Shade(color, .76f), emission);
            Quad(out, {lo.x, hi.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z},
                 Shade(color, .89f), emission);
            Quad(out, {lo.x, lo.y, hi.z}, {hi.x, lo.y, hi.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}, color,
                 emission);
        }

        void Pyramid(Vertices& out, Point center, float radius, float height, Color color, float emission = 1)
        {
            const Point top = {center.x, center.y, center.z + height};
            Triangle(out, {center.x - radius, center.y - radius, center.z},
                     {center.x + radius, center.y - radius, center.z}, top, Shade(color, .72f), emission);
            Triangle(out, {center.x - radius, center.y - radius, center.z}, top,
                     {center.x - radius, center.y + radius, center.z}, Shade(color, .8f), emission);
            Triangle(out, {center.x + radius, center.y - radius, center.z},
                     {center.x + radius, center.y + radius, center.z}, top, Shade(color, .9f), emission);
            Triangle(out, {center.x - radius, center.y + radius, center.z}, top,
                     {center.x + radius, center.y + radius, center.z}, color, emission);
        }

        void Flower(Vertices& out, float x, float y, float z, Color petal)
        {
            Box(out, {x - 1, y - 1, z}, {x + 1, y + 1, z + 15}, Leaf);
            Box(out, {x - 5, y, z + 4}, {x + 5, y + 2, z + 6}, Leaf);
            Box(out, {x - 6, y - 2, z + 15}, {x + 6, y + 2, z + 18}, petal);
            Box(out, {x - 2, y - 6, z + 15}, {x + 2, y + 6, z + 18}, petal);
            Box(out, {x - 2, y - 2, z + 18}, {x + 2, y + 2, z + 20}, Gold);
        }
    } // namespace

    void Append(std::vector<MeshCache::Vertex>& out, Style style, unsigned palette)
    {
        const Color petal = Petals[palette % Petals.size()];
        switch (style)
        {
        case Style::FlowerBed:
            Box(out, {-34, -18, 0}, {34, 18, 10}, Shade(Stone, .8f));
            Box(out, {-29, -13, 10}, {29, 13, 12}, {.25f, .24f, .22f, 1});
            for (int i = 0; i < 7; ++i)
            {
                Flower(out, -24.f + i * 8, (i % 2 ? 7.f : -7.f), 12, i % 3 ? petal : Petals[3]);
            }
            break;
        case Style::Lantern:
            Box(out, {-9, -9, 0}, {9, 9, 7}, Stone);
            Box(out, {-3, -3, 7}, {3, 3, 64}, Wood);
            Box(out, {-12, -12, 60}, {12, 12, 64}, Gold);
            Box(out, {-8, -8, 64}, {8, 8, 80}, {.77f, .91f, .95f, 1}, 2.8f);
            Box(out, {-10, -10, 64}, {-7, 10, 82}, Wood);
            Box(out, {7, -10, 64}, {10, 10, 82}, Wood);
            Pyramid(out, {0, 0, 82}, 15, 12, petal);
            break;
        case Style::Bench:
            for (int side : {-1, 1})
            {
                Box(out, {side * 24.f - 3, -12, 0}, {side * 24.f + 3, 12, 22}, Shade(Stone, .83f));
            }
            for (int row = 0; row < 4; ++row)
            {
                Box(out, {-36, -14.f + row * 8, 22}, {36, -8.f + row * 8, 26}, Wood);
            }
            Box(out, {-34, -14, 27}, {-30, -10, 48}, Gold);
            Box(out, {30, -14, 27}, {34, -10, 48}, Gold);
            Box(out, {-34, -14, 34}, {34, -10, 43}, Wood);
            break;
        case Style::Crystal:
            Box(out, {-30, -24, 0}, {30, 24, 5}, Shade(Stone, .6f));
            for (int i = 0; i < 5; ++i)
            {
                const float x = -24.f + i * 12, y = (i % 2 ? 9.f : -9.f);
                const float height = i == 2 ? 62.f : 24.f + (i % 3) * 9;
                Box(out, {x - 6, y - 6, 5}, {x + 6, y + 6, height}, Shade(petal, .9f), 1.5f);
                Pyramid(out, {x, y, height}, 6, 17, petal, 2.6f);
            }
            break;
        case Style::Pine:
            Box(out, {-5, -5, 0}, {5, 5, 58}, Wood);
            for (int tier = 0; tier < 3; ++tier)
            {
                const float z = 27.f + tier * 22, radius = 32.f - tier * 8;
                Pyramid(out, {0, 0, z}, radius, 42, Shade(Leaf, .8f + tier * .12f));
                if (palette % 4 == 3)
                {
                    Pyramid(out, {0, 0, z + 14}, radius * .67f, 28, Petals[3]);
                }
            }
            break;
        case Style::LilyPool:
            Box(out, {-42, -30, 0}, {42, 30, 6}, Stone);
            Box(out, {-36, -24, 6}, {36, 24, 8}, {.22f, .53f, .66f, 1});
            Box(out, {-25, -13, 8}, {-5, -1, 9}, Leaf);
            Box(out, {8, 7, 8}, {30, 21, 9}, Leaf);
            Flower(out, -17, -7, 7, petal);
            Flower(out, 20, 14, 7, Petals[3]);
            break;
        case Style::Palm:
            Box(out, {-5, -5, 0}, {5, 5, 75}, {.62f, .43f, .27f, 1});
            for (int i = 0; i < 4; ++i)
            {
                const float angle = i * 1.570796327f;
                const float x = std::cos(angle), y = std::sin(angle);
                Quad(out, {0, 0, 80}, {x * 31 - y * 9, y * 31 + x * 9, 78}, {x * 46, y * 46, 58},
                     {x * 31 + y * 9, y * 31 - x * 9, 78}, Leaf);
            }
            Box(out, {-9, -7, 69}, {0, 2, 78}, Gold);
            break;
        case Style::Blossom:
            Box(out, {-6, -6, 0}, {6, 6, 72}, Wood);
            Box(out, {-27, -22, 48}, {28, 23, 76}, Shade(petal, .8f));
            Box(out, {-33, -26, 70}, {34, 27, 91}, petal);
            Box(out, {-22, -18, 91}, {23, 19, 108}, Shade(petal, 1.04f));
            Flower(out, -26, 11, 0, petal);
            Flower(out, 22, 20, 0, Petals[3]);
            break;
        case Style::Arch:
            Box(out, {-64, -10, 0}, {-48, 10, 100}, Stone);
            Box(out, {48, -10, 0}, {64, 10, 100}, Stone);
            Box(out, {-70, -14, 96}, {70, 14, 109}, Gold);
            for (int i = -3; i <= 3; ++i)
            {
                Flower(out, i * 19.f, 0, 109, i % 2 ? petal : Petals[3]);
            }
            break;
        }
    }
} // namespace Ashen::WorldScenery

namespace Ashen
{
    void Game::DecorateChunk(ChunkKey key, ActorId root)
    {
        using WorldScenery::Style;
        if (!WorldAtlas::Traversable(key))
        {
            return;
        }
        const auto terrain = WorldAtlas::Surface(key);
        const int town = TownWorld::Index(key);
        const bool residential = TownWorld::At(key) >= 0;
        const unsigned palette = terrain == WorldAtlas::Terrain::Snow || town == 4 ? 3u
                                 : terrain == WorldAtlas::Terrain::Sand            ? 2u
                                 : terrain == WorldAtlas::Terrain::Crystal
                                     ? 1u
                                     : static_cast<unsigned>(TownWorld::Nearest(key)) % 3;
        const auto nearby = scene.QueryActors();
        unsigned accepted = 0;
        std::vector<std::pair<Vec2, Style>> placed;
        const unsigned limit = town >= 0 ? 12 : 4;
        const auto place = [&](Style style, Vec2 point)
        {
            if (accepted >= limit || point.x < 48 || point.y < 48 || point.x > 720 || point.y > 720)
            {
                return;
            }
            if (style != Style::Arch &&
                WorldLayout::Road(key, static_cast<int>(point.x / 32), static_cast<int>(point.y / 32)))
            {
                return;
            }
            for (const auto& other : placed)
            {
                const bool tree = style == Style::Pine || style == Style::Palm || style == Style::Blossom ||
                                  other.second == Style::Pine || other.second == Style::Palm ||
                                  other.second == Style::Blossom;
                const float separation = tree ? 92.f : 30.f;
                if (DistanceSquared(point, other.first) < separation * separation)
                {
                    return;
                }
            }
            for (int slot = 0; slot < 6; ++slot)
            {
                if (DistanceSquared(point, FarmingPosition(key, slot)) < 76 * 76)
                {
                    return;
                }
            }
            for (int slot = 0; slot < 2; ++slot)
            {
                if (EnemySlotEnabled(key, slot) &&
                    DistanceSquared(point, EnemyPosition(key, slot)) < 110 * 110)
                {
                    return;
                }
            }
            for (Actor* base : *nearby)
            {
                const auto* actor = dynamic_cast<const WorldActor*>(base);
                if (!actor || !(actor->chunk == key) || actor->kind == Kind::Ground ||
                    actor->kind == Kind::Citizen || actor->kind == Kind::Enemy || actor->kind == Kind::Quarry)
                {
                    continue;
                }
                const float clearance = actor->kind == Kind::Waypoint    ? 120.f
                                        : actor->kind == Kind::Residence ? 80.f
                                        : actor->solid                   ? actor->radius + 42
                                                                         : 50.f;
                if ((actor->solid || actor->CanInteract()) &&
                    DistanceSquared(point, actor->position) < clearance * clearance)
                {
                    return;
                }
            }
            auto& prop = Spawn(Kind::Scenery, key, root, point, static_cast<int>(palette));
            prop.variant = static_cast<unsigned>(style);
            prop.radius = style == Style::Arch ? 190.f : 150.f;
            prop.solid = false;
            placed.push_back({point, style});
            ++accepted;
        };
        if (town >= 0)
        {
            for (const Vec2 point : {Vec2{276, 280}, Vec2{492, 280}, Vec2{276, 488}, Vec2{492, 488}})
            {
                place(Style::FlowerBed, point);
            }
            for (const Vec2 point : {Vec2{292, 308}, Vec2{476, 308}, Vec2{292, 460}, Vec2{476, 460}})
            {
                place(Style::Lantern, point);
            }
            place(Style::Arch, {384, 176});
            place(terrain == WorldAtlas::Terrain::Sand ? Style::Palm : Style::Blossom, {64, 96});
            place(terrain == WorldAtlas::Terrain::Snow ? Style::Pine : Style::Blossom, {704, 96});
            place(Style::Bench, {224, 304});
        }
        else
        {
            if (key == ChapterTwo::Road().chunk)
            {
                place(Style::Arch, ChapterTwo::Road().local);
            }
            const bool lakeside = TownWorld::Nearest(key) == 8;
            for (unsigned i = 0; i < 12 && accepted < limit; ++i)
            {
                const auto hash = Hash(key, 44800 + i);
                const Vec2 point = {64.f + static_cast<float>(hash % 640),
                                    80.f + static_cast<float>((hash >> 16) % 384)};
                Style style = residential ? (i % 2 ? Style::Lantern : Style::FlowerBed)
                              : terrain == WorldAtlas::Terrain::Crystal ? Style::Crystal
                              : terrain == WorldAtlas::Terrain::Snow    ? Style::Pine
                              : terrain == WorldAtlas::Terrain::Sand    ? Style::Palm
                              : lakeside                                ? Style::LilyPool
                              : i % 3 == 0                              ? Style::Blossom
                                                                        : Style::FlowerBed;
                place(style, point);
            }
        }
        RenderProfiler::Event("world_scenery_generated",
                              "chunk=" + std::to_string(key.x) + "," + std::to_string(key.y) + " props=" +
                                  std::to_string(accepted) + " palette=" + std::to_string(palette));
    }
} // namespace Ashen
