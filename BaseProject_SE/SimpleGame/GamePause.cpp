#include "DarkAgeGame.h"
#include "RenderProfiler.h"

namespace Ashen
{
    void Game::SetPaused(PauseSource source, bool paused)
    {
        const bool before = Paused();
        const unsigned flag = static_cast<unsigned>(source);
        if (paused)
        {
            pauseSources |= flag;
        }
        else
        {
            pauseSources &= ~flag;
        }
        if (before == Paused())
        {
            return;
        }

        // Opening/closing a window never carries a held attack or a queued cast into the next frame.
        ClearInput();
        if (hero)
        {
            hero->CancelCasting();
        }
        if (Paused() && farSimulation)
        {
            farSimulation->Invalidate();
        }
        RenderProfiler::Event(Paused() ? "simulation_paused" : "simulation_resumed",
                              "sources=" + std::to_string(pauseSources));
    }
} // namespace Ashen
