#include "AcceptanceChecks.h"
#include "TownBossSequence.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace Ashen
{
    void AcceptanceChecks::BossMovement(const std::function<void(bool, const char*)>& require)
    {
        const Vec2 origin = {384, 384}, target = {384, 170};
        std::set<BossPattern> signatures;
        for (const auto& region : TownBossWorld::Regions())
        {
            signatures.insert(region.patterns[0]);
            for (int phase = 0; phase < 2; ++phase)
            {
                for (const auto player : {target, Vec2{200, 510}, Vec2{620, 400}})
                {
                    const auto plan = TownBossPatterns::Build(region.patterns[0], phase != 0, origin, player);
                    require(plan.windup >= .8f && plan.recovery >= 1.3f && plan.execution > .25f &&
                                plan.legs.size() <= 4 && plan.pulses.size() < 32,
                            "regional_signature_attacks_have_bounded_warning_execution_and_recovery");
                    bool moves = false;
                    for (float time = 0; time <= plan.execution; time += .025f)
                    {
                        const auto sample = TownBossSequence::At(plan, time);
                        require(std::isfinite(sample.position.x) && std::isfinite(sample.position.y) &&
                                    DistanceSquared(sample.position, {384, 384}) < 240 * 240 &&
                                    sample.opacity >= .1f && sample.opacity <= 1,
                                "signature_motion_stays_inside_the_arena_without_invalid_opacity");
                        moves |= DistanceSquared(sample.position, origin) > 16;
                    }
                    if (region.form != BossForm::RoseQueen && region.form != BossForm::DawnDragon)
                    {
                        require(moves, "mobile_boss_signatures_actually_move_the_world_actor");
                    }
                }
            }
        }
        require(signatures.size() == TownWorld::Count, "all_twelve_bosses_have_a_distinct_signature_attack");
        const auto charge = TownBossPatterns::Build(BossPattern::LionRush, false, origin, target);
        const auto& leg = charge.legs.front();
        const Vec2 middle = {(leg.from.x + leg.to.x) * .5f, (leg.from.y + leg.to.y) * .5f};
        require(TownBossSequence::Contact(charge, 0, 0, leg.duration, middle),
                "charge_contact_sweeps_the_traveled_segment_even_with_one_large_frame");
        require(!TownBossSequence::Contact(charge, 0, 0, leg.duration, {middle.x + 100, middle.y}),
                "a_player_beside_the_marked_charge_lane_is_safe");
        TownBossStrike capsule;
        capsule.shape = TownBossStrike::Shape::Capsule;
        capsule.center = leg.from;
        capsule.end = leg.to;
        capsule.radius = leg.contactRadius;
        require(TownBossPatterns::Contains(capsule, middle) &&
                    !TownBossPatterns::Contains(capsule, {middle.x + 100, middle.y}),
                "charge_preview_capsule_agrees_with_contact_lane");
        const auto dive = TownBossPatterns::Build(BossPattern::SkyDive, false, origin, target);
        const auto airborne = TownBossSequence::At(dive, .42f);
        require(airborne.height > 150 && !airborne.targetable && TownBossSequence::At(dive, 1).height == 0,
                "sky_dive_has_an_airborne_interval_and_a_grounded_landing");
        require(!TownBossSequence::Contact(dive, 0, 0, 1, target),
                "jump_flight_has_no_untelegraphed_contact_damage");
        const auto burrow = TownBossPatterns::Build(BossPattern::BurrowAmbush, false, origin, target);
        const auto underground = TownBossSequence::At(burrow, .52f);
        require(underground.height < 0 && underground.opacity < .2f && !underground.targetable,
                "burrowing_has_a_visible_distinct_hidden_state_before_the_eruption");
        const auto roll = TownBossPatterns::Build(BossPattern::MoonShellRoll, true, origin, target);
        require(roll.legs.size() == 3 && TownBossSequence::At(roll, .2f).rolling,
                "second_phase_turtle_roll_has_three_preplanned_legs");
        const auto stars = TownBossPatterns::Build(BossPattern::Starfall, true, origin, target);
        require(stars.pulses.size() == 5 && stars.pulses[0].at < stars.pulses[1].at &&
                    stars.pulses[1].at < stars.pulses[2].at,
                "falling_stars_fire_in_sequence_instead_of_one_simultaneous_blast");
        const auto orbit = TownBossPatterns::Build(BossPattern::BlizzardOrbit, true, origin, target);
        require(orbit.legs.size() == 2 && orbit.legs[1].mode == BossTravel::Orbit && orbit.pulses.size() == 6,
                "frost_moth_circles_the_arena_and_leaves_scheduled_ice_impacts");
        const auto breath = TownBossPatterns::Build(BossPattern::DawnBreath, true, origin, target);
        require(breath.pulses.size() == 6 &&
                    breath.pulses.front().strikes.front().angle != breath.pulses.back().strikes.front().angle,
                "dawn_dragon_breath_sweeps_its_cone_across_the_locked_firing_arc");
        TownBossStrike cone;
        cone.shape = TownBossStrike::Shape::Sector;
        cone.center = origin;
        cone.radius = 200;
        cone.angle = 0;
        cone.halfAngle = .5f;
        require(TownBossPatterns::Contains(cone, {500, 384}) &&
                    !TownBossPatterns::Contains(cone, {384, 500}) &&
                    !TownBossPatterns::Contains(cone, {600, 384}),
                "sweeping_cone_respects_direction_angle_and_radius");
    }
} // namespace Ashen
