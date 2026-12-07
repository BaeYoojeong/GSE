#pragma once
#include <algorithm>
#include <cmath>

namespace OpeningCinematic
{
    // Pure playback/input state: no world, profile, window or decoder dependencies.
    class Timeline
    {
      public:
        static constexpr float Duration = 22;
        static constexpr float SkipX = 862, SkipY = 20, SkipWidth = 250, SkipHeight = 46;

        void Start()
        {
            active = true;
            elapsed = 0;
            ClearInput();
        }

        void Advance(float seconds)
        {
            if (active && std::isfinite(seconds) && seconds > 0)
            {
                elapsed = (std::min)(Duration, elapsed + (std::min)(seconds, .1f));
                if (elapsed >= Duration - .0001f)
                {
                    elapsed = Duration;
                    active = false;
                }
            }
        }

        void Finish()
        {
            active = false;
            pressed = false;
        }

        bool Key(unsigned char key, bool down)
        {
            if (blockedKey && blockedKey == key)
            {
                if (!down)
                {
                    blockedKey = 0;
                }
                return true;
            }
            if (!active)
            {
                return false;
            }
            if (down && (key == 27 || key == ' ' || key == '\r'))
            {
                Finish();
                blockedKey = key;
            }
            return true;
        }

        static bool Hit(float x, float y, bool valid)
        {
            return valid && x >= SkipX && x < SkipX + SkipWidth && y >= SkipY && y < SkipY + SkipHeight;
        }

        bool PointerButton(float x, float y, bool down, bool valid)
        {
            if (!active)
            {
                return false;
            }
            const bool hit = Hit(x, y, valid);
            if (down)
            {
                pressed = hit;
            }
            else
            {
                if (pressed && hit)
                {
                    Finish();
                }
                pressed = false;
            }
            return true;
        }

        void ClearInput()
        {
            pressed = false;
            blockedKey = 0;
        }

        bool Active() const
        {
            return active;
        }

        float Elapsed() const
        {
            return elapsed;
        }

        float Progress() const
        {
            return elapsed / Duration;
        }

      private:
        bool active = false, pressed = false;
        unsigned char blockedKey = 0;
        float elapsed = 0;
    };
} // namespace OpeningCinematic
