#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "RenderProfiler.h"
#include "RenderBatch.h"
#include "DiskMeshCache.h"
#include <chrono>
#include "Dependencies/glew.h"
#include "DarkAgeRenderer.h"
#include "DarkAgeGeometry.h"
#include "ChapterGeometry.h"
#include "BlenderAssets.h"
#include "AssetCatalog.h"
#include "PoseMeshWorker.h"
#include "UiTextAtlas.h"
#include <iterator>
#include "PostProcessing.h"
#include "MeshCache.h"
#include "ShaderProgram.h"
#include "WorldLayout.h"
#include "WorldAtlas.h"
#include "WorldScenery.h"
#include "RegionalMonsterGeometry.h"
#include "TownBossActors.h"
#include "TownBossGeometry.h"
#include "ActorNameplates.h"
#include "MonsterArchetypes.h"
#include "WandPose.h"
#include "Facing.h"
#include "MagicalTheme.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace
{
    using namespace Ashen;
    using AshenRenderer::Color;
    using Vertex = MeshCache::Vertex;
    const Color Ink = MagicalTheme::Deep;
    const Color Stone = {.45f, .40f, .60f, 1};
    const Color StoneLight = {.72f, .65f, .79f, 1};
    const Color Wood = {.27f, .18f, .34f, 1};
    const Color Gold = MagicalTheme::Paper;
    GLuint program = 0, vao = 0, vbo = 0;
    GLint modeLocation = -1, cameraLocation = -1, pixelLocation = -1, anchorLocation = -1;
    GLint meshLocation = -1, textureLocation = -1, linearLocation = -1;
    GLint emissionScaleLocation = -1;
    GLint bossMotionLocation = -1, bossRigLocation = -1;
    GLint worldSpaceLocation = -1;
    GLint opacityLocation = -1;
    GLint scaleLocation = -1;
    GLint tintLocation = -1;
    GLint instancingLocation = -1, radianceLocation = -1, localLocation = -1;
    RenderBatch::Instance current;
    GLuint currentTexture = 0;
    int currentTextureMode = 1, framebufferHeight = 700;
    int viewportX = 0, viewportY = 0, viewportWidth = 1280, viewportHeight = 720;
    std::vector<Vertex> vertices;
    std::uint64_t textFrame = 0;
    std::uint64_t worldFrame = 0;

    struct LastPose
    {
        MeshCache::Handle mesh;
        AssetCatalog::Prepared source;
        std::uint64_t frame = 0;
    };

    std::map<ActorId, LastPose> lastPoses;

    struct Texture
    {
        GLuint id;
        int width, height;
        std::uint64_t lastUse = 0;
        UiTextAtlas::Region region;
    };

    std::map<std::pair<std::wstring, int>, Texture> textCache;

    Vertex V(float x, float y, Color color, float emission = 1, float u = 0, float v = 0)
    {
        return {x, y, color.r, color.g, color.b, color.a, u, v, emission};
    }

    void Tri(float x, float y, float x2, float y2, float x3, float y3, Color color, float emission = 1)
    {
        vertices.push_back(V(x, y, color, emission));
        vertices.push_back(V(x2, y2, color, emission));
        vertices.push_back(V(x3, y3, color, emission));
    }

    void Rect(float x, float y, float w, float h, Color color, float emission = 1)
    {
        Tri(x, y, x + w, y, x + w, y + h, color, emission);
        Tri(x, y, x + w, y + h, x, y + h, color, emission);
    }

    void Disc(float x, float y, float rx, float ry, Color color, float emission = 1)
    {
        for (float dy = -ry; dy < ry; dy += 4)
        {
            float t = (dy + 2) / ry;
            float half = std::floor(rx * std::sqrt((std::max)(0.0f, 1 - t * t)) / 2) * 2;

            if (half > 0)
            {
                Rect(x - half, y + dy, half * 2, (std::min)(4.0f, ry - dy), color, emission);
            }
        }
    }

    void Upload()
    {
        if (vertices.empty())
        {
            return;
        }
        RenderBatch::Flush("fallback");
        glUseProgram(program);
        glUniform1i(instancingLocation, 0);
        glUniform2f(meshLocation, current.x, current.y);
        glUniform2f(anchorLocation, current.x, current.y);
        glUniform2f(scaleLocation, current.sx, current.sy);
        glUniform2f(localLocation, current.localX, current.localY);
        glUniform4f(bossMotionLocation, current.bossTime, current.bossCharge, current.bossStrike,
                    current.bossPhase);
        glUniform4f(bossRigLocation, current.bossForwardX, current.bossForwardY, current.bossYaw,
                    current.bossFamily);
        glUniform4f(tintLocation, current.r, current.g, current.b, current.a);
        glUniform1i(modeLocation, static_cast<int>(current.projection));
        glUniform1f(opacityLocation, current.opacity);
        glUniform1f(emissionScaleLocation, current.emissionScale);
        glUniform1f(radianceLocation, current.radiance);
        glUniform1i(textureLocation, currentTexture ? currentTextureMode : 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, currentTexture);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        const auto bytes = vertices.size() * sizeof(Vertex);
        glBufferData(GL_ARRAY_BUFFER, bytes, vertices.data(), GL_STREAM_DRAW);
        RenderProfiler::Uploaded(bytes);
        RenderProfiler::Event("fallback_draw", "cache admission failed", bytes);
        RenderProfiler::DrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.size()));
        vertices.clear();
    }

    void Transform(Vec2 anchor, int projection)
    {
        current = {};
        current.x = anchor.x;
        current.y = anchor.y;
        current.projection = static_cast<float>(projection);
        currentTexture = 0;
        currentTextureMode = 1;
    }

    template <typename Builder>
    void DrawCachedMesh(const MeshCache::Key& key, Builder build, bool persist = true)
    {
        auto mesh = MeshCache::Find(key, persist);
        if (!mesh)
        {
            vertices.clear();
            const auto start = std::chrono::steady_clock::now();
            build();
            const double ms =
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            RenderProfiler::MeshBuilt(vertices.size(), ms);
            RenderProfiler::Event("mesh_build", DiskMeshCache::KeyName(key), vertices.size() * sizeof(Vertex),
                                  ms);
            mesh = MeshCache::Store(key, vertices, persist, persist);
            if (!mesh)
            {
                // Release leases before retrying eviction; never overwrite geometry still queued for drawing.
                RenderBatch::Flush("cache_pressure");
                mesh = MeshCache::Store(key, vertices, persist, persist);
            }
        }
        if (mesh)
        {
            RenderBatch::Submit(mesh, current, currentTexture, currentTextureMode);
            vertices.clear();
        }
        else
        {
            Upload();
        }
    }

    void Quad(float x, float y, float width, float height, Color color, float radiance = 1,
              GLuint texture = 0, int textureMode = 1)
    {
        if (width <= 0 || height <= 0 || color.a <= 0)
        {
            return;
        }
        const auto saved = current;
        const auto savedTexture = currentTexture;
        const auto savedMode = currentTextureMode;
        current.localX = x;
        current.localY = y;
        current.sx = width;
        current.sy = height;
        current.r = color.r;
        current.g = color.g;
        current.b = color.b;
        current.a = color.a;
        current.radiance = radiance;
        currentTexture = texture;
        currentTextureMode = textureMode;
        MeshCache::Key key = {};
        key[0] = 0x55495144;
        DrawCachedMesh(key,
                       []()
                       {
                           const Color white = {1, 1, 1, 1};
                           vertices = {V(0, 0, white, 1, 0, 0), V(1, 0, white, 1, 1, 0),
                                       V(1, 1, white, 1, 1, 1), V(0, 0, white, 1, 0, 0),
                                       V(1, 1, white, 1, 1, 1), V(0, 1, white, 1, 0, 1)};
                       });
        current = saved;
        currentTexture = savedTexture;
        currentTextureMode = savedMode;
    }

    void UiQuad(float x, float y, float width, float height, Color color, GLuint texture = 0,
                int textureMode = 1)
    {
        Transform({x, y}, 0);
        Quad(0, 0, width, height, color, 1, texture, textureMode);
    }

    Texture MakeText(const std::wstring& s, int size)
    {
        RenderProfiler::TextBuilt();
        Texture result = {0, 0, 0};
        HDC dc = CreateCompatibleDC(NULL);

        if (!dc)
        {
            return result;
        }

        const int fontSize = size;
        HFONT font = CreateFontW(-fontSize, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                 OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH,
                                 L"Malgun Gothic");

        if (!font)
        {
            DeleteDC(dc);
            return result;
        }

        HGDIOBJ oldFont = SelectObject(dc, font);
        SIZE extent = {};
        GetTextExtentPoint32W(dc, s.c_str(), static_cast<int>(s.size()), &extent);
        result.width = (std::max)(1, static_cast<int>(extent.cx) + 4);
        result.height = (std::max)(fontSize + 2, static_cast<int>(extent.cy) + 4);
        BITMAPINFO info = {};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = result.width;
        info.bmiHeader.biHeight = -result.height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        void* pixels = NULL;
        HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, NULL, 0);

        if (bitmap)
        {
            HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
            PatBlt(dc, 0, 0, result.width, result.height, BLACKNESS);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(255, 255, 255));
            TextOutW(dc, 2, 0, s.c_str(), static_cast<int>(s.size()));
            GdiFlush();
            // Keep grayscale coverage only: no ClearType color fringes and no low-resolution enlargement.
            std::vector<unsigned char> coverage(static_cast<std::size_t>(result.width) * result.height);
            const auto* bgra = static_cast<const unsigned char*>(pixels);
            for (std::size_t i = 0; i < coverage.size(); ++i)
            {
                coverage[i] = bgra[i * 4 + 2];
            }
            result.region = UiTextAtlas::Upload(result.width, result.height, coverage.data());
            result.id = result.region.texture;
            SelectObject(dc, oldBitmap);
            DeleteObject(bitmap);
        }

        SelectObject(dc, oldFont);
        DeleteObject(font);
        DeleteDC(dc);
        return result;
    }

    void Ground(const Game& game, const WorldActor& actor)
    {
        if (const auto* region = TownBossWorld::At(actor.chunk))
        {
            TownBossGeometry::Arena(vertices, region->town);
            return;
        }
        unsigned biome = game.Biome(actor.chunk);
        const bool authored = WorldAtlas::Contains(actor.chunk);
        const auto terrain = authored ? WorldAtlas::Surface(actor.chunk) : WorldAtlas::Terrain::Forest;
        const bool village = game.society.IsVillage(actor.chunk);

        for (int row = 0; row < 24; ++row)
        {
            for (int col = 0; col < 24; ++col)
            {
                auto h = game.Hash(actor.chunk, row * 24 + col + 9000);
                float variation = (static_cast<float>(h % 5) - 2) * .003f;
                bool road = WorldLayout::Road(actor.chunk, col, row);
                Color color = road ? (village ? Color{.43f, .38f, .55f, 1} : Color{.30f, .30f, .43f, 1})
                              : biome == 1 ? Color{.15f, .25f, .32f, 1}
                              : biome == 2 ? Color{.26f, .22f, .37f, 1}
                                           : Color{.19f, .27f, .34f, 1};
                if (authored)
                {
                    if (terrain == WorldAtlas::Terrain::Water)
                    {
                        color = {.055f, .30f, .40f, 1};
                    }
                    else if (!road)
                    {
                        color = terrain == WorldAtlas::Terrain::Snow      ? Color{.78f, .86f, .93f, 1}
                                : terrain == WorldAtlas::Terrain::Sand    ? Color{.72f, .51f, .30f, 1}
                                : terrain == WorldAtlas::Terrain::Crystal ? Color{.44f, .34f, .59f, 1}
                                : terrain == WorldAtlas::Terrain::Meadow  ? Color{.43f, .52f, .33f, 1}
                                                                          : Color{.27f, .43f, .34f, 1};
                    }
                    else
                    {
                        color = {.70f, .63f, .51f, 1};
                    }
                }
                color.r += variation;
                color.g += variation;
                color.b += variation;
                float x = col * 32.0f, y = row * 32.0f;
                Rect(x, y, 32, 32, color);

                if (authored && terrain == WorldAtlas::Terrain::Water)
                {
                    if (h % 4 == 0)
                    {
                        Rect(x + 4, y + 12, 20, 2, {.12f, .43f, .52f, 1});
                    }
                    continue;
                }
                if (road && village)
                {
                    Rect(x + 2, y + 2, 26, 2, {.61f, .54f, .70f, 1});
                    Rect(x + (row % 2 ? 8 : 20), y + 2, 2, 22, {.27f, .24f, .39f, 1});
                    Rect(x + 3, y + 28, 25, 2, {.30f, .26f, .43f, 1});
                }
                else if (h % 4 == 0)
                {
                    Rect(x + 8, y + 18, 4, 8, {.31f, .46f, .43f, 1});
                    Rect(x + 14, y + 22, 2, 6, {.43f, .57f, .50f, 1});
                    if (h % 12 == 0)
                    {
                        Rect(x + 6, y + 15, 8, 4, {.83f, .44f, .68f, 1});
                        Rect(x + 8, y + 13, 4, 8, {.83f, .44f, .68f, 1});
                        Rect(x + 9, y + 16, 2, 2, {.99f, .79f, .51f, 1});
                    }
                }
                else if (biome == 1 && h % 6 == 0)
                {
                    Rect(x + 4, y + 8, 22, 10, {.13f, .20f, .23f, 1});
                    Rect(x + 8, y + 10, 12, 2, {.27f, .36f, .37f, 1});
                }
            }
        }

        if (TownWorld::Index(actor.chunk) >= 0)
        {
            Disc(384, 384, 112, 112, {.73f, .68f, .65f, 1});
            Disc(384, 384, 101, 101, {.45f, .44f, .56f, 1});
            Disc(384, 384, 86, 86, {.66f, .62f, .69f, 1});
            for (int i = 0; i < 8; ++i)
            {
                const float a = i * .785398163f, b = a + .392699082f, c = a - .392699082f;
                Tri(384 + std::cos(a) * 74, 384 + std::sin(a) * 74, 384 + std::cos(b) * 24,
                    384 + std::sin(b) * 24, 384 + std::cos(c) * 24, 384 + std::sin(c) * 24,
                    {.96f, .82f, .55f, 1});
            }
            Disc(384, 384, 13, 13, {.88f, .93f, .96f, 1});
        }
    }

    AshenGeometry::CharacterRole HeirRole(const Memory* memory)
    {
        using AshenGeometry::CharacterRole;

        if (!memory)
        {
            return CharacterRole::Wanderer;
        }

        switch (memory->nature)
        {
        case Nature::Guardian:
            return CharacterRole::Guardian;
        case Nature::Giver:
            return CharacterRole::Giver;
        case Nature::Cautious:
            return CharacterRole::Cautious;
        default:
            return CharacterRole::Wanderer;
        }
    }

    bool CharacterAttackPose(const Game& game, const WorldActor& actor)
    {
        if (actor.kind == Kind::Enemy || actor.kind == Kind::Quarry || actor.kind == Kind::Citizen)
        {
            return actor.windup > 0;
        }

        const Memory* memory = actor.kind == Kind::Heir ? game.MemoryAt(actor.memory) : nullptr;
        return memory && memory->nature == Nature::Guardian && actor.flash > 0;
    }

    constexpr unsigned ArrowDirections = 32;

    unsigned ArrowHeading(Vec2 velocity)
    {
        // Actor positions move through the camera's ground projection, while the arrow is an upright mesh.
        const Vec2 screen = {CameraCos * velocity.x - CameraSin * velocity.y,
                             CameraDepth * (CameraSin * velocity.x + CameraCos * velocity.y)};
        if (screen.x * screen.x + screen.y * screen.y < .000001f)
        {
            return 0;
        }
        const float angle = std::atan2(screen.y, screen.x);
        const int heading =
            static_cast<int>(std::lround(angle * static_cast<float>(ArrowDirections) / 6.283185307f));
        return static_cast<unsigned>((heading + static_cast<int>(ArrowDirections)) %
                                     static_cast<int>(ArrowDirections));
    }

    void Model(const Game& game, const WorldActor& actor, unsigned frame)
    {
        const bool lit = TownWorld::At(actor.chunk) >= 0; // Cosmetic window lights only.

        switch (actor.kind)
        {
        case Kind::Ground:
            Ground(game, actor);
            break;
        case Kind::TownBossGate:
            TownBossGeometry::Gate(vertices, static_cast<unsigned>(actor.slot));
            break;
        case Kind::TownBoss:
        {
            const auto* boss = dynamic_cast<const TownBossActor*>(&actor);
            const int facing = boss ? boss->Animation().MeshFacing() : actor.facing;
            TownBossGeometry::Append(vertices, static_cast<unsigned>(actor.slot), facing, false, false);
            break;
        }
        case Kind::Scenery:
            WorldScenery::Append(vertices, static_cast<WorldScenery::Style>(actor.variant),
                                 static_cast<unsigned>(actor.slot));
            break;
        case Kind::Residence:
            ChapterGeometry::Residence(vertices, actor.variant);
            break;
        case Kind::BellAltar:
            ChapterGeometry::Tower(vertices, game.chapter.Complete());
            break;
        case Kind::BellKeeper:
            ChapterGeometry::Keeper(vertices, actor.health <= game.chapter.BossMaximumHealth() * .5f);
            break;
        case Kind::Exploration:
        {
            const auto site = static_cast<WorldLayout::Site>(actor.variant);
            if (site == WorldLayout::Site::Camp)
            {
                Rect(-36, -3, 72, 8, Wood);
                Tri(0, -57, -34, -3, 34, -3, {.32f, .33f, .25f, 1});
                Tri(0, -57, 0, -3, 34, -3, {.21f, .24f, .22f, 1});
                Tri(0, -31, -10, -3, 10, -3, Ink);
                Rect(-2, -61, 4, 8, Wood);
            }
            else if (site == WorldLayout::Site::Ruins)
            {
                Rect(-54, -4, 108, 10, Stone);
                Rect(-42, -78, 17, 78, Stone);
                Rect(27, -59, 16, 59, Stone);
                Rect(-46, -83, 29, 10, StoneLight);
                Rect(22, -64, 25, 10, StoneLight);
                Rect(-26, -49, 18, 9, Stone);
                Rect(8, -34, 21, 8, Stone);
                Rect(-17, -18, 34, 18, {.23f, .28f, .28f, 1});
                Rect(-2, -16, 4, 11, {.52f, .67f, .65f, 1}, 1.3f);
            }
            else
            {
                Rect(-34, -1, 68, 8, {.15f, .22f, .18f, 1});
                for (int stem = 0; stem < 7; ++stem)
                {
                    const float x = -30.f + stem * 10;
                    const float height = 16.f + (stem % 3) * 7;
                    Rect(x, -height, 3, height, {.28f, .44f, .29f, 1});
                    Rect(x - 4, -height - 5, 11, 6, {.56f, .63f, .39f, 1});
                }
            }
            break;
        }
        case Kind::Waypoint:
        {
            const bool active = game.waypoints.Active(static_cast<unsigned>(actor.slot));
            const Color gem = active ? Color{.92f, .52f, .90f, 1} : Color{.40f, .31f, .53f, 1};
            const float emission = active ? 3.2f : 1;
            Rect(-26, -4, 52, 9, Stone);
            Rect(-20, -50, 7, 48, Stone);
            Rect(13, -50, 7, 48, Stone);
            Rect(-23, -54, 46, 7, {.30f, .34f, .36f, 1});
            Tri(0, -49, -9, -31, 0, -13, gem, emission);
            Tri(0, -49, 0, -13, 9, -31, gem, emission);
            Rect(-9, -4, 18, 3, gem, emission);
            break;
        }
        case Kind::MarketStall:
            Rect(-35, -28, 70, 28, Wood);
            Rect(-35, -60, 5, 65, StoneLight);
            Rect(30, -60, 5, 65, StoneLight);
            for (int stripe = 0; stripe < 8; ++stripe)
            {
                const Color color = stripe % 2 ? MagicalTheme::Rose : MagicalTheme::Paper;
                Rect(-40 + stripe * 10.f, -68, 10, 13, color);
                Rect(-40 + stripe * 10.f, -55, 10, stripe % 2 ? 6.f : 9.f, color);
            }
            Rect(-30, -29, 60, 5, StoneLight);
            Rect(-26, -38, 13, 9, {.98f, .76f, .47f, 1});
            Rect(-5, -40, 10, 11, MagicalTheme::Rose);
            Rect(13, -38, 12, 9, MagicalTheme::Lavender);
            Rect(17, -42, 4, 4, MagicalTheme::Paper);
            break;
        case Kind::FixedMerchant:
            AshenGeometry::Character(vertices, AshenGeometry::CharacterRole::Merchant, 0, 3);
            break;
        case Kind::Citizen:
        {
            const AshenGeometry::CharacterRole roles[] = {
                AshenGeometry::CharacterRole::Hunter, AshenGeometry::CharacterRole::Raider,
                AshenGeometry::CharacterRole::Merchant, AshenGeometry::CharacterRole::Cautious};
            AshenGeometry::Character(vertices, roles[actor.variant % 4], frame, actor.facing, false,
                                     CharacterAttackPose(game, actor));
            break;
        }
        case Kind::Quarry:
        case Kind::Enemy:
        {
            if (actor.variant >= 3)
            {
                RegionalMonsterGeometry::Append(vertices, actor.variant, frame, actor.facing,
                                                actor.windup > 0);
                break;
            }
            const auto type = Monsters::Get(actor.variant).type;
            const auto role = type == Monsters::Type::Archer  ? AshenGeometry::CharacterRole::EnemyArcher
                              : type == Monsters::Type::Hexer ? AshenGeometry::CharacterRole::EnemyHexer
                                                              : AshenGeometry::CharacterRole::Enemy;
            AshenGeometry::Character(vertices, role, frame, actor.facing, false, actor.windup > 0);
            break;
        }
        case Kind::House:
            AshenGeometry::Building(vertices, false, lit, actor.variant);
            break;
        case Kind::Chapel:
            AshenGeometry::Building(vertices, true, lit, actor.variant);
            break;
        case Kind::Tree:
        {
            Rect(-7, -80, 14, 85, Wood);
            Rect(-3, -76, 4, 72, {.46f, .31f, .47f, 1});
            const bool blossom = actor.variant % 3 == 1;
            const Color leaf = blossom ? Color{.64f, .41f, .72f, 1} : Color{.18f, .36f, .40f, 1};
            const Color light = blossom ? Color{.84f, .55f, .79f, 1} : Color{.29f, .48f, .49f, 1};
            Rect(-34, -87, 66, 28, leaf);
            Rect(-29, -106, 58, 34, leaf);
            Rect(-20, -119, 40, 27, leaf);
            Rect(-32, -94, 35, 15, light);
            Rect(-22, -112, 26, 14, light);
            Rect(7, -91, 23, 13, light);
            Rect(-26, -72, 51, 8, {.18f, .24f, .36f, 1});
            if (blossom)
            {
                Rect(-18, -104, 7, 4, MagicalTheme::Rose);
                Rect(9, -97, 6, 4, MagicalTheme::Paper);
                Rect(-7, -77, 6, 4, MagicalTheme::Rose);
            }
            break;
        }
        case Kind::Rubble:
            AshenGeometry::Rubble(vertices);
            break;
        case Kind::MonsterProjectile:
            if (Monsters::Get(actor.variant).type == Monsters::Type::Archer)
            {
                const auto first = vertices.size();
                Rect(-10, -2, 20, 4, {.73f, .53f, .25f, 1});
                Tri(15, 0, 6, -5, 6, 5, {.96f, .70f, .32f, 1}, 1.8f);
                Rect(-12, -5, 4, 10, {.48f, .32f, .17f, 1});
                const float angle = static_cast<float>(ArrowHeading(actor.velocity)) *
                                    (6.283185307f / static_cast<float>(ArrowDirections));
                const float cosine = std::cos(angle), sine = std::sin(angle);
                // Build each direction once; translation remains an instance parameter.
                for (auto index = first; index < vertices.size(); ++index)
                {
                    auto& vertex = vertices[index];
                    const float x = vertex.x, y = vertex.y;
                    vertex.x = x * cosine - y * sine;
                    vertex.y = x * sine + y * cosine - 33;
                }
            }
            else
            {
                const auto tint = Monsters::Palette(actor.variant);
                const Color magic = {tint[0], tint[1], tint[2], 1};
                Rect(-7, -39, 14, 14, magic, 2.f);
                Rect(-3, -43, 6, 22, MagicalTheme::Paper, 2.6f);
                Rect(-10, -35, 20, 6, magic, 2.1f);
            }
            break;
        case Kind::Projectile:
            Rect(-8, -34, 16, 4, MagicalTheme::Rose, 2.2f);
            Rect(-2, -40, 4, 16, MagicalTheme::Rose, 2.2f);
            Rect(-4, -36, 8, 8, MagicalTheme::Paper, 2.7f);
            break;
        case Kind::Drop:
        {
            const Color colors[] = {
                {.97f, .70f, .26f, 1}, {.86f, .29f, .33f, 1}, {.31f, .68f, .96f, 1}, {.65f, .40f, .95f, 1}};
            const Color color = colors[actor.variant % 4];
            const float x = actor.variant == static_cast<unsigned>(ItemKind::Experience) ? -8.0f : 8.0f;

            switch (static_cast<ItemKind>(actor.variant))
            {
            case ItemKind::Weapon:
                Rect(x - 1, -20, 2, 16, MagicalTheme::Paper, 1.4f);
                Rect(x - 7, -27, 14, 4, MagicalTheme::Rose, 2.0f);
                Rect(x - 2, -32, 4, 14, MagicalTheme::Rose, 2.0f);
                Rect(x - 2, -27, 4, 4, MagicalTheme::Paper, 2.4f);
                break;
            case ItemKind::Healing:
                Rect(x - 4, -24, 8, 6, StoneLight);
                Rect(x - 7, -18, 14, 13, color, 1.8f);
                Rect(x - 1, -17, 2, 10, StoneLight);
                Rect(x - 5, -13, 10, 2, StoneLight);
                break;
            case ItemKind::Experience:
                Rect(x - 4, -25, 8, 20, color, 2.6f);
                Rect(x - 8, -21, 16, 12, color, 2.1f);
                Rect(x - 2, -23, 4, 8, {.76f, .88f, 1, 1}, 2.8f);
                break;
            case ItemKind::Magnet:
                Rect(x - 9, -25, 5, 19, color, 2.0f);
                Rect(x + 4, -25, 5, 19, color, 2.0f);
                Rect(x - 9, -10, 18, 5, color, 2.0f);
                Rect(x - 9, -27, 5, 5, StoneLight);
                Rect(x + 4, -27, 5, 5, StoneLight);
                break;
            }
        }

        break;
        case Kind::Herb:
            Rect(-12, -3, 24, 7, {.18f, .29f, .33f, 1});
            Rect(-7, -20, 3, 21, MagicalTheme::Mint);
            Rect(5, -28, 3, 28, MagicalTheme::Mint);
            Rect(-13, -13, 12, 4, {.29f, .53f, .47f, 1});
            Rect(2, -17, 12, 4, {.29f, .53f, .47f, 1});
            Rect(-12, -23, 13, 5, MagicalTheme::Rose);
            Rect(-8, -27, 5, 13, MagicalTheme::Rose);
            Rect(1, -31, 13, 5, MagicalTheme::Lavender);
            Rect(5, -35, 5, 13, MagicalTheme::Lavender);
            Rect(-7, -23, 3, 3, MagicalTheme::Paper);
            Rect(6, -31, 3, 3, MagicalTheme::Paper);
            break;
        case Kind::Grave:
            AshenGeometry::Grave(vertices);
            break;
        case Kind::Player:
            AshenGeometry::Player(vertices, frame, actor.facing, game.Dead(), actor.CastFrame(),
                                  game.inventory.VisualArmorCode(), game.inventory.Equipped());
            break;
        case Kind::Settler:
            AshenGeometry::Character(vertices, AshenGeometry::CharacterRole::Settler, frame, actor.facing);
            break;
        case Kind::Heir:
            AshenGeometry::Character(vertices, HeirRole(game.MemoryAt(actor.memory)), frame, actor.facing,
                                     false, CharacterAttackPose(game, actor));
            break;
        }
    }

    bool OnScreen(const Game& game, const WorldActor& actor)
    {
        Vec2 position = actor.WorldPosition();
        const Vec2 camera = game.Camera();
        float padding = 300;

        if (actor.kind == Kind::Ground)
        {
            position.x += 384;
            position.y += 384;
            padding = 650;
        }

        const float x = CameraCos * (position.x - camera.x) - CameraSin * (position.y - camera.y) +
                        MagicalTheme::Width / 2;
        const float y =
            CameraDepth * (CameraSin * (position.x - camera.x) + CameraCos * (position.y - camera.y)) +
            MagicalTheme::Height / 2;

        return x >= -padding && x <= MagicalTheme::Width + padding && y >= -padding &&
               y <= MagicalTheme::Height + padding;
    }

    void Shadow(const Game& game, const WorldActor& actor)
    {
        if (actor.kind == Kind::Ground || actor.kind == Kind::Scenery)
        {
            return;
        }

        float radius = 16;

        switch (actor.kind)
        {
        case Kind::Residence:
            radius = 32;
            break;
        case Kind::BellAltar:
            radius = 40;
            break;
        case Kind::TownBoss:
            radius = TownBossWorld::Regions()[static_cast<unsigned>(actor.slot)].hitRadius * .85f;
            break;
        case Kind::TownBossGate:
            radius = 52;
            break;
        case Kind::BellKeeper:
            radius = 24;
            break;
        case Kind::House:
            radius = 48;
            break;
        case Kind::Chapel:
            radius = 60;
            break;
        case Kind::Tree:
            radius = 22;
            break;
        case Kind::Herb:
        case Kind::Drop:
            radius = 10;
            break;
        case Kind::Projectile:
        case Kind::MonsterProjectile:
            radius = 5;
            break;
        default:
            break;
        }

        const bool fallenPlayer = actor.kind == Kind::Player && game.Dead();

        if (fallenPlayer)
        {
            radius = 30;
        }

        // Contact shadows belong to the ground plane, not to the upright sprite plane.
        Transform(actor.WorldPosition(), 0);
        current.emissionScale = 1;
        current.opacity = 1;
        if (const auto* boss = dynamic_cast<const TownBossActor*>(&actor))
        {
            const float height = (std::max)(0.f, boss->VisualHeight());
            current.sx = current.sy = 1 - height / 500;
            current.opacity = (1 - height / 600) * (1 - boss->Animation().Pose().defeat);
        }

        MeshCache::Key key = {};
        key[0] = 0x53484145;
        key[1] = static_cast<unsigned>(radius);
        DrawCachedMesh(key,
                       [radius]()
                       {
                           Disc(8, 6, radius * 1.25f, radius, {.015f, .020f, .028f, .18f});
                           Disc(0, 0, radius, radius * .8f, {.015f, .020f, .028f, .22f});
                       });
    }

    float OcclusionOpacity(const Game& game, const WorldActor& actor)
    {
        if (game.Dead() ||
            (actor.kind != Kind::House && actor.kind != Kind::Chapel && actor.kind != Kind::Tree &&
             actor.kind != Kind::Residence && actor.kind != Kind::BellAltar && actor.kind != Kind::Scenery))
        {
            return 1;
        }

        const Vec2 position = actor.WorldPosition();
        const Vec2 hero = game.Hero().WorldPosition();
        const float dx = CameraCos * (hero.x - position.x) - CameraSin * (hero.y - position.y);
        const float dy =
            CameraDepth * (CameraSin * (hero.x - position.x) + CameraCos * (hero.y - position.y));
        const float height = actor.kind == Kind::Residence   ? 150.0f
                             : actor.kind == Kind::BellAltar ? 150.0f
                             : actor.kind == Kind::Chapel    ? 232.0f
                                                             : (actor.kind == Kind::House ? 150.0f : 124.0f);
        const float width = actor.kind == Kind::Tree ? 38.0f : 76.0f;

        return dy <= 0 && dy >= -height && std::fabs(dx) < width ? .38f : 1.0f;
    }

    MeshCache::Key ModelKey(const Game& game, const WorldActor& actor, unsigned frame)
    {
        MeshCache::Key key = {};
        key[0] = 0x41534849;
        key[1] = static_cast<unsigned>(actor.kind);

        // Include only inputs read by Model/Character. Position, time and opacity remain uniforms.
        switch (actor.kind)
        {
        case Kind::TownBossGate:
            key[2] = static_cast<unsigned>(actor.slot) + 1;
            key[9] = 2;
            break;
        case Kind::TownBoss:
        {
            const auto* boss = dynamic_cast<const TownBossActor*>(&actor);
            key[3] = static_cast<unsigned>(boss ? boss->Animation().MeshFacing() : actor.facing);
            key[5] = static_cast<unsigned>(actor.slot);
            key[9] = 3; // Immutable rigged rest pose; animation time is exclusively instance data.
            break;
        }
        case Kind::Waypoint:
            key[2] = game.waypoints.Active(static_cast<unsigned>(actor.slot)) ? 1 : 0;
            break;
        case Kind::Residence:
            key[2] = actor.variant % 4;
            key[9] = BlenderAssets::Revision("cottage_" + std::to_string(actor.variant % 4));
            break;
        case Kind::BellAltar:
            key[2] = game.chapter.Complete() ? 1 : 0;
            key[9] = BlenderAssets::Revision(game.chapter.Complete() ? "tower_lit" : "tower_dark");
            break;
        case Kind::BellKeeper:
            key[2] = actor.health <= game.chapter.BossMaximumHealth() * .5f ? 1 : 0;
            key[9] = BlenderAssets::Revision(key[2] ? "keeper_enraged" : "keeper_dark");
            break;
        case Kind::Ground:
        {
            const auto hash = game.Hash(actor.chunk);
            key[5] = static_cast<unsigned>(hash);
            key[6] = static_cast<unsigned>(hash >> 32);
            key[7] = game.Biome(actor.chunk);
            key[8] = TownWorld::Index(actor.chunk) >= 0 ? 2 : game.society.IsVillage(actor.chunk) ? 1 : 0;
            key[9] = 10; // Regional boss floors; definition identity is stable, time stays in uniforms.
            if (const auto* region = TownBossWorld::At(actor.chunk))
            {
                key[2] = region->town + 1;
            }
            key[8] |= TownBossWorld::Reserved(actor.chunk) ? 256u : 0u;
            if (WorldAtlas::Contains(actor.chunk))
            {
                key[7] |= (static_cast<unsigned>(WorldAtlas::Surface(actor.chunk)) + 1) << 8;
            }
            key[8] |= 4u * ((WorldLayout::Road(actor.chunk, 11, 0) ? 1u : 0u) |
                            (WorldLayout::Road(actor.chunk, 0, 11) ? 2u : 0u));
            break;
        }
        case Kind::Exploration:
            key[2] = actor.variant;
            break;
        case Kind::House:
        case Kind::Chapel:
            key[2] = actor.variant;
            key[3] = TownWorld::At(actor.chunk) >= 0 ? 1 : 0;
            break;
        case Kind::Scenery:
            key[2] = actor.variant;
            key[3] = static_cast<unsigned>(actor.slot);
            key[9] = 1;
            break;
        case Kind::Tree:
            key[2] = actor.variant % 2;
            break;
        case Kind::MonsterProjectile:
            key[2] = actor.variant;
            key[3] = Monsters::Get(actor.variant).type == Monsters::Type::Archer
                         ? ArrowHeading(actor.velocity)
                         : 0;
            key[9] = 1; // Invalidate the old upright arrow meshes on disk.
            break;
        case Kind::Drop:
            key[2] = actor.variant;
            break;
        case Kind::Player:
            key[2] = game.inventory.VisualArmorCode();
            key[3] = static_cast<unsigned>(game.inventory.Equipped());
            key[4] = frame;
            key[5] = actor.facing;
            key[6] = game.Dead() ? 1 : 0;
            key[7] = actor.CastFrame();
            key[9] = 3; // Body, removable clothing and held wand share face sorting and one cached mesh.
            break;
        case Kind::Citizen:
        case Kind::Quarry:
        case Kind::Enemy:
        case Kind::Settler:
        case Kind::Heir:
        {
            const Memory* memory = actor.kind == Kind::Heir ? game.MemoryAt(actor.memory) : nullptr;
            key[2] = actor.kind == Kind::Citizen || actor.kind == Kind::Enemy || actor.kind == Kind::Quarry
                         ? actor.variant
                         : 0;
            // Invalidate persisted citizen meshes after the profession-model change.
            key[9] = actor.kind == Kind::Citizen || actor.kind == Kind::Enemy || actor.kind == Kind::Quarry
                         ? 2
                         : 0;
            key[4] = frame;
            key[5] = memory ? static_cast<unsigned>(memory->nature) : 0;
            key[7] = static_cast<unsigned>(actor.facing);
            key[8] = CharacterAttackPose(game, actor) ? 1 : 0;
            break;
        }
        default:
            break;
        }

        return key;
    }

    void CitizenAttackEffect(const WorldActor& actor)
    {
        if (actor.kind != Kind::Citizen || actor.attackVisualSeconds <= 0)
        {
            return;
        }
        Transform(actor.WorldPosition(), 1);
        const Vec2 delta = {actor.attackVisualTarget.x - actor.position.x,
                            actor.attackVisualTarget.y - actor.position.y};
        const Vec2 end = {CameraCos * delta.x - CameraSin * delta.y,
                          CameraDepth * (CameraSin * delta.x + CameraCos * delta.y)};
        const float progress =
            (std::clamp)(1 - actor.attackVisualSeconds / WorldSociety::AttackVisualDuration, 0.0f, 1.0f);
        const Color color = actor.variant == static_cast<unsigned>(Profession::Raider)
                                ? Color{1, .40f, .24f, 1}
                                : Color{.60f, .91f, 1, 1};
        // Six instances of the shared unit quad show direction without rebuilding a mesh.
        const float head = (std::min)(1.0f, progress * 3);
        for (int i = 0; i < 6; ++i)
        {
            const float t = head - i * .10f;
            if (t < 0)
            {
                continue;
            }
            Color trail = color;
            trail.a = (1 - progress) * (1 - i * .12f);
            Quad(std::round(end.x * t / 2) * 2 - 3, std::round(end.y * t / 2) * 2 - 39, 6, 6, trail, 1.7f);
        }
        if (progress >= .25f)
        {
            Color impact = color;
            impact.a = (1 - progress) * 1.2f;
            const float spread = 4 + progress * 12;
            Quad(end.x - spread, end.y - 37, spread * 2, 4, impact, 2);
            Quad(end.x - 2, end.y - 35 - spread, 4, spread * 2, impact, 2);
        }
    }

    void MonsterAimEffect(const Game& game, const WorldActor& actor)
    {
        if ((actor.kind != Kind::Enemy && actor.kind != Kind::Quarry) || !actor.IsVisible() ||
            actor.health <= 0 || actor.windup <= 0 || !Monsters::Ranged(actor.variant))
        {
            return;
        }
        const Vec2 aim = game.ScenePosition(actor.attackAim);
        Transform(aim, 0);
        const auto palette = Monsters::Palette(actor.variant);
        const Color color = {palette[0], palette[1], palette[2], .75f};
        Quad(-13, -2, 26, 4, color, 1.3f);
        Quad(-2, -13, 4, 26, color, 1.3f);
        Transform(actor.WorldPosition(), 1);
        const float progress = (std::clamp)(1 - actor.windup / Monsters::Get(actor.variant).windup, 0.f, 1.f);
        const float chargeY = Monsters::Get(actor.variant).type == Monsters::Type::Hexer ? -124.f : -104.f;
        Quad(-21, chargeY, 42, 3, Ink);
        Quad(-21, chargeY, 42 * progress, 3, color, 1.4f);
    }

    void BossAttackEffect(const WorldActor& actor)
    {
        if (actor.kind != Kind::BellKeeper || (actor.windup <= 0 && actor.attackVisualSeconds <= 0))
        {
            return;
        }
        Vec2 anchor = actor.WorldPosition();
        anchor.x += actor.attackVisualTarget.x - actor.position.x;
        anchor.y += actor.attackVisualTarget.y - actor.position.y;
        Transform(anchor, 0);
        const Color color = actor.windup > 0 ? Color{1, .18f, .08f, .8f} : Color{1, .8f, .3f, .9f};
        // Shared unit-quad instances; no transient circle mesh.
        for (unsigned i = 0; i < 40; ++i)
        {
            const float angle = static_cast<float>(i) * .1570796327f;
            Quad(std::cos(angle) * actor.remainingRange - 3, std::sin(angle) * actor.remainingRange - 3, 6, 6,
                 color, 1.5f);
        }
        Quad(-12, -2, 24, 4, color, 1.5f);
        Quad(-2, -12, 4, 24, color, 1.5f);
    }

    void SelectPlayerParts(AssetCatalog::Request& request, const Game& game)
    {
        request.asset = "MG_Player_Modular";
        request.preserveOrigin = true;
        request.resolveDepth = true;
        const std::string prefix = "MG_Player_Modular__";
        const bool madokaHair = IsMadokaItem(game.inventory.VisualItem(ArmorSlot::Head));
        request.meshPrefixes = {prefix + "Base_Body_", prefix + "Base_Face_",
                                prefix + (madokaHair ? "Madoka_Hair_" : "Base_Hair_")};
        const char* slots[] = {"Head_", "Chest_", "Legs_", "Hands_", "Feet_"};
        const unsigned code = game.inventory.VisualArmorCode();
        for (unsigned slot = 0; slot < ArmorSlotCount; ++slot)
        {
            const auto tier = (code >> (slot * 2)) & 3u;
            if (tier)
            {
                const bool madoka = IsMadokaItem(game.inventory.VisualItem(static_cast<ArmorSlot>(slot)));
                request.meshPrefixes.push_back(
                    prefix + (madoka ? "Madoka_" : "Tier" + std::to_string(tier) + "_") + slots[slot]);
            }
        }
        const auto weapon = game.inventory.Equipped();
        if (weapon != ItemId::Count)
        {
            const unsigned index = weapon == ItemId::IronStaff    ? 1
                                   : weapon == ItemId::EmberStaff ? 2
                                   : weapon == ItemId::SteelStaff ? 3
                                                                  : 0;
            request.meshPrefixes.push_back(prefix + "Weapon" + std::to_string(index) + "_");
        }
    }

    AssetCatalog::Prepared ImportedModel(const Game& game, const WorldActor& actor)
    {
        if (!MagicalTheme::UseBlender())
        {
            return {};
        }
        AssetCatalog::Request request;
        request.seconds = actor.motionSeconds;
        request.clip = AssetCatalog::ClipName(WorldActor::MotionName(actor.motion));
        request.loop = WorldActor::Loops(actor.motion);
        request.previousClip = AssetCatalog::ClipName(WorldActor::MotionName(actor.previousMotion));
        request.previousSeconds = actor.previousMotionSeconds;
        request.previousLoop = WorldActor::Loops(actor.previousMotion);
        request.blend = (std::min)(1.f, actor.blendSeconds / .12f);
        request.suppressRootRotation =
            actor.motion == WorldActor::Motion::TurnLeft || actor.motion == WorldActor::Motion::TurnRight ||
            (request.blend < 1 && (actor.previousMotion == WorldActor::Motion::TurnLeft ||
                                   actor.previousMotion == WorldActor::Motion::TurnRight));
        // Pixel characters turn to their actual eight-way facing immediately.
        // Interpolated yaw would enqueue several obsolete orientations during every turn.
        request.yawRadians = Facing::Yaw(actor.facing);
        const bool gemdoka = AssetCatalog::RoleAsset("player", 0) == "MG_Player_Modular";
        request.preserveOrigin = gemdoka;
        switch (actor.kind)
        {
        case Kind::Player:
            if (!gemdoka || game.Dead())
            {
                return {};
            }
            SelectPlayerParts(request, game);
            if (actor.CastFrame())
            {
                request.upperClip = "Cast";
                request.upperSeconds = actor.CastFrame() * .4f / 8;
                request.upperLoop = false;
                request.upperRoot = "body";
            }
            break;
        case Kind::Citizen:
        {
            const auto* npc = game.society.Find(actor.memory);
            if (!npc)
            {
                return {};
            }
            request.asset = AssetCatalog::RoleAsset("citizen", actor.memory);
            if (gemdoka)
            {
                const char* jobs[] = {"MG_NPC_Hunter", "MG_NPC_Raider", "MG_NPC_Merchant", "MG_NPC_Cautious"};
                request.asset = jobs[static_cast<unsigned>(npc->profession) % 4];
            }
            const unsigned outfit = npc->profession == Profession::Hunter   ? 2
                                    : npc->profession == Profession::Raider ? 1
                                                                            : 0;
            request.parts = AssetCatalog::NpcParts(npc->id, outfit);
            if (actor.moving && npc->activity == Activity::Raid)
            {
                request.clip = AssetCatalog::ClipName("run");
            }
            break;
        }
        case Kind::Settler:
        case Kind::Heir:
            request.asset = gemdoka ? (actor.kind == Kind::Settler ? "MG_NPC_Settler" : "MG_NPC_Wanderer")
                                    : AssetCatalog::RoleAsset("citizen", actor.memory);
            request.parts = AssetCatalog::NpcParts(actor.memory, 0);
            break;
        case Kind::FixedMerchant:
            request.asset = gemdoka ? "MG_NPC_Merchant" : AssetCatalog::RoleAsset("shopkeeper", actor.memory);
            request.maximumFootprint = 70;
            break;
        case Kind::Enemy:
        case Kind::Quarry:
        {
            if (actor.variant >= 3)
            {
                return {}; // Regional creatures use their cached native 2.5D volume meshes.
            }
            const auto type = Monsters::Get(actor.variant).type;
            const char* role = type == Monsters::Type::Archer  ? "enemy_archer"
                               : type == Monsters::Type::Hexer ? "enemy_hexer"
                                                               : "enemy";
            request.asset = AssetCatalog::RoleAsset(role, game.Hash(actor.chunk, 410 + actor.slot));
            if (gemdoka)
            {
                request.asset = type == Monsters::Type::Archer  ? "MG_MOB_EnemyArcher"
                                : type == Monsters::Type::Hexer ? "MG_MOB_EnemyHexer"
                                                                : "MG_MOB_CrystalSlime";
            }
            request.maximumFootprint = 70;
            break;
        }
        case Kind::Residence:
        case Kind::House:
            request.asset =
                AssetCatalog::RoleAsset(actor.kind == Kind::Residence ? "residence" : "house", actor.memory);
            request.maximumFootprint = actor.kind == Kind::Residence ? 64.0f : 96.0f;
            // Cottage doors/windows face glTF +Z, away from the default camera.
            request.yawRadians = gemdoka ? 0 : 3.141592654f;
            break;
        case Kind::Chapel:
            request.asset = AssetCatalog::RoleAsset("chapel", 0);
            request.maximumFootprint = 120;
            request.yawRadians = 0;
            break;
        case Kind::Tree:
            request.asset = AssetCatalog::RoleAsset("tree", actor.variant);
            request.maximumFootprint = 48;
            request.yawRadians = 0;
            break;
        case Kind::Rubble:
            request.asset = AssetCatalog::RoleAsset("rubble", actor.variant);
            request.maximumFootprint = 30;
            request.yawRadians = 0;
            break;
        case Kind::Herb:
            request.asset = AssetCatalog::RoleAsset("herb", 0);
            request.maximumFootprint = 26;
            request.yawRadians = 0;
            break;
        case Kind::MarketStall:
            if (!gemdoka)
            {
                return {};
            }
            request.asset = "MG_ENV_MarketStall";
            request.yawRadians = 0;
            break;
        case Kind::BellAltar:
            if (!gemdoka)
            {
                return {};
            }
            request.asset = "MG_ENV_Sanctuary_00";
            request.yawRadians = 0;
            break;
        case Kind::BellKeeper:
            if (!gemdoka)
            {
                return {};
            }
            request.asset = "MG_MOB_StarKeeper";
            break;
        case Kind::Waypoint:
            if (!gemdoka)
            {
                return {};
            }
            request.asset = game.waypoints.Active(static_cast<unsigned>(actor.slot))
                                ? "MG_ENV_CrystalPortal_Active"
                                : "MG_ENV_CrystalPortal_Inactive";
            request.yawRadians = 0;
            break;
        case Kind::Grave:
            if (!gemdoka)
            {
                return {};
            }
            request.asset = "MG_ENV_CrystalMemorial";
            request.yawRadians = 0;
            break;
        case Kind::Exploration:
            if (!gemdoka)
            {
                return {};
            }
            request.asset = actor.variant == static_cast<unsigned>(WorldLayout::Site::Camp)
                                ? "MG_ENV_ExplorationCamp"
                            : actor.variant == static_cast<unsigned>(WorldLayout::Site::Ruins)
                                ? "MG_ENV_ExplorationRuins"
                                : "MG_ENV_ExplorationMeadow";
            request.yawRadians = 0;
            break;
        case Kind::Projectile:
            if (!gemdoka)
            {
                return {};
            }
            request.asset = "MG_ITEM_StarMagic";
            request.yawRadians = 0;
            break;
        case Kind::MonsterProjectile:
            if (!gemdoka || actor.variant >= 3 || Monsters::Get(actor.variant).type == Monsters::Type::Archer)
            {
                return {};
            }
            request.asset = "MG_ITEM_EnemyHex";
            request.yawRadians = 0;
            break;
        case Kind::Drop:
            if (!gemdoka)
            {
                return {};
            }
            request.asset =
                actor.variant == static_cast<unsigned>(ItemKind::Weapon)       ? "MG_ITEM_Wand_Traveler"
                : actor.variant == static_cast<unsigned>(ItemKind::Healing)    ? "MG_ITEM_HealingPotion"
                : actor.variant == static_cast<unsigned>(ItemKind::Experience) ? "MG_ITEM_ExperienceCrystal"
                                                                               : "MG_ITEM_Magnet";
            request.yawRadians = 0;
            break;
        default:
            return {};
        }
        // Gemdoka authoring uses +Y forward; legacy assets use -Y forward.
        if (gemdoka)
        {
            // These GLBs preserve the existing game's authored dimensions.
            request.maximumFootprint = 0;
        }
        if (gemdoka &&
            (actor.kind == Kind::Player || actor.kind == Kind::Citizen || actor.kind == Kind::Settler ||
             actor.kind == Kind::Heir || actor.kind == Kind::FixedMerchant || actor.kind == Kind::Enemy ||
             actor.kind == Kind::Quarry || actor.kind == Kind::BellKeeper))
        {
            request.yawRadians += 3.141592654f;
            request.resolveDepth = true;
        }
        return AssetCatalog::Prepare(request);
    }

    void SubmitPose(const MeshCache::Handle& mesh, const AssetCatalog::Prepared& source,
                    const WorldActor& actor)
    {
        auto& last = lastPoses[actor.Id()];
        if (last.source.key != source.key || last.source.model != source.model)
        {
            last.source = source;
        }
        last.mesh = mesh;
        last.frame = worldFrame;
        RenderBatch::Submit(mesh, current, currentTexture, currentTextureMode);
    }

    bool DrawImported(const AssetCatalog::Prepared& imported, const WorldActor& actor)
    {
        // Observe cache hits as well, so they cancel any older queued request for this actor.
        PoseMeshWorker::Observe(actor.Id(), imported);
        if (auto mesh = MeshCache::Find(imported.key, !imported.animated))
        {
            SubmitPose(mesh, imported, actor);
            return true;
        }
        if (!PoseMeshWorker::Request(imported, actor.kind == Kind::Player))
        {
            // Explicit comparison mode or thread creation failure retains the original path.
            bool generated = true;
            DrawCachedMesh(
                imported.key,
                [&]
                {
                    generated =
                        GltfModel::Project(*imported.model, imported.pose, imported.projection, vertices);
                    if (!generated)
                    {
                        vertices.clear();
                    }
                },
                !imported.animated);
            return generated;
        }
        // Completed animation frames remain usable after the requested clock has advanced.
        // This index requires the current direction, action, model and outfit to match.
        const auto previous = lastPoses.find(actor.Id());
        AssetCatalog::Prepared completedSource;
        if (auto mesh = PoseMeshWorker::LatestCompatible(imported, &completedSource))
        {
            if (previous == lastPoses.end() ||
                PoseMeshWorker::PreferFor(completedSource, previous->second.source, imported))
            {
                SubmitPose(mesh, completedSource, actor);
                return true;
            }
        }
        if (previous != lastPoses.end() && PoseMeshWorker::CanReuse(previous->second.source, imported))
        {
            auto& last = previous->second;
            last.frame = worldFrame;
            RenderBatch::Submit(last.mesh, current, currentTexture, currentTextureMode);
            return true;
        }
        // The native fallback already faces the requested direction; never hold a wrong-facing pose.
        return false;
    }

    void TownBossAura(const Game& game, const WorldActor& actor)
    {
        const auto* boss = dynamic_cast<const TownBossActor*>(&actor);
        if (!boss)
        {
            return;
        }
        const auto& pose = boss->Animation().Pose();
        const auto& magic = TownBossWorld::Regions()[static_cast<unsigned>(actor.slot)].magic;
        Transform(actor.WorldPosition(), 0);
        const float radius = 54 + pose.charge * 26 + pose.strike * 45 + pose.phase * 8;
        current.sx = current.sy = radius;
        current.r = magic[0];
        current.g = magic[1];
        current.b = magic[2];
        current.opacity = (.11f + pose.charge * .18f + pose.transition * .20f) * (1 - pose.defeat);
        MeshCache::Key ring = {};
        ring[0] = 0x42414e49;
        ring[9] = 1;
        const auto drawRing = [&]
        {
            DrawCachedMesh(ring,
                           [&]
                           {
                               for (int i = 0; i < 64; ++i)
                               {
                                   const float a = i * .098174770f, b = (i + 1) * .098174770f;
                                   Tri(std::cos(a), std::sin(a), std::cos(b), std::sin(b), std::cos(a) * .96f,
                                       std::sin(a) * .96f, {1, 1, 1, 1}, 1.65f);
                                   Tri(std::cos(b), std::sin(b), std::cos(b) * .96f, std::sin(b) * .96f,
                                       std::cos(a) * .96f, std::sin(a) * .96f, {1, 1, 1, 1}, 1.65f);
                               }
                           });
        };
        drawRing();
        if (pose.transition > .03f || pose.strike > .03f)
        {
            const float wave = pose.transition > .03f ? pose.phase : 1 - pose.strike;
            current.sx = current.sy = 65 + wave * 195;
            current.opacity =
                (pose.transition > .03f ? pose.transition * .28f : pose.strike * .24f) * (1 - pose.defeat);
            drawRing();
        }
    }

    void TownBossMotes(const Game& game, const WorldActor& actor)
    {
        const auto* boss = dynamic_cast<const TownBossActor*>(&actor);
        if (!boss)
        {
            return;
        }
        const auto& pose = boss->Animation().Pose();
        const auto& magic = TownBossWorld::Regions()[static_cast<unsigned>(actor.slot)].magic;
        MeshCache::Key star = {};
        star[0] = 0x42414e49;
        star[1] = 1;
        star[9] = 1;
        for (int i = 0; i < 4; ++i)
        {
            const float angle = pose.time + i * 1.570796327f;
            const float radius = 56 + pose.phase * 16 + pose.defeat * 45;
            const Vec2 anchor = actor.WorldPosition();
            Transform({anchor.x + std::cos(angle) * radius, anchor.y + std::sin(angle) * radius}, 1);
            current.localY = -65 - std::sin(pose.time * 2 + i) * 12 - pose.charge * 12 - pose.defeat * 55;
            current.sx = current.sy = .6f + pose.charge * .3f + pose.transition * .35f;
            current.r = magic[0];
            current.g = magic[1];
            current.b = magic[2];
            current.opacity = (.30f + pose.charge * .15f + pose.transition * .15f) * (1 - pose.defeat);
            DrawCachedMesh(star,
                           [&]
                           {
                               Tri(0, -6, -2, 0, 2, 0, {1, 1, 1, 1}, 1.85f);
                               Tri(0, 6, -2, 0, 2, 0, {1, 1, 1, 1}, 1.85f);
                               Tri(-5, 0, 0, -2, 0, 2, {1, 1, 1, 1}, 1.85f);
                               Tri(5, 0, 0, -2, 0, 2, {1, 1, 1, 1}, 1.85f);
                           });
        }
    }

    void BossMotionArea(const Game& game, const WorldActor& boss, const TownBossStrike& strike)
    {
        const auto prepare = [&](Vec2 point)
        {
            Transform(game.ScenePosition({boss.chunk, point}), 0);
            current.r = 1;
            current.g = strike.impact ? .75f : .39f;
            current.b = strike.impact ? .86f : .57f;
            current.opacity = strike.impact ? .57f : .23f + strike.progress * .23f;
        };
        MeshCache::Key key = {};
        key[0] = 0x42534d56;
        key[9] = 1;
        if (strike.shape == TownBossStrike::Shape::Sector)
        {
            prepare(strike.center);
            current.sx = current.sy = strike.radius;
            current.bossFamily = -1;
            current.bossYaw = strike.angle;
            key[1] = 2;
            key[2] = static_cast<unsigned>(std::lround(strike.halfAngle * 10000));
            DrawCachedMesh(key,
                           [&]
                           {
                               for (int i = 0; i < 40; ++i)
                               {
                                   const float a = -strike.halfAngle + 2 * strike.halfAngle * i / 40;
                                   const float b = -strike.halfAngle + 2 * strike.halfAngle * (i + 1) / 40;
                                   Tri(0, 0, std::cos(a), std::sin(a), std::cos(b), std::sin(b),
                                       {1, 1, 1, .6f}, 1.25f);
                                   Tri(std::cos(a), std::sin(a), std::cos(b), std::sin(b), std::cos(a) * .97f,
                                       std::sin(a) * .97f, {1, 1, 1, 1}, 1.5f);
                                   Tri(std::cos(b), std::sin(b), std::cos(b) * .97f, std::sin(b) * .97f,
                                       std::cos(a) * .97f, std::sin(a) * .97f, {1, 1, 1, 1}, 1.5f);
                               }
                           });
            return;
        }
        const Vec2 delta = {strike.end.x - strike.center.x, strike.end.y - strike.center.y};
        const float length = std::hypot(delta.x, delta.y), angle = std::atan2(delta.y, delta.x);
        prepare({(strike.center.x + strike.end.x) * .5f, (strike.center.y + strike.end.y) * .5f});
        current.sx = length;
        current.sy = strike.radius * 2;
        current.bossYaw = angle;
        current.bossFamily = -1;
        key[1] = 1;
        DrawCachedMesh(key, [&] { Rect(-.5f, -.5f, 1, 1, {1, 1, 1, .6f}, 1.3f); });
        key[1] = 0;
        for (const auto point : {strike.center, strike.end})
        {
            prepare(point);
            current.sx = current.sy = strike.radius;
            DrawCachedMesh(key,
                           [&]
                           {
                               for (int i = 0; i < 64; ++i)
                               {
                                   const float a = i * .098174770f, b = (i + 1) * .098174770f;
                                   Tri(0, 0, std::cos(a), std::sin(a), std::cos(b), std::sin(b),
                                       {1, 1, 1, .6f}, 1.3f);
                               }
                           });
        }
        prepare(strike.end);
        current.sx = 16;
        current.sy = 14;
        current.bossYaw = angle;
        current.bossFamily = -1;
        key[1] = 3;
        DrawCachedMesh(key, [&] { Tri(.8f, 0, -.6f, -.7f, -.6f, .7f, {1, 1, 1, 1}, 1.5f); });
    }

    void TownBossTelegraphs(const Game& game, const WorldActor& actor)
    {
        const auto* boss = dynamic_cast<const TownBossActor*>(&actor);
        if (!boss || boss->Strikes().empty())
        {
            return;
        }
        for (const auto& strike : boss->Strikes())
        {
            if (strike.shape == TownBossStrike::Shape::Capsule ||
                strike.shape == TownBossStrike::Shape::Sector)
            {
                BossMotionArea(game, actor, strike);
                continue;
            }
            const bool impact = strike.impact;
            const float progress = strike.progress;
            Transform(game.ScenePosition({boss->chunk, strike.center}), 0);
            current.r = impact ? 1.f : .98f;
            current.g = impact ? .86f : .57f;
            current.b = impact ? 1.f : .72f;
            current.opacity = impact ? .65f : .23f + progress * .23f;
            MeshCache::Key key = {};
            key[0] = 0x54424f53;
            key[1] = static_cast<unsigned>(strike.shape);
            key[2] = strike.heading;
            key[3] = static_cast<unsigned>(strike.width);
            key[4] = static_cast<unsigned>(strike.length);
            key[9] = 1;
            if (strike.shape == TownBossStrike::Shape::Circle)
            {
                current.sx = current.sy = strike.radius;
                // A unit disc and ring are shared by every radius and animated through instance scale.
                key[2] = key[3] = key[4] = 0;
                DrawCachedMesh(key,
                               [&]
                               {
                                   for (int i = 0; i < 64; ++i)
                                   {
                                       const float a = i * .098174770f, b = (i + 1) * .098174770f;
                                       Tri(0, 0, std::cos(a), std::sin(a), std::cos(b), std::sin(b),
                                           {1, 1, 1, .46f}, 1.2f);
                                       Tri(std::cos(a), std::sin(a), std::cos(b), std::sin(b),
                                           std::cos(a) * .95f, std::sin(a) * .95f, {1, 1, 1, 1}, 1.45f);
                                       Tri(std::cos(b), std::sin(b), std::cos(b) * .95f, std::sin(b) * .95f,
                                           std::cos(a) * .95f, std::sin(a) * .95f, {1, 1, 1, 1}, 1.45f);
                                   }
                               });
            }
            else if (strike.shape == TownBossStrike::Shape::Ring)
            {
                current.sx = current.sy = strike.radius;
                key[2] = 0;
                key[3] = static_cast<unsigned>(strike.innerRadius);
                key[4] = static_cast<unsigned>(strike.radius);
                DrawCachedMesh(
                    key,
                    [&]
                    {
                        const float inner = strike.innerRadius / strike.radius;
                        for (int i = 0; i < 64; ++i)
                        {
                            const float a = i * .098174770f, b = (i + 1) * .098174770f;
                            const Vec2 p = {std::cos(a), std::sin(a)}, q = {std::cos(b), std::sin(b)};
                            Tri(p.x * inner, p.y * inner, p.x, p.y, q.x, q.y, {1, 1, 1, .68f}, 1.3f);
                            Tri(p.x * inner, p.y * inner, q.x, q.y, q.x * inner, q.y * inner, {1, 1, 1, .68f},
                                1.3f);
                            Tri(p.x * .97f, p.y * .97f, p.x, p.y, q.x, q.y, {1, 1, 1, 1}, 1.45f);
                            Tri(p.x * .97f, p.y * .97f, q.x, q.y, q.x * .97f, q.y * .97f, {1, 1, 1, 1},
                                1.45f);
                            Tri(p.x * inner, p.y * inner, q.x * inner, q.y * inner, q.x * (inner + .025f),
                                q.y * (inner + .025f), {1, 1, 1, 1}, 1.45f);
                            Tri(p.x * inner, p.y * inner, q.x * (inner + .025f), q.y * (inner + .025f),
                                p.x * (inner + .025f), p.y * (inner + .025f), {1, 1, 1, 1}, 1.45f);
                        }
                    });
            }
            else
            {
                DrawCachedMesh(
                    key,
                    [&]
                    {
                        const float a = strike.heading * .785398163f;
                        const Vec2 along = {std::cos(a) * strike.length / 2, std::sin(a) * strike.length / 2};
                        const Vec2 across = {-std::sin(a) * strike.width / 2, std::cos(a) * strike.width / 2};
                        const Vec2 points[] = {{-along.x - across.x, -along.y - across.y},
                                               {along.x - across.x, along.y - across.y},
                                               {along.x + across.x, along.y + across.y},
                                               {-along.x + across.x, -along.y + across.y}};
                        Tri(points[0].x, points[0].y, points[1].x, points[1].y, points[2].x, points[2].y,
                            {1, 1, 1, .64f}, 1.4f);
                        Tri(points[0].x, points[0].y, points[2].x, points[2].y, points[3].x, points[3].y,
                            {1, 1, 1, .64f}, 1.4f);
                    });
            }
        }
    }

    void TownBossStars(const Game& game, const WorldActor& actor)
    {
        const auto* boss = dynamic_cast<const TownBossActor*>(&actor);
        if (!boss ||
            (boss->Pattern() != BossPattern::Starfall && boss->Pattern() != BossPattern::CometLine) ||
            boss->Strikes().empty())
        {
            return;
        }
        MeshCache::Key key = {};
        key[0] = 0x54424f53;
        key[1] = 100;
        key[9] = 1;
        const auto& magic = TownBossWorld::Regions()[static_cast<unsigned>(boss->slot)].magic;
        for (const auto& strike : boss->Strikes())
        {
            const bool impact = strike.impact;
            const float progress = strike.progress;
            if (strike.shape != TownBossStrike::Shape::Circle || (!impact && progress < .5f))
            {
                continue;
            }
            Transform(game.ScenePosition({boss->chunk, strike.center}), 1);
            current.r = magic[0];
            current.g = magic[1];
            current.b = magic[2];
            current.localY = impact ? 0.f : -(1 - progress) * 200;
            current.opacity = impact ? .65f : .85f;
            DrawCachedMesh(key,
                           [&]
                           {
                               Rect(-2, -86, 4, 80, {.61f, .86f, 1, .46f}, 1.8f);
                               Tri(0, -34, -8, -12, 8, -12, {1, .91f, .73f, 1}, 2.1f);
                               Tri(0, 8, -8, -12, 8, -12, {1, .91f, .73f, 1}, 2.1f);
                               Tri(-20, -12, 0, -18, 0, -6, {1, .91f, .73f, 1}, 2.1f);
                               Tri(20, -12, 0, -18, 0, -6, {1, .91f, .73f, 1}, 2.1f);
                           });
        }
    }

    void AttackRange(const Game& game)
    {
        if (!game.showAttackRange || game.Dead() || game.Paused() || game.inputBlocked ||
            !game.dialogue.empty())
        {
            return;
        }
        Transform(game.Hero().WorldPosition(), 0);
        MeshCache::Key key = {};
        key[0] = 0x52414E47;
        key[1] = static_cast<std::uint32_t>(Game::AttackRange);
        key[2] = 1;
        DrawCachedMesh(key,
                       [&]
                       {
                           constexpr unsigned segments = 96;
                           constexpr float turn = 6.283185307f;
                           const float outer = Game::AttackRange;
                           const float inner = outer - 5;
                           const Color color = {.38f, .85f, .98f, .62f};
                           for (unsigned i = 0; i < segments; ++i)
                           {
                               const float a = turn * i / segments, b = turn * (i + 1) / segments;
                               const auto p = V(std::cos(a) * inner, std::sin(a) * inner, color, 1.1f);
                               const auto q = V(std::cos(a) * outer, std::sin(a) * outer, color, 1.1f);
                               const auto r = V(std::cos(b) * outer, std::sin(b) * outer, color, 1.1f);
                               const auto s = V(std::cos(b) * inner, std::sin(b) * inner, color, 1.1f);
                               vertices.insert(vertices.end(), {p, q, r, p, r, s});
                           }
                       });
    }

    void Draw(const Game& game, const WorldActor& actor)
    {
        Vec2 anchor = actor.WorldPosition();
        const int projection = actor.kind == Kind::Ground ? 0 : 1;

        if (actor.kind == Kind::Drop)
        {
            anchor.y -= 3 + std::sin(game.elapsed * 3 + actor.slot) * 2;
        }

        Transform(anchor, projection);
        current.opacity = OcclusionOpacity(game, actor);
        if (actor.kind == Kind::Projectile)
        {
            current.localY = 35 - actor.projectileHeight;
        }
        const auto* resident = actor.kind == Kind::Citizen ? game.society.Find(actor.memory) : nullptr;
        const CombatEffects* effects = actor.kind == Kind::Player ? &game.PlayerEffects()
                                       : resident                 ? &resident->effects
                                                                  : nullptr;
        if (effects)
        {
            const float hurt = effects->HurtAmount();
            const float poison = effects->Poisoned() ? 1.f : 0.f;
            current.sx = 1 + hurt * .07f;
            current.sy = 1 - hurt * .12f;
            current.localX = std::sin((CombatEffects::HitDuration - effects->HitRemaining()) * 38) * 3 * hurt;
            current.localY = hurt * 3;
            current.r = 1 - poison * .18f;
            current.g = 1 - hurt * .35f;
            current.b = 1 - poison * .25f - hurt * .25f;
        }
        float emissionScale = 1;
        if (const auto* boss = dynamic_cast<const TownBossActor*>(&actor))
        {
            const auto& pose = boss->Animation().Pose();
            const auto form = TownBossWorld::Regions()[static_cast<unsigned>(actor.slot)].form;
            const auto forward = Facing::Forward(boss->Animation().MeshFacing());
            current.bossTime = pose.time;
            current.bossCharge = boss->Traveling() ? -1.f : pose.charge;
            current.bossStrike = pose.strike;
            current.bossPhase = pose.phase;
            current.bossForwardX = forward.x;
            current.bossForwardY = forward.y;
            current.bossYaw = boss->Animation().YawOffset();
            current.bossFamily = static_cast<unsigned>(form) + 1.f;
            const bool floating = form == BossForm::SanctuaryGuardian || form == BossForm::FrostMoth ||
                                  form == BossForm::WindOwl;
            current.localY = -(floating ? 4.f : 0.f) - std::sin(pose.time * 2) * (floating ? 3.f : .65f) -
                             pose.charge * 3 + pose.defeat * 30;
            current.sx = 1 + pose.strike * .035f - pose.defeat * .16f;
            current.sy = 1 - pose.strike * .025f - pose.defeat * .22f;
            current.localY -= boss->VisualHeight();
            current.opacity *= (1 - pose.defeat) * boss->VisualOpacity();
            if (boss->Rolling())
            {
                current.sx *= 1.12f;
                current.sy *= .76f;
            }
            emissionScale = 1 + pose.charge * .16f + pose.strike * .18f + pose.transition * .22f;
            if (actor.flash > 0)
            {
                current.g = current.b = .82f;
            }
        }

        if (actor.kind == Kind::Player)
        {
            const float phase = static_cast<float>(game.Hash(actor.chunk, 190 + actor.slot) % 97);
            const float flicker = std::sin(game.elapsed * 4.3f + phase) * .08f +
                                  std::sin(game.elapsed * 9.7f + phase * 1.7f) * .035f;
            emissionScale += flicker * .4f;
        }

        // Boss articulation is instance-driven; other actors retain the existing emission path.
        current.emissionScale = emissionScale;
        const bool npc = actor.kind == Kind::Enemy || actor.kind == Kind::Quarry ||
                         actor.kind == Kind::Settler || actor.kind == Kind::Heir ||
                         actor.kind == Kind::Citizen;
        const unsigned frame = actor.kind == Kind::Player
                                   ? (actor.moving ? static_cast<unsigned>(actor.walkCycle) % 4 : 0)
                                   : (npc && actor.moving && (!game.Dead() || actor.kind == Kind::Citizen)
                                          ? static_cast<unsigned>(actor.walkCycle) % 4
                                          : 0);
        const auto imported = ImportedModel(game, actor);
        if (!imported || !DrawImported(imported, actor))
        {
            DrawCachedMesh(ModelKey(game, actor, frame), [&]() { Model(game, actor, frame); });
        }

        // Player clothing is in the combined body mesh; only citizens need a separate equipment overlay.
        const unsigned armor = resident ? OutfitCode(resident->outfit) : 0;
        if (armor)
        {
            MeshCache::Key gear = {};
            gear[0] = 0x47454152;
            gear[1] = armor;
            gear[2] = static_cast<unsigned>(ItemId::Count);
            gear[3] = static_cast<unsigned>(actor.facing);
            gear[4] = frame;
            DrawCachedMesh(
                gear, [&]()
                { AshenGeometry::Equipment(vertices, armor, ItemId::Count, frame, actor.facing, false); });
        }
        if (actor.kind == Kind::Citizen || actor.kind == Kind::Quarry || actor.kind == Kind::Enemy)
        {
            const auto* citizen = actor.kind == Kind::Citizen ? game.society.Find(actor.memory) : nullptr;
            const float maximum = citizen                     ? citizen->maximumHealth
                                  : actor.kind == Kind::Enemy ? Game::EnemyMaximumHealth
                                                              : HuntingGround::MaximumHealth;
            const Color jobColors[] = {
                {.35f, .72f, .46f, 1}, {.9f, .28f, .24f, 1}, {.95f, .76f, .28f, 1}, {.48f, .60f, .94f, 1}};
            const auto palette = Monsters::Palette(actor.variant);
            const Color tint = citizen ? jobColors[static_cast<unsigned>(citizen->profession)]
                                       : Color{palette[0], palette[1], palette[2], 1};
            const float healthY =
                !citizen && (actor.variant >= 3 || Monsters::Get(actor.variant).type == Monsters::Type::Hexer)
                    ? -114.f
                    : -94.f;
            Quad(-21, healthY, 42, 4, Ink);
            Quad(-21, healthY, 42 * (std::max)(0.0f, actor.health) / maximum, 4, tint);
            if (citizen)
            {
                if (citizen->journeyKind != JourneyKind::None)
                {
                    const Color travel = citizen->journeyKind == JourneyKind::Migration
                                             ? Color{.4f, 1, .65f, 1}
                                             : Color{.75f, .88f, 1, 1};
                    Quad(24, -105, 18, 12, travel, .6f);
                    Quad(27, -102, 12, 2, Ink);
                    Quad(27, -98, 8, 2, Ink);
                }
                if (citizen->raidResultSeconds > 0)
                {
                    // A confirmed theft leaves a visible gold marker for four seconds.
                    Quad(25, -105, 16, 14, Ink);
                    Quad(29, -103, 8, 10, Gold, 1.5f);
                    Quad(26, -100, 14, 4, Gold, 1.5f);
                }
                else if (citizen->intention == Activity::Raid && citizen->raidCooldown <= 0)
                {
                    const Color pursuit = {1, .32f, .18f, 1};
                    Quad(29, -106, 4, 12, pursuit, 1.5f);
                    Quad(29, -91, 4, 4, pursuit, 1.5f);
                }
                if (citizen->profession == Profession::Merchant)
                {
                    // Pixel coin icon: the gold hat identifies the body, the badge identifies service.
                    const bool open =
                        !game.society.IsHostile(citizen->id) && game.society.IsAtMarket(*citizen);
                    Quad(-10, -112, 20, 18, Ink);
                    Quad(-6, -111, 12, 16, tint, 1.3f);
                    Quad(-8, -108, 16, 10, tint, 1.3f);
                    Quad(-2, -108, 4, 10, Ink);
                    Quad(-10, -92, 20, 3, open ? Color{.4f, .85f, .6f, 1} : Stone);
                }
                else
                {
                    Quad(-5, -99, 10, 6, tint, .4f);
                }
            }
            if (actor.windup > 0)
            {
                Quad(-2, -115, 4, 10, Gold, 2);
            }
        }

        if (actor.kind == Kind::BellKeeper)
        {
            Quad(-36, -162, 72, 6, Ink);
            Quad(-36, -162, 72 * (std::clamp)(actor.health / game.chapter.BossMaximumHealth(), 0.0f, 1.0f), 6,
                 {.8f, .2f, .15f, 1});
        }
        if (actor.kind == Kind::Enemy && actor.windup > 0 && !Monsters::Ranged(actor.variant))
        {
            Quad(-3, -104, 6, 13, Gold, 2.5f);
            Quad(-3, -87, 6, 4, Gold, 2.5f);
        }

        if (effects && effects->Poisoned())
        {
            for (int particle = 0; particle < 3; ++particle)
            {
                const float phase = std::fmod(game.elapsed * .9f + static_cast<float>(particle) / 3, 1.f);
                const float x = std::sin(phase * 6.283185307f + static_cast<float>(particle)) * 15;
                Quad(x - 2, -12 - phase * 38, 4, 4, {.46f, .84f, .25f, (1 - phase) * .7f}, 1.3f);
            }
        }
        if (actor.flash > 0)
        {
            Quad(-28, -40, 56, 4, {.91f, .83f, .62f, .75f}, 2);
            Quad(22, -44, 4, 12, Gold, 2);
        }
    }
} // namespace

