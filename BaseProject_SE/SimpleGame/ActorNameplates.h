#pragma once

#include "WorldTypes.h"
#include <array>
#include <string>

namespace Ashen
{
    class Game;
    class WorldActor;

    struct ActorNameplate
    {
        std::wstring text;
        float height = 110;
        std::array<float, 3> color = {1, .86f, .57f};
    };

    // General residents, heirs and settlers deliberately have no overhead label.
    bool DescribeNameplate(const Game& game, const WorldActor& actor, ActorNameplate& label);
} // namespace Ashen
