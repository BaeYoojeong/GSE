#include "InventoryInterface.h"
#include "DarkAgeGame.h"
#include "DarkAgeRenderer.h"
#include "MagicalTheme.h"
#include "CharacterStatus.h"
#include "GameAudio.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <vector>

namespace InventoryInterface
{
    using namespace Ashen;
    using namespace AshenRenderer;

    namespace
    {
        using namespace Ashen;
        using namespace AshenRenderer;
        enum class Mode
        {
            Closed,
            Inventory,
            Status,
            Shop
        };
        Mode mode = Mode::Closed;
        ActorId shop = 0;
        unsigned selection = 0;
        Section shopSection = Section::Equipment;
        Vec2 mouse, pressedAt;
        bool mouseValid = false, pressed = false, dragging = false;
        ItemId dragged = ItemId::Count;
        const Color Gold = MagicalTheme::Lavender, Muted = MagicalTheme::Muted;

        struct Rect
        {
            float x, y, w, h;

            bool Hit(float px, float py) const
            {
                return px >= x && px < x + w && py >= y && py < y + h;
            }
        };

        constexpr Rect Grid = {410, 266, 504, 252};
        constexpr Rect Tabs[] = {{410, 214, 128, 28}, {548, 214, 128, 28}, {686, 214, 128, 28}};
        constexpr Rect PreviousPage = {836, 214, 28, 28}, NextPage = {912, 214, 28, 28};
        constexpr unsigned GridPageSize = 18;
        constexpr Rect Action = {410, 530, 210, 36};
        constexpr ItemId Essentials[] = {ItemId::HealingPotion, ItemId::Bread, ItemId::Stew,
                                         ItemId::Supplies};

        Rect EssentialCell(unsigned index)
        {
            return {60 + (index % 2) * 144.f, 430 + (index / 2) * 30.f, 136, 26};
        }

        ItemId HitEssential(float x, float y)
        {
            if (mode == Mode::Shop)
            {
                for (unsigned i = 0; i < 4; ++i)
                {
                    if (EssentialCell(i).Hit(x, y))
                    {
                        return Essentials[i];
                    }
                }
            }
            return ItemId::Count;
        }

        void SelectSection(Section section)
        {
            if (shopSection != section)
            {
                GameAudio::Play(GameAudio::Cue::Click);
            }
            shopSection = section;
            selection = 0;
            CancelPointer();
        }

        unsigned Quantity(const Game& game, ItemId id)
        {
            return id == ItemId::Supplies ? static_cast<unsigned>((std::max)(0, game.supplies))
                                          : game.inventory.Quantity(id);
        }

        bool Equipped(const Game& game, ItemId id)
        {
            const auto* item = FindItem(id);
            return item &&
                   (item->category == ItemCategory::Weapon  ? game.inventory.Equipped() == id
                    : item->category == ItemCategory::Armor ? game.inventory.Equipped(item->slot) == id
                                                            : false);
        }

        std::vector<ItemId> FilterSection(std::vector<ItemId> items, Section section)
        {
            items.erase(std::remove_if(items.begin(), items.end(),
                                       [section](ItemId id)
                                       {
                                           const auto category = FindItem(id)->category;
                                           return section == Section::Weapon
                                                      ? category != ItemCategory::Weapon
                                                      : category != ItemCategory::Armor;
                                       }),
                        items.end());
            return items;
        }

        std::vector<ItemId> ItemList(const Game& game, bool stock)
        {
            std::vector<ItemId> ids;
            for (const auto& item : Items())
            {
                if (stock ? item.price > 0 : Quantity(game, item.id) > 0)
                {
                    ids.push_back(item.id);
                }
            }
            std::stable_sort(ids.begin(), ids.end(),
                             [](ItemId a, ItemId b)
                             {
                                 const auto& x = *FindItem(a);
                                 const auto& y = *FindItem(b);
                                 if (x.category != y.category)
                                 {
                                     return x.category < y.category;
                                 }
                                 if (x.category == ItemCategory::Weapon)
                                 {
                                     return x.attack < y.attack;
                                 }
                                 return static_cast<unsigned>(a) < static_cast<unsigned>(b);
                             });
            return ids;
        }