bool AshenRenderer::Initialize()
{
    RenderProfiler::Initialize();
    program = ShaderProgram::Load(L"World.vs", L"World.fs");

    if (!program)
    {
        return false;
    }

    if (!MeshCache::Initialize() || !RenderBatch::Initialize(program))
    {
        RenderProfiler::Event("renderer_init", "atlas or batch allocation failed");
        return false;
    }
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    MeshCache::BindVertexLayout();
    modeLocation = glGetUniformLocation(program, "objectProjection");
    cameraLocation = glGetUniformLocation(program, "cameraOffset");
    pixelLocation = glGetUniformLocation(program, "pixelSize");
    worldSpaceLocation = glGetUniformLocation(program, "worldSpace");
    anchorLocation = glGetUniformLocation(program, "objectAnchor");
    meshLocation = glGetUniformLocation(program, "meshOffset");
    textureLocation = glGetUniformLocation(program, "useTexture");
    linearLocation = glGetUniformLocation(program, "linearOutput");
    emissionScaleLocation = glGetUniformLocation(program, "emissionScale");
    opacityLocation = glGetUniformLocation(program, "objectOpacity");
    scaleLocation = glGetUniformLocation(program, "meshScale");
    tintLocation = glGetUniformLocation(program, "meshTint");
    instancingLocation = glGetUniformLocation(program, "useInstancing");
    radianceLocation = glGetUniformLocation(program, "meshRadiance");
    localLocation = glGetUniformLocation(program, "meshLocalOffset");
    bossMotionLocation = glGetUniformLocation(program, "bossMotion");
    bossRigLocation = glGetUniformLocation(program, "bossRig");
    glUseProgram(program);
    glUniform2f(glGetUniformLocation(program, "canvasSize"), MagicalTheme::Width, MagicalTheme::Height);
    glUniform3f(glGetUniformLocation(program, "cameraBasis"), CameraCos, CameraSin, CameraDepth);
    glUniform1f(glGetUniformLocation(program, "fade"), 1);
    glUniform1i(glGetUniformLocation(program, "image"), 0);
    current.emissionScale = 1;
    current.opacity = 1;
    PostProcessing::Initialize();
    PostProcessing::Reset();
    return true;
}

