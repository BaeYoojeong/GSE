#include "AcceptanceChecks.h"
#include "DarkAgeGame.h"
#include "InventoryInterface.h"
#include "WorldActors.h"
#include <algorithm>
#include <limits>
#include <sstream>

namespace Ashen
{
    void AcceptanceChecks::Wardrobe(const std::function<void(bool, const char*)>& require)
    {
        Inventory fresh;
        for (unsigned slot = 0; slot < ArmorSlotCount; ++slot)
        {
            require(fresh.Quantity(StarterOutfit[slot]) == 1 &&
                        fresh.Quantity(MadokaOutfit[slot]) == 1 &&
                        fresh.Equipped(static_cast<ArmorSlot>(slot)) == MadokaOutfit[slot],
                    "madoka_costume_is_equipped_and_previous_costume_remains_owned");
        }
        require(fresh.Defense() == 0, "materializing_the_old_costume_does_not_increase_player_defense");
        require(fresh.Add(ItemId::ClothChest) && fresh.Add(ItemId::IronChest) &&
                    fresh.Equip(ItemId::ClothChest) && fresh.EquipAppearance(ItemId::StarterDress) &&
                    fresh.Equip(ItemId::IronChest) && fresh.Defense() == 8 &&
                    fresh.Appearance(ArmorSlot::Chest) == ItemId::StarterDress,
                "changing_stat_equipment_preserves_the_separate_explicit_appearance");
        require(fresh.Unequip(ArmorSlot::Chest) && fresh.Defense() == 0 &&
                    fresh.Equipped(ArmorSlot::Chest) == ItemId::Count &&
                    fresh.VisualItem(ArmorSlot::Chest) == ItemId::StarterDress &&
                    fresh.Quantity(ItemId::StarterDress) == 1 && fresh.Quantity(ItemId::IronChest) == 1,
                "taking_off_stat_equipment_keeps_cosmetics_visible_and_owned_items_unchanged");
        std::ostringstream cosmeticOnly;
        fresh.Write(cosmeticOnly);
        Inventory cosmeticLoaded;
        std::istringstream cosmeticSave(cosmeticOnly.str());
        require(cosmeticLoaded.Read(cosmeticSave) &&
                    cosmeticLoaded.Equipped(ArmorSlot::Chest) == ItemId::Count &&
                    cosmeticLoaded.Appearance(ArmorSlot::Chest) == ItemId::StarterDress &&
                    cosmeticLoaded.Defense() == 0,
                "v4_roundtrips_a_cosmetic_outfit_with_no_stat_equipment_in_that_slot");
        for (unsigned slot = 0; slot < ArmorSlotCount; ++slot)
        {
            fresh.Unequip(static_cast<ArmorSlot>(slot));
            fresh.ClearAppearance(static_cast<ArmorSlot>(slot));
        }
        require(fresh.VisualArmorCode() == 0,
                "no_costume_layers_remain_only_when_equipment_and_cosmetics_are_both_empty");
        std::ostringstream saved;
        fresh.Write(saved);
        Inventory loaded;
        std::istringstream current(saved.str());
        require(loaded.Read(current) && loaded.VisualArmorCode() == 0 &&
                    loaded.Quantity(ItemId::StarterDress) == 1 && saved.str().find("INVENTORY_V4 ") == 0,
                "v4_preserves_undressed_state_and_does_not_reequip_starter_clothes_on_reload");

        const unsigned empty = (std::numeric_limits<unsigned>::max)();
        std::ostringstream old;
        old << "INVENTORY_V3 0 18";
        for (unsigned id = 0; id < 18; ++id)
        {
            old << ' ' << (id == 0 || id == static_cast<unsigned>(ItemId::ClothHelmet) ? 1 : 0);
        }
        old << ' ' << static_cast<unsigned>(ItemId::ClothHelmet);
        for (unsigned i = 0; i < ArmorSlotCount - 1; ++i)
        {
            old << ' ' << empty;
        }
        for (unsigned i = 0; i < ArmorSlotCount; ++i)
        {
            old << ' ' << empty;
        }
        Inventory migrated;
        std::istringstream legacy(old.str());
        require(migrated.Read(legacy) && migrated.Equipped(ArmorSlot::Head) == ItemId::MadokaHeadpiece &&
                    migrated.Equipped(ArmorSlot::Chest) == ItemId::MadokaTop && migrated.Defense() == 0 &&
                    migrated.Quantity(ItemId::StarterRibbon) == 1 && migrated.Quantity(ItemId::ClothHelmet) == 1,
                "legacy_migration_equips_madoka_once_and_keeps_all_previous_items_owned");
        const auto before = loaded.VisualArmorCode();
        std::istringstream truncated("INVENTORY_V4 0 18");
        require(!loaded.Read(truncated) && loaded.VisualArmorCode() == before,
                "truncated_v4_catalog_is_rejected_without_granting_or_equipping_clothes");

        Game game;
        game.headless = true;
        game.hero = &game.scene.Create<PlayerActor>(0, game);
        game.supplies = 8;
        game.inventory.Add(ItemId::HealingPotion);
        game.inventory.Add(ItemId::Bread);
        game.inventory.Add(ItemId::Stew);
        const auto wardrobe = InventoryInterface::WardrobeItems(game);
        const auto all = InventoryInterface::OwnedItems(game);
        require(wardrobe.size() == ArmorSlotCount * 2 + 1 && all.size() > wardrobe.size() &&
                    std::all_of(wardrobe.begin(), wardrobe.end(),
                                [](ItemId id)
                                {
                                    const auto category = FindItem(id)->category;
                                    return category == ItemCategory::Armor ||
                                           category == ItemCategory::Weapon;
                                }),
                "u_wardrobe_shows_only_owned_clothes_and_wands_while_i_inventory_keeps_other_items");
        InventoryInterface::OpenStatus(game);
        InventoryInterface::PointerButton(game, 346, 350, true);
        InventoryInterface::PointerMove(game, 436, 544);
        InventoryInterface::PointerButton(game, 436, 544, false);
        require(game.inventory.VisualItem(ArmorSlot::Chest) == ItemId::Count &&
                    game.inventory.Quantity(ItemId::StarterDress) == 1,
                "dragging_the_current_dress_back_to_wardrobe_removes_the_visible_layer");
        // Equipment section: ribbon, dress, stockings, gloves, boots.
        InventoryInterface::PointerButton(game, 350, 544, true);
        InventoryInterface::PointerMove(game, 266, 350);
        InventoryInterface::PointerButton(game, 266, 350, false);
        require(game.inventory.Equipped(ArmorSlot::Chest) == ItemId::Count &&
                    game.inventory.Equipped(ArmorSlot::Head) == ItemId::MadokaHeadpiece,
                "a_dress_cannot_be_dropped_into_the_head_slot");
        InventoryInterface::PointerButton(game, 350, 544, true);
        InventoryInterface::PointerMove(game, 346, 350);
        InventoryInterface::PointerButton(game, 346, 350, false);
        require(game.inventory.Equipped(ArmorSlot::Chest) == ItemId::StarterDress &&
                    game.inventory.Quantity(ItemId::StarterDress) == 1,
                "dragging_owned_dress_to_the_chest_slot_puts_it_back_on_without_duplication");
        require(game.inventory.Add(ItemId::ClothChest),
                "independent_cosmetic_drag_fixture_grants_owned_dress");
        // The added cloth dress is now the first armor in the filtered wardrobe, before starter pieces.
        InventoryInterface::PointerButton(game, 266, 544, true);
        InventoryInterface::PointerMove(game, 628, 350);
        InventoryInterface::PointerButton(game, 628, 350, false);
        InventoryInterface::PointerButton(game, 346, 350, true);
        InventoryInterface::PointerMove(game, 436, 544);
        InventoryInterface::PointerButton(game, 436, 544, false);
        require(game.inventory.Equipped(ArmorSlot::Chest) == ItemId::Count &&
                    game.inventory.Appearance(ArmorSlot::Chest) == ItemId::ClothChest &&
                    game.inventory.VisualItem(ArmorSlot::Chest) == ItemId::ClothChest,
                "u_equipment_drag_out_does_not_remove_the_appearance_pane_item");
        InventoryInterface::PointerButton(game, 628, 350, true);
        InventoryInterface::PointerMove(game, 436, 544);
        InventoryInterface::PointerButton(game, 436, 544, false);
        require(game.inventory.Appearance(ArmorSlot::Chest) == ItemId::Count &&
                    game.inventory.VisualItem(ArmorSlot::Chest) == ItemId::Count,
                "u_cosmetic_drag_out_removes_only_that_explicit_appearance");
        InventoryInterface::Close(game);
    }
} // namespace Ashen