        std::vector<ItemId> List(const Game& game)
        {
            return mode == Mode::Shop ? ShopItems(game, shopSection) : ItemList(game, false);
        }

        Rect Cell(unsigned index)
        {
            const unsigned cell = index % GridPageSize;
            return {Grid.x + static_cast<float>(cell % 6) * 84, Grid.y + static_cast<float>(cell / 6) * 84,
                    76, 74};
        }

        int HitCell(const Game& game, float x, float y)
        {
            const auto ids = List(game);
            const unsigned first = selection / GridPageSize * GridPageSize;
            for (unsigned i = first; i < ids.size() && i < first + GridPageSize; ++i)
            {
                if (Cell(i).Hit(x, y))
                {
                    return static_cast<int>(i);
                }
            }
            return -1;
        }

        void ShiftPage(const Game& game, int direction)
        {
            const auto previous = selection;
            const int pages =
                (std::max)(1, static_cast<int>((List(game).size() + GridPageSize - 1) / GridPageSize));
            const int page =
                (std::clamp)(static_cast<int>(selection / GridPageSize) + direction, 0, pages - 1);
            selection = static_cast<unsigned>(page) * GridPageSize;
            if (selection != previous)
            {
                GameAudio::Play(GameAudio::Cue::Click);
            }
            CancelPointer();
        }

        std::wstring Number(float value)
        {
            std::wostringstream text;
            text << std::fixed << std::setprecision(1) << value;
            return text.str();
        }