void AshenRenderer::Resize(int width, int height)
{
    width = (std::max)(1, width);
    height = (std::max)(1, height);
    framebufferHeight = height;
    const float scale = (std::min)(width / MagicalTheme::Width, height / MagicalTheme::Height);
    viewportWidth = (std::max)(1, static_cast<int>(MagicalTheme::Width * scale));
    viewportHeight = (std::max)(1, static_cast<int>(MagicalTheme::Height * scale));
    viewportX = (width - viewportWidth) / 2;
    viewportY = (height - viewportHeight) / 2;
    PostProcessing::Resize(viewportWidth, viewportHeight);
    RenderProfiler::Event("display_viewport", "framebuffer=" + std::to_string(width) + "x" +
                                                  std::to_string(height) +
                                                  " viewport=" + std::to_string(viewportWidth) + "x" +
                                                  std::to_string(viewportHeight));
}

namespace
{
    void DrawNpcNameplates(const Game& game, const std::vector<const WorldActor*>& actors)
    {
        struct Label
        {
            std::wstring text;
            Vec2 position, size;
            Color color;
        };

        std::vector<Label> labels;
        labels.reserve(32);
        const Vec2 camera = game.Camera();
        constexpr int fontSize = 14;
        constexpr float left = MagicalTheme::UiLeft + 6, top = MagicalTheme::UiTop + 6;
        constexpr float right = MagicalTheme::UiLeft + MagicalTheme::Width - 6;
        constexpr float bottom = MagicalTheme::UiTop + MagicalTheme::Height - 6;
        for (const WorldActor* actor : actors)
        {
            ActorNameplate description;
            if (!DescribeNameplate(game, *actor, description))
            {
                continue;
            }
            const Vec2 position = actor->WorldPosition();
            const float dx = position.x - camera.x, dy = position.y - camera.y;
            Vec2 head = {CameraCos * dx - CameraSin * dy + MagicalTheme::Width / 2 + MagicalTheme::UiLeft,
                         CameraDepth * (CameraSin * dx + CameraCos * dy) + MagicalTheme::Height / 2 +
                             MagicalTheme::UiTop - description.height};
            if (const auto* boss = dynamic_cast<const TownBossActor*>(actor))
            {
                head.y -= boss->VisualHeight();
            }
            if (head.x < left || head.x > right || head.y < top || head.y > bottom - 24)
            {
                continue;
            }
            std::wstring name = std::move(description.text);
            const Color color = {description.color[0], description.color[1], description.color[2], 1};
            const Vec2 size = AshenRenderer::TextSize(name, fontSize);
            Vec2 anchor = {(std::clamp)(head.x - size.x / 2, left, right - size.x), head.y};
            // Stagger a few tightly packed names above the crowd instead of covering another name.
            for (unsigned row = 0; row < 3; ++row)
            {
                bool overlaps = false;
                for (const auto& label : labels)
                {
                    overlaps |= anchor.x < label.position.x + label.size.x + 4 &&
                                anchor.x + size.x + 4 > label.position.x &&
                                anchor.y < label.position.y + label.size.y + 3 &&
                                anchor.y + size.y + 3 > label.position.y;
                }
                if (!overlaps || anchor.y - size.y - 4 < top)
                {
                    break;
                }
                anchor.y -= size.y + 4;
            }
            labels.push_back({std::move(name), anchor, size, color});
        }
        // Separate backgrounds from glyphs so the existing renderer can batch equal materials.
        for (const auto& label : labels)
        {
            AshenRenderer::Panel(label.position.x - 4, label.position.y - 2, label.size.x + 8,
                                 label.size.y + 3, {.035f, .025f, .075f, .68f});
        }
        for (const auto& label : labels)
        {
            AshenRenderer::Text(label.position.x, label.position.y, label.text, fontSize, label.color);
        }
    }
} // namespace

