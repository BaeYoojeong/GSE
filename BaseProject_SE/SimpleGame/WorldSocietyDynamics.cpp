#include "WorldSociety.h"
#include "DarkAgeGame.h"
#include <algorithm>
#include <cmath>

namespace Ashen
{
    const wchar_t* WorldSociety::ConditionName(TownCondition condition)
    {
        const wchar_t* names[] = {L"안정", L"물자 부족", L"분쟁", L"번영"};
        return names[static_cast<unsigned>(condition) % 4];
    }

    TownDynamics WorldSociety::ObserveTown(ChunkKey village) const
    {
        TownDynamics state;
        const int town = TownWorld::Index(village);
        if (town < 0)
        {
            return state;
        }
        double money = 0, goods = 0, raiding = 0;
        for (const auto& pair : citizens)
        {
            const auto& npc = pair.second;
            if (npc.village == village && npc.health > 0)
            {
                ++state.residents;
                money += npc.coins;
                goods += npc.goods;
                raiding += npc.raidWeight;
            }
        }
        for (unsigned site = 0; site < 2; ++site)
        {
            goods += vendors[town * 2 + site].goods;
        }
        const double count = (std::max)(1u, state.residents);
        const auto recent = RecentIncidents(village);
        state.supply = static_cast<float>((std::clamp)(goods / (count * 5), 0.0, 1.0));
        state.prosperity =
            static_cast<float>((std::clamp)(money / (count * 100) * .7 + state.supply * .3, 0.0, 1.0));
        state.safety =
            static_cast<float>((std::clamp)(.45 + TownWorld::Towns()[town].law * .45 - raiding / count * .35 -
                                                (std::min)(.65, recent.raids * .012 + recent.murders * .10) +
                                                (std::min)(.10, recent.aid * .004),
                                            0.0, 1.0));
        state.supplyPrice = state.supply < .25f ? 5 : state.supply < .5f ? 4 : 3;
        state.condition = state.safety < .4f       ? TownCondition::Conflict
                          : state.supply < .3f     ? TownCondition::Shortage
                          : state.prosperity > .7f ? TownCondition::Prosperous
                                                   : TownCondition::Stable;
        return state;
    }

    int WorldSociety::SupplyPrice(ChunkKey village, int basePrice) const
    {
        const int town = TownWorld::At(village);
        return basePrice + (town >= 0 && dynamicsReady ? townDynamics[town].supplyPrice - 3 : 0);
    }

    void WorldSociety::RefreshTownDynamics(bool publish)
    {
        if (publish && dynamicsReady && simulationSeconds < nextDynamicsUpdate)
        {
            return;
        }
        nextDynamicsUpdate = simulationSeconds + 2;
        for (unsigned town = 0; town < TownWorld::Count; ++town)
        {
            const auto center = TownWorld::Towns()[town].center;
            const auto before = townDynamics[town];
            const auto after = ObserveTown(center);
            townDynamics[town] = after;
            if (!publish || !dynamicsReady || before.condition == after.condition)
            {
                continue;
            }
            std::uint64_t cause = 0;
            for (auto it = monitorEvents.rbegin(); it != monitorEvents.rend(); ++it)
            {
                if (it->hasVillage && it->village == center && it->type != "town_changed" &&
                    simulationSeconds - it->timeSeconds <= 2.1 &&
                    (it->category == "economy" || it->type == "raid" || it->type == "murder" ||
                     it->type == "aid" || it->type == "hunt" || it->type == "player_hunt"))
                {
                    cause = it->id;
                    break;
                }
            }
            RecordEvent("town_changed", 0, 0, 0,
                        std::wstring(TownWorld::Towns()[town].name) + L" · " +
                            ConditionName(before.condition) + L" → " + ConditionName(after.condition) +
                            L" · 치안 " + std::to_wstring(static_cast<int>(after.safety * 100)) +
                            L" / 물자 " + std::to_wstring(static_cast<int>(after.supply * 100)),
                        &center, 0, cause);
            auto& event = monitorEvents.back();
            event.hasTownChange = true;
            event.townBefore = before;
            event.townAfter = after;
        }
        dynamicsReady = true;
    }