        void Icon(ItemId id, float x, float y)
        {
            const auto* item = FindItem(id);
            if (!item)
            {
                return;
            }
            const Color metal = item->tier == 2 ? Color{.74f, .69f, .94f, 1} : Color{.94f, .72f, .84f, 1};
            const auto block = [&](float dx, float dy, float w, float h, Color color)
            { Panel(x + dx, y + dy, w, h, color); };
            if (item->category == ItemCategory::Armor && item->tier == 3)
            {
                const bool madoka = IsMadokaItem(id);
                const Color paper = {1, .92f, .85f, 1};
                const Color rose = madoka ? Color{.65f, .09f, .20f, 1} : Color{.96f, .49f, .73f, 1};
                const Color violet = madoka ? Color{.96f, .48f, .66f, 1} : Color{.64f, .43f, .85f, 1};
                switch (item->slot)
                {
                case ArmorSlot::Head:
                    block(3, 12, 15, 12, rose);
                    block(24, 12, 15, 12, rose);
                    block(18, 8, 6, 21, madoka ? violet : Gold);
                    break;
                case ArmorSlot::Chest:
                    block(12, 3, 18, 18, violet);
                    block(6, 3, 8, 11, paper);
                    block(28, 3, 8, 11, paper);
                    block(8, 21, 26, 9, violet);
                    block(4, 30, 34, 6, paper);
                    block(16, 11, 10, 5, rose);
                    break;
                case ArmorSlot::Legs:
                    if (madoka)
                    {
                        block(8, 17, 10, 18, paper);
                        block(25, 17, 10, 18, paper);
                        block(9, 2, 25, 9, violet);
                        block(3, 10, 37, 9, violet);
                        block(2, 18, 39, 4, paper);
                        block(3, 14, 37, 3, rose);
                        break;
                    }
                    block(8, 6, 10, 29, paper);
                    block(25, 6, 10, 29, paper);
                    block(8, 5, 27, 5, violet);
                    break;
                case ArmorSlot::Hands:
                    block(5, 12, 12, 23, paper);
                    block(26, 12, 12, 23, paper);
                    block(4, 29, 14, 5, rose);
                    block(25, 29, 14, 5, rose);
                    break;
                case ArmorSlot::Feet:
                    block(6, 8, 10, 24, rose);
                    block(6, 29, 16, 8, rose);
                    block(26, 8, 10, 24, rose);
                    block(26, 29, 16, 8, rose);
                    block(7, 14, 8, 4, paper);
                    block(27, 14, 8, 4, paper);
                    break;
                default:
                    break;
                }
                return;
            }
            if (item->category == ItemCategory::Weapon)
            {
                const Color crystal = id == ItemId::EmberStaff   ? Color{.98f, .47f, .67f, 1}
                                      : id == ItemId::SteelStaff ? Color{.35f, .87f, .91f, 1}
                                      : id == ItemId::IronStaff  ? Color{.56f, .55f, .95f, 1}
                                                                 : MagicalTheme::Rose;
                block(18, 13, 5, 26, metal);
                block(13, 11, 15, 4, Gold);
                block(13, 3, 15, 11, crystal);
                block(17, 0, 7, 17, crystal);
                block(19, 4, 3, 6, {.92f, .95f, 1, 1});
            }
            else if (item->category == ItemCategory::Armor)
            {
                switch (item->slot)
                {
                case ArmorSlot::Head:
                    block(4, 10, 16, 10, metal);
                    block(23, 10, 16, 10, metal);
                    block(18, 8, 7, 14, Gold);
                    break;
                case ArmorSlot::Chest:
                    block(6, 7, 30, 28, metal);
                    block(0, 7, 9, 12, metal);
                    block(33, 7, 9, 12, metal);
                    block(18, 7, 5, 27, Gold);
                    break;
                case ArmorSlot::Legs:
                    block(7, 5, 28, 10, metal);
                    block(7, 13, 11, 24, metal);
                    block(24, 13, 11, 24, metal);
                    break;
                case ArmorSlot::Hands:
                    block(3, 12, 13, 22, metal);
                    block(26, 12, 13, 22, metal);
                    block(14, 19, 5, 8, metal);
                    block(22, 19, 5, 8, metal);
                    break;
                case ArmorSlot::Feet:
                    block(4, 9, 11, 22, metal);
                    block(4, 27, 17, 9, metal);
                    block(26, 9, 11, 22, metal);
                    block(26, 27, 17, 9, metal);
                    break;
                default:
                    break;
                }
            }
            else if (item->category == ItemCategory::Consumable)
            {
                const Color food =
                    id == ItemId::Stew ? Color{.62f, .29f, .16f, 1} : Color{.90f, .64f, .30f, 1};
                if (id == ItemId::HealingPotion)
                {
                    block(13, 5, 16, 7, Gold);
                    block(9, 12, 24, 25, {.78f, .25f, .33f, 1});
                    block(18, 17, 5, 15, Gold);
                }
                else
                {
                    block(4, 13, 34, 20, food);
                    block(9, 8, 24, 8, food);
                    block(8, 30, 26, 5, metal);
                }
            }
            else
            {
                block(5, 11, 32, 23, metal);
                block(18, 9, 5, 27, Gold);
            }
        }

        void Prepare(Game& game)
        {
            game.SetPaused(Game::PauseSource::Inventory, true);
            if (!game.dialogue.empty())
            {
                game.Interact();
            }
            game.ClearInput();
            game.inputBlocked = true;
            CancelPointer();
            selection = 0;
        }

        void Activate(Game& game)
        {
            auto ids = List(game);
            if (ids.empty())
            {
                return;
            }
            const auto id = ids[(std::min)(selection, static_cast<unsigned>(ids.size() - 1))];
            if (mode == Mode::Shop)
            {
                const bool bought = game.BuyItem(shop, id);
                GameAudio::Play(bought ? GameAudio::Cue::Purchase : GameAudio::Cue::Error);
                if (bought && shopSection == Section::Appearance && game.StorageHealthy())
                {
                    game.Notify(std::wstring(FindItem(id)->name) + L" 구매 완료 · U 옷장 외형 섹션에서 장착");
                }
            }
            else
            {
                GameAudio::Play(game.UseItem(id) ? GameAudio::Cue::Confirm : GameAudio::Cue::Error);
            }
        }

