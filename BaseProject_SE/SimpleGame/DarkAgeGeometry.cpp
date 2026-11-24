#include "DarkAgeGeometry.h"
#include "WandPose.h"
#include "Facing.h"
#include "DarkAgeGame.h"
#include "DarkAgeRenderer.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace
{
    using AshenRenderer::Color;
    using Vertex = MeshCache::Vertex;

    struct Point
    {
        float x;
        float y;
        float z;
    };

    const Color Stone = {.61f, .53f, .71f, 1};
    const Color Wood = {.30f, .20f, .36f, 1};
    const Color Dark = {.12f, .09f, .24f, 1};
    const Color Gold = {1.f, .83f, .49f, 1};

    Color Shade(Color color, float light)
    {
        return {color.r * light, color.g * light, color.b * light, color.a};
    }

    Vertex Project(Point point, Color color, float emission)
    {
        const float x = Ashen::CameraCos * point.x - Ashen::CameraSin * point.y;
        const float y =
            Ashen::CameraDepth * (Ashen::CameraSin * point.x + Ashen::CameraCos * point.y) - point.z;

        return {x, y, color.r, color.g, color.b, color.a, 0, 0, emission};
    }

    void Triangle(std::vector<Vertex>& vertices, Point a, Point b, Point c, Color color, float emission = 1)
    {
        vertices.push_back(Project(a, color, emission));
        vertices.push_back(Project(b, color, emission));
        vertices.push_back(Project(c, color, emission));
    }

    void Quad(std::vector<Vertex>& vertices, Point a, Point b, Point c, Point d, Color color,
              float emission = 1)
    {
        Triangle(vertices, a, b, c, color, emission);
        Triangle(vertices, a, c, d, color, emission);
    }

    void Front(std::vector<Vertex>& vertices, float x, float y, float z, float width, float height,
               Color color, float emission = 1)
    {
        Quad(vertices, {x, y, z}, {x + width, y, z}, {x + width, y, z + height}, {x, y, z + height}, color,
             emission);
    }

    void Side(std::vector<Vertex>& vertices, float x, float y, float z, float width, float height,
              Color color, float emission = 1)
    {
        Quad(vertices, {x, y, z}, {x, y + width, z}, {x, y + width, z + height}, {x, y, z + height}, color,
             emission);
    }

    void Box(std::vector<Vertex>& vertices, Point low, Point high, Color color)
    {
        Side(vertices, high.x, low.y, low.z, high.y - low.y, high.z - low.z, Shade(color, .67f));
        Front(vertices, low.x, high.y, low.z, high.x - low.x, high.z - low.z, color);
        Quad(vertices, {low.x, low.y, high.z}, {high.x, low.y, high.z}, {high.x, high.y, high.z},
             {low.x, high.y, high.z}, Shade(color, 1.24f));
    }

    struct CharacterFace
    {
        std::array<Point, 4> points;
        Color color;
        float emission;
        float depth;
    };

    class CharacterMesh
    {
      public:
        CharacterMesh(int facing, bool fallen) : dead(fallen)
        {
            forward = Ashen::Facing::Forward(facing);
            right = {forward.y, -forward.x};
        }

        void Block(Point low, Point high, Color color, float emission = 1)
        {
            Face({{{low.x, high.y, low.z},
                   {high.x, high.y, low.z},
                   {high.x, high.y, high.z},
                   {low.x, high.y, high.z}}},
                 {0, 1, 0}, color, emission);
            Face({{{low.x, low.y, low.z},
                   {high.x, low.y, low.z},
                   {high.x, low.y, high.z},
                   {low.x, low.y, high.z}}},
                 {0, -1, 0}, color, emission);
            Face({{{high.x, low.y, low.z},
                   {high.x, high.y, low.z},
                   {high.x, high.y, high.z},
                   {high.x, low.y, high.z}}},
                 {1, 0, 0}, color, emission);
            Face({{{low.x, low.y, low.z},
                   {low.x, high.y, low.z},
                   {low.x, high.y, high.z},
                   {low.x, low.y, high.z}}},
                 {-1, 0, 0}, color, emission);
            Face({{{low.x, low.y, high.z},
                   {high.x, low.y, high.z},
                   {high.x, high.y, high.z},
                   {low.x, high.y, high.z}}},
                 {0, 0, 1}, color, emission);
            Face({{{low.x, low.y, low.z},
                   {high.x, low.y, low.z},
                   {high.x, high.y, low.z},
                   {low.x, high.y, low.z}}},
                 {0, 0, -1}, color, emission);
        }

        void Parts(const std::vector<Ashen::WandAnimation::Face>& parts)
        {
            for (const auto& part : parts)
            {
                std::array<Point, 4> points;
                for (unsigned i = 0; i < 4; ++i)
                {
                    points[i] = {part.points[i].x, part.points[i].y, part.points[i].z};
                }
                const Point a = {points[1].x - points[0].x, points[1].y - points[0].y,
                                 points[1].z - points[0].z};
                const Point b = {points[2].x - points[0].x, points[2].y - points[0].y,
                                 points[2].z - points[0].z};
                Point normal = {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
                const float length =
                    std::sqrt(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z);
                if (length <= .00001f)
                {
                    continue;
                }
                normal = {normal.x / length, normal.y / length, normal.z / length};
                Face(points, normal, {part.color[0], part.color[1], part.color[2], part.color[3]},
                     part.emission);
            }
        }

        void Limb(Ashen::WandAnimation::Point a, Ashen::WandAnimation::Point b, float width, Color color)
        {
            // Four narrow axis-aligned blocks preserve the existing voxel silhouette along the arm.
            for (int i = 0; i < 4; ++i)
            {
                const float t = (static_cast<float>(i) + .5f) / 4;
                const Point center = {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
                Block({center.x - width, center.y - width, center.z - width},
                      {center.x + width, center.y + width, center.z + width}, color);
            }
        }

        void AppendTo(std::vector<Vertex>& vertices)
        {
            // Sort visible body/equipment faces together so direction changes also change occlusion.
            std::stable_sort(faces.begin(), faces.end(), [](const CharacterFace& a, const CharacterFace& b)
                             { return a.depth < b.depth; });

            for (const CharacterFace& face : faces)
            {
                Quad(vertices, face.points[0], face.points[1], face.points[2], face.points[3], face.color,
                     face.emission);
            }
        }

      private:
        Point Rotate(Point point, bool normal) const
        {
            if (dead)
            {
                point = {point.x, point.z - (normal ? 0 : 32.0f), (normal ? 0 : 12.0f) - point.y};
            }

            return {right.x * point.x + forward.x * point.y, right.y * point.x + forward.y * point.y,
                    point.z};
        }

        void Face(std::array<Point, 4> points, Point normal, Color color, float emission)
        {
            const Point worldNormal = Rotate(normal, true);
            const float visibility = worldNormal.x * Ashen::CameraSin + worldNormal.y * Ashen::CameraCos +
                                     worldNormal.z * Ashen::CameraDepth;

            if (visibility <= .001f)
            {
                return;
            }

            float depth = 0;

            for (Point& point : points)
            {
                point = Rotate(point, false);
                depth +=
                    point.x * Ashen::CameraSin + point.y * Ashen::CameraCos + point.z * Ashen::CameraDepth;
            }

            const float light = worldNormal.z > .5f ? 1.18f : .76f + worldNormal.y * .20f;
            faces.push_back({points, Shade(color, emission > 1 ? 1 : light), emission, depth * .25f});
        }

        Ashen::Vec2 forward;
        Ashen::Vec2 right;
        bool dead;
        std::vector<CharacterFace> faces;
    };

    void PlayerClothing(CharacterMesh& mesh, unsigned armor, unsigned frame, bool dead, unsigned castFrame)
    {
        const auto pose = Ashen::WandAnimation::Sample(frame, castFrame, dead);
        const float steps[] = {0, 5, 0, -5};
        const float step = dead ? 0 : steps[frame % 4];
        const float bob = !dead && frame % 2 ? 2.f : 0;
        const Color paper = {1, .92f, .85f, 1}, rose = {.96f, .49f, .73f, 1};
        for (unsigned slot = 0; slot < Ashen::ArmorSlotCount; ++slot)
        {
            const unsigned tier = (armor >> (slot * 2)) & 3u;
            if (!tier)
            {
                continue;
            }
            if (armor & (1u << (Ashen::ArmorSlotCount * 2 + slot)))
            {
                const Color pink = {.96f,.48f,.66f,1}, red = {.65f,.09f,.20f,1};
                switch (static_cast<Ashen::ArmorSlot>(slot))
                {
                case Ashen::ArmorSlot::Head:
                    for (int side : {-1,1})
                    {
                        const float x = side*18.f;
                        mesh.Block({x-6,-1,72+bob},{x-1,6,81+bob},red);
                        mesh.Block({x+1,-1,72+bob},{x+6,6,81+bob},red);
                    }
                    break;
                case Ashen::ArmorSlot::Chest:
                    mesh.Block({-11,-8.6f,29+bob},{11,8.6f,46+bob},pink);
                    mesh.Block({-12,-9,43+bob},{12,9,48+bob},paper);
                    mesh.Block({-8,9,37+bob},{-1,12,44+bob},red);
                    mesh.Block({1,9,37+bob},{8,12,44+bob},red);
                    mesh.Limb(pose.shoulder,pose.elbow,3.4f,paper);
                    mesh.Block({11,-step-5,36+bob},{20,-step+5,47+bob},paper);
                    break;
                case Ashen::ArmorSlot::Legs:
                    mesh.Block({-21,-13,19+bob},{21,13,23+bob},paper);
                    mesh.Block({-19,-12,23+bob},{19,12,28+bob},pink);
                    mesh.Block({-14,-9,28+bob},{14,9,32+bob},pink);
                    for (int side : {-1,1})
                    {
                        const float x=side*6.f,swing=step*side,lift=(std::max)(0.f,swing*.6f);
                        mesh.Block({x-3.4f,swing-3.4f,8+lift},{x+3.4f,swing+3.4f,25+bob},paper);
                    }
                    break;
                case Ashen::ArmorSlot::Hands:
                    mesh.Block({pose.hand.x-3.5f,pose.hand.y-3.5f,pose.hand.z-4},{pose.hand.x+3.5f,pose.hand.y+3.5f,pose.hand.z+8},paper);
                    mesh.Block({11.5f,-step-3.5f,23+bob},{18.5f,-step+3.5f,35+bob},paper);
                    break;
                case Ashen::ArmorSlot::Feet:
                    for (int side : {-1,1})
                    {
                        const float x=side*6.f,swing=step*side,lift=(std::max)(0.f,swing*.6f);
                        mesh.Block({x-4.4f,swing-4.4f,lift},{x+4.4f,swing+7.8f,9+lift},red);
                        mesh.Block({x-3.8f,swing-4.4f,9+lift},{x+3.8f,swing+1.5f,13+lift},red);
                    }
                    break;
                default: break;
                }
                continue;
            }
            const Color fabric = tier == 3   ? Color{.64f, .43f, .85f, 1}
                                 : tier == 2 ? Color{.74f, .69f, .94f, 1}
                                             : Color{.94f, .72f, .84f, 1};
            switch (static_cast<Ashen::ArmorSlot>(slot))
            {
            case Ashen::ArmorSlot::Head:
                if (tier == 2)
                {
                    mesh.Block({-14, 6, 72 + bob}, {14, 10, 76 + bob}, fabric);
                    mesh.Block({-3, 10, 70 + bob}, {3, 13, 79 + bob}, Gold, 1.3f);
                }
                else
                {
                    const Color ribbon = tier == 3 ? rose : fabric;
                    mesh.Block({10, 5, 70 + bob}, {18, 11, 76 + bob}, ribbon);
                    mesh.Block({18, 5, 70 + bob}, {25, 11, 76 + bob}, ribbon);
                    mesh.Block({15, 10, 68 + bob}, {20, 13, 78 + bob}, Gold, 1.4f);
                    for (int side : {-1, 1})
                    {
                        const float x = side * 18.f, sway = step * side * .45f;
                        mesh.Block({x - 5, -9 + sway, 65 + bob}, {x + 5, -1 + sway, 70 + bob}, ribbon);
                    }
                }
                break;
            case Ashen::ArmorSlot::Chest:
                mesh.Block({-15, -10, 21 + bob}, {15, 10, 27 + bob}, paper);
                mesh.Block({-13, -9, 27 + bob}, {13, 9, 33 + bob}, fabric);
                mesh.Block({-10.5f, -7.5f, 33 + bob}, {10.5f, 7.5f, 46 + bob}, fabric);
                mesh.Block({-12, -8, 43 + bob}, {12, 8, 48 + bob}, paper);
                mesh.Block({-8, 8, 37 + bob}, {-1, 11, 43 + bob}, rose);
                mesh.Block({1, 8, 37 + bob}, {8, 11, 43 + bob}, rose);
                mesh.Block({-2, 10, 38 + bob}, {2, 13, 42 + bob}, Gold, 1.3f);
                mesh.Block({-2, 8, 27 + bob}, {2, 10, 37 + bob}, rose);
                mesh.Limb(pose.shoulder, pose.elbow, 3.3f, paper);
                mesh.Block({11.5f, -step - 4.5f, 35 + bob}, {18.5f, -step + 4.5f, 46.5f + bob}, paper);
                break;
            case Ashen::ArmorSlot::Legs:
            case Ashen::ArmorSlot::Feet:
                for (int side : {-1, 1})
                {
                    const float x = side * 6.f, swing = step * side, lift = (std::max)(0.f, swing * .6f);
                    if (slot == static_cast<unsigned>(Ashen::ArmorSlot::Legs))
                    {
                        mesh.Block({x - 3.3f, swing - 3.3f, 7 + lift}, {x + 3.3f, swing + 3.3f, 26.5f + bob},
                                   tier == 3 ? paper : fabric);
                    }
                    else
                    {
                        mesh.Block({x - 4.3f, swing - 4.3f, lift}, {x + 4.3f, swing + 7.3f, 8.5f + lift},
                                   tier == 3 ? rose : fabric);
                        mesh.Block({x - 2, swing + 7.4f, 5 + lift}, {x + 2, swing + 8, 7 + lift}, paper);
                    }
                }
                break;
            case Ashen::ArmorSlot::Hands:
                mesh.Block({pose.hand.x - 3.1f, pose.hand.y - 3.1f, pose.hand.z - 4},
                           {pose.hand.x + 3.1f, pose.hand.y + 3.1f, pose.hand.z + 4},
                           tier == 3 ? paper : fabric);
                mesh.Block({11.7f, -step - 3.3f, 24.5f + bob}, {18.3f, -step + 3.3f, 33 + bob},
                           tier == 3 ? paper : fabric);
                break;
            default:
                break;
            }
        }
    }
} // namespace

void AshenGeometry::Building(std::vector<Vertex>& vertices, bool chapel, bool lit, unsigned variant,
                             float footprintScale)
{
    // The new art keeps the authoritative solid footprint and entrances unchanged.
    const float w = (chapel ? 44.f : 38.f) * footprintScale, d = (chapel ? 38.f : 28.f) * footprintScale;
    const float h = chapel ? 132.f : 88.f, roof = chapel ? 66.f : 48.f;
    const Color plaster = {.89f, .80f, .82f, 1};
    const Color roofs[] = {
        {.51f, .33f, .72f, 1}, {.65f, .36f, .65f, 1}, {.35f, .44f, .69f, 1}, {.43f, .29f, .61f, 1}};
    const Color slate = roofs[variant % 4];
    const Color window = lit ? Color{1, .78f, .39f, 1} : Color{.54f, .45f, .66f, 1};
    const float light = lit ? 2.3f : 1;
    Box(vertices, {-w, -d, 0}, {w, d, h}, plaster);
    Box(vertices, {-w - 2, -d - 2, 0}, {w + 2, d + 2, 8}, Stone);
    for (float x : {-w, 0.f, w - 4})
    {
        Front(vertices, x, d, 8, 4, h - 8, Wood);
    }
    for (float y : {-d, 0.f, d - 4})
    {
        Side(vertices, w, y, 8, 4, h - 8, Wood);
    }
    Front(vertices, -w, d, h - 8, w * 2, 6, Wood);
    Side(vertices, w, -d, h - 8, d * 2, 6, Wood);
    Front(vertices, -w, d, 48, w * 2, 4, Wood);
    Side(vertices, w, -d, 48, d * 2, 4, Wood);
    Front(vertices, -12, d + 1, 8, 24, 38, Dark);
    Front(vertices, -9, d + 2, 8, 18, 34, {.42f, .26f, .42f, 1});
    Front(vertices, 5, d + 3, 23, 2, 3, Gold);
    Box(vertices, {-15, d, 0}, {15, d + 6, 5}, Stone);
    for (int side : {-1, 1})
    {
        const float x = side * (w - 15) - 6;
        Front(vertices, x - 3, d + 1, h - 37, 18, 27, Wood);
        Front(vertices, x, d + 2, h - 34, 12, 21, window, light);
        Front(vertices, x + 5, d + 3, h - 34, 2, 21, Wood);
        Front(vertices, x, d + 3, h - 25, 12, 2, Wood);
        Box(vertices, {x - 3, d + 1, h - 43}, {x + 15, d + 7, h - 38}, Wood);
        for (int flower = 0; flower < 3; ++flower)
        {
            const float fx = x + flower * 5.f;
            Front(vertices, fx, d + 8, h - 38, 3, 5, {.31f, .53f, .46f, 1});
            Front(vertices, fx - 1, d + 9, h - 34, 5, 4, {.96f, .50f, .72f, 1});
        }
    }
    Side(vertices, w + 1, -13, h - 38, 26, 27, Wood);
    Side(vertices, w + 2, -10, h - 35, 20, 21, window, light);
    Side(vertices, w + 3, -1, h - 35, 2, 21, Wood);
    Side(vertices, w + 3, -10, h - 26, 20, 2, Wood);

    const float rx = w + 7, ry = d + 7;
    Triangle(vertices, {-rx, ry, h}, {rx, ry, h}, {0, ry, h + roof}, plaster);
    Front(vertices, -2, ry + 1, h, 4, roof - 5, Wood);
    for (int side : {-1, 1})
    {
        Quad(vertices, {0, -ry, h + roof}, {rx * side, -ry, h}, {rx * side, ry, h}, {0, ry, h + roof},
             Shade(slate, side > 0 ? .80f : 1.12f));
        for (int row = 0; row < 7; ++row)
        {
            const float a = (row + .5f) / 7, b = a + .035f;
            Quad(vertices, {rx * a * side, -ry, h + roof * (1 - a)}, {rx * b * side, -ry, h + roof * (1 - b)},
                 {rx * b * side, ry, h + roof * (1 - b)}, {rx * a * side, ry, h + roof * (1 - a)},
                 Shade(slate, 1.30f));
            for (int tile = 0; tile < 5; ++tile)
            {
                const float y = -ry + tile * ry * .4f + (row % 2) * 4;
                const float next = (std::min)(.98f, a + .1f);
                Quad(vertices, {rx * a * side, y, h + roof * (1 - a)},
                     {rx * next * side, y, h + roof * (1 - next)},
                     {rx * next * side, y + 1, h + roof * (1 - next)},
                     {rx * a * side, y + 1, h + roof * (1 - a)}, Shade(slate, .67f));
            }
        }
    }
    Box(vertices, {-3, -ry, h + roof - 1}, {3, ry, h + roof + 3}, Shade(slate, 1.25f));
    Box(vertices, {-w * .65f, -d * .6f, h + roof * .45f}, {-w * .65f + 10, -d * .6f + 10, h + roof * .85f},
        Stone);
    if (chapel)
    {
        Box(vertices, {-2, ry - 4, h + roof}, {2, ry, h + roof + 24}, Gold);
        Box(vertices, {-10, ry - 4, h + roof + 9}, {10, ry, h + roof + 13}, Gold);
        Front(vertices, -4, ry + 1, h + roof + 7, 8, 8, {.98f, .53f, .84f, 1}, 2.3f);
    }
}

void AshenGeometry::Rubble(std::vector<Vertex>& vertices)
{
    Box(vertices, {-11, -8, 0}, {8, 8, 17}, Stone);
    Box(vertices, {4, 1, 0}, {12, 9, 9}, Shade(Stone, .74f));
    Box(vertices, {-6, -5, 17}, {5, 4, 24}, Shade(Stone, 1.10f));
}

void AshenGeometry::Grave(std::vector<Vertex>& vertices)
{
    Box(vertices, {-17, -10, 0}, {17, 10, 5}, Shade(Stone, .80f));
    Box(vertices, {-10, -5, 5}, {10, 5, 12}, Stone);
    const Color crystal = {.78f, .58f, .95f, 1};
    Triangle(vertices, {-9, 5, 24}, {0, 5, 42}, {9, 5, 24}, crystal, 1.8f);
    Triangle(vertices, {-9, 5, 24}, {9, 5, 24}, {0, 5, 11}, Shade(crystal, .75f), 1.5f);
    Front(vertices, -2, 6, 20, 4, 12, Gold, 1.9f);
    Front(vertices, -6, 6, 24, 12, 4, Gold, 1.9f);
}

void AshenGeometry::Player(std::vector<Vertex>& vertices, unsigned frame, int facing, bool dead,
                           unsigned castFrame, unsigned armor, Ashen::ItemId weapon)
{
    Character(vertices, CharacterRole::Traveler, frame, facing, dead, false, castFrame, true, armor, weapon);
}

void AshenGeometry::Character(std::vector<Vertex>& vertices, CharacterRole role, unsigned frame, int facing,
                              bool dead, bool attacking, unsigned castFrame, bool wandHeld, unsigned armor,
                              Ashen::ItemId weapon)
{
    CharacterMesh mesh(facing, dead);
    const bool player = role == CharacterRole::Traveler;
    const bool enemy = role == CharacterRole::Enemy || role == CharacterRole::EnemyArcher ||
                       role == CharacterRole::EnemyHexer;
    const float stride[] = {0, 5, 0, -5};
    const float step = dead ? 0 : stride[frame % 4];
    const float bob = !dead && frame % 2 ? 2.f : 0.f;
    const Color paper = {1, .92f, .85f, 1}, rose = {.96f, .49f, .73f, 1};
    const Color skin = {.98f, .79f, .73f, 1};
    const Color violet = {.64f, .43f, .85f, 1};
    const float liftWeapon = attacking && !dead ? 8.f : 0;

    if (role == CharacterRole::Enemy)
    {
        // Starshade: a squat crystal slime, with the same collision and combat identity as before.
        mesh.Block({-14, -10, 4 + bob}, {14, 10, 30 + bob}, {.37f, .25f, .54f, 1});
        mesh.Block({-18, -8, 8 + bob}, {18, 8, 23 + bob}, {.43f, .30f, .63f, 1});
        mesh.Block({-10, -8, 30 + bob}, {10, 8, 39 + bob}, {.54f, .38f, .74f, 1});
        mesh.Block({-8, -4, 39 + bob}, {-3, 1, 49 + bob + liftWeapon}, rose, 1.5f);
        mesh.Block({3, -3, 39 + bob}, {7, 1, 46 + bob}, violet, 1.5f);
        mesh.Block({-9, 10, 20 + bob}, {-4, 12, 26 + bob}, paper, 1.5f);
        mesh.Block({4, 10, 20 + bob}, {9, 12, 26 + bob}, paper, 1.5f);
        mesh.Block({-3, 10, 13 + bob}, {3, 12, 15 + bob}, Dark);
        mesh.Block({-15, step - 6, 0}, {-5, step + 5, 8}, Dark);
        mesh.Block({5, -step - 6, 0}, {15, -step + 5, 8}, Dark);
        mesh.AppendTo(vertices);
        return;
    }

    Color cloth = violet, trim = paper, hair = {.39f, .28f, .52f, 1};
    switch (role)
    {
    case CharacterRole::Traveler:
        hair = (armor & (1u << (Ashen::ArmorSlotCount*2))) ? Color{.99f,.59f,.64f,1}
                                                         : Color{.72f,.52f,.90f,1};
        break;
    case CharacterRole::Merchant:
        cloth = {.74f, .40f, .65f, 1};
        trim = Gold;
        break;
    case CharacterRole::Hunter:
        cloth = {.28f, .55f, .50f, 1};
        trim = {.73f, .89f, .69f, 1};
        break;
    case CharacterRole::Raider:
        cloth = {.49f, .26f, .46f, 1};
        trim = rose;
        break;
    case CharacterRole::Guardian:
        cloth = {.43f, .48f, .71f, 1};
        break;
    case CharacterRole::Giver:
        cloth = {.39f, .61f, .55f, 1};
        break;
    case CharacterRole::Settler:
        cloth = {.62f, .43f, .67f, 1};
        hair = {.40f, .23f, .32f, 1};
        break;
    case CharacterRole::Wanderer:
        cloth = {.38f, .46f, .68f, 1};
        break;
    case CharacterRole::EnemyArcher:
        cloth = {.29f, .31f, .48f, 1};
        trim = {.91f, .63f, .47f, 1};
        break;
    case CharacterRole::EnemyHexer:
        cloth = {.39f, .23f, .58f, 1};
        trim = {.71f, .55f, .92f, 1};
        break;
    default:
        break;
    }

    for (int side : {-1, 1})
    {
        const float x = side * 6.f, swing = step * side, lift = (std::max)(0.f, swing * .6f);
        mesh.Block({x - 4, swing - 4, lift}, {x + 4, swing + 7, 8 + lift}, player ? skin : Dark);
        mesh.Block({x - 3, swing - 3, 8 + lift}, {x + 3, swing + 3, 26 + bob}, player ? skin : trim);
        if (side < 0 && wandHeld)
        {
            const auto pose = Ashen::WandAnimation::Sample(frame, castFrame, dead);
            mesh.Limb(pose.shoulder, pose.elbow, 2.7f, skin);
            mesh.Limb(pose.elbow, pose.hand, 2.5f, skin);
        }
        else
        {
            const float xArm = side * 15.f, z = side > 0 ? liftWeapon : 0;
            mesh.Block({xArm - 3, -swing - 4, 32 + bob + z}, {xArm + 3, -swing + 4, 46 + bob + z},
                       player ? skin : cloth);
            mesh.Block({xArm - 3, -swing - 3, 25 + bob + z}, {xArm + 3, -swing + 3, 33 + bob + z}, skin);
        }
    }
    if (player)
    {
        // The body carries only plain white undergarments. Every visible costume piece is a removable layer.
        const Color underwear = {1, 1, 1, 1};
        mesh.Block({-10, -7, 27 + bob}, {10, 7, 47 + bob}, skin);
        mesh.Block({-4, -4, 47 + bob}, {4, 4, 53 + bob}, skin);
        mesh.Block({-11, -8, 21 + bob}, {11, 8, 29 + bob}, underwear);
        mesh.Block({-9, -7, 18 + bob}, {-2, 7, 23 + bob}, underwear);
        mesh.Block({2, -7, 18 + bob}, {9, 7, 23 + bob}, underwear);
        mesh.Block({-10, -7, 33 + bob}, {10, 7, 44 + bob}, underwear);
        mesh.Block({-8, -7, 44 + bob}, {-4, 7, 48 + bob}, underwear);
        mesh.Block({4, -7, 44 + bob}, {8, 7, 48 + bob}, underwear);
        for (int side : {-1, 1})
        {
            const float x = side * 18.f, sway = step * side * .45f;
            mesh.Block({x - 4, -9 + sway, 40 + bob}, {x + 4, -3 + sway, 70 + bob}, hair);
            mesh.Block({x - 3, -8 + sway, 34 + bob}, {x + 3, -2 + sway, 44 + bob}, hair);
        }
    }
    else
    {
        mesh.Block({-12, -8, 21 + bob}, {12, 8, 30 + bob}, cloth);
        mesh.Block({-10, -7, 30 + bob}, {10, 7, 46 + bob}, cloth);
        mesh.Block({-12, -8, 43 + bob}, {12, 8, 48 + bob}, trim);
        mesh.Block({-11, -8, 29 + bob}, {11, 8, 32 + bob}, Dark);
        mesh.Block({-2, 8, 30 + bob}, {2, 10, 34 + bob}, Gold);
    }

    // Large head and stepped hair clusters form a 35–40-pixel tall chibi character at native resolution.
    mesh.Block({-13, -9, 50 + bob}, {13, 9, 72 + bob}, enemy ? cloth : hair);
    mesh.Block({-11, 9, 52 + bob}, {11, 11, 70 + bob}, enemy ? Dark : skin);
    mesh.Block({-13, -9, 71 + bob}, {13, 8, 77 + bob}, enemy ? cloth : hair);
    mesh.Block({-15, -7, 51 + bob}, {-11, 11, 71 + bob}, enemy ? cloth : hair);
    mesh.Block({11, -7, 51 + bob}, {15, 11, 71 + bob}, enemy ? cloth : hair);
    mesh.Block({-11, 10, 68 + bob}, {-3, 12, 73 + bob}, enemy ? cloth : hair);
    mesh.Block({0, 10, 69 + bob}, {9, 12, 74 + bob}, enemy ? cloth : hair);
    const Color eyes = enemy ? trim : Color{.28f, .15f, .45f, 1};
    mesh.Block({-8, 11, 58 + bob}, {-3, 13, 65 + bob}, eyes, enemy ? 1.7f : 1);
    mesh.Block({3, 11, 58 + bob}, {8, 13, 65 + bob}, eyes, enemy ? 1.7f : 1);
    if (!enemy)
    {
        mesh.Block({-7, 13, 63 + bob}, {-5, 14, 65 + bob}, paper);
        mesh.Block({4, 13, 63 + bob}, {6, 14, 65 + bob}, paper);
        mesh.Block({-10, 11, 55 + bob}, {-7, 12, 57 + bob}, rose);
        mesh.Block({7, 11, 55 + bob}, {10, 12, 57 + bob}, rose);
    }
    if (role == CharacterRole::Merchant)
    {
        mesh.Block({-17, -12, 73 + bob}, {17, 12, 77 + bob}, cloth);
        mesh.Block({-10, -8, 77 + bob}, {10, 8, 85 + bob}, cloth);
        mesh.Block({-10, -8, 78 + bob}, {10, 8, 81 + bob}, Gold);
        mesh.Block({-7, 8, 22 + bob}, {7, 10, 42 + bob}, paper);
        mesh.Block({13, -step - 5, 17 + bob}, {23, -step + 5, 30 + bob}, Wood);
        mesh.Block({16, -step + 5, 21 + bob}, {20, -step + 7, 26 + bob}, Gold);
    }
    if (role == CharacterRole::Hunter || role == CharacterRole::EnemyArcher)
    {
        mesh.Block({17, 3, 22 + liftWeapon}, {21, 7, 58 + liftWeapon}, Wood);
        mesh.Block({12, 3, 20 + liftWeapon}, {18, 7, 26 + liftWeapon}, trim);
        mesh.Block({12, 3, 54 + liftWeapon}, {18, 7, 60 + liftWeapon}, trim);
        mesh.Block({11, 4, 23 + liftWeapon}, {12, 5, 57 + liftWeapon}, paper);
    }
    else if (role == CharacterRole::EnemyHexer)
    {
        mesh.Block({-19, -13, 74 + bob}, {19, 13, 78 + bob}, cloth);
        mesh.Block({-10, -8, 78 + bob}, {10, 8, 87 + bob}, cloth);
        mesh.Block({-5, -5, 87 + bob}, {5, 5, 94 + bob}, cloth);
        mesh.Block({-2, -2, 94 + bob}, {2, 2, 99 + bob}, trim);
        mesh.Block({16, 1, 10 + liftWeapon}, {19, 4, 71 + liftWeapon}, Wood);
        mesh.Block({12, -1, 69 + liftWeapon}, {23, 7, 80 + liftWeapon}, violet, 2.2f);
    }
    else if (role == CharacterRole::Guardian || role == CharacterRole::Raider)
    {
        mesh.Block({15, 1, 12 + liftWeapon}, {18, 4, 62 + liftWeapon}, Wood);
        mesh.Block({11, -2, 59 + liftWeapon}, {22, 7, 68 + liftWeapon}, trim, 1.6f);
    }
    else if (role == CharacterRole::Giver || role == CharacterRole::Settler)
    {
        mesh.Block({12, -step - 5, 14 + bob}, {23, -step + 5, 26 + bob}, Wood);
        mesh.Block({14, -step - 4, 26 + bob}, {21, -step + 4, 31 + bob}, rose);
    }
    if (role == CharacterRole::Wanderer || role == CharacterRole::Guardian || role == CharacterRole::Giver ||
        role == CharacterRole::Cautious)
    {
        mesh.Block({4, 9, 35 + bob}, {8, 11, 42 + bob}, {.57f, .90f, .83f, 1}, 1.7f);
    }
    if (player)
    {
        PlayerClothing(mesh, armor, frame, dead, castFrame);
        mesh.Parts(
            Ashen::WandAnimation::Geometry(weapon, Ashen::WandAnimation::Sample(frame, castFrame, dead)));
    }
    mesh.AppendTo(vertices);
}

void AshenGeometry::Equipment(std::vector<Vertex>& vertices, unsigned armor, Ashen::ItemId weapon,
                              unsigned frame, int facing, bool dead, unsigned castFrame, bool skeletonHand)
{
    const auto wandPose = Ashen::WandAnimation::Sample(frame, castFrame, dead);
    CharacterMesh mesh(facing, dead);
    const float stride[] = {0, 5, 0, -5};
    const float step = dead ? 0 : stride[frame % 4];
    const float bob = !dead && frame % 2 ? 2.f : 0.f;
    for (unsigned slot = 0; slot < Ashen::ArmorSlotCount; ++slot)
    {
        const auto tier = (armor >> (slot * 2)) & 3u;
        if (!tier)
        {
            continue;
        }
        const Color color = tier == 2 ? Color{.74f, .69f, .94f, 1} : Color{.94f, .72f, .84f, 1};
        switch (static_cast<Ashen::ArmorSlot>(slot))
        {
        case Ashen::ArmorSlot::Head:
            mesh.Block({-14, 6, 72 + bob}, {14, 10, 76 + bob}, color);
            mesh.Block({-3, 10, 70 + bob}, {3, 13, 78 + bob}, Gold, 1.2f);
            break;
        case Ashen::ArmorSlot::Chest:
            mesh.Block({-11, -8, 32 + bob}, {11, 8, 44 + bob}, color);
            mesh.Block({-3, 8, 36 + bob}, {3, 10, 42 + bob}, Gold);
            break;
        case Ashen::ArmorSlot::Legs:
        case Ashen::ArmorSlot::Feet:
            for (int side : {-1, 1})
            {
                const float x = side * 6.f, swing = step * side, lift = (std::max)(0.f, swing * .6f);
                if (slot == 2)
                {
                    mesh.Block({x - 4, swing - 4, 8 + lift}, {x + 4, swing + 4, 27 + bob}, color);
                }
                else
                {
                    mesh.Block({x - 5, swing - 5, lift}, {x + 5, swing + 8, 9 + lift}, color);
                }
            }
            break;
        case Ashen::ArmorSlot::Hands:
            if (!skeletonHand)
            {
                if (weapon != Ashen::ItemId::Count)
                {
                    mesh.Block({wandPose.hand.x - 4, wandPose.hand.y - 4, wandPose.hand.z - 4},
                               {wandPose.hand.x + 4, wandPose.hand.y + 4, wandPose.hand.z + 4}, color);
                }
                else
                {
                    mesh.Block({-19, step - 4, 23 + bob}, {-11, step + 4, 32 + bob}, color);
                }
            }
            mesh.Block({11, -step - 4, 23 + bob}, {19, -step + 4, 32 + bob}, color);
            break;
        default:
            break;
        }
    }
    mesh.Parts(Ashen::WandAnimation::Geometry(weapon, wandPose));
    mesh.AppendTo(vertices);
}
