#include "WorldMap.h"
#include "DarkAgeGame.h"
#include "DarkAgeRenderer.h"
#include "MagicalTheme.h"
#include "RenderProfiler.h"
#include "WorldLayout.h"
#include "WorldAtlas.h"
#include "UiImage.h"
#include <chrono>
#include <limits>
#include <array>
#include <algorithm>
#include <cmath>

namespace WorldMap
{
    namespace
    {
        View view, cachedView, dragView;
        bool dragging = false, dragged = false;
        Ashen::Vec2 dragStart;
        std::chrono::steady_clock::time_point nextBuild;

        unsigned texture = 0;
        std::uint64_t revision = 0;
        std::uint64_t cachedDiscovery = ~0ull;
        std::uint64_t attemptedDiscovery = ~0ull;
        const AshenRenderer::Color Gold = MagicalTheme::Lavender;
        const AshenRenderer::Color Cyan = {.28f, .87f, .98f, 1};

        struct Artwork
        {
            int width = 0, height = 0;
            std::vector<unsigned char> pixels;
            std::chrono::steady_clock::time_point nextAttempt;
        } art;

        // Chunk offsets are subtracted as integers before conversion to floating point.
        void Shift(Ashen::Location& center, double x, double y)
        {
            constexpr auto limit = (std::numeric_limits<std::int64_t>::max)() / 4 - 128;
            const auto move = [&](std::int64_t& chunk, float& local, double delta)
            {
                const double offset = local / Ashen::ChunkSize + delta;
                const auto whole = static_cast<std::int64_t>(std::floor(offset));
                chunk = (std::clamp)(chunk + whole, -limit, limit);
                local = static_cast<float>((offset - whole) * Ashen::ChunkSize);
                if (local >= Ashen::ChunkSize)
                {
                    local = 0;
                    chunk = (std::min)(limit, chunk + 1);
                }
            };
            move(center.chunk.x, center.local.x, x);
            move(center.chunk.y, center.local.y, y);
        }

        bool SameView(const View& a, const View& b)
        {
            return a.center.chunk == b.center.chunk && a.center.local.x == b.center.local.x &&
                   a.center.local.y == b.center.local.y && a.pixelsPerChunk == b.pixelsPerChunk;
        }

        struct Axis
        {
            int chunk;
            float local;
        };

        template <std::size_t Size> std::array<Axis, Size> Coordinates(float local)
        {
            std::array<Axis, Size> result;
            for (std::size_t pixel = 0; pixel < Size; ++pixel)
            {
                const double coordinate =
                    (static_cast<double>(pixel) + .5 - Size / 2.0) / view.pixelsPerChunk +
                    local / Ashen::ChunkSize;
                const int chunk = static_cast<int>(std::floor(coordinate));
                result[pixel] = {chunk, static_cast<float>((coordinate - chunk) * Ashen::ChunkSize)};
            }
            return result;
        }

        std::uint64_t Revision(const Ashen::Game& game)
        {
            auto value = (game.Hash({}, 81273) ^ game.waypoints.ActiveMask()) * 1099511628211ull;
            return (value ^ game.exploration.Revision()) * 1099511628211ull;
        }
    } // namespace

    View CurrentView()
    {
        return view;
    }

    void Focus(const Ashen::Location& location)
    {
        CancelDrag();
        view.center = location;
    }

    void FocusPlayer(const Ashen::Game& game)
    {
        Focus(game.PlayerLocation());
    }

    void Overview()
    {
        CancelDrag();
        view = {};
        view.center =
            Ashen::WorldAtlas::FromArt({Ashen::WorldAtlas::ArtWidth / 2, Ashen::WorldAtlas::ArtHeight / 2});
        view.pixelsPerChunk = (std::min)((Width - 12) / Ashen::WorldAtlas::MapWidth,
                                         (Height - 12) / Ashen::WorldAtlas::MapHeight);
    }

    void Pan(float x, float y)
    {
        if (std::isfinite(x) && std::isfinite(y))
        {
            Shift(view.center, -(std::clamp)(x, -10000.f, 10000.f) / view.pixelsPerChunk,
                  -(std::clamp)(y, -10000.f, 10000.f) / view.pixelsPerChunk);
        }
    }

