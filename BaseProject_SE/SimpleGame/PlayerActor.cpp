#include "WorldActors.h"
#include "DarkAgeGame.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <cmath>

namespace Ashen
{
    PlayerActor::PlayerActor(Game& owner) : WorldActor(owner, Kind::Player)
    {
    }

    void PlayerActor::OnUpdate(float seconds)
    {
        Game& game = Owner();
        if (game.inputBlocked || !game.dialogue.empty())
        {
            CancelCasting();
            return;
        }
        const auto& effects = game.PlayerEffects();
        const float movement = effects.MovementScale();
        sprinting = game.sprint && effects.HitRemaining() <= 0 && game.stamina.CanSprint();
        Vec2 direction = {static_cast<float>(game.arrows[2]) - static_cast<float>(game.arrows[0]),
                          static_cast<float>(game.arrows[3]) - static_cast<float>(game.arrows[1])};
        Vec2 delta = ScreenToGround(direction);
        float length = std::sqrt(delta.x * delta.x + delta.y * delta.y);
        Vec2 previous = position;

        if (length > 0)
        {
            const float speed = TownWorld::PlayerSpeed * (sprinting ? 1.45f : 1.f) * movement;
            game.Move(*this, {delta.x / length * seconds * speed, delta.y / length * seconds * speed});
        }

        float travelled = std::sqrt(DistanceSquared(position, previous));
        moving = travelled > .01f;
        sprinting = sprinting && moving;
        const bool wasExhausted = game.stamina.Exhausted();
        game.stamina.Update(seconds, sprinting);
        if (wasExhausted != game.stamina.Exhausted())
        {
            RenderProfiler::Event("stamina_state", game.stamina.Exhausted() ? "exhausted" : "ready");
        }
        if (moving && castRemaining <= 0)
        {
            // Use actual displacement so wall sliding and diagonals face the movement that occurred.
            FaceDirection({position.x - previous.x, position.y - previous.y});
        }
        walkCycle = std::fmod(walkCycle + travelled / 21.f, 4.f);
        game.life.distance += travelled;
        game.dirty = game.dirty || moving;
        game.Rebase();
        game.dirty |= game.exploration.Visit(game.PlayerLocation());
        game.AdvanceCasting(seconds);

        if (game.attack && game.attackTimer <= 0 && !effects.Flinching() && castRemaining <= 0)
        {
            game.Attack();
        }
    }
} // namespace Ashen
