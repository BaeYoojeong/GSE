#include "CombatEffects.h"
#include <algorithm>
#include <cmath>

namespace Ashen
{
    void CombatEffects::Reset()
    {
        hitRemaining = poisonRemaining = 0;
        poisonTickRemaining = PoisonInterval;
    }

    void CombatEffects::Hit()
    {
        hitRemaining = HitDuration;
    }

    void CombatEffects::Poison()
    {
        if (!Poisoned())
        {
            poisonTickRemaining = PoisonInterval;
        }
        // Refresh duration without stacking damage or postponing the next tick.
        poisonRemaining = PoisonDuration;
    }

    float CombatEffects::Advance(float seconds)
    {
        if (!std::isfinite(seconds) || seconds <= 0)
        {
            return 0;
        }
        hitRemaining = (std::max)(0.f, hitRemaining - seconds);
        if (!Poisoned())
        {
            return 0;
        }
        const float active = (std::min)(seconds, poisonRemaining);
        poisonRemaining = (std::max)(0.f, poisonRemaining - active);
        poisonTickRemaining -= active;
        float damage = 0;
        // Active time is bounded by five seconds, even after a long frame.
        while (poisonTickRemaining <= .00001f)
        {
            damage += PoisonDamage;
            poisonTickRemaining += PoisonInterval;
        }
        if (poisonRemaining <= .00001f)
        {
            poisonRemaining = 0;
            poisonTickRemaining = PoisonInterval;
        }
        return damage;
    }

    float CombatEffects::MovementScale() const
    {
        const float progress = 1 - HurtAmount();
        const float recovery = progress * progress * (3 - 2 * progress);
        return .35f + .65f * recovery;
    }

    float CombatEffects::HurtAmount() const
    {
        return (std::clamp)(hitRemaining / HitDuration, 0.f, 1.f);
    }

    bool CombatEffects::Flinching() const
    {
        return hitRemaining > HitDuration - .12f;
    }

    bool CombatEffects::Poisoned() const
    {
        return poisonRemaining > 0;
    }

    float CombatEffects::HitRemaining() const
    {
        return hitRemaining;
    }

    float CombatEffects::PoisonRemaining() const
    {
        return poisonRemaining;
    }

    float CombatEffects::PoisonTickRemaining() const
    {
        return poisonTickRemaining;
    }
} // namespace Ashen