        void Details(const Game& game, ItemId id, float x, float y, bool tooltip)
        {
            const auto* item = FindItem(id);
            if (!item)
            {
                return;
            }
            if (tooltip)
            {
                Window(x - 10, y - 8, 282, 164);
            }
            Text(x, y, item->name, 18, Gold);
            Text(x, y + 27, item->description, 12);
            std::wstring stats =
                item->category == ItemCategory::Weapon ? L"마법 공격력 " + Number(game.DamageForWeapon(id))
                : item->category == ItemCategory::Armor
                    ? std::wstring(SlotName(item->slot)) + L" · 방어력 +" + Number(item->defense)
                : item->category == ItemCategory::Consumable
                    ? L"체력 회복 " + Number(item->healing * 100) + L"%"
                    : L"세계에서 채집하는 물자";
            Text(x, y + 52, stats, 14);
            Text(x, y + 78,
                 L"가격 " + std::to_wstring(item->price) + L" 동전 · 보유 " +
                     std::to_wstring(Quantity(game, id)),
                 13, Gold);
            Text(x, y + 102,
                 Equipped(game, id)                      ? L"장착 중"
                 : item->category == ItemCategory::Armor ? L"U 상태창에서 부위에 드래그"
                                                         : L"클릭 선택 후 장착·사용",
                 12, Muted);
            if (item->category == ItemCategory::Armor)
            {
                Text(x, y + 125, L"기존 장비는 가방에 그대로 보관", 12, Muted);
            }
            else if (item->category == ItemCategory::Weapon)
            {
                Text(x, y + 125, L"마법봉 기본 공격력 " + Number(item->attack), 12, Muted);
            }
        }
    } // namespace

    std::vector<ItemId> OwnedItems(const Game& game)
    {
        return ItemList(game, false);
    }

    std::vector<ItemId> WardrobeItems(const Game& game)
    {
        auto items = OwnedItems(game);
        items.erase(std::remove_if(items.begin(), items.end(),
                                   [](ItemId id)
                                   {
                                       const auto* item = FindItem(id);
                                       return !item || (item->category != ItemCategory::Armor &&
                                                        item->category != ItemCategory::Weapon);
                                   }),
                    items.end());
        return items;
    }

    std::vector<ItemId> WardrobeItems(const Game& game, Section section)
    {
        return FilterSection(WardrobeItems(game), section);
    }

    std::vector<ItemId> ShopItems(const Game& game, Section section)
    {
        return FilterSection(ItemList(game, true), section);
    }

    const wchar_t* SectionName(Section section)
    {
        switch (section)
        {
        case Section::Equipment:
            return L"장비";
        case Section::Appearance:
            return L"외형";
        case Section::Weapon:
            return L"무기";
        }
        return L"";
    }

    void DrawItemIcon(ItemId id, float x, float y)
    {
        Icon(id, x, y);
    }

    void DrawItemDetails(const Game& game, ItemId id, float x, float y, bool tooltip)
    {
        Details(game, id, x, y, tooltip);
    }

    bool IsOpen()
    {
        return mode != Mode::Closed;
    }

    void CancelPointer()
    {
        CharacterStatus::CancelPointer();
        pressed = dragging = mouseValid = false;
        dragged = ItemId::Count;
    }

    void Close(Game& game)
    {
        mode = Mode::Closed;
        shop = 0;
        game.requestedShop = game.tradingMerchant = 0;
        game.inputBlocked = false;
        game.ClearInput();
        CancelPointer();
        game.SetPaused(Game::PauseSource::Inventory, false);
    }

    void OpenInventory(Game& game)
    {
        if (game.Dead())
        {
            return;
        }
        Prepare(game);
        mode = Mode::Inventory;
        shop = game.tradingMerchant = game.requestedShop = 0;
        game.requestedMap = -1;
    }

    void OpenStatus(Game& game)
    {
        OpenInventory(game);
        if (!game.Dead())
        {
            mode = Mode::Status;
            CharacterStatus::Open();
        }
    }

    void OpenShop(Game& game)
    {
        const auto requested = game.requestedShop;
        game.requestedShop = 0;
        if (game.Dead() || !game.Shopkeeper(requested))
        {
            return;
        }
        Prepare(game);
        mode = Mode::Shop;
        shopSection = Section::Equipment;
        shop = game.tradingMerchant = requested;
    }

