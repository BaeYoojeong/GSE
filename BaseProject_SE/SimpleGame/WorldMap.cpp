#include "WorldMap.h"
#include "TownBosses.h"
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
        int textureWidth = 0, textureHeight = 0;
        int attemptedWidth = 0, attemptedHeight = 0;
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

        std::vector<Axis> Coordinates(int pixels, int logicalSize, float local)
        {
            std::vector<Axis> result(pixels);
            const double density = static_cast<double>(pixels) / logicalSize;
            for (int pixel = 0; pixel < pixels; ++pixel)
            {
                const double coordinate =
                    (pixel + .5 - pixels / 2.0) / (view.pixelsPerChunk * density) + local / Ashen::ChunkSize;
                const int chunk = static_cast<int>(std::floor(coordinate));
                result[pixel] = {chunk,
                                 (std::min)(std::nextafter(Ashen::ChunkSize, 0.f),
                                            static_cast<float>((coordinate - chunk) * Ashen::ChunkSize))};
            }
            return result;
        }

        std::array<int, 3> SampleArt(Ashen::Vec2 point)
        {
            // Bilinear sampling retains the painted map's fine strokes at any viewport scale.
            const float x =
                (std::clamp)(point.x / Ashen::WorldAtlas::ArtWidth * art.width - .5f, 0.f, art.width - 1.f);
            const float y = (std::clamp)(point.y / Ashen::WorldAtlas::ArtHeight * art.height - .5f, 0.f,
                                         art.height - 1.f);
            const int x0 = static_cast<int>(x), y0 = static_cast<int>(y);
            const int x1 = (std::min)(x0 + 1, art.width - 1), y1 = (std::min)(y0 + 1, art.height - 1);
            const float tx = x - x0, ty = y - y0;
            std::array<int, 3> color;
            for (unsigned channel = 0; channel < 3; ++channel)
            {
                const float top = art.pixels[(y0 * art.width + x0) * 4 + channel] * (1 - tx) +
                                  art.pixels[(y0 * art.width + x1) * 4 + channel] * tx;
                const float bottom = art.pixels[(y1 * art.width + x0) * 4 + channel] * (1 - tx) +
                                     art.pixels[(y1 * art.width + x1) * 4 + channel] * tx;
                color[channel] = static_cast<int>(top * (1 - ty) + bottom * ty + .5f);
            }
            return color;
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
                         156.f);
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
                Ashen::DistanceSquared({x, y}, point) <= 16 * 16)
            {
                return static_cast<int>(town);
            }
        }
        return -1;
    }

    bool TravelButton(float x, float y)
    {
        return x >= TravelLeft && x <= TravelLeft + TravelWidth && y >= TravelTop &&
               y <= TravelTop + TravelHeight;
    }

    std::vector<unsigned char> BuildImage(const Ashen::Game& game, int rasterWidth, int rasterHeight)
    {
        using namespace Ashen;
        const auto now = std::chrono::steady_clock::now();
        if (art.pixels.empty() && now >= art.nextAttempt)
        {
            UiImage::Decode(L"Assets/Maps/FantasyAtlas.png", art.width, art.height, art.pixels);
            art.nextAttempt = now + std::chrono::seconds(2);
        }
        rasterWidth = (std::clamp)(rasterWidth, 1, 2048);
        rasterHeight = (std::clamp)(rasterHeight, 1, 2048);
        std::vector<unsigned char> pixels(static_cast<std::size_t>(rasterWidth) * rasterHeight * 4);
        const auto xs = Coordinates(rasterWidth, Width, view.center.local.x);
        const auto ys = Coordinates(rasterHeight, Height, view.center.local.y);
        const int columns = xs.back().chunk - xs.front().chunk + 1;
        const int rows = ys.back().chunk - ys.front().chunk + 1;

        struct Tile
        {
            bool revealed, land;
            std::uint64_t mask;
            std::array<int, 3> color;
        };

        std::vector<Tile> tiles(columns * rows);
        for (int y = 0; y < rows; ++y)
        {
            for (int x = 0; x < columns; ++x)
            {
                const ChunkKey chunk = {view.center.chunk.x + xs.front().chunk + x,
                                        view.center.chunk.y + ys.front().chunk + y};
                const bool land = WorldAtlas::Traversable(chunk);
                auto color = land ? std::array<int, 3>{68, 105, 87} : std::array<int, 3>{14, 65, 84};
                switch (WorldAtlas::Surface(chunk))
                {
                case WorldAtlas::Terrain::Snow:
                    color = {182, 205, 221};
                    break;
                case WorldAtlas::Terrain::Sand:
                    color = {182, 134, 79};
                    break;
                case WorldAtlas::Terrain::Crystal:
                    color = {116, 95, 150};
                    break;
                case WorldAtlas::Terrain::Meadow:
                    color = {126, 145, 79};
                    break;
                default:
                    break;
                }
                tiles[y * columns + x] = {game.waypoints.Revealed(chunk), land, game.exploration.Mask(chunk),
                                          color};
            }
        }
        constexpr float cellSize = ChunkSize / MapExploration::CellsPerChunk;
        for (int y = 0; y < rasterHeight; ++y)
        {
            for (int x = 0; x < rasterWidth; ++x)
            {
                const auto& tile =
                    tiles[(ys[y].chunk - ys.front().chunk) * columns + xs[x].chunk - xs.front().chunk];
                const int cellX = static_cast<int>(xs[x].local / cellSize),
                          cellY = static_cast<int>(ys[y].local / cellSize);
                const bool visible =
                    tile.revealed ||
                    (tile.mask & (std::uint64_t{1} << (cellY * MapExploration::CellsPerChunk + cellX)));
                const Location location = {
                    {view.center.chunk.x + xs[x].chunk, view.center.chunk.y + ys[y].chunk},
                    {xs[x].local, ys[y].local}};
                const auto point = WorldAtlas::ArtPoint(location);
                const bool inArt = point.x >= 0 && point.y >= 0 && point.x < WorldAtlas::ArtWidth &&
                                   point.y < WorldAtlas::ArtHeight;
                auto color = tile.color;
                if (visible && inArt && !art.pixels.empty())
                {
                    color = SampleArt(point);
                }
                else if (!visible)
                {
                    color =
                        tile.land && inArt ? std::array<int, 3>{42, 48, 64} : std::array<int, 3>{20, 28, 42};
                }
                const auto offset = (y * rasterWidth + x) * 4;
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
        const auto density = UiPixelScale();
        const float rasterScale = (std::clamp)((std::max)(density.x, density.y), 1.f, 2048.f / Width);
        const int rasterWidth = (std::min)(2048, static_cast<int>(std::ceil(Width * rasterScale)));
        const int rasterHeight = static_cast<int>(std::ceil(Height * rasterScale));
        const bool densityChanged = rasterWidth != textureWidth || rasterHeight != textureHeight;
        const bool newDensity = rasterWidth != attemptedWidth || rasterHeight != attemptedHeight;
        const auto next = Revision(game);
        const auto discovery = next;
        const bool newlyDiscovered = discovery != attemptedDiscovery;
        const auto now = std::chrono::steady_clock::now();
        if (!dragging &&
            (!texture || densityChanged || next != revision || !SameView(view, cachedView) ||
             (art.pixels.empty() && now >= art.nextAttempt)) &&
            (newlyDiscovered || newDensity || now >= nextBuild))
        {
            attemptedDiscovery = discovery;
            attemptedWidth = rasterWidth;
            attemptedHeight = rasterHeight;
            const auto start = std::chrono::steady_clock::now();
            const auto pixels = BuildImage(game, rasterWidth, rasterHeight);
            const auto replacement = CreateImage(rasterWidth, rasterHeight, pixels, true);
            if (replacement)
            {
                DeleteImage(texture);
                texture = replacement;
                textureWidth = rasterWidth;
                textureHeight = rasterHeight;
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
                    " explored_chunks=" + std::to_string(game.exploration.Chunks()) +
                    " raster=" + std::to_string(rasterWidth) + "x" + std::to_string(rasterHeight),
                pixels.size(),
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        }
        Panel(-140, -10, 1280, 720, {.04f, .02f, .10f, .30f});
        Window(-124, 12, 1248, 684);
        Panel(Left, 23, 1208, 1, {.79f, .67f, .93f, .55f});
        Text(Left, 28, L"은방울의 여정 · 탐험 지도", 25, Gold);
        Text(Left, 59, L"걸어간 길이 기록됩니다 · E 포탈 활성화 시 구역 전체 공개", 14, MagicalTheme::Muted);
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
                    Panel(point.x - 12, point.y - 6, 24, 12, Gold);
                    Panel(point.x - 6, point.y - 12, 12, 24, Gold);
                }
                // A faceted portal gem matches the illustrated atlas without baking unlocks into it.
                Panel(point.x - 3, point.y - 9, 6, 18, Cyan);
                Panel(point.x - 6, point.y - 6, 12, 12, Cyan);
                Panel(point.x - 9, point.y - 3, 18, 6, Cyan);
                Panel(point.x - 3, point.y - 5, 4, 7, {.91f, .99f, 1, 1});
            }
            Text(point.x + 10, point.y - 6, TownWorld::Towns()[town].name, 14,
                 game.waypoints.Active(town) ? Cyan : Gold);
        }
        for (const auto& region : TownBossWorld::Regions())
        {
            Vec2 point;
            const auto entry = TownBossWorld::Entrance(region.town);
            if (!region.available || !game.MapVisible(entry) || !Project(entry, point))
            {
                continue;
            }
            const Color tint = game.bosses.Defeated(region.town) ? Gold : MagicalTheme::Rose;
            Panel(point.x - 7, point.y - 5, 14, 10, tint);
            Panel(point.x - 3, point.y - 9, 6, 18, tint);
            Panel(point.x - 2, point.y - 2, 4, 4, MagicalTheme::Deep);
            Text(point.x + 11, point.y - 7, region.mapName, 14, tint);
            Text(point.x + 11, point.y + 10,
                 game.bosses.Defeated(region.town) ? L"격파 완료 · 재도전 가능" : region.bossName, 11, tint);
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
        unsigned activeCount = 0;
        for (unsigned town = 0; town < TownWorld::Count; ++town)
        {
            activeCount += game.waypoints.Active(town) ? 1 : 0;
        }
        Text(846, 34,
             L"깨어난 포탈 " + std::to_wstring(activeCount) + L" / " + std::to_wstring(TownWorld::Count), 18,
             Cyan);
        const bool selected = selectedTown >= 0 && selectedTown < static_cast<int>(TownWorld::Count) &&
                              game.waypoints.Active(static_cast<unsigned>(selectedTown));
        if (selected)
        {
            Text(Left, 646, TownWorld::Towns()[selectedTown].name, 21, Gold);
            Text(Left + 214, 651, L"활성 포탈 · Enter 또는 이동 버튼", 14, Cyan);
            Panel(TravelLeft, TravelTop, TravelWidth, TravelHeight, {.11f, .37f, .42f, 1});
            CenteredText(TravelLeft, TravelTop + 7, TravelWidth, L"포탈로 순간이동", 18, Cyan);
        }
        else
        {
            Text(Left, 647,
                 game.notice.empty() ? L"활성 포탈을 클릭해 목적지를 선택하세요." : game.notice.substr(0, 55),
                 16, Gold);
        }
        Text(Left, 678, L"드래그 이동 · 휠 확대/축소 · F 내 위치 · G 전체 보기 · M / Esc 닫기", 13,
             MagicalTheme::Muted);
    }

    void Shutdown()
    {
        AshenRenderer::DeleteImage(texture);
        texture = 0;
        textureWidth = textureHeight = 0;
        attemptedWidth = attemptedHeight = 0;
        revision = 0;
        cachedDiscovery = ~0ull;
        attemptedDiscovery = ~0ull;
        view = {};
        art = {};
        CancelDrag();
        nextBuild = {};
    }
} // namespace WorldMap
