#pragma once

namespace Ashen
{
    // Transient combat state. Player and resident simulation share the same timing rules.
    class CombatEffects
    {
      public:
        static constexpr float HitDuration = .8f;
        static constexpr float PoisonDuration = 5;
        static constexpr float PoisonInterval = 1;
        static constexpr float PoisonDamage = 2;

        void Reset();
        void Hit();
        void Poison();
        float Advance(float seconds);
        float MovementScale() const;
        float HurtAmount() const;
        bool Flinching() const;
        bool Poisoned() const;
        float HitRemaining() const;
        float PoisonRemaining() const;
        float PoisonTickRemaining() const;

      private:
        float hitRemaining = 0;
        float poisonRemaining = 0;
        float poisonTickRemaining = PoisonInterval;
    };
} // namespace Ashen
