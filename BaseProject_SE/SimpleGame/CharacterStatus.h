#pragma once

#include "WindowInput.h"

namespace Ashen
{
    class Game;
}

// U-panel owns its layout and pointer state; inventory/shop keep their existing screens.
namespace CharacterStatus
{
    void Open();
    void CancelPointer();
    void Update(const Ashen::Game& game);
    void Render(const Ashen::Game& game);
    void ToggleWardrobe();
    bool SectionKey(unsigned char key);
    void Activate(Ashen::Game& game);
    bool Arrow(WorldScene::SpecialKey key, bool down);
    void PointerMove(float x, float y, bool valid);
    bool PointerButton(Ashen::Game& game, float x, float y, bool down, bool valid);
    void Scroll(const Ashen::Game& game, float x, float y, double steps);
} // namespace CharacterStatus