void AshenRenderer::World(const Game& game)
{
    DiskMeshCache::Poll();
    AssetCatalog::Poll();
    PoseMeshWorker::Poll();
    ++worldFrame;
    ++textFrame;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(viewportX, viewportY, viewportWidth, viewportHeight);
    glClearColor(.035f, .025f, .09f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_FRAMEBUFFER_SRGB);
    bool hdr = PostProcessing::BeginScene();
    glUseProgram(program);
    Vec2 camera = game.Camera();
    glUniform2f(cameraLocation, camera.x, camera.y);
    // Projection and pixel quantization are independent. Keep the 2.5D camera at native detail.
    glUniform1i(worldSpaceLocation, 1);
    glUniform1f(pixelLocation, 0);
    glUniform1i(linearLocation, hdr ? 1 : 0);
    const auto selectionStarted = std::chrono::steady_clock::now();
    const auto visibleActors = game.Scene().RenderSnapshot({CameraSin, CameraCos},
                                                           [&](const Actor& base)
                                                           {
                                                               const auto* actor =
                                                                   dynamic_cast<const WorldActor*>(&base);
                                                               if (!actor)
                                                               {
                                                                   return false;
                                                               }
                                                               const bool visible = OnScreen(game, *actor);
                                                               RenderProfiler::Visibility(visible);
                                                               return visible;
                                                           });
    std::vector<const WorldActor*> actors;
    actors.reserve(visibleActors.size());
    for (const Actor* actor : visibleActors)
    {
        actors.push_back(static_cast<const WorldActor*>(actor));
    }
    RenderProfiler::SceneSelection(actors.size(), std::chrono::duration<double, std::milli>(
                                                      std::chrono::steady_clock::now() - selectionStarted)
                                                      .count());

    // Preserve painter order within each pass; never regroup translucent objects by material.
    const RenderProfiler::Pass passes[] = {RenderProfiler::Pass::Ground, RenderProfiler::Pass::Shadow,
                                           RenderProfiler::Pass::World};
    for (int pass = 0; pass < 3; ++pass)
    {
        RenderProfiler::SetPass(passes[pass]);
        for (const WorldActor* actor : actors)
        {
            if (pass == 1)
            {
                Shadow(game, *actor);
            }
            else if ((pass == 0) == (actor->kind == Kind::Ground))
            {
                Draw(game, *actor);
            }
        }
        if (pass == 0)
        {
            AttackRange(game);
            for (const WorldActor* actor : actors)
            {
                if (actor->kind == Kind::TownBoss)
                {
                    TownBossAura(game, *actor);
                    TownBossTelegraphs(game, *actor);
                }
            }
        }
        RenderBatch::Flush("pass_end");
    }

    // Draw combat cues after world geometry so the target's model cannot hide the hit.
    for (const WorldActor* actor : actors)
    {
        CitizenAttackEffect(*actor);
        BossAttackEffect(*actor);
        if (actor->kind == Kind::TownBoss)
        {
            TownBossStars(game, *actor);
            TownBossMotes(game, *actor);
        }
        MonsterAimEffect(game, *actor);
    }
    current.opacity = 1;
    current.emissionScale = 1;

    if (!game.Dead() && game.dialogue.empty())
    {
        if (const WorldActor* target = game.AimTarget())
        {
            Transform(target->WorldPosition(), 1);
            Quad(-28, -72, 10, 3, {.43f, .76f, .95f, 1}, 1.5f);
            Quad(18, -72, 10, 3, {.43f, .76f, .95f, 1}, 1.5f);
            Quad(-28, -72, 3, 12, {.43f, .76f, .95f, 1}, 1.5f);
            Quad(25, -72, 3, 12, {.43f, .76f, .95f, 1}, 1.5f);
        }

        const WorldActor* nearest = game.Nearest();

        if (nearest)
        {
            Transform(nearest->WorldPosition(), 1);
            Quad(-25, 6, 12, 3, Gold);
            Quad(13, 6, 12, 3, Gold);
        }
    }

    for (auto it = lastPoses.begin(); it != lastPoses.end();)
    {
        it = it->second.frame == worldFrame ? std::next(it) : lastPoses.erase(it);
    }
    PoseMeshWorker::FinishFrame();
    RenderBatch::Flush("before_post");
    RenderProfiler::SetPass(RenderProfiler::Pass::Post);
    if (hdr)
    {
        PostProcessing::EndScene(viewportX, viewportY, viewportWidth, viewportHeight, 1);
    }

    glUseProgram(program);
    RenderProfiler::SetPass(RenderProfiler::Pass::UI);
    glUniform1i(linearLocation, 0);
    current.opacity = 1;
    current.emissionScale = 1;
    glUniform1i(worldSpaceLocation, 0);
    glUniform1f(pixelLocation, 0);
    Transform({}, 0);
    glActiveTexture(GL_TEXTURE0);
    // Sparse star motes share the unit quad; no full-screen haze or new per-frame meshes.
    for (int i = 0; i < 14; ++i)
    {
        float x = std::fmod(i * 97.0f + game.elapsed * (2 + i % 3), MagicalTheme::Width) - 140;
        float y = std::fmod(i * 127.0f + game.elapsed * 9, 700.0f);
        Quad(x, y, 2, 2, {.94f, .68f, .91f, .28f});
    }
    // Draw at framebuffer text density after HDR/Bloom, above the NPC's health bar.
    DrawNpcNameplates(game, actors);
}

