#include "ItemCatalog.h"
#include <algorithm>

namespace Ashen
{
    const std::array<ItemDefinition, ItemTypeCount>& Items()
    {
        static const std::array<ItemDefinition, ItemTypeCount> items = {
            {{ItemId::TravelerStaff, L"별빛 마법봉", L"처음 함께하는 별빛 마법봉", ItemCategory::Weapon, 0,
              16, 1},
             {ItemId::IronStaff, L"달빛 마법봉", L"주문을 증폭하는 달빛 마법봉", ItemCategory::Weapon, 18, 18,
              1},
             {ItemId::EmberStaff, L"장미 마법봉", L"장미의 마력을 담은 상급 마법봉", ItemCategory::Weapon, 60,
              19.5f, 1},
             {ItemId::HealingPotion, L"회복 물약", L"최대 체력의 35% 회복", ItemCategory::Consumable, 6, 0,
              99, ArmorSlot::None, 0, .35f},
             {ItemId::Supplies, L"물자", L"별빛 분수 복구·봉헌·나눔에 사용", ItemCategory::Resource, 3, 0,
              99},
             {ItemId::SteelStaff, L"수정 마법봉", L"균형 잡힌 강달빛 마법봉", ItemCategory::Weapon, 38, 19,
              1},
             {ItemId::ClothHelmet, L"리본 머리장식", L"별 장식이 달린 견습 리본", ItemCategory::Armor, 8, 0,
              1, ArmorSlot::Head, 2, 0, 1},
             {ItemId::ClothChest, L"견습 드레스", L"마력을 두른 견습 드레스", ItemCategory::Armor, 14, 0, 1,
              ArmorSlot::Chest, 4, 0, 1},
             {ItemId::ClothLegs, L"별빛 스타킹", L"작은 별이 수놓인 스타킹", ItemCategory::Armor, 10, 0, 1,
              ArmorSlot::Legs, 3, 0, 1},
             {ItemId::ClothGloves, L"레이스 장갑", L"주문을 돕는 레이스 장갑", ItemCategory::Armor, 6, 0, 1,
              ArmorSlot::Hands, 1, 0, 1},
             {ItemId::ClothBoots, L"리본 부츠", L"가벼운 걸음을 돕는 부츠", ItemCategory::Armor, 8, 0, 1,
              ArmorSlot::Feet, 2, 0, 1},
             {ItemId::IronHelmet, L"월광 티아라", L"월광의 수호를 담은 티아라", ItemCategory::Armor, 24, 0, 1,
              ArmorSlot::Head, 4, 0, 2},
             {ItemId::IronChest, L"월광 드레스", L"월광의 수호를 담은 드레스", ItemCategory::Armor, 42, 0, 1,
              ArmorSlot::Chest, 8, 0, 2},
             {ItemId::IronLegs, L"월광 스타킹", L"월광의 수호를 담은 스타킹", ItemCategory::Armor, 30, 0, 1,
              ArmorSlot::Legs, 6, 0, 2},
             {ItemId::IronGloves, L"월광 장갑", L"월광의 수호를 담은 장갑", ItemCategory::Armor, 18, 0, 1,
              ArmorSlot::Hands, 2, 0, 2},
             {ItemId::IronBoots, L"월광 부츠", L"월광의 수호를 담은 부츠", ItemCategory::Armor, 24, 0, 1,
              ArmorSlot::Feet, 4, 0, 2},
             {ItemId::Bread, L"빵", L"먹으면 최대 체력의 20% 회복", ItemCategory::Consumable, 3, 0, 99,
              ArmorSlot::None, 0, .20f},
             {ItemId::Stew, L"고기 스튜", L"먹으면 최대 체력의 50% 회복", ItemCategory::Consumable, 9, 0, 99,
              ArmorSlot::None, 0, .50f},
             {ItemId::StarterRibbon, L"별빛 리본", L"처음 입고 있던 분홍 리본과 별 장식", ItemCategory::Armor,
              0, 0, 1, ArmorSlot::Head, 0, 0, 3},
             {ItemId::StarterDress, L"별빛 드레스", L"처음 입고 있던 보라색 드레스와 흰 소매",
              ItemCategory::Armor, 0, 0, 1, ArmorSlot::Chest, 0, 0, 3},
             {ItemId::StarterStockings, L"흰빛 스타킹", L"처음 입고 있던 흰색 스타킹", ItemCategory::Armor, 0,
              0, 1, ArmorSlot::Legs, 0, 0, 3},
             {ItemId::StarterGloves, L"별빛 장갑", L"기본 의상에 어울리는 흰색 장갑", ItemCategory::Armor, 0,
              0, 1, ArmorSlot::Hands, 0, 0, 3},
             {ItemId::StarterBoots, L"장미 리본 부츠", L"처음 신고 있던 분홍색 부츠", ItemCategory::Armor, 0,
              0, 1, ArmorSlot::Feet, 0, 0, 3},
             {ItemId::MadokaHeadpiece, L"마도카의 머리장식", L"분홍색 짧은 트윈테일과 붉은 리본 머리장식",
              ItemCategory::Armor, 0, 0, 1, ArmorSlot::Head, 0, 0, 3},
             {ItemId::MadokaTop, L"마도카의 상의", L"흰 퍼프소매와 붉은 가슴 리본이 달린 분홍 상의",
              ItemCategory::Armor, 0, 0, 1, ArmorSlot::Chest, 0, 0, 3},
             {ItemId::MadokaBottom, L"마도카의 하의", L"분홍 프릴 치마와 흰 스타킹",
              ItemCategory::Armor, 0, 0, 1, ArmorSlot::Legs, 0, 0, 3},
             {ItemId::MadokaShoes, L"마도카의 신발", L"붉은 발목 끈과 작은 리본이 달린 신발",
              ItemCategory::Armor, 0, 0, 1, ArmorSlot::Feet, 0, 0, 3},
             {ItemId::MadokaGloves, L"마도카의 장갑", L"분홍 소매단을 두른 흰 장갑",
              ItemCategory::Armor, 0, 0, 1, ArmorSlot::Hands, 0, 0, 3}}};
        return items;
    }

