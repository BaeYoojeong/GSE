#include "AcceptanceChecks.h"
#include "DarkAgeGame.h"
#include "InventoryInterface.h"
#include "WorldActors.h"
#include <algorithm>

namespace Ashen
{
    void AcceptanceChecks::ItemSections(const std::function<void(bool, const char*)>& require)
    {
        using Section = InventoryInterface::Section;
        Game game;
        game.headless = true;
        game.hero = &game.scene.Create<PlayerActor>(0, game);
        game.hero->position = {384, 600};
        game.inventory.Add(ItemId::ClothHelmet);
        game.inventory.Add(ItemId::IronStaff);
        game.inventory.Add(ItemId::HealingPotion);
        const auto equipment = InventoryInterface::WardrobeItems(game, Section::Equipment);
        const auto appearance = InventoryInterface::WardrobeItems(game, Section::Appearance);
        const auto weapons = InventoryInterface::WardrobeItems(game, Section::Weapon);
        require(equipment == appearance && equipment.size() == ArmorSlotCount * 2 + 1 && weapons.size() == 2 &&
                    std::all_of(equipment.begin(), equipment.end(),
                                [](ItemId id) { return FindItem(id)->category == ItemCategory::Armor; }) &&
                    std::all_of(weapons.begin(), weapons.end(),
                                [](ItemId id) { return FindItem(id)->category == ItemCategory::Weapon; }),
                "wardrobe_sections_filter_by_use_without_duplicating_owned_items");
        for (const auto section : {Section::Equipment, Section::Appearance, Section::Weapon})
        {
            const auto stock = InventoryInterface::ShopItems(game, section);
            require(!stock.empty() && std::all_of(stock.begin(), stock.end(),
                                                  [section](ItemId id)
                                                  {
                                                      const auto& item = *FindItem(id);
                                                      return item.price > 0 &&
                                                             (section == Section::Weapon
                                                                  ? item.category == ItemCategory::Weapon
                                                                  : item.category == ItemCategory::Armor);
                                                  }),
                    "shop_sections_exclude_free_items_food_and_resources_from_main_tabs");
        }
        InventoryInterface::OpenStatus(game);
        const auto originalHead = game.inventory.Equipped(ArmorSlot::Head);
        InventoryInterface::Key(game, '2', true);
        InventoryInterface::Key(game, '\r', true);
        require(game.inventory.Appearance(ArmorSlot::Head) == ItemId::ClothHelmet &&
                    game.inventory.Equipped(ArmorSlot::Head) == originalHead && game.inventory.Defense() == 0,
                "appearance_section_keyboard_activation_applies_only_cosmetics");
        // Start dragging a dress, then change sections before releasing over an equipment slot.
        InventoryInterface::PointerButton(game, 442, 544, true);
        InventoryInterface::PointerMove(game, 450, 540);
        InventoryInterface::PointerButton(game, 500, 502, true);
        InventoryInterface::PointerButton(game, 346, 350, false);
        require(game.inventory.Equipped(ArmorSlot::Chest) == ItemId::MadokaTop &&
                    game.inventory.Appearance(ArmorSlot::Chest) == ItemId::Count,
                "switching_section_cancels_in_flight_drag");
        InventoryInterface::Arrow(WorldScene::SpecialKey::Right, true);
        InventoryInterface::Key(game, '\r', true);
        require(game.inventory.Equipped() == ItemId::IronStaff,
                "weapon_tab_click_and_keyboard_activation_select_only_wands");
        InventoryInterface::Key(game, '1', true);
        InventoryInterface::Key(game, '\r', true);
        require(game.inventory.Equipped(ArmorSlot::Head) == ItemId::ClothHelmet &&
                    game.inventory.Appearance(ArmorSlot::Head) == ItemId::ClothHelmet &&
                    game.inventory.Defense() == 2,
                "equipment_section_resets_selection_and_preserves_explicit_cosmetic");
        InventoryInterface::Close(game);

        auto& root = game.scene.Create<Actor>(0);
        game.chunks.emplace(ChunkKey{}, root.Id());
        auto& merchant = game.Spawn(Kind::FixedMerchant, {}, root.Id(), {400, 600});
        merchant.memory = FixedVendorBase;
        game.requestedShop = merchant.Id();
        game.society.playerCoins = 20;
        // This isolated fixture has no save path; previous wardrobe saves deliberately failed.
        game.storageHealthy = true;
        InventoryInterface::OpenShop(game);
        game.GrantDebugGold();
        require(game.society.playerCoins == 100020 && game.Paused(),
                "debug_gold_adds_100000_while_shop_is_paused");
        const int vendorBefore = game.society.vendors[0].coins;
        const auto potionsBefore = game.inventory.Quantity(ItemId::HealingPotion);
        InventoryInterface::PointerButton(game, 100, 440, true);
        InventoryInterface::PointerButton(game, 100, 440, false);
        require(game.society.playerCoins == 100014 && game.society.vendors[0].coins == vendorBefore + 6 &&
                    game.inventory.Quantity(ItemId::HealingPotion) == potionsBefore + 1 && game.Paused(),
                "separate_essentials_buttons_use_existing_purchase_and_pause_rules");
        game.society.playerCoins = 999950;
        game.GrantDebugGold();
        game.GrantDebugGold();
        require(game.society.playerCoins == 1000000,
                "repeated_debug_gold_grants_respect_existing_save_purse_limit");
        InventoryInterface::Close(game);
    }
} // namespace Ashen
