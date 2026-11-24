#include "Inventory.h"
#include <istream>
#include <ostream>
#include <string>
#include <limits>

namespace Ashen
{
    Inventory::Inventory()
    {
        quantities[static_cast<std::size_t>(ItemId::TravelerStaff)] = 1;
        for (unsigned slot = 0; slot < ArmorSlotCount; ++slot)
        {
            quantities[static_cast<unsigned>(StarterOutfit[slot])] = 1;
            quantities[static_cast<unsigned>(MadokaOutfit[slot])] = 1;
            armor[slot] = MadokaOutfit[slot];
        }
    }

    unsigned Inventory::Quantity(ItemId id) const
    {
        const auto index = static_cast<std::size_t>(id);
        return index < quantities.size() ? quantities[index] : 0;
    }

    bool Inventory::CanAdd(ItemId id, unsigned amount) const
    {
        const auto* item = FindItem(id);
        return item && item->category != ItemCategory::Resource && amount > 0 && amount <= item->stackLimit &&
               Quantity(id) <= item->stackLimit - amount;
    }

    bool Inventory::Add(ItemId id, unsigned amount)
    {
        if (!CanAdd(id, amount))
        {
            return false;
        }
        quantities[static_cast<std::size_t>(id)] += amount;
        return true;
    }

    bool Inventory::Equip(ItemId id)
    {
        const auto* item = FindItem(id);
        if (!item || Quantity(id) == 0)
        {
            return false;
        }
        if (item->category == ItemCategory::Weapon)
        {
            equipped = id;
        }
        else if (item->category == ItemCategory::Armor)
        {
            const auto slot = static_cast<unsigned>(item->slot);
            armor[slot] = id;
        }
        else
        {
            return false;
        }
        return true;
    }

    bool Inventory::ConsumePotion()
    {
        return Consume(ItemId::HealingPotion);
    }

    bool Inventory::Consume(ItemId id)
    {
        const auto* item = FindItem(id);
        if (!item || item->category != ItemCategory::Consumable || Quantity(id) == 0)
        {
            return false;
        }
        --quantities[static_cast<unsigned>(id)];
        return true;
    }

    bool Inventory::Unequip(ArmorSlot slot)
    {
        const auto i = static_cast<unsigned>(slot);
        if (i >= ArmorSlotCount || armor[i] == ItemId::Count)
        {
            return false;
        }
        armor[i] = ItemId::Count;
        return true;
    }

    ItemId Inventory::Equipped(ArmorSlot slot) const
    {
        const auto i = static_cast<unsigned>(slot);
        return i < ArmorSlotCount ? armor[i] : ItemId::Count;
    }

    float Inventory::Defense() const
    {
        return OutfitDefense(armor);
    }

    unsigned Inventory::ArmorCode() const
    {
        return OutfitCode(armor);
    }

    bool Inventory::EquipAppearance(ItemId id)
    {
        const auto* item = FindItem(id);
        if (!item || Quantity(id) == 0 || item->category != ItemCategory::Armor ||
            static_cast<unsigned>(item->slot) >= ArmorSlotCount)
        {
            return false;
        }
        appearance[static_cast<unsigned>(item->slot)] = id;
        return true;
    }

    bool Inventory::ClearAppearance(ArmorSlot slot)
    {
        const auto index = static_cast<unsigned>(slot);
        if (index >= ArmorSlotCount || appearance[index] == ItemId::Count)
        {
            return false;
        }
        appearance[index] = ItemId::Count;
        return true;
    }

    ItemId Inventory::Appearance(ArmorSlot slot) const
    {
        const auto index = static_cast<unsigned>(slot);
        return index < ArmorSlotCount ? appearance[index] : ItemId::Count;
    }

    ItemId Inventory::VisualItem(ArmorSlot slot) const
    {
        const auto item = Appearance(slot);
        return item == ItemId::Count ? Equipped(slot) : item;
    }

    unsigned Inventory::VisualArmorCode() const
    {
        auto visible = armor;
        for (unsigned slot = 0; slot < ArmorSlotCount; ++slot)
        {
            if (appearance[slot] != ItemId::Count)
            {
                visible[slot] = appearance[slot];
            }
        }
        return OutfitCode(visible);
    }

    ItemId Inventory::Equipped() const
    {
        return equipped;
    }

    float Inventory::WeaponDamage() const
    {
        const auto* item = FindItem(equipped);
        return item ? item->attack : 16.0f;
    }

