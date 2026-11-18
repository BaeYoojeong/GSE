#include "DarkAgeGame.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <cmath>

namespace Ashen
{
    bool Game::ReceiveDamage(float damage, bool poison, float immunitySeconds)
    {
        if (Paused() || Dead() || immunity > 0 || !std::isfinite(damage) || damage <= 0 ||
            !std::isfinite(immunitySeconds) || immunitySeconds < 0)
        {
            return false;
        }
        damage = MitigatedDamage(damage, inventory.Defense());
        health = (std::max)(0.f, health - damage);
        immunity = immunitySeconds;
        playerEffects.Hit();
        if (hero)
        {
            hero->CancelCasting();
        }
        if (poison && !Dead())
        {
            playerEffects.Poison();
        }
        if (hero)
        {
            hero->flash = .3f;
        }
        dirty = true;
        RenderProfiler::Event("player_hit",
                              "damage=" + std::to_string(damage) + " poison=" + (poison ? "1" : "0"));
        return true;
    }

    void Game::AdvancePlayerEffects(float seconds)
    {
        if (Paused())
        {
            return;
        }
        if (Dead())
        {
            playerEffects.Reset();
            return;
        }
        const float damage = playerEffects.Advance(seconds);
        if (damage > 0)
        {
            // Poison ignores hit invulnerability, but never restarts flinching or movement slow.
            health = (std::max)(0.f, health - damage);
            if (hero)
            {
                hero->flash = (std::max)(hero->flash, .12f);
            }
            dirty = true;
            RenderProfiler::Event("player_poison_tick", "damage=" + std::to_string(damage) + " remaining=" +
                                                            std::to_string(playerEffects.PoisonRemaining()));
        }
    }
} // namespace Ashen
