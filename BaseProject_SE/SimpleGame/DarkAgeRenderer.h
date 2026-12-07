#pragma once

#include "DarkAgeGame.h"
#include <vector>

namespace AshenRenderer
{
    struct Color
    {
        float r, g, b, a = 1;
    };

    bool Initialize();
    void Shutdown();
    void Resize(int width, int height);
    void World(const Ashen::Game& game);
    void BeginUiFrame();
    void Window(float x, float y, float width, float height);
    void EndFrame();
    Ashen::Vec2 TextSize(const std::wstring& text, int size = 18);
    void CenteredText(float x, float y, float width, const std::wstring& text, int size = 18,
                      Color color = {1.f, .94f, .85f, 1});
    void PlayerPreview(const Ashen::Game& game, float centerX, float baseline, float scale);
    void WeaponPreview(Ashen::ItemId item, float centerX, float baseline, float scale);
    unsigned CreateImage(int width, int height, const std::vector<unsigned char>& rgba, bool smooth = false);
    bool UpdateImage(unsigned texture, int width, int height, const std::vector<unsigned char>& rgba);
    Ashen::Vec2 UiPixelScale();
    void DeleteImage(unsigned texture);
    void Image(float x, float y, float width, float height, unsigned texture);
    bool UiPoint(float framebufferX, float framebufferY, Ashen::Vec2& point);
    void Clip(float x, float y, float width, float height);
    void EndClip();
    void Panel(float x, float y, float width, float height, Color color);
    void Text(float x, float y, const std::wstring& text, int size = 18, Color color = {1.f, .94f, .85f, 1});
} // namespace AshenRenderer
