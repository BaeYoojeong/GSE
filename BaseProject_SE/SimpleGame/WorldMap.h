#pragma once

#include "WorldTypes.h"
#include <vector>

namespace Ashen
{
    class Game;
}

namespace WorldMap
{
    constexpr int Width = 1208, Height = 548;
    constexpr float Left = -104, Top = 82;
    constexpr float TravelLeft = 828, TravelTop = 650, TravelWidth = 256, TravelHeight = 36;

    struct View
    {
        Ashen::Location center = {{0, 0}, {384, 400}};
        float pixelsPerChunk = 46;
    };

    View CurrentView();
    void Focus(const Ashen::Location& location);
    void FocusPlayer(const Ashen::Game& game);
    void Overview();
    void Pan(float pixelsX, float pixelsY);
    void Zoom(float x, float y, double steps);
    bool Contains(float x, float y);
    bool BeginDrag(float x, float y);
    void Drag(float x, float y);
    bool EndDrag(float x, float y);
    void CancelDrag();
    Ashen::Vec2 Marker(unsigned town);
    int Hit(const Ashen::Game& game, float x, float y);
    bool TravelButton(float x, float y);
    bool Project(const Ashen::Location& position, Ashen::Vec2& point);
    std::vector<unsigned char> BuildImage(const Ashen::Game& game, int rasterWidth = Width,
                                          int rasterHeight = Height);
    void Render(const Ashen::Game& game, int selectedTown);
    void Shutdown();
} // namespace WorldMap