    void Update(Game& game)
    {
        if (game.Dead())
        {
            if (IsOpen())
            {
                Close(game);
            }
            return;
        }
        if (mode == Mode::Status)
        {
            CharacterStatus::Update(game);
            return;
        }
        if (game.requestedShop)
        {
            OpenShop(game);
        }
        if (mode == Mode::Shop && (game.tradingMerchant != shop || !game.Shopkeeper(shop)))
        {
            Close(game);
            game.Notify(L"상인과의 거래를 종료했습니다.");
        }
        const auto ids = List(game);
        if (selection >= ids.size())
        {
            selection = 0;
        }
        if (dragging && Quantity(game, dragged) == 0)
        {
            CancelPointer();
        }
    }

    bool Arrow(WorldScene::SpecialKey key, bool down)
    {
        if (!IsOpen())
        {
            return false;
        }
        if (mode == Mode::Status)
        {
            return CharacterStatus::Arrow(key, down);
        }
        using K = WorldScene::SpecialKey;
        if (key < K::Left || key > K::Down)
        {
            return false;
        }
        if (down)
        {
            int step = key == K::Left ? -1 : key == K::Right ? 1 : key == K::Up ? -6 : 6;
            const auto previous = selection;
            selection = static_cast<unsigned>((std::max)(0, static_cast<int>(selection) + step));
            if (selection != previous)
            {
                GameAudio::Play(GameAudio::Cue::Click);
            }
        }
        return true;
    }

    bool Key(Game& game, unsigned char key, bool down)
    {
        if (!IsOpen())
        {
            return false;
        }
        if (!down)
        {
            return true;
        }
        if (key == 27)
        {
            Close(game);
        }
        else if (key >= '1' && key <= '3' && (mode == Mode::Shop || mode == Mode::Status))
        {
            if (mode == Mode::Status)
            {
                CharacterStatus::SectionKey(key);
            }
            else
            {
                SelectSection(static_cast<Section>(key - '1'));
            }
        }
        else if (key == 'i' || key == 'I')
        {
            if (mode == Mode::Status)
            {
                CharacterStatus::ToggleWardrobe();
            }
            else if (mode == Mode::Inventory)
            {
                Close(game);
            }
            else
            {
                OpenInventory(game);
            }
        }
        else if (key == 'u' || key == 'U')
        {
            if (mode == Mode::Status)
            {
                Close(game);
            }
            else
            {
                OpenStatus(game);
            }
        }
        else if (key == '\r' || key == 'e' || key == 'E')
        {
            if (mode == Mode::Status)
            {
                CharacterStatus::Activate(game);
            }
            else
            {
                Activate(game);
            }
        }
        else if ((key == 'n' || key == 'N') && mode == Mode::Shop)
        {
            GameAudio::Play(game.SellSupplies(shop) ? GameAudio::Cue::Purchase : GameAudio::Cue::Error);
        }
        else if (key == 'h' || key == 'H')
        {
            game.UseItem(ItemId::HealingPotion);
        }
        return true;
    }

    void PointerMove(Game&, float x, float y, bool valid)
    {
        if (mode == Mode::Status)
        {
            CharacterStatus::PointerMove(x, y, valid);
            return;
        }
        mouse = {x, y};
        mouseValid = valid;
        if (pressed && DistanceSquared(mouse, pressedAt) >= 25)
        {
            dragging = true;
        }
    }

