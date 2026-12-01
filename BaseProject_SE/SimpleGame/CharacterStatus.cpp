#include "CharacterStatus.h"
#include "GameAudio.h"
#include "InventoryInterface.h"
#include "DarkAgeGame.h"
#include "DarkAgeRenderer.h"
#include "MagicalTheme.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace CharacterStatus
{
    namespace
    {
        using namespace Ashen;
        using namespace AshenRenderer;

        struct Rect
        {
            float x, y, w, h;

            bool Hit(float px, float py) const
            {
                return px >= x && px < x + w && py >= y && py < y + h;
            }
        };

        constexpr Rect Equipment[] = {{234, 322, 64, 68},
                                      {314, 322, 64, 68},
                                      {394, 322, 64, 68},
                                      {274, 410, 64, 68},
                                      {354, 410, 64, 68}};
        constexpr Rect Looks[] = {{516, 322, 64, 68},
                                  {596, 322, 64, 68},
                                  {676, 322, 64, 68},
                                  {556, 410, 64, 68},
                                  {636, 410, 64, 68}};
        constexpr Rect Tabs[] = {{270, 492, 88, 24}, {366, 492, 88, 24}, {462, 492, 88, 24}};
        constexpr Rect Wardrobe = {218, 518, 546, 144}, Weapon = {782, 116, 280, 546};
        constexpr Rect Close = {1026, 70, 42, 30}, Previous = {684, 494, 28, 22}, Next = {720, 494, 28, 22};
        constexpr unsigned PageSize = 12;
        unsigned selection = 0;
        InventoryInterface::Section section = InventoryInterface::Section::Equipment;
        bool wardrobeOpen = true, pressed = false, dragging = false, validMouse = false;
        Vec2 mouse, pressedAt;
        ItemId dragged = ItemId::Count;
        ArmorSlot source = ArmorSlot::None;
        bool sourceLook = false;

        Rect Cell(unsigned index)
        {
            const unsigned cell = index % PageSize;
            return {226 + (cell % 6) * 88.f, 526 + (cell / 6) * 68.f, 80, 60};
        }

        unsigned Quantity(const Game& game, ItemId item)
        {
            return game.inventory.Quantity(item);
        }

        int HitCell(const Game& game, float x, float y)
        {
            if (!wardrobeOpen)
            {
                return -1;
            }
            const auto items = InventoryInterface::WardrobeItems(game, section);
            const unsigned first = selection / PageSize * PageSize;
            for (unsigned i = first; i < items.size() && i < first + PageSize; ++i)
            {
                if (Cell(i).Hit(x, y))
                {
                    return static_cast<int>(i);
                }
            }
            return -1;
        }

        ArmorSlot HitSlot(float x, float y, bool appearance)
        {
            for (unsigned slot = 0; slot < ArmorSlotCount; ++slot)
            {
                if ((appearance ? Looks[slot] : Equipment[slot]).Hit(x, y))
                {
                    return static_cast<ArmorSlot>(slot);
                }
            }
            return ArmorSlot::None;
        }

        std::wstring Number(float value)
        {
            std::wostringstream text;
            text << std::fixed << std::setprecision(1) << value;
            return text.str();
        }

        void Page(const Game& game, int direction)
        {
            const auto previous = selection;
            const auto count = InventoryInterface::WardrobeItems(game, section).size();
            const int pages = (std::max)(1, static_cast<int>((count + PageSize - 1) / PageSize));
            const int page = (std::clamp)(static_cast<int>(selection / PageSize) + direction, 0, pages - 1);
            selection = static_cast<unsigned>(page) * PageSize;
            if (selection != previous)
            {
                GameAudio::Play(GameAudio::Cue::Click);
            }
            CancelPointer();
        }

        void SelectSection(InventoryInterface::Section value)
        {
            if (section != value)
            {
                GameAudio::Play(GameAudio::Cue::Click);
            }
            section = value;
            selection = 0;
            CancelPointer();
        }

        void Bar(float y, float value, float maximum, Color color)
        {
            Panel(402, y, 240, 12, MagicalTheme::Deep);
            Panel(404, y + 2, 236 * (std::clamp)(value / maximum, 0.f, 1.f), 8, color);
            Text(664, y - 4, Number(value), 17, MagicalTheme::Paper);
        }

        void Slots(const Game& game, bool appearance)
        {
            const wchar_t* names[] = {L"머리", L"상의", L"하의", L"손", L"발"};
            const auto* item = FindItem(dragged);
            for (unsigned index = 0; index < ArmorSlotCount; ++index)
            {
                const auto slot = static_cast<ArmorSlot>(index);
                const auto& box = appearance ? Looks[index] : Equipment[index];
                const ItemId id =
                    appearance ? game.inventory.Appearance(slot) : game.inventory.Equipped(slot);
                // The appearance pane displays explicit cosmetic choices only, not equipment fallback copies.
                const ItemId visible = id;
                const bool match =
                    dragging && item && item->category == ItemCategory::Armor && item->slot == slot;
                Panel(box.x - 2, box.y - 2, box.w + 4, box.h + 4,
                      match ? MagicalTheme::Mint : MagicalTheme::Border);
                Panel(box.x, box.y, box.w, box.h, MagicalTheme::Deep);
                if (visible != ItemId::Count)
                {
                    InventoryInterface::DrawItemIcon(visible, box.x + 11, box.y + 3);
                }
                if (appearance && id == ItemId::Count)
                {
                    Panel(box.x + 1, box.y + 1, 42, 15, MagicalTheme::Deep);
                    Text(box.x + 2, box.y + 2, L"미설정", 12, MagicalTheme::Muted);
                }
                CenteredText(box.x, box.y + 47, box.w, names[index], 14, MagicalTheme::Paper);
            }
        }

        void DrawWardrobe(const Game& game)
        {
            using namespace MagicalTheme;
            Text(222, 493, L"옷장", 15, Paper);
            if (wardrobeOpen)
            {
                for (unsigned i = 0; i < 3; ++i)
                {
                    const auto& box = Tabs[i];
                    const auto value = static_cast<InventoryInterface::Section>(i);
                    Panel(box.x, box.y, box.w, box.h, section == value ? Color{.35f, .24f, .49f, 1} : Deep);
                    CenteredText(box.x, box.y + 4, box.w,
                                 std::to_wstring(i + 1) + L" " + InventoryInterface::SectionName(value), 12,
                                 Paper);
                }
            }
            Text(222, 665, wardrobeOpen ? L"I 접기 · 슬롯→옷장: 벗기 · F12 골드 +100000" : L"I 열기", 12,
                 Muted);
            Window(Wardrobe.x, Wardrobe.y, Wardrobe.w, Wardrobe.h);
            if (!wardrobeOpen)
            {
                CenteredText(Wardrobe.x, 568, Wardrobe.w, L"I 키로 옷장을 펼치세요", 16, Lavender);
                return;
            }
            const auto items = InventoryInterface::WardrobeItems(game, section);
            const unsigned first = selection / PageSize * PageSize;
            const unsigned pages =
                (std::max)(1u, static_cast<unsigned>((items.size() + PageSize - 1) / PageSize));
            Text(620, 495, std::to_wstring(selection / PageSize + 1) + L"/" + std::to_wstring(pages), 12,
                 Paper);
            Panel(Previous.x, Previous.y, Previous.w, Previous.h, Deep);
            Panel(Next.x, Next.y, Next.w, Next.h, Deep);
            CenteredText(Previous.x, Previous.y, Previous.w, L"〈", 16, Paper);
            CenteredText(Next.x, Next.y, Next.w, L"〉", 16, Paper);
            if (items.empty())
            {
                CenteredText(Wardrobe.x, 572, Wardrobe.w, L"이 섹션에 보유한 아이템이 없습니다.", 15, Muted);
            }
            for (unsigned i = first; i < items.size() && i < first + PageSize; ++i)
            {
                const auto box = Cell(i);
                const auto* item = FindItem(items[i]);
                Panel(box.x, box.y, box.w, box.h, i == selection ? Color{.28f, .19f, .43f, 1} : Deep);
                const bool worn = item->category == ItemCategory::Weapon
                                      ? game.inventory.Equipped() == items[i]
                                  : section == InventoryInterface::Section::Appearance
                                      ? game.inventory.Appearance(item->slot) == items[i]
                                      : game.inventory.Equipped(item->slot) == items[i];
                if (worn)
                {
                    Panel(box.x, box.y, 3, box.h, Mint);
                }
                InventoryInterface::DrawItemIcon(items[i], box.x + 18, box.y);
                CenteredText(box.x, box.y + 44, box.w, std::wstring(item->name).substr(0, 5), 12, Paper);
                Text(box.x + 55, box.y + 2, std::to_wstring(Quantity(game, items[i])), 12, Lavender);
            }
        }
    } // namespace

    void Open()
    {
        selection = 0;
        section = InventoryInterface::Section::Equipment;
        wardrobeOpen = true;
        CancelPointer();
    }

    void CancelPointer()
    {
        pressed = dragging = validMouse = false;
        source = ArmorSlot::None;
        sourceLook = false;
        dragged = ItemId::Count;
    }

    void ToggleWardrobe()
    {
        wardrobeOpen = !wardrobeOpen;
        CancelPointer();
    }

    bool SectionKey(unsigned char key)
    {
        if (key < '1' || key > '3')
        {
            return false;
        }
        wardrobeOpen = true;
        SelectSection(static_cast<InventoryInterface::Section>(key - '1'));
        return true;
    }

    void Update(const Game& game)
    {
        const auto items = InventoryInterface::WardrobeItems(game, section);
        if (selection >= items.size())
        {
            selection = 0;
        }
        if (dragging && Quantity(game, dragged) == 0)
        {
            CancelPointer();
        }
    }

    void Activate(Game& game)
    {
        const auto items = InventoryInterface::WardrobeItems(game, section);
        if (wardrobeOpen && selection < items.size())
        {
            if (section == InventoryInterface::Section::Appearance)
            {
                GameAudio::Play(game.UseAppearance(items[selection]) ? GameAudio::Cue::Confirm
                                                                     : GameAudio::Cue::Error);
            }
            else
            {
                GameAudio::Play(game.UseItem(items[selection]) ? GameAudio::Cue::Confirm
                                                               : GameAudio::Cue::Error);
            }
        }
    }

    bool Arrow(WorldScene::SpecialKey key, bool down)
    {
        using K = WorldScene::SpecialKey;
        if (key < K::Left || key > K::Down)
        {
            return false;
        }
        if (down && wardrobeOpen)
        {
            const int step = key == K::Left ? -1 : key == K::Right ? 1 : key == K::Up ? -6 : 6;
            const auto previous = selection;
            selection = static_cast<unsigned>((std::max)(0, static_cast<int>(selection) + step));
            if (selection != previous)
            {
                GameAudio::Play(GameAudio::Cue::Click);
            }
        }
        return true;
    }

    void PointerMove(float x, float y, bool valid)
    {
        mouse = {x, y};
        validMouse = valid;
        if (valid && pressed && DistanceSquared(mouse, pressedAt) >= 25)
        {
            dragging = true;
        }
    }

    bool PointerButton(Game& game, float x, float y, bool down, bool valid)
    {
        mouse = {x, y};
        validMouse = valid;
        if (!valid)
        {
            if (!down)
            {
                CancelPointer();
            }
            return false;
        }
        if (down)
        {
            if (Close.Hit(x, y))
            {
                return true;
            }
            if (wardrobeOpen)
            {
                for (unsigned i = 0; i < 3; ++i)
                {
                    if (Tabs[i].Hit(x, y))
                    {
                        SelectSection(static_cast<InventoryInterface::Section>(i));
                        return false;
                    }
                }
            }
            if (wardrobeOpen && (Previous.Hit(x, y) || Next.Hit(x, y)))
            {
                Page(game, Previous.Hit(x, y) ? -1 : 1);
                return false;
            }
            const int cell = HitCell(game, x, y);
            source = HitSlot(x, y, false);
            sourceLook = false;
            if (source == ArmorSlot::None)
            {
                source = HitSlot(x, y, true);
                sourceLook = source != ArmorSlot::None;
            }
            dragged = ItemId::Count;
            if (cell >= 0)
            {
                selection = static_cast<unsigned>(cell);
                dragged = InventoryInterface::WardrobeItems(game, section)[selection];
            }
            else if (source != ArmorSlot::None)
            {
                dragged = sourceLook ? game.inventory.Appearance(source) : game.inventory.Equipped(source);
            }
            pressed = dragged != ItemId::Count;
            if (pressed)
            {
                GameAudio::Play(GameAudio::Cue::Click);
            }
            dragging = false;
            pressedAt = mouse;
        }
        else
        {
            dragging = dragging || (pressed && DistanceSquared(mouse, pressedAt) >= 25);
            const ItemId current = source == ArmorSlot::None ? dragged
                                   : sourceLook              ? game.inventory.Appearance(source)
                                                             : game.inventory.Equipped(source);
            if (pressed && dragging && current == dragged && Quantity(game, dragged) > 0)
            {
                const auto equip = HitSlot(x, y, false), look = HitSlot(x, y, true);
                const auto* item = FindItem(dragged);
                const auto target = look != ArmorSlot::None ? look : equip;
                if (target != ArmorSlot::None && item && item->category == ItemCategory::Armor &&
                    item->slot == target)
                {
                    if (look != ArmorSlot::None)
                    {
                        GameAudio::Play(game.UseAppearance(dragged) ? GameAudio::Cue::Confirm
                                                                    : GameAudio::Cue::Error);
                    }
                    else
                    {
                        GameAudio::Play(game.UseItem(dragged) ? GameAudio::Cue::Confirm
                                                              : GameAudio::Cue::Error);
                    }
                }
                else if (source != ArmorSlot::None && wardrobeOpen && Wardrobe.Hit(x, y))
                {
                    if (sourceLook)
                    {
                        GameAudio::Play(game.ClearAppearance(source) ? GameAudio::Cue::Confirm
                                                                     : GameAudio::Cue::Error);
                    }
                    else
                    {
                        GameAudio::Play(game.UnequipArmor(source) ? GameAudio::Cue::Confirm
                                                                  : GameAudio::Cue::Error);
                    }
                }
                else if (item && item->category == ItemCategory::Weapon && Weapon.Hit(x, y))
                {
                    GameAudio::Play(game.UseItem(dragged) ? GameAudio::Cue::Confirm : GameAudio::Cue::Error);
                }
                else if (target != ArmorSlot::None)
                {
                    game.Notify(L"의상은 맞는 부위에, 마법봉은 오른쪽 무기 칸에 놓으세요.");
                    GameAudio::Play(GameAudio::Cue::Error);
                }
            }
            CancelPointer();
            mouse = {x, y};
            validMouse = true;
        }
        return false;
    }

    void Scroll(const Game& game, float x, float y, double steps)
    {
        if (wardrobeOpen && Wardrobe.Hit(x, y) && std::isfinite(steps) && steps != 0)
        {
            Page(game, steps > 0 ? -1 : 1);
        }
    }

    void Render(const Game& game)
    {
        using namespace MagicalTheme;
        Panel(-140, -10, 1280, 720, {.035f, .02f, .09f, .65f});
        Window(-88, 54, 1176, 624);
        Text(-64, 72, L"마법소녀 상태", 24, Paper);
        Text(218, 80,
             game.notice.empty() ? L"장비는 능력치 · 외형은 모습 · 슬롯별로 해제" : game.notice.substr(0, 50),
             14, game.notice.empty() ? Muted : Rose);
        Text(Close.x, Close.y + 4, L"닫기", 14, Paper);

        Window(-64, 116, 260, 546);
        CenteredText(-64, 132, 260, L"현재 캐릭터", 20, Lavender);
        Panel(-38, 564, 208, 4, Border);
        Panel(-16, 568, 164, 4, Deep);
        Clip(-60, 164, 252, 406);
        PlayerPreview(game, 66, 560, 4.5f);
        EndClip();
        CenteredText(-64, 590, 260, L"겜도카 · Lv." + std::to_wstring(game.growth.level), 20, Paper);
        CenteredText(-64, 624, 260, L"HP " + Number(game.health) + L" / " + Number(game.MaxHealth()), 16,
                     Rose);

        Window(218, 116, 546, 126);
        Text(234, 128, L"주문력(공격력)", 17, Paper);
        Bar(136, game.ShotDamage(), (std::max)(40.f, game.ShotDamage()), Rose);
        Text(234, 166, L"방어", 17, Paper);
        Bar(174, game.inventory.Defense(), 24.f, Mint);
        Text(234, 202, L"사망 횟수: " + std::to_wstring(game.deathCount) + L"번", 17, Paper);

        Window(218, 260, 264, 228);
        Window(500, 260, 264, 228);
        CenteredText(218, 273, 264, L"아이템창", 20, Paper);
        CenteredText(500, 273, 264, L"외형창", 20, Paper);
        CenteredText(218, 300, 264, L"능력치에 반영되는 장비", 12, Muted);
        CenteredText(500, 300, 264, L"미설정 시 장비 외형 사용", 12, Muted);
        Slots(game, false);
        Slots(game, true);
        DrawWardrobe(game);

        Window(Weapon.x, Weapon.y, Weapon.w, Weapon.h);
        const auto* draggedItem = FindItem(dragged);
        const bool wandDrop = dragging && draggedItem && draggedItem->category == ItemCategory::Weapon;
        if (wandDrop)
        {
            Panel(Weapon.x + 4, Weapon.y + 4, Weapon.w - 8, 3, Mint);
            Panel(Weapon.x + 4, Weapon.y + 4, 3, Weapon.h - 8, Mint);
            Panel(Weapon.x + Weapon.w - 7, Weapon.y + 4, 3, Weapon.h - 8, Mint);
        }
        CenteredText(Weapon.x, 132, Weapon.w, L"무기 외형", 20, Lavender);
        Clip(790, 166, 264, 354);
        WeaponPreview(game.inventory.Equipped(), 922, 500, 4.8f);
        EndClip();
        CenteredText(Weapon.x, 532, Weapon.w, L"현재 무기", 16, Muted);
        CenteredText(Weapon.x, 562, Weapon.w, FindItem(game.inventory.Equipped())->name, 22, Paper);
        CenteredText(Weapon.x, 608, Weapon.w, L"마법 공격력 " + Number(game.ShotDamage()), 16, Rose);
        CenteredText(Weapon.x, 636, Weapon.w,
                     wandDrop ? L"여기에 마법봉을 놓으세요" : L"강화 +" + std::to_wstring(game.growth.weapon),
                     14, wandDrop ? Mint : Lavender);

        if (dragging && validMouse)
        {
            Panel(mouse.x - 2, mouse.y - 2, 46, 46, Deep);
            InventoryInterface::DrawItemIcon(dragged, mouse.x, mouse.y);
        }
        else if (validMouse)
        {
            const auto items = InventoryInterface::WardrobeItems(game, section);
            const int cell = HitCell(game, mouse.x, mouse.y);
            const auto equip = HitSlot(mouse.x, mouse.y, false), look = HitSlot(mouse.x, mouse.y, true);
            const ItemId hover = cell >= 0                  ? items[static_cast<unsigned>(cell)]
                                 : equip != ArmorSlot::None ? game.inventory.Equipped(equip)
                                 : look != ArmorSlot::None  ? game.inventory.Appearance(look)
                                                            : ItemId::Count;
            if (hover != ItemId::Count)
            {
                InventoryInterface::DrawItemDetails(game, hover, (std::clamp)(mouse.x + 16, -70.f, 780.f),
                                                    (std::clamp)(mouse.y + 16, 100.f, 500.f), true);
            }
        }
    }
} // namespace CharacterStatus