    bool Contains(float x, float y)
    {
        return x >= Left && x < Left + Width && y >= Top && y < Top + Height;
    }

    void Zoom(float x, float y, double steps)
    {
        if (!Contains(x, y) || !std::isfinite(steps) || dragging)
        {
            return;
        }
        const float previous = view.pixelsPerChunk;
        view.pixelsPerChunk =
            (std::clamp)(previous * static_cast<float>(std::pow(1.25, (std::clamp)(steps, -8., 8.))), 8.f,
                         78.f);
        Shift(view.center, (x - Left - Width / 2.f) * (1.0 / previous - 1.0 / view.pixelsPerChunk),
              (y - Top - Height / 2.f) * (1.0 / previous - 1.0 / view.pixelsPerChunk));
    }

    bool BeginDrag(float x, float y)
    {
        if (!Contains(x, y))
        {
            return false;
        }
        dragging = true;
        dragged = false;
        dragStart = {x, y};
        dragView = view;
        return true;
    }

    void Drag(float x, float y)
    {
        if (!dragging)
        {
            return;
        }
        dragged |= Ashen::DistanceSquared(dragStart, {x, y}) >= 25;
        if (dragged)
        {
            view = dragView;
            Pan(x - dragStart.x, y - dragStart.y);
        }
    }

    bool EndDrag(float x, float y)
    {
        if (!dragging)
        {
            return false;
        }
        Drag(x, y);
        const bool click = !dragged && Contains(x, y);
        CancelDrag();
        return click;
    }

    void CancelDrag()
    {
        dragging = dragged = false;
    }

    bool Project(const Ashen::Location& position, Ashen::Vec2& point)
    {
        const double x = Width / 2.0 + (static_cast<double>(position.chunk.x - view.center.chunk.x) +
                                        (position.local.x - view.center.local.x) / Ashen::ChunkSize) *
                                           view.pixelsPerChunk;
        const double y = Height / 2.0 + (static_cast<double>(position.chunk.y - view.center.chunk.y) +
                                         (position.local.y - view.center.local.y) / Ashen::ChunkSize) *
                                            view.pixelsPerChunk;
        point = {Left + static_cast<float>(x), Top + static_cast<float>(y)};
        return x >= 0 && x < Width && y >= 0 && y < Height;
    }

    Ashen::Vec2 Marker(unsigned town)
    {
        Ashen::Vec2 point;
        Project(Ashen::Waypoints::Position(town), point);
        return point;
    }

    int Hit(const Ashen::Game& game, float x, float y)
    {
        if (!Contains(x, y))
        {
            return -1;
        }
        for (unsigned town = 0; town < Ashen::TownWorld::Count; ++town)
        {
            Ashen::Vec2 point;
            if (game.waypoints.Active(town) && Project(Ashen::Waypoints::Position(town), point) &&
                Ashen::DistanceSquared({x, y}, point) <= 13 * 13)
            {
                return static_cast<int>(town);
            }
        }
        return -1;
    }

    bool TravelButton(float x, float y)
    {
        return x >= 640 && x <= 894 && y >= 490 && y <= 536;
    }

