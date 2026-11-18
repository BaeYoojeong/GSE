#pragma once

#include "WorldTypes.h"

namespace Ashen
{
    class Game;
    class WorldActor;

    class MonsterCombat
    {
      public:
        static void Update(Game& game, WorldActor& monster, float seconds, bool stationary);

      private:
        static bool Targetable(const Game& game, const WorldActor& target);
        static void Fire(Game& game, WorldActor& monster);
    };
} // namespace Ashen
