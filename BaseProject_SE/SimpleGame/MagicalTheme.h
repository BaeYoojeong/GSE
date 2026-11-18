#pragma once

#include "DarkAgeRenderer.h"

namespace MagicalTheme
{
    using AshenRenderer::Color;
    inline constexpr Color Night = {.105f, .075f, .22f, .97f};
    inline constexpr Color Deep = {.055f, .045f, .13f, 1};
    inline constexpr Color Border = {.63f, .48f, .84f, 1};
    inline constexpr Color Lavender = {.75f, .61f, .96f, 1};
    inline constexpr Color Paper = {1.f, .94f, .85f, 1};
    inline constexpr Color Rose = {.98f, .55f, .77f, 1};
    inline constexpr Color Mint = {.50f, .81f, .75f, 1};
    inline constexpr Color Muted = {.62f, .57f, .74f, 1};
    inline constexpr float Width = 1280, Height = 720;
    inline constexpr float UiLeft = -140, UiTop = -10;

    // Keep the source asset workflow available without letting the former art override the new style.
    bool UseBlender();
} // namespace MagicalTheme
