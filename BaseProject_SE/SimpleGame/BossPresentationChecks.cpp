#include "AcceptanceChecks.h"
#include "ActorNameplates.h"
#include "DarkAgeGame.h"
#include "Facing.h"
#include "MonsterArchetypes.h"
#include "RenderBatch.h"
#include "TownBossActors.h"
#include "TownBossGeometry.h"
#include <cmath>
#include <cstddef>

namespace Ashen
{
    void AcceptanceChecks::BossPresentation(const std::function<void(bool, const char*)>& require)
    {
        TownBossAnimation fine, coarse;
        for (int i = 0; i < 60; ++i)
        {
            fine.Advance(1.f / 60, Facing::Left, true, 0, 1, 0, false);
        }
        coarse.Advance(1, Facing::Left, true, 0, 1, 0, false);
        require(std::fabs(fine.Pose().yaw - coarse.Pose().yaw) < .002f &&
                    std::fabs(fine.Pose().phase - coarse.Pose().phase) < .002f,
                "boss_turn_and_phase_transition_are_independent_of_frame_rate");
        require(fine.Pose().phase > .95f && std::fabs(fine.YawOffset()) < .6f,
                "boss_turn_uses_nearest_cached_direction_with_a_small_continuous_residual");
        TownBossAnimation casting;
        casting.Advance(.2f, Facing::Down, false, .25f, 1, 0, false);
        const float prepared = casting.Pose().charge;
        casting.Advance(.1f, Facing::Down, false, 0, 1, .4f, false);
        require(prepared > 0 && casting.Pose().charge < prepared && casting.Pose().strike == 1,
                "boss_release_keeps_a_smooth_recovery_instead_of_a_pose_switch");
        casting.Advance(.5f, Facing::Down, false, 0, 1, 0, true);
        require(casting.Pose().defeat > 0 && casting.Pose().defeat < 1,
                "defeated_boss_has_a_short_visible_fade_before_removal");
        casting.Advance(.5f, Facing::Down, false, 0, 1, 0, true);
        require(casting.Pose().defeat == 1, "boss_victory_fade_has_a_bounded_lifetime");
        require(sizeof(RenderBatch::Instance) == 96 && offsetof(RenderBatch::Instance, bossTime) == 64 &&
                    offsetof(RenderBatch::Instance, bossForwardX) == 80,
                "batch_and_fallback_boss_animation_share_the_expected_instance_layout");
        for (const auto& region : TownBossWorld::Regions())
        {
            for (int facing = 0; facing < 8; ++facing)
            {
                std::vector<MeshCache::Vertex> vertices;
                TownBossGeometry::Append(vertices, region.town, facing, false, false);
                bool valid = !vertices.empty();
                for (const auto& vertex : vertices)
                {
                    const float part = std::floor(vertex.u / 1024);
                    const float x = vertex.u - part * 1024 - 512, y = vertex.v;
                    valid &=
                        part >= 0 && part <= 7 && std::fabs(CameraCos * x - CameraSin * y - vertex.x) < .004f;
                }
                require(
                    valid,
                    "all_boss_rest_meshes_keep_reconstructible_rig_metadata_in_the_existing_vertex_layout");
            }
            std::vector<MeshCache::Vertex> gate;
            TownBossGeometry::Gate(gate, region.town);
            bool still = true;
            for (const auto& vertex : gate)
            {
                still &= vertex.u == 0 && vertex.v == 0;
            }
            require(still, "regional_gate_geometry_does_not_receive_boss_rig_metadata");
        }
        Game game;
        game.headless = true;
        auto& fading = game.scene.Create<TownBossActor>(0, game);
        fading.health = 0;
        game.SetPaused(Game::PauseSource::Inventory, true);
        fading.Update(.2f);
        require(fading.Animation().Pose().time == 0 && fading.Animation().Pose().defeat == 0,
                "inventory_pause_freezes_the_boss_animation_and_victory_fade");
        game.SetPaused(Game::PauseSource::Inventory, false);
        fading.Update(.2f);
        require(fading.Animation().Pose().time > 0 && fading.IsActive(),
                "boss_animation_resumes_after_closing_the_panel");
        fading.Update(1);
        require(!fading.IsActive(), "defeated_boss_actor_is_removed_after_its_fade");
        game.society.Initialize({});
        auto& citizen = game.scene.Create<WorldActor>(0, game, Kind::Citizen);
        ActorNameplate label;
        unsigned merchantNames = 0, hiddenPeople = 0;
        for (const auto& pair : game.society.citizens)
        {
            citizen.memory = pair.first;
            const bool named = DescribeNameplate(game, citizen, label);
            if (pair.second.profession == Profession::Merchant)
            {
                require(named && label.text == L"상인", "traveling_merchants_use_the_generic_merchant_label");
                ++merchantNames;
            }
            else
            {
                require(!named, "hunters_raiders_and_seekers_have_no_overhead_name");
                ++hiddenPeople;
            }
        }
        require(merchantNames > 0 && hiddenPeople > 0,
                "nameplate_policy_preserves_merchants_and_hides_general_residents");
        auto& actor = game.scene.Create<WorldActor>(0, game, Kind::FixedMerchant);
        actor.memory = FixedVendorBase;
        require(DescribeNameplate(game, actor, label) && label.text == L"상인",
                "fixed_stall_merchants_remain_named");
        for (const auto kind : {Kind::Heir, Kind::Settler})
        {
            actor.kind = kind;
            require(!DescribeNameplate(game, actor, label),
                    "ordinary_heirs_and_settlers_have_no_overhead_name");
        }
        for (const auto kind : {Kind::Enemy, Kind::Quarry})
        {
            actor.kind = kind;
            for (unsigned variant = 0; variant < Monsters::Count; ++variant)
            {
                actor.variant = variant;
                require(DescribeNameplate(game, actor, label) && label.text == Monsters::Get(variant).name,
                        "every_enemy_and_hunting_monster_uses_its_species_name");
            }
        }
        actor.kind = Kind::TownBoss;
        actor.slot = TownBossWorld::Sanctuary;
        require(DescribeNameplate(game, actor, label) &&
                    label.text == TownBossWorld::Regions()[actor.slot].bossName,
                "regional_boss_overhead_name_matches_the_boss_hud");
        actor.health = 0;
        require(!DescribeNameplate(game, actor, label), "dead_monsters_and_fading_bosses_have_no_nameplate");
    }
} // namespace Ashen
