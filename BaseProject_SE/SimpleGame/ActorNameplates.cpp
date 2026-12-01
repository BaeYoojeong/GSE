#include "ActorNameplates.h"
#include "DarkAgeGame.h"
#include "MonsterArchetypes.h"

namespace Ashen
{
    bool DescribeNameplate(const Game& game, const WorldActor& actor, ActorNameplate& label)
    {
        label = {};
        if (!actor.IsActive() || !actor.IsVisible() || actor.health <= 0)
        {
            return false;
        }
        if (actor.kind == Kind::Citizen)
        {
            const auto* npc = game.society.Find(actor.memory);
            if (!npc || npc->health <= 0 || npc->profession != Profession::Merchant)
            {
                return false;
            }
            label.text = L"상인";
            label.height = 120;
            return true;
        }
        if (actor.kind == Kind::FixedMerchant)
        {
            label.text = L"상인";
            return true;
        }
        if (actor.kind == Kind::Enemy || actor.kind == Kind::Quarry)
        {
            static constexpr float heights[] = {108, 108, 112, 92, 96, 106, 100, 85, 94};
            static_assert(sizeof(heights) / sizeof(heights[0]) == Monsters::Count,
                          "Add a label height for each monster.");
            label.text = Monsters::Get(actor.variant).name;
            label.height = heights[actor.variant < Monsters::Count ? actor.variant : 0];
            label.color = {1, .65f, .69f};
            return true;
        }
        if (actor.kind == Kind::TownBoss)
        {
            if (actor.slot < 0 || static_cast<unsigned>(actor.slot) >= TownWorld::Count)
            {
                return false;
            }
            const auto& definition = TownBossWorld::Regions()[static_cast<unsigned>(actor.slot)];
            label.text = definition.bossName;
            label.height = 216;
            label.color = {1, .79f, .49f};
            return true;
        }
        if (actor.kind == Kind::BellKeeper)
        {
            label.text = L"그림자 종지기";
            label.height = 146;
            label.color = {1, .69f, .61f};
            return true;
        }
        return false;
    }
} // namespace Ashen