void AshenRenderer::BeginUiFrame()
{
    DiskMeshCache::Poll();
    ++textFrame;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glViewport(viewportX, viewportY, viewportWidth, viewportHeight);
    glClearColor(.025f, .015f, .07f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_FRAMEBUFFER_SRGB);
    glUseProgram(program);
    glUniform1i(linearLocation, 0);
    glUniform1i(worldSpaceLocation, 0);
    glUniform1f(pixelLocation, 0);
    glUniform2f(cameraLocation, 0, 0);
    RenderProfiler::SetPass(RenderProfiler::Pass::UI);
    Transform({}, 0);
    glActiveTexture(GL_TEXTURE0);
}

void AshenRenderer::Window(float x, float y, float width, float height)
{
    using namespace MagicalTheme;
    UiQuad(x + 4, y + 6, width, height, {Deep.r, Deep.g, Deep.b, .65f});
    UiQuad(x, y, width, height, Deep);
    UiQuad(x + 2, y + 2, width - 4, height - 4, Border);
    UiQuad(x + 4, y + 4, width - 8, height - 8, Night);
    UiQuad(x + 8, y + 6, width - 16, 2, {.86f, .74f, .98f, .75f});
}

void AshenRenderer::Panel(float x, float y, float width, float height, Color color)
{
    UiQuad(x, y, width, height, color);
}

