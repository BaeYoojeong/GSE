#pragma once

#include "WindowInput.h"
#include <string>

namespace TitleScreen
{
    enum class Action
    {
        None,
        Continue,
        NewGame,
        Exit
    };

    void Initialize();
    void Open(bool savedGame);
    void Shutdown();
    void Update(float seconds);
    void Render(float revealOpacity = 0);
    void Arrow(WorldScene::SpecialKey key, bool down);
    void Key(unsigned char key, bool down);
    void PointerMove(float x, float y, bool valid);
    void PointerButton(float x, float y, bool down, bool valid);
    void ClearInput();
    Action TakeAction();
    void Error(const std::wstring& message);
} // namespace TitleScreen
