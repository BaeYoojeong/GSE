#include "DarkAgeGame.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <limits>

namespace Ashen
{
    void Game::GrantDebugGold()
    {
        if (!hero)
        {
            return;
        }
        // Match the existing society/save purse limit; repeated debug grants stay loadable.
        constexpr int limit = 1000000;
        const int granted = (std::min)(100000, (std::max)(0, limit - society.playerCoins));
        if (granted == 0)
        {
            Notify(L"골드 보유 한도 1,000,000에 도달했습니다.");
            return;
        }
        society.playerCoins += granted;
        dirty = true;
        RenderProfiler::Event("debug_gold_grant", "amount=" + std::to_string(granted) +
                                                      " balance=" + std::to_string(society.playerCoins));
        Notify(L"골드 +" + std::to_wstring(granted) + L" · 보유 " + std::to_wstring(society.playerCoins));
        if (initialized && !Save())
        {
            Notify(L"골드는 충전했지만 저장에 실패했습니다. F8로 다시 저장하세요.");
        }
    }

    std::uint64_t Game::Shopkeeper(ActorId merchantActor) const
    {
        const auto* actor = dynamic_cast<const WorldActor*>(scene.Find(merchantActor));
        if (!hero || Dead() || !actor || !actor->IsActive())
        {
            return 0;
        }
        if (actor->kind == Kind::FixedMerchant)
        {
            return society.MerchantAvailable(actor->memory) &&
                           DistanceSquared(hero->position, actor->WorldPosition()) <= 110 * 110 &&
                           ClearPath(hero->position, actor->WorldPosition())
                       ? actor->memory
                       : 0;
        }
        if (actor->kind != Kind::Citizen)
        {
            return 0;
        }
        const auto* npc = society.Find(actor->memory);
        if (!npc || npc->profession != Profession::Merchant || npc->health <= 0 ||
            npc->journeyKind != JourneyKind::None || society.IsHostile(npc->id) ||
            !society.IsAtMarket(*npc) ||
            DistanceSquared(hero->position, actor->WorldPosition()) > 110 * 110 ||
            !ClearPath(hero->position, actor->WorldPosition()))
        {
            return 0;
        }
        return npc->id;
    }

    bool Game::BuyItem(ActorId shop, ItemId item)
    {
        const auto merchant = Shopkeeper(shop);
        if (tradingMerchant != shop || !merchant)
        {
            Notify(L"시장의 상인 NPC에게 가까이 가서 E로 대화하세요.");
            return false;
        }
        if (!storageHealthy)
        {
            Notify(L"저장 상태를 복구한 뒤 다시 거래하세요. F8 저장 재시도");
            return false;
        }
        if (!society.PurchaseItem(*this, merchant, item))
        {
            return false;
        }
        if (!Save())
        {
            Notify(L"구매했지만 저장에 실패했습니다. F8로 저장을 다시 시도하세요.");
        }
        return true;
    }

    bool Game::SellSupplies(ActorId shop)
    {
        const auto merchant = Shopkeeper(shop);
        if (tradingMerchant != shop || !merchant || !storageHealthy)
        {
            Notify(L"판매 가능한 상점과 저장 상태를 확인하세요.");
            return false;
        }
        if (!society.SellSupplies(*this, merchant))
        {
            return false;
        }
        if (!Save())
        {
            Notify(L"판매했지만 저장에 실패했습니다. F8로 저장을 다시 시도하세요.");
        }
        return true;
    }