    void PointerButton(Game& game, float x, float y, bool down, bool valid)
    {
        if (mode == Mode::Status)
        {
            if (CharacterStatus::PointerButton(game, x, y, down, valid))
            {
                Close(game);
            }
            return;
        }
        mouse = {x, y};
        mouseValid = valid;
        if (!IsOpen() || !valid)
        {
            if (!down)
            {
                CancelPointer();
            }
            return;
        }
        if (down)
        {
            if (Rect{900, 175, 40, 30}.Hit(x, y))
            {
                Close(game);
                return;
            }
            if (mode == Mode::Shop)
            {
                for (unsigned i = 0; i < 3; ++i)
                {
                    if (Tabs[i].Hit(x, y))
                    {
                        SelectSection(static_cast<Section>(i));
                        return;
                    }
                }
                const ItemId essential = HitEssential(x, y);
                if (essential != ItemId::Count)
                {
                    CancelPointer();
                    GameAudio::Play(game.BuyItem(shop, essential) ? GameAudio::Cue::Purchase
                                                                  : GameAudio::Cue::Error);
                    return;
                }
            }
            if (PreviousPage.Hit(x, y) || NextPage.Hit(x, y))
            {
                ShiftPage(game, PreviousPage.Hit(x, y) ? -1 : 1);
                return;
            }
            if (Action.Hit(x, y))
            {
                Activate(game);
                return;
            }
            if (mode == Mode::Shop && Rect{60, 500, 280, 36}.Hit(x, y))
            {
                GameAudio::Play(game.SellSupplies(shop) ? GameAudio::Cue::Purchase : GameAudio::Cue::Error);
                return;
            }
            const int cell = HitCell(game, x, y);
            dragged = ItemId::Count;
            if (cell >= 0)
            {
                selection = static_cast<unsigned>(cell);
                GameAudio::Play(GameAudio::Cue::Click);
                if (mode != Mode::Shop)
                {
                    dragged = List(game)[selection];
                }
            }
            pressed = dragged != ItemId::Count;
            dragging = false;
            pressedAt = mouse;
        }
        else
        {
            pressed = dragging = false;
            dragged = ItemId::Count;
        }
    }

    void Scroll(const Game& game, float x, float y, double steps)
    {
        if (mode == Mode::Status)
        {
            CharacterStatus::Scroll(game, x, y, steps);
        }
        else if (IsOpen() && Grid.Hit(x, y) && std::isfinite(steps) && steps != 0)
        {
            ShiftPage(game, steps > 0 ? -1 : 1);
        }
    }