    std::vector<unsigned char> BuildImage(const Ashen::Game& game)
    {
        using namespace Ashen;
        const auto now = std::chrono::steady_clock::now();
        if (art.pixels.empty() && now >= art.nextAttempt)
        {
            UiImage::Decode(L"Assets/Maps/FantasyAtlas.png", art.width, art.height, art.pixels);
            art.nextAttempt = now + std::chrono::seconds(2);
        }
        std::vector<unsigned char> pixels(Width * Height * 4);
        const auto xs = Coordinates<Width>(view.center.local.x);
        const auto ys = Coordinates<Height>(view.center.local.y);
        for (int y = 0; y < Height; ++y)
        {
            for (int x = 0; x < Width; ++x)
            {
                const Location location = {
                    {view.center.chunk.x + xs[x].chunk, view.center.chunk.y + ys[y].chunk},
                    {xs[x].local, ys[y].local}};
                const bool visible = game.MapVisible(location);
                const auto point = WorldAtlas::ArtPoint(location);
                const bool inArt = point.x >= 0 && point.y >= 0 && point.x < WorldAtlas::ArtWidth &&
                                   point.y < WorldAtlas::ArtHeight;
                const bool land = WorldAtlas::Traversable(location.chunk);
                std::array<int, 3> color =
                    land ? std::array<int, 3>{68, 105, 87} : std::array<int, 3>{14, 65, 84};
                if (visible && inArt && !art.pixels.empty())
                {
                    const int ax = (std::clamp)(static_cast<int>(point.x / WorldAtlas::ArtWidth * art.width),
                                                0, art.width - 1);
                    const int ay =
                        (std::clamp)(static_cast<int>(point.y / WorldAtlas::ArtHeight * art.height), 0,
                                     art.height - 1);
                    const auto offset = (static_cast<std::size_t>(ay) * art.width + ax) * 4;
                    for (unsigned channel = 0; channel < 3; ++channel)
                    {
                        color[channel] = art.pixels[offset + channel];
                    }
                }
                else if (visible)
                {
                    const auto terrain = WorldAtlas::Surface(location.chunk);
                    if (terrain == WorldAtlas::Terrain::Snow)
                    {
                        color = {182, 205, 221};
                    }
                    if (terrain == WorldAtlas::Terrain::Sand)
                    {
                        color = {182, 134, 79};
                    }
                    if (terrain == WorldAtlas::Terrain::Crystal)
                    {
                        color = {116, 95, 150};
                    }
                    if (terrain == WorldAtlas::Terrain::Meadow)
                    {
                        color = {126, 145, 79};
                    }
                }
                else
                {
                    // Only a quiet landmass silhouette is shown, never roads, houses or portal pins.
                    color = land && inArt ? std::array<int, 3>{42, 48, 64} : std::array<int, 3>{20, 28, 42};
                }
                const auto offset = (y * Width + x) * 4;
                for (unsigned channel = 0; channel < 3; ++channel)
                {
                    pixels[offset + channel] = static_cast<unsigned char>(color[channel]);
                }
                pixels[offset + 3] = 255;
            }
        }
        return pixels;
    }