unsigned AshenRenderer::CreateImage(int width, int height, const std::vector<unsigned char>& rgba,
                                    bool smooth)
{
    if (width <= 0 || height <= 0 || width > 2048 || height > 2048 ||
        rgba.size() != static_cast<std::size_t>(width) * height * 4)
    {
        return 0;
    }
    RenderBatch::Flush("image_create");
    GLuint image = 0;
    glGenTextures(1, &image);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, image);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    GLint allocated = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &allocated);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (allocated != width)
    {
        glDeleteTextures(1, &image);
        return 0;
    }
    RenderProfiler::Uploaded(rgba.size());
    return image;
}

bool AshenRenderer::UpdateImage(unsigned texture, int width, int height,
                                const std::vector<unsigned char>& rgba)
{
    if (!texture || width <= 0 || height <= 0 || width > 2048 || height > 2048 ||
        rgba.size() != static_cast<std::size_t>(width) * height * 4)
    {
        return false;
    }
    RenderBatch::Flush("image_update");
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    RenderProfiler::Uploaded(rgba.size());
    return true;
}

void AshenRenderer::DeleteImage(unsigned texture)
{
    if (texture)
    {
        RenderBatch::Flush("image_delete");
        glDeleteTextures(1, &texture);
    }
}

void AshenRenderer::Image(float x, float y, float width, float height, unsigned texture)
{
    if (texture)
    {
        UiQuad(x, y, width, height, {1, 1, 1, 1}, texture, 2);
    }
}