    void Render(const Game& game)
    {
        if (!IsOpen() || game.Dead())
        {
            return;
        }
        if (mode == Mode::Status)
        {
            CharacterStatus::Render(game);
            return;
        }
        Panel(-140, -10, 1280, 720, {.04f, .02f, .10f, .30f});
        Window(40, 158, 920, 468);
        Text(60, 175, mode == Mode::Shop ? L"별빛 상점" : L"인벤토리 · 보유한 아이템", 22, Gold);
        Text(905, 178, L"닫기", 13);
        Text(60, 211,
             L"HP " + Number(game.health) + L" / " + Number(game.MaxHealth()) + L"  ·  동전 " +
                 std::to_wstring(game.society.playerCoins),
             15);
        Text(60, 235,
             L"Lv." + std::to_wstring(game.growth.level) + L" · XP " +
                 std::to_wstring(game.growth.experience) + L" · 무기 강화 +" +
                 std::to_wstring(game.growth.weapon),
             12, Gold);
        if (mode == Mode::Shop)
        {
            for (unsigned i = 0; i < 3; ++i)
            {
                const auto& box = Tabs[i];
                const auto section = static_cast<Section>(i);
                Panel(box.x, box.y, box.w, box.h,
                      section == shopSection ? Color{.35f, .24f, .49f, 1} : MagicalTheme::Deep);
                CenteredText(box.x, box.y + 5, box.w, std::to_wstring(i + 1) + L" " + SectionName(section),
                             14, Gold);
            }
            Text(410, 247,
                 shopSection == Section::Appearance ? L"같은 의상을 외형용으로 구매 · 능력치는 유지"
                 : shopSection == Section::Weapon   ? L"마법봉 · 공격력과 가격을 비교하세요"
                                                    : L"방어구 · U 아이템창에 장착하면 능력치 적용",
                 12, Muted);
        }
        const auto ids = List(game);
        const unsigned pages =
            (std::max)(1u, static_cast<unsigned>((ids.size() + GridPageSize - 1) / GridPageSize));
        const unsigned first = selection / GridPageSize * GridPageSize;
        Panel(PreviousPage.x, PreviousPage.y, PreviousPage.w, PreviousPage.h, MagicalTheme::Deep);
        Panel(NextPage.x, NextPage.y, NextPage.w, NextPage.h, MagicalTheme::Deep);
        CenteredText(PreviousPage.x, PreviousPage.y + 3, PreviousPage.w, L"〈", 16, Gold);
        CenteredText(NextPage.x, NextPage.y + 3, NextPage.w, L"〉", 16, Gold);
        CenteredText(868, 220, 40,
                     std::to_wstring(selection / GridPageSize + 1) + L"/" + std::to_wstring(pages), 12);
        for (unsigned i = first; i < ids.size() && i < first + GridPageSize; ++i)
        {
            const auto& item = *FindItem(ids[i]);
            const auto cell = Cell(i);
            Panel(cell.x, cell.y, cell.w, cell.h,
                  i == selection ? Color{.32f, .22f, .46f, 1} : Color{.13f, .09f, .24f, 1});
            Icon(item.id, cell.x + 16, cell.y + 4);
            Text(cell.x + 4, cell.y + 46, std::wstring(item.name).substr(0, 5), 11, Gold);
            Text(cell.x + 4, cell.y + 60,
                 mode == Mode::Shop ? std::to_wstring(item.price) + L" 금"
                                    : L"x" + std::to_wstring(Quantity(game, item.id)),
                 10);
            if (Equipped(game, item.id))
            {
                Text(cell.x + 58, cell.y + 4, L"E", 13, Gold);
            }
        }
        if (!ids.empty())
        {
            Details(game, ids[(std::min)(selection, static_cast<unsigned>(ids.size() - 1))], 60, 265, false);
        }
        if (ids.empty())
        {
            CenteredText(Grid.x, Grid.y + 100, Grid.w, L"이 섹션에는 아이템이 없습니다.", 16, Muted);
        }
        if (mode == Mode::Shop)
        {
            Text(60, 406, L"회복·물자 · 가격 확인 후 클릭 구매", 12, Gold);
            for (unsigned i = 0; i < 4; ++i)
            {
                const auto& item = *FindItem(Essentials[i]);
                const auto box = EssentialCell(i);
                Panel(box.x, box.y, box.w, box.h, MagicalTheme::Deep);
                CenteredText(box.x, box.y + 6, box.w,
                             std::wstring(item.name) + L" " + std::to_wstring(item.price) + L"금", 12, Gold);
            }
            Panel(60, 500, 280, 36, {.16f, .20f, .21f, 1});
            Text(75, 509, L"물자 1개 판매 · +2 동전", 14);
        }
        Panel(Action.x, Action.y, Action.w, Action.h, {.20f, .32f, .28f, 1});
        Text(Action.x + 17, Action.y + 9,
             mode == Mode::Shop ? L"선택한 아이템 구매" : L"선택한 아이템 장착·사용", 14, Gold);
        Text(410, 578,
             mode == Mode::Shop ? L"1/2/3 섹션 · I 가방 · U 상태창 · Esc 닫기 · F12 골드 +100000"
                                : L"I 가방 · U 상태창 · Esc 닫기 · F12 골드 +100000",
             12);
        Text(60, 601,
             game.notice.empty() ? L"방어구: 가방 → 맞는 부위 드래그 / 해제: 부위 → 가방"
                                 : game.notice.substr(0, 58),
             12, Gold);
        if (dragging && mouseValid)
        {
            Panel(mouse.x - 2, mouse.y - 2, 46, 46, {.1f, .13f, .16f, .95f});
            Icon(dragged, mouse.x, mouse.y);
        }
        else if (mouseValid)
        {
            ItemId hover = HitEssential(mouse.x, mouse.y);
            const auto cell = HitCell(game, mouse.x, mouse.y);
            if (cell >= 0)
            {
                hover = ids[static_cast<unsigned>(cell)];
            }
            if (hover != ItemId::Count)
            {
                Details(game, hover, (std::clamp)(mouse.x + 16, 55.f, 710.f),
                        (std::clamp)(mouse.y + 16, 170.f, 465.f), true);
            }
        }
    }
} // namespace InventoryInterface