    const ItemDefinition* FindItem(ItemId id)
    {
        auto i = static_cast<std::size_t>(id);
        return i < Items().size() ? &Items()[i] : nullptr;
    }

    const wchar_t* SlotName(ArmorSlot slot)
    {
        static const wchar_t* names[] = {L"머리", L"상체", L"하체", L"손", L"발", L"없음"};
        return names[(std::min)(static_cast<unsigned>(slot), 5u)];
    }

    float MitigatedDamage(float damage, float defense)
    {
        defense = (std::max)(0.f, defense);
        return damage * (1 - (std::min)(.65f, defense / (defense + 60.f)));
    }

    unsigned OutfitCode(const std::array<ItemId, ArmorSlotCount>& outfit)
    {
        unsigned code = 0;
        for (unsigned slot = 0; slot < ArmorSlotCount; ++slot)
        {
            const auto* item = FindItem(outfit[slot]);
            if (item && item->category == ItemCategory::Armor && static_cast<unsigned>(item->slot) == slot)
            {
                code |= item->tier << (slot * 2);
                if (IsMadokaItem(item->id))
                {
                    code |= 1u << (ArmorSlotCount * 2 + slot);
                }
            }
        }
        return code;
    }

    float OutfitDefense(const std::array<ItemId, ArmorSlotCount>& outfit)
    {
        float defense = 0;
        for (unsigned slot = 0; slot < ArmorSlotCount; ++slot)
        {
            const auto* item = FindItem(outfit[slot]);
            if (item && static_cast<unsigned>(item->slot) == slot)
            {
                defense += item->defense;
            }
        }
        return defense;
    }
} // namespace Ashen