    bool Game::UseItem(ItemId itemId)
    {
        const auto* item = FindItem(itemId);
        if (!item || Dead())
        {
            return false;
        }
        if (item->category == ItemCategory::Weapon || item->category == ItemCategory::Armor)
        {
            if (!inventory.Equip(itemId))
            {
                Notify(L"아직 갖고 있지 않은 장비입니다.");
                return false;
            }
            if (item->category == ItemCategory::Armor)
            {
                RenderProfiler::Event("wardrobe_equip",
                                      "item=" + std::to_string(static_cast<unsigned>(itemId)) +
                                          " slot=" + std::to_string(static_cast<unsigned>(item->slot)) +
                                          " visual_code=" + std::to_string(inventory.VisualArmorCode()));
            }
            const bool cosmetic =
                item->category == ItemCategory::Armor && inventory.Appearance(item->slot) != ItemId::Count;
            Notify(std::wstring(item->name) + (cosmetic ? L" 장비 장착 · 지정 외형 유지" : L" 장착 완료"));
        }
        else if (item->category == ItemCategory::Consumable)
        {
            if (health >= MaxHealth() || healingCooldown > 0 || inventory.Quantity(itemId) == 0)
            {
                Notify(health >= MaxHealth() ? L"체력이 가득 차 있어 회복 아이템을 사용하지 않았습니다."
                       : healingCooldown > 0 ? L"회복 아이템 재사용 대기 중입니다."
                                             : L"회복 물약이 없습니다. 상점에서 구매하세요.");
                return false;
            }
            inventory.Consume(itemId);
            health = (std::min)(MaxHealth(), health + MaxHealth() * item->healing);
            healingCooldown = 2;
            Notify(std::wstring(item->name) + L" 사용 · 체력 회복");
        }
        else
        {
            Notify(L"물자는 별빛 분수 복구·봉헌·나눔에 사용하거나 상점에서 N으로 판매합니다.");
            return false;
        }
        dirty = true;
        if (!Save())
        {
            Notify(L"아이템을 사용했지만 저장에 실패했습니다. F8로 다시 시도하세요.");
        }
        return true;
    }

    bool Game::UnequipArmor(ArmorSlot slot)
    {
        if (Dead() || !inventory.Unequip(slot))
        {
            return false;
        }
        dirty = true;
        RenderProfiler::Event("wardrobe_unequip",
                              "slot=" + std::to_string(static_cast<unsigned>(slot)) +
                                  " visual_code=" + std::to_string(inventory.VisualArmorCode()));
        Notify(std::wstring(SlotName(slot)) + (inventory.Appearance(slot) != ItemId::Count
                                                   ? L" 장비 해제 · 지정 외형 유지"
                                                   : L" 장비 해제 · 옷장에 보관"));
        if (!Save())
        {
            Notify(L"장비를 해제했지만 저장에 실패했습니다. F8로 다시 시도하세요.");
        }
        return true;
    }

    bool Game::UseAppearance(ItemId item)
    {
        if (Dead() || !inventory.EquipAppearance(item))
        {
            Notify(L"보유한 의상만 외형 슬롯에 장착할 수 있습니다.");
            return false;
        }
        dirty = true;
        RenderProfiler::Event("wardrobe_appearance",
                              "item=" + std::to_string(static_cast<unsigned>(item)) +
                                  " visual_code=" + std::to_string(inventory.VisualArmorCode()));
        Notify(std::wstring(FindItem(item)->name) + L" 외형 적용 · 능력치는 유지됩니다.");
        if (!Save())
        {
            Notify(L"외형은 적용했지만 저장에 실패했습니다. F8로 다시 저장해 주세요.");
        }
        return true;
    }

    bool Game::ClearAppearance(ArmorSlot slot)
    {
        if (Dead() || !inventory.ClearAppearance(slot))
        {
            return false;
        }
        dirty = true;
        RenderProfiler::Event("wardrobe_appearance_clear",
                              "slot=" + std::to_string(static_cast<unsigned>(slot)) +
                                  " visual_code=" + std::to_string(inventory.VisualArmorCode()));
        Notify(std::wstring(SlotName(slot)) + L" 외형 해제 · 장착 장비의 모습을 따릅니다.");
        if (!Save())
        {
            Notify(L"외형은 해제했지만 저장에 실패했습니다. F8로 다시 저장해 주세요.");
        }
        return true;
    }

    float Game::DamageForWeapon(ItemId item) const
    {
        const auto* definition = FindItem(item);
        return definition && definition->category == ItemCategory::Weapon
                   ? definition->attack + (growth.level - 1) * .25f + growth.weapon * .45f
                   : 0;
    }
} // namespace Ashen