    bool Inventory::Read(std::istream& in)
    {
        Inventory candidate;
        candidate.armor.fill(ItemId::Count);
        std::string marker;
        unsigned weapon = 0;
        if (!(in >> marker >> weapon) ||
            (marker != "INVENTORY_V1" && marker != "INVENTORY_V2" && marker != "INVENTORY_V3" &&
             marker != "INVENTORY_V4") ||
            weapon >= ItemTypeCount)
        {
            return false;
        }
        unsigned count = 5;
        if (marker != "INVENTORY_V1" && (!(in >> count) || count < 5 || count > ItemTypeCount))
        {
            return false;
        }
        if (marker == "INVENTORY_V4" && count < static_cast<unsigned>(ItemId::StarterBoots) + 1)
        {
            return false;
        }
        for (unsigned i = 0; i < count; ++i)
        {
            const auto& item = Items()[i];
            auto& quantity = candidate.quantities[i];
            if (!(in >> quantity) || quantity > item.stackLimit ||
                (item.category == ItemCategory::Resource && quantity != 0))
            {
                return false;
            }
        }
        const auto* definition = FindItem(static_cast<ItemId>(weapon));
        if (!definition || definition->category != ItemCategory::Weapon ||
            candidate.Quantity(ItemId::TravelerStaff) != 1 || !candidate.Equip(static_cast<ItemId>(weapon)))
        {
            return false;
        }
        if (marker != "INVENTORY_V1")
        {
            for (unsigned i = 0; i < ArmorSlotCount; ++i)
            {
                unsigned id = 0;
                if (!(in >> id))
                {
                    return false;
                }
                if (id == (std::numeric_limits<unsigned>::max)())
                {
                    continue;
                }
                if (id >= count)
                {
                    return false;
                }
                const auto* item = FindItem(static_cast<ItemId>(id));
                if (!item || item->category != ItemCategory::Armor ||
                    static_cast<unsigned>(item->slot) != i || !candidate.Equip(item->id))
                {
                    return false;
                }
            }
        }
        if (marker == "INVENTORY_V3" || marker == "INVENTORY_V4")
        {
            for (unsigned slot = 0; slot < ArmorSlotCount; ++slot)
            {
                unsigned id = 0;
                if (!(in >> id))
                {
                    return false;
                }
                if (id == (std::numeric_limits<unsigned>::max)())
                {
                    continue;
                }
                const auto* item = id < count ? FindItem(static_cast<ItemId>(id)) : nullptr;
                if (!item || item->category != ItemCategory::Armor ||
                    static_cast<unsigned>(item->slot) != slot || !candidate.EquipAppearance(item->id))
                {
                    return false;
                }
            }
        }
        if (marker != "INVENTORY_V4")
        {
            // Older models had these clothes baked into the body. Materialize them once on migration.
            for (unsigned slot = 0; slot < ArmorSlotCount; ++slot)
            {
                candidate.quantities[static_cast<unsigned>(StarterOutfit[slot])] = 1;
                if (candidate.armor[slot] == ItemId::Count)
                {
                    candidate.armor[slot] = StarterOutfit[slot];
                }
            }
        }
        if (count < static_cast<unsigned>(ItemId::MadokaGloves) + 1)
        {
            // Append-only catalog migration: grant/equip once, leaving every
            // prior item quantity intact. Subsequent saves include the new IDs.
            for (unsigned slot = 0; slot < ArmorSlotCount; ++slot)
            {
                candidate.quantities[static_cast<unsigned>(MadokaOutfit[slot])] = 1;
                candidate.armor[slot] = MadokaOutfit[slot];
            }
            candidate.appearance.fill(ItemId::Count);
        }
        *this = candidate;
        return true;
    }

    void Inventory::Write(std::ostream& out) const
    {
        out << "INVENTORY_V4 " << static_cast<unsigned>(equipped) << ' ' << ItemTypeCount;
        for (unsigned count : quantities)
        {
            out << ' ' << count;
        }
        for (ItemId id : armor)
        {
            out << ' '
                << (id == ItemId::Count ? (std::numeric_limits<unsigned>::max)() : static_cast<unsigned>(id));
        }
        for (ItemId id : appearance)
        {
            out << ' '
                << (id == ItemId::Count ? (std::numeric_limits<unsigned>::max)() : static_cast<unsigned>(id));
        }
        out << '\n';
    }
} // namespace Ashen
