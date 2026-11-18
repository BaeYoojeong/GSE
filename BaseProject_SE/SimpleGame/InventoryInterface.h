#pragma once

#include "WindowInput.h"
#include "ItemCatalog.h"
#include <vector>

namespace Ashen
{
    class Game;
}

namespace InventoryInterface
{
    enum class Section
    {
        Equipment,
        Appearance,
        Weapon
    };

    bool IsOpen();
    std::vector<Ashen::ItemId> OwnedItems(const Ashen::Game& game);
    std::vector<Ashen::ItemId> WardrobeItems(const Ashen::Game& game);
    std::vector<Ashen::ItemId> WardrobeItems(const Ashen::Game& game, Section section);
    std::vector<Ashen::ItemId> ShopItems(const Ashen::Game& game, Section section);
    const wchar_t* SectionName(Section section);
    void DrawItemIcon(Ashen::ItemId id, float x, float y);
    void DrawItemDetails(const Ashen::Game& game, Ashen::ItemId id, float x, float y, bool tooltip);
    void Scroll(const Ashen::Game& game, float x, float y, double steps);
    void Close(Ashen::Game& game);
    void OpenInventory(Ashen::Game& game);
    void OpenStatus(Ashen::Game& game);
    void CancelPointer();
    void PointerMove(Ashen::Game& game, float x, float y, bool valid = true);
    void PointerButton(Ashen::Game& game, float x, float y, bool down, bool valid = true);
    void OpenShop(Ashen::Game& game);
    void Update(Ashen::Game& game);
    bool Key(Ashen::Game& game, unsigned char key, bool down);
    bool Arrow(WorldScene::SpecialKey key, bool down);
    void Render(const Ashen::Game& game);
} // namespace InventoryInterface