void AshenRenderer::Clip(float x, float y, float width, float height)
{
    RenderBatch::Flush("ui_clip_begin");
    const int left =
        viewportX + static_cast<int>(std::floor((x + 140) * viewportWidth / MagicalTheme::Width));
    const int bottom = viewportY + static_cast<int>(std::floor((MagicalTheme::Height - 10 - y - height) *
                                                               viewportHeight / MagicalTheme::Height));
    const int right =
        viewportX + static_cast<int>(std::ceil((x + width + 140) * viewportWidth / MagicalTheme::Width));
    const int top =
        viewportY +
        static_cast<int>(std::ceil((MagicalTheme::Height - 10 - y) * viewportHeight / MagicalTheme::Height));
    glEnable(GL_SCISSOR_TEST);
    glScissor(left, bottom, (std::max)(0, right - left), (std::max)(0, top - bottom));
}

void AshenRenderer::EndClip()
{
    RenderBatch::Flush("ui_clip_end");
    glDisable(GL_SCISSOR_TEST);
}

Ashen::Vec2 AshenRenderer::UiPixelScale()
{
    return {viewportWidth / MagicalTheme::Width, viewportHeight / MagicalTheme::Height};
}

bool AshenRenderer::UiPoint(float x, float y, Ashen::Vec2& point)
{
    const int top = framebufferHeight - viewportY - viewportHeight;
    if (x < viewportX || x >= viewportX + viewportWidth || y < top || y >= top + viewportHeight)
    {
        return false;
    }
    point = {(x - viewportX) * MagicalTheme::Width / viewportWidth - 140,
             (y - top) * MagicalTheme::Height / viewportHeight - 10};
    return true;
}

