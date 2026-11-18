#pragma once

#include "ItemCatalog.h"
#include <array>
#include <iosfwd>

namespace Ashen
{
    class Inventory
    {
      public:
        Inventory();
        unsigned Quantity(ItemId id) const;
        bool CanAdd(ItemId id, unsigned amount = 1) const;
        bool Add(ItemId id, unsigned amount = 1);
        bool Equip(ItemId id);
        bool ConsumePotion();
        bool Consume(ItemId id);
        bool Unequip(ArmorSlot slot);
        ItemId Equipped(ArmorSlot slot) const;
        float Defense() const;
        unsigned ArmorCode() const;
        bool EquipAppearance(ItemId id);
        bool ClearAppearance(ArmorSlot slot);
        ItemId Appearance(ArmorSlot slot) const;
        ItemId VisualItem(ArmorSlot slot) const;
        unsigned VisualArmorCode() const;
        ItemId Equipped() const;
        float WeaponDamage() const;
        bool Read(std::istream& in);
        void Write(std::ostream& out) const;

      private:
        std::array<unsigned, ItemTypeCount> quantities = {};
        std::array<ItemId, ArmorSlotCount> armor = {ItemId::Count, ItemId::Count, ItemId::Count,
                                                    ItemId::Count, ItemId::Count};
        std::array<ItemId, ArmorSlotCount> appearance = {ItemId::Count, ItemId::Count, ItemId::Count,
                                                         ItemId::Count, ItemId::Count};
        ItemId equipped = ItemId::TravelerStaff;
    };
} // namespace Ashen