    void Render(const Ashen::Game& game, int selectedTown)
    {
        using namespace AshenRenderer;
        using namespace Ashen;
        const auto next = Revision(game);
        const auto discovery = next;
        const bool newlyDiscovered = discovery != attemptedDiscovery;
        const auto now = std::chrono::steady_clock::now();
        if (!dragging &&
            (!texture || next != revision || !SameView(view, cachedView) ||
             (art.pixels.empty() && now >= art.nextAttempt)) &&
            (newlyDiscovered || now >= nextBuild))
        {
            attemptedDiscovery = discovery;
            const auto start = std::chrono::steady_clock::now();
            const auto pixels = BuildImage(game);
            const auto replacement = CreateImage(Width, Height, pixels);
            if (replacement)
            {
                DeleteImage(texture);
                texture = replacement;
                revision = next;
                cachedView = view;
                cachedDiscovery = discovery;
            }
            nextBuild = now + std::chrono::milliseconds(replacement ? 120 : 1000);
            RenderProfiler::Event(
                "world_map_image",
                (replacement ? "cached_viewport visibility_revision="
                             : "upload_failed visibility_revision=") +
                    std::to_string(discovery) + " portals=" + std::to_string(game.waypoints.ActiveMask()) +
                    " explored_chunks=" + std::to_string(game.exploration.Chunks()),
                pixels.size(),
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        }
        Panel(-140, -10, 1280, 720, {.04f, .02f, .10f, .30f});
        Window(54, 169, 892, 450);
        Text(72, 180, L"은방울의 여정 · 탐험 지도", 22, Gold);
        Panel(Left - 3, Top - 3, Width + 6, Height + 6, {.49f, .40f, .63f, 1});
        Panel(Left, Top, Width, Height, {.08f, .12f, .10f, 1});
        Clip(Left, Top, Width, Height);
        if (texture && cachedDiscovery == discovery)
        {
            // Reuse the cached bitmap while dragging; no per-frame texture upload.
            Vec2 center;
            Project(cachedView.center, center);
            const float scale = view.pixelsPerChunk / cachedView.pixelsPerChunk;
            Image(center.x - Width * scale / 2, center.y - Height * scale / 2, Width * scale, Height * scale,
                  texture);
        }
        for (unsigned town = 0; town < TownWorld::Count; ++town)
        {
            Vec2 point;
            const auto location = Waypoints::Position(town);
            if (!game.MapVisible(location) || !Project(location, point))
            {
                continue;
            }
            if (game.waypoints.Active(town))
            {
                if (selectedTown == static_cast<int>(town))
                {
                    Panel(point.x - 9, point.y - 9, 18, 18, Gold);
                }
                Panel(point.x - 6, point.y - 6, 12, 12, Cyan);
                Panel(point.x - 3, point.y - 3, 6, 6, {.88f, .98f, 1, 1});
            }
            Text(point.x + 10, point.y - 6, TownWorld::Towns()[town].name, 11,
                 game.waypoints.Active(town) ? Cyan : Gold);
        }
        Vec2 player;
        if (Project(game.PlayerLocation(), player))
        {
            Panel(player.x - 4, player.y - 4, 8, 8, {.98f, .88f, .38f, 1});
            Text(player.x + 6, player.y + 8, L"나", 12, Gold);
        }
        EndClip();
        // A small compass belongs to the atlas frame, not the cached terrain texture.
        Panel(Left + 20, Top + 16, 2, 24, Gold);
        Panel(Left + 10, Top + 27, 22, 2, Gold);
        Panel(Left + 18, Top + 13, 6, 6, Cyan);
        Text(Left + 17, Top + 2, L"N", 12, Gold);
        Text(72, 603, L"드래그 이동 · 휠 확대/축소 · F 내 위치 · G 전체 보기", 12, Gold);
        unsigned activeCount = 0;
        for (unsigned town = 0; town < TownWorld::Count; ++town)
        {
            activeCount += game.waypoints.Active(town) ? 1 : 0;
        }
        Text(614, 220,
             L"깨어난 포탈 " + std::to_wstring(activeCount) + L" / " + std::to_wstring(TownWorld::Count), 16,
             Cyan);
        Text(614, 247, L"걸어간 길 주변이 지도에 남습니다.", 12, Gold);
        Text(614, 271, L"E 포탈 활성화: 해당 구역 전체 공개", 12);
        if (selectedTown >= 0 && selectedTown < static_cast<int>(TownWorld::Count) &&
            game.waypoints.Active(static_cast<unsigned>(selectedTown)))
        {
            const auto town = static_cast<unsigned>(selectedTown);
            Text(614, 309, TownWorld::Towns()[town].name, 23, Gold);
            Text(614, 354, L"활성화된 마법 포탈", 16, Cyan);
            Text(614, 391, L"빛의 길을 따라 순간이동할 수 있습니다.", 14);
            Panel(640, 490, 254, 46, {.11f, .37f, .42f, 1});
            Text(686, 503, L"포탈로 순간이동", 18, Cyan);
        }
        else
        {
            Text(614, 321, L"활성 포탈을 선택하세요.", 17, Gold);
            Text(614, 357, L"미활성 포탈은 지도에 표시되지 않습니다.", 12);
            Text(614, 389, L"실루엣을 따라 새로운 길을 탐험하세요.", 12);
        }
        if (!game.notice.empty())
        {
            Text(614, 547, game.notice.substr(0, 22), 12, Gold);
            if (game.notice.size() > 22)
            {
                Text(614, 563, game.notice.substr(22, 22), 12, Gold);
            }
        }
        Text(614, 580, L"활성 포탈 클릭 · Enter 순간이동", 13);
        Text(614, 603, L"M / Esc 닫기 · 창을 닫으면 게임 재개", 12);
    }

    void Shutdown()
    {
        AshenRenderer::DeleteImage(texture);
        texture = 0;
        revision = 0;
        cachedDiscovery = ~0ull;
        attemptedDiscovery = ~0ull;
        view = {};
        art = {};
        CancelDrag();
        nextBuild = {};
    }
} // namespace WorldMap
