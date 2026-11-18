#include "AcceptanceChecks.h"
#include "CombatEffects.h"
#include "DarkAgeGame.h"
#include <cmath>
#include <limits>

namespace Ashen
{
    void AcceptanceChecks::CombatStatus(const std::function<void(bool, const char*)>& require)
    {
        CombatEffects effects;
        effects.Hit();
        const float initial = effects.MovementScale();
        require(initial >= .34f && initial <= .36f && effects.Flinching(),
                "a_direct_hit_briefly_flinches_and_reduces_movement");
        effects.Advance(.2f);
        const float recovery = effects.MovementScale();
        require(recovery > initial && recovery < 1 && !effects.Flinching(),
                "movement_recovers_gradually_after_the_initial_flinch");
        effects.Advance(1);
        require(effects.HitRemaining() == 0 && effects.MovementScale() == 1,
                "hit_reaction_expires_without_permanent_movement_loss");
        effects.Poison();
        require(effects.Advance(.5f) == 0, "poison_waits_one_interval_before_its_first_tick");
        effects.Poison();
        require(effects.Advance(.5f) == 2 && effects.PoisonRemaining() < 5,
                "poison_reapplication_refreshes_duration_without_postponing_or_stacking_ticks");
        require(effects.Advance(4.5f) == 8 && !effects.Poisoned() && effects.Advance(10) == 0,
                "poison_deals_bounded_damage_and_clears_at_expiry");
        effects.Poison();
        require(effects.Advance(100) == 10 && !effects.Poisoned(),
                "a_long_frame_cannot_extend_poison_or_create_unbounded_damage");
        effects.Poison();
        require(effects.Advance(std::numeric_limits<float>::quiet_NaN()) == 0 &&
                    effects.PoisonRemaining() == 5,
                "invalid_time_does_not_corrupt_status_timers");
        effects.Reset();
        require(!effects.Poisoned() && effects.MovementScale() == 1, "reset_clears_transient_combat_state");

        Game player;
        player.health = 100;
        require(player.ReceiveDamage(14, true) && player.health == 86 && player.PlayerEffects().Poisoned(),
                "a_hexer_hit_applies_direct_damage_and_poison");
        require(!player.ReceiveDamage(10, true) && player.health == 86,
                "hit_invulnerability_rejects_both_repeat_damage_and_new_poison");
        player.AdvancePlayerEffects(1);
        require(player.health == 84 && !player.PlayerEffects().Flinching() &&
                    player.PlayerEffects().MovementScale() == 1,
                "poison_ticks_ignore_hit_invulnerability_without_restarting_flinch_or_slow");
        player.AdvancePlayerEffects(4);
        require(player.health == 76 && !player.PlayerEffects().Poisoned(),
                "player_poison_recovers_after_five_seconds");

        CitizenRecord resident;
        resident.id = 1;
        player.society.citizens.emplace(resident.id, resident);
        auto& npc = player.society.citizens.at(resident.id);
        require(player.society.DamageByMonster(player, npc.id, 14, true) && npc.effects.Poisoned(),
                "residents_share_the_hexer_poison_effect");
        const float poisonDamage = npc.effects.Advance(1);
        player.society.DamageByMonster(player, npc.id, poisonDamage, false, false);
        require(npc.effects.HitRemaining() == 0 && npc.hostileSeconds == 0 && player.society.notoriety == 0,
                "resident_poison_does_not_restart_stagger_or_blame_the_player");
        player.society.Revive(npc, "status_test");
        require(!npc.effects.Poisoned() && npc.effects.MovementScale() == 1,
                "resident_revival_clears_poison_and_slow");
    }
} // namespace Ashen
