#pragma once

#include <algorithm>
#include <cmath>

namespace Ashen
{
    class Stamina
    {
      public:
        static constexpr float Maximum = 100;
        static constexpr float DrainPerSecond = 24;
        static constexpr float RecoveryPerSecond = 20;
        static constexpr float RecoveryDelay = .75f;
        static constexpr float ExhaustionRecovery = 25;

        float Value() const
        {
            return value;
        }

        float Fraction() const
        {
            return value / Maximum;
        }

        bool Exhausted() const
        {
            return exhausted;
        }

        bool CanSprint() const
        {
            return !exhausted && value > 0;
        }

        void Reset()
        {
            value = Maximum;
            delay = 0;
            exhausted = false;
        }

        void Update(float seconds, bool running)
        {
            if (!std::isfinite(seconds) || seconds <= 0)
            {
                return;
            }
            seconds = (std::min)(seconds, .25f);
            if (running && CanSprint())
            {
                value = (std::max)(0.f, value - seconds * DrainPerSecond);
                delay = RecoveryDelay;
                exhausted |= value <= 0;
                return;
            }
            const float recovery = (std::max)(0.f, seconds - delay);
            delay = (std::max)(0.f, delay - seconds);
            value = (std::min)(Maximum, value + recovery * RecoveryPerSecond);
            if (exhausted && value >= ExhaustionRecovery)
            {
                exhausted = false;
            }
        }

      private:
        float value = Maximum, delay = 0;
        bool exhausted = false;
    };
} // namespace Ashen
