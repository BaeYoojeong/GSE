#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace Ashen
{
    enum class ItemId : unsigned
    {
        TravelerStaff,
        IronStaff,
        EmberStaff,
        HealingPotion,
        Supplies,
        SteelStaff,
        ClothHelmet,
        ClothChest,
        ClothLegs,
        ClothGloves,
        ClothBoots,
        IronHelmet,
        IronChest,
        IronLegs,
        IronGloves,
        IronBoots,
        Bread,
        Stew,
        StarterRibbon,
        StarterDress,
        StarterStockings,
        StarterGloves,
        StarterBoots,
        MadokaHeadpiece,
        MadokaTop,
        MadokaBottom,
        MadokaShoes,
        MadokaGloves,
        Count,
        TravelerSword = TravelerStaff,
        IronSword = IronStaff,
        EmberSword = EmberStaff,
        SteelSword = SteelStaff
    };
    enum class ArmorSlot : unsigned
    {
        Head,
        Chest,
        Legs,
        Hands,
        Feet,
        None
    };
    constexpr std::size_t ArmorSlotCount = 5;
    inline constexpr std::array<ItemId, ArmorSlotCount> StarterOutfit = {
        ItemId::StarterRibbon, ItemId::StarterDress, ItemId::StarterStockings, ItemId::StarterGloves,
        ItemId::StarterBoots};
    inline constexpr std::array<ItemId, ArmorSlotCount> MadokaOutfit = {
        ItemId::MadokaHeadpiece, ItemId::MadokaTop, ItemId::MadokaBottom,
        ItemId::MadokaGloves, ItemId::MadokaShoes};
    constexpr bool IsMadokaItem(ItemId id)
    {
        return id >= ItemId::MadokaHeadpiece && id <= ItemId::MadokaGloves;
    }
    enum class ItemCategory
    {
        Weapon,
        Consumable,
        Resource,
        Armor
    };

    struct ItemDefinition
    {
        ItemId id;
        const wchar_t* name;
        const wchar_t* description;
        ItemCategory category;
        int price;
        float attack;
        unsigned stackLimit;
        ArmorSlot slot = ArmorSlot::None;
        float defense = 0;
        float healing = 0;
        unsigned tier = 0;
    };

    constexpr std::size_t ItemTypeCount = static_cast<std::size_t>(ItemId::Count);
    const std::array<ItemDefinition, ItemTypeCount>& Items();
    const ItemDefinition* FindItem(ItemId id);
    const wchar_t* SlotName(ArmorSlot slot);
    float MitigatedDamage(float damage, float defense);
    unsigned OutfitCode(const std::array<ItemId, ArmorSlotCount>& outfit);
    float OutfitDefense(const std::array<ItemId, ArmorSlotCount>& outfit);
} // namespace Ashen