    bool WorldSociety::SocialContact(Game& game, CitizenRecord& npc)
    {
        if (game.Paused() || npc.socialCheckSeconds > 0 || npc.actionTimer > 0 ||
            npc.health < npc.maximumHealth * .6f || npc.raidWeight >= .5f || npc.hostileSeconds > 0 ||
            npc.reviveProtection > 0 || npc.journeyKind != JourneyKind::None ||
            npc.intention == Activity::Raid || npc.marketDuty)
        {
            return false;
        }
        npc.socialCheckSeconds = 1 + static_cast<float>(npc.id % 4) * .1f;
        CitizenRecord* recipient = nullptr;
        bool teaching = false;
        float best = 1e20f;
        for (auto& pair : citizens)
        {
            auto& other = pair.second;
            if (other.id == npc.id || other.health <= 0 || other.hostileSeconds > 0 ||
                other.reviveProtection > 0 || other.intention == Activity::Raid ||
                other.journeyKind != JourneyKind::None)
            {
                continue;
            }
            const bool aid = npc.goods > 1 && other.health < other.maximumHealth * .6f;
            const bool mentor = npc.profession == Profession::Seeker && npc.insight >= other.insight + 3 &&
                                other.insight < 10000;
            if (!aid && !mentor)
            {
                continue;
            }
            const Vec2 point = InFrame(other.village, other.position, npc.village);
            const float distance = DistanceSquared(npc.position, point);
            const float priority = distance + (aid ? 0 : 20000);
            if (distance > 110 * 110 || priority >= best)
            {
                continue;
            }
            const auto location = Locate(npc.village, npc.position);
            if (game.chunks.count(location.chunk) &&
                !game.ClearPath(game.Relative(location), game.Relative({other.village, other.position})))
            {
                continue;
            }
            recipient = &other;
            teaching = !aid;
            best = priority;
        }
        if (!recipient)
        {
            return false;
        }
        npc.actionTimer = 8;
        npc.socialTarget = recipient->id;
        npc.socialSeconds = 2;
        npc.sharedKnowledge = teaching;
        const auto site = Locate(npc.village, npc.position).chunk;
        if (teaching)
        {
            ++recipient->insight;
            Log("mentoring", npc.id, recipient->id, 1,
                L"주민 간 지식 공유 · 수혜 주민의 깨달음 +1, 이후 전투 능력에 반영", &site);
        }
        else
        {
            --npc.goods;
            const float before = recipient->health;
            recipient->health = (std::min)(recipient->maximumHealth, recipient->health + 18);
            Log("aid", npc.id, recipient->id, 1,
                L"이웃에게 물자 1개를 사용해 응급 도움 · 체력 " + std::to_wstring(static_cast<int>(before)) +
                    L" → " + std::to_wstring(static_cast<int>(recipient->health)),
                &site);
        }
        recipient->decisionTimer = 0;
        game.dirty = true;
        return true;
    }

    bool WorldSociety::TradeWithStall(CitizenRecord& npc, bool execute)
    {
        if ((execute && !IsAtMarket(npc)) || npc.health <= 0 || npc.hostileSeconds > 0)
        {
            return false;
        }
        const auto location = execute ? Locate(npc.village, npc.position) : Location{npc.village, {384, 460}};
        const int town = TownWorld::At(location.chunk);
        if (town < 0)
        {
            return false;
        }
        const Vec2 point = InFrame(location.chunk, location.local, TownWorld::Towns()[town].center);
        const unsigned site =
            DistanceSquared(point, MarketPosition(0)) <= DistanceSquared(point, MarketPosition(1)) ? 0 : 1;
        auto& stall = vendors[town * 2 + site];
        const auto vendor = FixedVendorBase + town * 2 + site;
        const int price = SupplyPrice(location.chunk);
        if (!execute)
        {
            for (unsigned candidate = 0; candidate < 2; ++candidate)
            {
                const auto& account = vendors[town * 2 + candidate];
                if ((npc.goods >= 3 && account.goods < 60 && account.coins >= price - 1 &&
                     npc.coins <= 1000000 - (price - 1)) ||
                    (npc.goods < 2 && account.goods > 0 && npc.coins >= price &&
                     account.coins <= 1000000 - price))
                {
                    return true;
                }
            }
            return false;
        }
        if (npc.goods >= 3 && stall.goods < 60 && stall.coins >= price - 1 &&
            npc.coins <= 1000000 - (price - 1))
        {
            --npc.goods;
            ++stall.goods;
            npc.coins += price - 1;
            stall.coins -= price - 1;
            ++trades;
            Log("market_supply", npc.id, vendor, price - 1,
                L"사냥 물자 1개를 가판대에 판매 · 상점 재고 +1, 주민 자산 증가", &location.chunk);
            return true;
        }
        if (npc.goods < 2 && stall.goods > 0 && npc.coins >= price && stall.coins <= 1000000 - price)
        {
            --stall.goods;
            ++npc.goods;
            npc.coins -= price;
            stall.coins += price;
            ++trades;
            Log("market_purchase", npc.id, vendor, price,
                L"가판대에서 생활 물자 1개 구매 · 휴식·학습·이웃 도움에 사용", &location.chunk);
            return true;
        }
        return false;
    }
} // namespace Ashen