namespace
{
    float UiScaleX()
    {
        return viewportWidth / MagicalTheme::Width;
    }

    float UiScaleY()
    {
        return viewportHeight / MagicalTheme::Height;
    }

    Texture& FontTexture(const std::wstring& text, int size)
    {
        const int pixels = (std::max)(1, static_cast<int>(std::lround((std::max)(12, size) * UiScaleY())));
        const auto key = std::make_pair(text, pixels);
        auto found = textCache.find(key);
        if (found != textCache.end() && !UiTextAtlas::Valid(found->second.region))
        {
            textCache.erase(found);
            found = textCache.end();
        }
        if (found == textCache.end())
        {
            if (textCache.size() >= 192)
            {
                const auto oldest =
                    std::min_element(textCache.begin(), textCache.end(), [](const auto& a, const auto& b)
                                     { return a.second.lastUse < b.second.lastUse; });
                RenderProfiler::Event("text_evict", "full_resolution_glyph_cache_limit=192");
                UiTextAtlas::Release(oldest->second.region);
                textCache.erase(oldest);
            }
            found = textCache.emplace(key, MakeText(text, pixels)).first;
        }
        found->second.lastUse = textFrame;
        UiTextAtlas::Touch(found->second.region);
        return found->second;
    }
} // namespace

Ashen::Vec2 AshenRenderer::TextSize(const std::wstring& text, int size)
{
    if (text.empty())
    {
        return {};
    }
    const auto& texture = FontTexture(text, size);
    return {texture.width / UiScaleX(), texture.height / UiScaleY()};
}

void AshenRenderer::Text(float x, float y, const std::wstring& text, int size, Color color)
{
    if (text.empty())
    {
        return;
    }
    const auto& texture = FontTexture(text, size);
    if (!texture.id)
    {
        return;
    }
    // Snap once in physical framebuffer pixels. The texture is sampled at 1:1 pixel density.
    const float px = std::round((x + 140) * UiScaleX()) / UiScaleX() - 140;
    const float py = std::round((y + 10) * UiScaleY()) / UiScaleY() - 10;
    const auto region = texture.region;
    const float u0 = region.standalone ? 0.f : static_cast<float>(region.x) / region.edge;
    const float v0 = region.standalone ? 0.f : static_cast<float>(region.y) / region.edge;
    const float u1 = region.standalone ? 1.f : static_cast<float>(region.x + region.width) / region.edge;
    const float v1 = region.standalone ? 1.f : static_cast<float>(region.y + region.height) / region.edge;
    Transform({px, py}, 0);
    current.sx = texture.width / UiScaleX();
    current.sy = texture.height / UiScaleY();
    current.r = color.r;
    current.g = color.g;
    current.b = color.b;
    current.a = color.a;
    currentTexture = texture.id;
    MeshCache::Key key = {};
    key[0] = 0x54455854;
    key[1] = static_cast<std::uint32_t>(region.generation);
    key[2] = static_cast<std::uint32_t>(region.generation >> 32);
    key[3] = region.texture;
    key[4] = region.x;
    key[5] = region.y;
    key[6] = region.width;
    key[7] = region.height;
    DrawCachedMesh(
        key,
        [&]
        {
            const Color white = {1, 1, 1, 1};
            vertices = {V(0, 0, white, 1, u0, v0), V(1, 0, white, 1, u1, v0), V(1, 1, white, 1, u1, v1),
                        V(0, 0, white, 1, u0, v0), V(1, 1, white, 1, u1, v1), V(0, 1, white, 1, u0, v1)};
        },
        false);
}

void AshenRenderer::CenteredText(float x, float y, float width, const std::wstring& text, int size,
                                 Color color)
{
    const float textWidth = TextSize(text, size).x;
    Text(x + (width - textWidth) / 2, y, text, size, color);
}

void AshenRenderer::PlayerPreview(const Game& game, float x, float baseline, float scale)
{
    Transform({x, baseline}, 0);
    current.sx = current.sy = scale;
    if (MagicalTheme::UseBlender() && AssetCatalog::RoleAsset("player", 0) == "MG_Player_Modular")
    {
        AssetCatalog::Request request;
        SelectPlayerParts(request, game);
        request.yawRadians = Facing::Yaw(3) + 3.141592654f;
        const auto model = AssetCatalog::Prepare(request);
        if (model)
        {
            DrawCachedMesh(
                model.key,
                [&]() { GltfModel::Project(*model.model, model.pose, model.projection, vertices); }, false);
            return;
        }
    }
    MeshCache::Key body = {};
    body[0] = 0x55505056;
    body[1] = game.inventory.VisualArmorCode();
    body[2] = static_cast<unsigned>(game.inventory.Equipped());
    body[3] = 1;
    DrawCachedMesh(body,
                   [&]()
                   {
                       AshenGeometry::Player(vertices, 0, 3, false, 0, game.inventory.VisualArmorCode(),
                                             game.inventory.Equipped());
                   });
}

void AshenRenderer::WeaponPreview(Ashen::ItemId item, float x, float baseline, float scale)
{
    Transform({x, baseline}, 0);
    current.sx = current.sy = scale;
    MeshCache::Key key = {};
    key[0] = 0x55505750;
    key[1] = static_cast<unsigned>(item);
    DrawCachedMesh(key,
                   [&]()
                   {
                       AshenGeometry::Equipment(vertices, 0, item, 0, 3, false);
                       if (vertices.empty())
                       {
                           return;
                       }
                       float left = vertices[0].x, right = left, bottom = vertices[0].y;
                       for (const auto& vertex : vertices)
                       {
                           left = (std::min)(left, vertex.x);
                           right = (std::max)(right, vertex.x);
                           bottom = (std::max)(bottom, vertex.y);
                       }
                       for (auto& vertex : vertices)
                       {
                           vertex.x -= (left + right) * .5f;
                           vertex.y -= bottom;
                       }
                   });
}

void AshenRenderer::EndFrame()
{
    RenderBatch::Flush("frame_end");
    const auto textAtlas = UiTextAtlas::GetStatistics();
    RenderProfiler::TextAtlas(textAtlas.pages, textAtlas.bytes);
    RenderProfiler::SetPass(RenderProfiler::Pass::Other);
}

void AshenRenderer::Shutdown()
{
    PoseMeshWorker::Shutdown();
    lastPoses.clear();
    AssetCatalog::Shutdown();
    BlenderAssets::Clear();
    RenderBatch::Shutdown();
    for (const auto& pair : textCache)
    {
        UiTextAtlas::Release(pair.second.region);
    }

    textCache.clear();
    UiTextAtlas::Shutdown();
    MeshCache::Shutdown();
    PostProcessing::Shutdown();

    if (vbo)
    {
        glDeleteBuffers(1, &vbo);
    }

    if (vao)
    {
        glDeleteVertexArrays(1, &vao);
    }

    if (program)
    {
        glDeleteProgram(program);
    }

    program = vao = vbo = 0;
    RenderProfiler::Shutdown();
}
