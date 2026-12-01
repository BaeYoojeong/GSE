#include "AcceptanceChecks.h"
#include "DarkAgeGame.h"
#include "WorldActors.h"
#include "FarSimulation.h"
#include <cmath>
#include <iomanip>
#include <sstream>

namespace Ashen
{
    void AcceptanceChecks::SocietyDynamics(const std::function<void(bool, const char*)>& require)
    {
        Game arena;
        arena.headless = true;
        auto& society = arena.society;
        const auto home = TownWorld::Towns()[0].center;
        CitizenRecord helper;
        helper.id = 1;
        helper.village = home;
        helper.position = {300, 300};
        helper.goods = 5;
        CitizenRecord patient = helper;
        patient.id = 2;
        patient.health = 20;
        patient.position.x += 40;
        society.citizens.emplace(helper.id, helper);
        society.citizens.emplace(patient.id, patient);
        auto& first = society.citizens.at(1);
        auto& second = society.citizens.at(2);
        require(society.SocialContact(arena, first) && first.goods == 4 && second.health == 38,
                "nearby_residents_consume_real_supplies_to_heal_an_injured_neighbor");
        require(!society.SocialContact(arena, first) && second.health == 38,
                "a_social_action_cannot_repeat_during_its_cooldown");
        require(society.RecentIncidents(home).aid == 1 && society.monitorEvents.back().target == second.id,
                "aid_is_observable_as_an_actual_actor_target_interaction");
        first.actionTimer = first.socialCheckSeconds = 0;
        first.goods = 0;
        first.profession = Profession::Seeker;
        first.insight = 10;
        require(society.SocialContact(arena, first) && second.insight == 1 && first.goods == 0,
                "knowledge_sharing_changes_the_recipient_insight_without_inventing_goods");
        first.actionTimer = first.socialCheckSeconds = 0;
        second.position.x += 1000;
        require(!society.SocialContact(arena, first), "social_interactions_require_physical_proximity");
        second.position = first.position;
        first.socialCheckSeconds = 0;
        arena.SetPaused(Game::PauseSource::Inventory, true);
        require(!society.SocialContact(arena, first) && second.insight == 1,
                "opening_inventory_also_pauses_social_interactions");
        arena.SetPaused(Game::PauseSource::Inventory, false);
        const float previousWeight = second.raidWeight;
        --second.coins;
        ++first.coins;
        society.RecordRaid(first, second.id, 1);
        require(second.raidWeight > previousWeight && second.decisionTimer == 0,
                "being_robbed_changes_a_resident_disposition_and_requests_a_new_decision");

        for (unsigned site = 0; site < 2; ++site)
        {
            first.position = WorldSociety::MarketPosition(site);
            first.goods = 5;
            const auto vendor = site;
            const auto untouched = society.vendors[1 - site];
            const auto gold = first.coins + society.vendors[vendor].coins;
            const auto goods = first.goods + society.vendors[vendor].goods;
            require(society.TradeWithStall(first), "residents_can_supply_either_fixed_market_stall");
            require(first.goods == 4 && society.vendors[vendor].goods == 31 &&
                        first.coins + society.vendors[vendor].coins == gold &&
                        first.goods + society.vendors[vendor].goods == goods &&
                        society.vendors[1 - site].goods == untouched.goods,
                    "market_supply_transfers_inventory_and_gold_to_the_correct_stall_conservatively");
            first.goods = 0;
            const int previous = first.coins;
            require(society.TradeWithStall(first) && first.goods == 1 &&
                        first.coins == previous - society.SupplyPrice(home),
                    "residents_purchase_real_supplies_from_the_fixed_vendor_stock");
        }
        first.position = {4000, 4000};
        require(!society.TradeWithStall(first), "fixed_vendor_trades_require_arrival_at_the_market");
        first.village = TownWorld::Towns()[4].center;
        first.position = WorldSociety::InFrame(home, WorldSociety::MarketPosition(0), first.village);
        first.goods = 5;
        require(society.TradeWithStall(first) &&
                    society.monitorEvents.back().originalTarget == FixedVendorBase,
                "visiting_residents_use_the_host_town_stall_and_not_their_home_stall");
        first.village = home;
        first.position = {300, 300};
        first.goods = second.goods = 0;
        society.vendors[0].goods = society.vendors[1].goods = 0;
        society.RefreshTownDynamics(false);
        require(society.ObserveTown(home).condition == TownCondition::Shortage &&
                    society.SupplyPrice(home) == 5,
                "actual_supply_shortages_change_town_conditions_and_npc_trade_prices");
        society.EnsureGrounds(home);
        for (auto& entry : society.hunting)
        {
            entry.second.placementPending = false;
        }
        first.decisionTimer = first.travelCommitSeconds = 0;
        society.SelectActivity(first, false);
        const auto shortageScore = first.decisionScores[1];
        first.goods = 20;
        second.goods = 20;
        society.simulationSeconds += 3;
        const auto cause = society.RecordEvent("hunt", first.id, 0, 2, L"검증용 실제 물자 증가", &home);
        society.RefreshTownDynamics();
        require(society.ObserveTown(home).condition != TownCondition::Shortage &&
                    society.SupplyPrice(home) == 3,
                "restored_supplies_recover_town_conditions_and_prices");
        require(society.monitorEvents.back().hasTownChange &&
                    society.monitorEvents.back().sourceEvent == cause,
                "town_change_events_include_before_after_state_and_a_recent_related_event");
        first.goods = second.goods = 0;
        // Hold personal needs constant while changing only the cached town supply context.
        first.intentionAge = first.travelCommitSeconds = 0;
        society.SelectActivity(first, false);
        require(shortageScore > first.decisionScores[1],
                "town_shortage_increases_hunting_priority_for_the_same_resident");
        const float safety = society.ObserveTown(home).safety;
        for (unsigned i = 0; i < 40; ++i)
        {
            society.RecordEvent("raid", first.id, second.id, 1, L"검증용 약탈 사건", &home);
        }
        require(society.ObserveTown(home).condition == TownCondition::Conflict &&
                    society.ObserveTown(home).safety < safety,
                "repeated_actual_incidents_reduce_town_safety_and_create_conflict");
        society.simulationSeconds += WorldSociety::RecentEventSeconds + 1;
        require(society.RecentIncidents(home).raids == 0 && society.ObserveTown(home).safety >= safety - .01f,
                "old_incidents_expire_so_towns_can_recover_instead_of_staying_permanently_hostile");

        WorldSociety stored;
        stored.Initialize({});
        stored.citizens.at(1).health = 38;
        stored.citizens.at(1).goods = 4;
        stored.citizens.at(2).insight = 7;
        stored.vendors[0].goods = 31;
        std::ostringstream saved;
        saved << std::setprecision(9);
        stored.Write(saved);
        stored.WriteEquipment(saved);
        WorldSociety restored;
        std::istringstream input(saved.str());
        require(restored.Read(input, 1) && restored.ReadEquipment(input) &&
                    restored.citizens.at(1).health == 38 && restored.citizens.at(1).goods == 4 &&
                    restored.citizens.at(2).insight == 7 && restored.vendors[0].goods == 31,
                "social_outcomes_and_market_inventory_keep_the_existing_compatible_save_format");

        Game distant;
        distant.headless = true;
        distant.hero = &distant.scene.Create<PlayerActor>(0, distant);
        distant.society.Initialize({});
        auto& donor = distant.society.citizens.at(1);
        auto& receiver = distant.society.citizens.at(2);
        donor.profession = Profession::Hunter;
        donor.raidWeight = 0;
        donor.goods = 5;
        donor.position = {300, 300};
        donor.simulationDebt = 1;
        donor.actionTimer = 0;
        receiver.position = donor.position;
        receiver.health = 20;
        const auto originalGoods = donor.goods;
        FarSimulation worker;
        worker.Submit(distant);
        require(worker.WaitReady(5000) && worker.Poll(distant),
                "distant_social_actions_commit_through_the_background_simulation");
        require(donor.goods == originalGoods - 1 && receiver.health == 38 &&
                    distant.society.RecentIncidents(donor.village).aid == 1,
                "offscreen_aid_updates_both_residents_and_the_live_event_ledger_once");
        require(!worker.Poll(distant) && receiver.health == 38,
                "a_completed_worker_batch_cannot_duplicate_social_rewards");
    }
} // namespace Ashen
