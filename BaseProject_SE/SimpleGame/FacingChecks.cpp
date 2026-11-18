#include "AcceptanceChecks.h"
#include "DarkAgeGame.h"
#include "Facing.h"
#include "WandPose.h"
#include "WorldActors.h"
#include <cmath>

namespace Ashen
{
    void AcceptanceChecks::FacingDirections(const std::function<void(bool, const char*)>& require)
    {
        const Vec2 inputs[] = {{-1, 0}, {0, -1}, {1, 0}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
        Game game;
        game.headless = true;
        game.hero = &game.scene.Create<PlayerActor>(0, game);
        game.hero->position = {384, 400};
        for (unsigned direction = 0; direction < Facing::Count; ++direction)
        {
            const auto desired = inputs[direction];
            const auto world = ScreenToGround(desired);
            require(Facing::FromWorld(world) == static_cast<int>(direction),
                    "all_eight_screen_directions_roundtrip_through_the_ground_projection");
            const auto forward = Facing::Forward(static_cast<int>(direction));
            const Vec2 projected = {CameraCos * forward.x - CameraSin * forward.y,
                                    CameraDepth * (CameraSin * forward.x + CameraCos * forward.y)};
            require(std::fabs(projected.x * desired.y - projected.y * desired.x) < .0001f &&
                        projected.x * desired.x + projected.y * desired.y > 0,
                    "rendered_model_forward_projects_to_the_requested_screen_direction");
            const float yaw = Facing::Yaw(static_cast<int>(direction));
            require(std::fabs(std::sin(yaw) - forward.x) < .0001f &&
                        std::fabs(-std::cos(yaw) - forward.y) < .0001f,
                    "skeletal_animation_yaw_uses_the_same_forward_basis_as_pixel_models");
            const auto tip = WandAnimation::Tip(WandAnimation::Sample(1, 4));
            const auto muzzle = WandAnimation::Ground(tip, static_cast<int>(direction));
            const auto expected = Facing::Ground(tip.x, tip.y, static_cast<int>(direction));
            require(std::hypot(muzzle.x - expected.x, muzzle.y - expected.y) < .0001f,
                    "wand_socket_and_body_share_the_eight_direction_basis");

            game.ClearInput();
            game.arrows[0] = desired.x < 0;
            game.arrows[1] = desired.y < 0;
            game.arrows[2] = desired.x > 0;
            game.arrows[3] = desired.y > 0;
            const Vec2 previous = game.hero->position;
            game.hero->Update(.02f);
            require(game.hero->facing == static_cast<int>(direction) && game.hero->moving &&
                        std::fabs(std::hypot(game.hero->position.x - previous.x,
                                             game.hero->position.y - previous.y) -
                                  TownWorld::PlayerSpeed * .02f) < .001f,
                    "diagonal_player_movement_faces_actual_displacement_without_a_speed_boost");
        }
        game.ClearInput();
        const int last = game.hero->facing;
        game.hero->Update(.02f);
        require(!game.hero->moving && game.hero->facing == last && Facing::FromWorld({}, last) == last,
                "stopping_keeps_the_previous_diagonal_facing");
        game.hero->facing = Facing::UpRight;
        game.Attack();
        const auto goal = game.Relative(game.hero->castAim);
        require(game.hero->castRemaining > 0 &&
                    Facing::FromWorld({goal.x - game.hero->position.x, goal.y - game.hero->position.y}) ==
                        Facing::UpRight,
                "free_casting_in_a_diagonal_does_not_wrap_back_to_a_cardinal_direction");
    }
} // namespace Ashen
