#include "AcceptanceChecks.h"
#include "DarkAgeGame.h"
#include "WorldActors.h"
#include "InventoryInterface.h"
#include <sstream>

namespace Ashen
{
    void AcceptanceChecks::Equipment(const std::function<void(bool, const char*)>& require)
    {
        Inventory inventory;
        std::istringstream legacy("INVENTORY_V1 1 1 1 0 3 0");
        require(inventory.Read(legacy) && inventory.Equipped() == ItemId::IronStaff &&
                    inventory.Quantity(ItemId::HealingPotion) == 3,
                "legacy_inventory_keeps_weapon_and_consumables");
        require(inventory.Add(ItemId::ClothHelmet) && inventory.Add(ItemId::IronHelmet) &&
                    inventory.Equip(ItemId::ClothHelmet) && inventory.Defense() == 2 &&
                    inventory.Equip(ItemId::IronHelmet) && inventory.Defense() == 4 &&
                    inventory.Quantity(ItemId::ClothHelmet) == 1,
                "armor_swap_preserves_ownership_and_changes_defense");
        require(!inventory.Equip(ItemId::IronChest) &&
                    inventory.Equipped(ArmorSlot::Chest) == ItemId::MadokaTop,
                "unowned_armor_cannot_be_equipped");
        require(inventory.EquipAppearance(ItemId::ClothHelmet) && inventory.Defense() == 4 &&
                    inventory.VisualArmorCode() != inventory.ArmorCode(),
                "cosmetic_override_changes_visuals_without_changing_defense");
        require(!inventory.EquipAppearance(ItemId::IronChest) &&
                    !inventory.EquipAppearance(ItemId::IronStaff),
                "cosmetic_slots_reject_unowned_items_and_weapons");
        std::ostringstream encoded;
        inventory.Write(encoded);
        Inventory decoded;
        std::istringstream input(encoded.str());
        require(decoded.Read(input) && decoded.Equipped(ArmorSlot::Head) == ItemId::IronHelmet &&
                    decoded.Defense() == 4 && decoded.Appearance(ArmorSlot::Head) == ItemId::ClothHelmet,
                "inventory_v4_roundtrips_equipment_and_appearance_slots");
        require(decoded.Unequip(ArmorSlot::Head) && decoded.Quantity(ItemId::IronHelmet) == 1 &&
                    decoded.Defense() == 0 && decoded.Appearance(ArmorSlot::Head) == ItemId::ClothHelmet &&
                    decoded.VisualItem(ArmorSlot::Head) == ItemId::ClothHelmet,
                "removing_stat_equipment_preserves_the_explicit_cosmetic_slot");
        require(decoded.ClearAppearance(ArmorSlot::Head) && decoded.VisualArmorCode() == decoded.ArmorCode(),
                "only_clearing_the_cosmetic_slot_restores_equipment_fallback");
        std::ostringstream v2;
        v2 << "INVENTORY_V2 " << static_cast<unsigned>(inventory.Equipped()) << ' ' << ItemTypeCount;
        for (const auto& item : Items())
        {
            v2 << ' ' << inventory.Quantity(item.id);
        }
        for (unsigned slot = 0; slot < ArmorSlotCount; ++slot)
        {
            const auto id = inventory.Equipped(static_cast<ArmorSlot>(slot));
            v2 << ' ' << (id == ItemId::Count ? 4294967295u : static_cast<unsigned>(id));
        }
        Inventory old;
        std::istringstream oldSave(v2.str());
        require(old.Read(oldSave) && old.Appearance(ArmorSlot::Head) == ItemId::Count && old.Defense() == 4,
                "inventory_v2_loads_with_no_cosmetic_override_and_preserves_stats");
        auto invalid = encoded.str();
        const auto appearanceStart = invalid.rfind(" 6 ");
        require(appearanceStart != std::string::npos, "cosmetic_fixture_contains_a_helmet_override");
        invalid.replace(appearanceStart + 1, 1, "7");
        const auto previous = inventory.VisualArmorCode();
        std::istringstream bad(invalid);
        require(!inventory.Read(bad) && inventory.VisualArmorCode() == previous && inventory.Defense() == 4,
                "wrong_slot_cosmetic_is_rejected_without_partially_replacing_inventory");
        float lastAttack = 0;
        int lastPrice = -1;
        for (ItemId id : {ItemId::TravelerStaff, ItemId::IronStaff, ItemId::SteelStaff, ItemId::EmberStaff})
        {
            const auto& item = *FindItem(id);
            require(item.attack > lastAttack && item.price > lastPrice,
                    "wand_prices_increase_with_magic_attack");
            lastAttack = item.attack;
            lastPrice = item.price;
        }
        Game game;
        game.headless = true;
        game.health = 50;
        game.supplies = 0;
        game.hero = &game.scene.Create<PlayerActor>(0, game);
        game.hero->position = {384, 600};
        auto& root = game.scene.Create<Actor>(0);
        game.chunks.emplace(ChunkKey{}, root.Id());
        auto& merchant = game.Spawn(Kind::FixedMerchant, {}, root.Id(), {400, 600});
        merchant.memory = FixedVendorBase;
        const Vec2 original = merchant.position;
        merchant.Update(2);
        require(merchant.position.x == original.x && merchant.position.y == original.y &&
                    game.Shopkeeper(merchant.Id()) == FixedVendorBase,
                "fixed_merchant_stays_at_its_stall_and_is_physically_accessible");
        const int beforeCoins = game.society.vendors[0].coins;
        game.society.playerCoins = 100;
        require(game.society.PurchaseItem(game, FixedVendorBase, ItemId::ClothHelmet) &&
                    game.society.playerCoins == 92 && game.society.vendors[0].coins == beforeCoins + 8,
                "fixed_vendor_purchase_transfers_currency_and_grants_owned_armor");
        InventoryInterface::OpenStatus(game);
        // Equipment section starts with the purchased helmet, without the wand.
        InventoryInterface::PointerButton(game, 266, 544, true);
        InventoryInterface::PointerMove(game, 266, 350);
        InventoryInterface::PointerButton(game, 266, 350, false);
        require(game.inventory.Equipped(ArmorSlot::Head) == ItemId::ClothHelmet,
                "dragging_owned_armor_to_the_matching_body_slot_equips_it");
        require(game.inventory.Add(ItemId::IronHelmet), "status_cosmetic_fixture_grants_owned_second_helmet");
        const float equippedDefense = game.inventory.Defense();
        InventoryInterface::PointerButton(game, 350, 544, true);
        InventoryInterface::PointerMove(game, 548, 350);
        InventoryInterface::PointerButton(game, 548, 350, false);
        require(game.inventory.Appearance(ArmorSlot::Head) == ItemId::IronHelmet &&
                    game.inventory.Defense() == equippedDefense &&
                    game.inventory.Quantity(ItemId::IronHelmet) == 1,
                "dragging_to_appearance_slot_changes_looks_without_stats_or_duplication");
        InventoryInterface::PointerButton(game, 548, 350, true);
        InventoryInterface::PointerMove(game, 350, 544);
        InventoryInterface::PointerButton(game, 350, 544, false);
        require(game.inventory.Appearance(ArmorSlot::Head) == ItemId::Count &&
                    game.inventory.VisualArmorCode() == game.inventory.ArmorCode(),
                "dragging_cosmetics_back_to_bag_clears_only_the_appearance_override");
        InventoryInterface::PointerButton(game, 266, 350, true);
        InventoryInterface::PointerMove(game, 350, 544);
        InventoryInterface::PointerButton(game, 350, 544, false);
        require(game.inventory.Equipped(ArmorSlot::Head) == ItemId::Count &&
                    game.inventory.Quantity(ItemId::ClothHelmet) == 1,
                "dragging_equipment_into_the_bag_unequips_without_losing_it");
        InventoryInterface::Close(game);
        CitizenRecord citizen;
        citizen.id = 1;
        // FixedVendorBase is town slot zero; the sanctuary at (0, 0) is now town slot four.
        citizen.village = TownWorld::Towns()[0].center;
        citizen.position = WorldSociety::MarketPosition(0);
        citizen.coins = 30;
        game.society.citizens.emplace(citizen.id, citizen);
        auto& resident = game.society.citizens.at(1);
        const int total = resident.coins + game.society.vendors[0].coins;
        require(game.society.BuyClothes(game, resident) && OutfitDefense(resident.outfit) > 0 &&
                    resident.coins + game.society.vendors[0].coins == total,
                "resident_clothing_purchases_equip_gear_and_conserve_currency");
        std::ostringstream economy;
        game.society.WriteEquipment(economy);
        WorldSociety restored;
        restored.citizens.emplace(1, citizen);
        std::istringstream saved(economy.str());
        require(restored.ReadEquipment(saved) && restored.citizens.at(1).outfit == resident.outfit &&
                    restored.vendors[0].coins == game.society.vendors[0].coins,
                "npc_outfits_and_vendor_accounts_roundtrip_in_the_equipment_section");
        require(MitigatedDamage(24, 24) < 24 && MitigatedDamage(24, 0) == 24,
                "equipped_armor_reduces_direct_damage");
    }
} // namespace Ashen
