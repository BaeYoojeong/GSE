#include "WorldSociety.h"
#include "DarkAgeGame.h"
#include <istream>
#include <ostream>
#include <set>
#include <limits>

namespace Ashen
{
    bool WorldSociety::MerchantAvailable(std::uint64_t id) const
    {
        if (id >= FixedVendorBase)
        {
            return id - FixedVendorBase < FixedVendorCount;
        }
        const auto* npc = Find(id);
        return npc && npc->profession == Profession::Merchant && npc->health > 0 && !IsHostile(id);
    }

    bool WorldSociety::MerchantAccount(std::uint64_t id, int*& coins, int*& goods, ChunkKey& village)
    {
        if (!MerchantAvailable(id))
        {
            return false;
        }
        if (id >= FixedVendorBase)
        {
            const auto index = static_cast<unsigned>(id - FixedVendorBase);
            coins = &vendors[index].coins;
            goods = &vendors[index].goods;
            village = TownWorld::Towns()[index / 2].center;
        }
        else
        {
            auto& npc = citizens.at(id);
            coins = &npc.coins;
            goods = &npc.goods;
            village = npc.village;
        }
        return true;
    }

    bool WorldSociety::CanBuyClothes(const CitizenRecord& npc) const
    {
        for (const auto& item : Items())
        {
            if (item.category != ItemCategory::Armor || item.price <= 0 || item.price > npc.coins)
            {
                continue;
            }
            const auto* old = FindItem(npc.outfit[static_cast<unsigned>(item.slot)]);
            if (!old || old->defense < item.defense)
            {
                return true;
            }
        }
        return false;
    }

    bool WorldSociety::BuyClothes(Game& game, CitizenRecord& npc)
    {
        if (!IsAtMarket(npc) || npc.hostileSeconds > 0 || npc.health <= 0)
        {
            return false;
        }
        const auto location = Locate(npc.village, npc.position);
        int town = TownWorld::Nearest(location.chunk);
        const auto center = TownWorld::Towns()[town].center;
        const Vec2 point = InFrame(npc.village, npc.position, center);
        const unsigned site =
            DistanceSquared(point, MarketPosition(0)) <= DistanceSquared(point, MarketPosition(1)) ? 0u : 1u;
        auto& vendor = vendors[static_cast<unsigned>(town) * 2 + site];
        const ItemDefinition* selected = nullptr;
        for (const auto& item : Items())
        {
            if (item.category != ItemCategory::Armor || item.price <= 0 || item.price > npc.coins ||
                vendor.coins > 1000000 - item.price)
            {
                continue;
            }
            const auto* old = FindItem(npc.outfit[static_cast<unsigned>(item.slot)]);
            if (old && old->defense >= item.defense)
            {
                continue;
            }
            if (!selected || item.price < selected->price)
            {
                selected = &item;
            }
        }
        if (!selected)
        {
            return false;
        }
        npc.coins -= selected->price;
        vendor.coins += selected->price;
        npc.outfit[static_cast<unsigned>(selected->slot)] = selected->id;
        ++trades;
        game.dirty = true;
        Log("npc_equipment_purchase", npc.id, FixedVendorBase + static_cast<unsigned>(town) * 2 + site,
            selected->price, L"주민 #" + std::to_wstring(npc.id) + L" 방어구 구매 · " + selected->name,
            &center);
        FinishMarketVisit(npc, "clothes");
        return true;
    }

    void WorldSociety::WriteEquipment(std::ostream& out) const
    {
        out << "GEAR_ECONOMY_V1 " << FixedVendorCount;
        for (const auto& vendor : vendors)
        {
            out << ' ' << vendor.coins << ' ' << vendor.goods;
        }
        out << ' ' << citizens.size();
        for (const auto& pair : citizens)
        {
            out << ' ' << pair.first;
            for (auto id : pair.second.outfit)
            {
                out << ' '
                    << (id == ItemId::Count ? (std::numeric_limits<unsigned>::max)()
                                            : static_cast<unsigned>(id));
            }
        }
        out << '\n';
    }

    bool WorldSociety::ReadEquipment(std::istream& in)
    {
        std::string marker;
        unsigned count = 0;
        auto accounts = vendors;
        if (!(in >> marker >> count) || marker != "GEAR_ECONOMY_V1" || count != readingTownCount * 2)
        {
            return false;
        }
        for (unsigned index = 0; index < count; ++index)
        {
            auto& account = accounts[index];
            if (!(in >> account.coins >> account.goods) || account.coins < 0 || account.coins > 1000000 ||
                account.goods < 0 || account.goods > 99)
            {
                return false;
            }
        }
        std::size_t size = 0;
        if (!(in >> size) || size != citizens.size())
        {
            return false;
        }
        std::map<std::uint64_t, std::array<ItemId, ArmorSlotCount>> outfits;
        for (std::size_t i = 0; i < size; ++i)
        {
            std::uint64_t id = 0;
            if (!(in >> id) || !citizens.count(id) || outfits.count(id))
            {
                return false;
            }
            std::array<ItemId, ArmorSlotCount> outfit;
            for (unsigned slot = 0; slot < ArmorSlotCount; ++slot)
            {
                unsigned item = 0;
                if (!(in >> item))
                {
                    return false;
                }
                if (item == (std::numeric_limits<unsigned>::max)())
                {
                    outfit[slot] = ItemId::Count;
                    continue;
                }
                if (item >= ItemTypeCount)
                {
                    return false;
                }
                outfit[slot] = static_cast<ItemId>(item);
                const auto* definition = FindItem(outfit[slot]);
                if (!definition || definition->category != ItemCategory::Armor ||
                    static_cast<unsigned>(definition->slot) != slot)
                {
                    return false;
                }
            }
            outfits.emplace(id, outfit);
        }
        vendors = accounts;
        for (const auto& pair : outfits)
        {
            citizens.at(pair.first).outfit = pair.second;
        }
        return true;
    }
} // namespace Ashen
