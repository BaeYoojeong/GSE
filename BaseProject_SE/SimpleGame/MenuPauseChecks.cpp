#include "AcceptanceChecks.h"
#include "DarkAgeGame.h"
#include "InventoryInterface.h"
#include "WorldActors.h"
#include <cmath>

namespace Ashen
{
    void AcceptanceChecks::MenuPause(const std::function<void(bool, const char*)>& require)
    {
        Game game;
        game.headless = true;
        game.hero = &game.scene.Create<PlayerActor>(0, game);
        game.hero->position = {384, 600};
        auto& root = game.scene.Create<Actor>(0);
        game.chunks.emplace(ChunkKey{}, root.Id());
        auto& enemy = game.scene.Create<WorldActor>(root.Id(), game, Kind::Enemy);
        enemy.position = {650, 650};
        enemy.cooldown = 3;
        enemy.windup = .4f;
        auto& shot = game.scene.Create<MonsterProjectileActor>(0, game);
        shot.position = {100, 100};
        shot.velocity = {100, 0};
        shot.remainingRange = 300;
        shot.damage = 99;
        const Vec2 position = shot.position;
        game.health = 1;
        game.playerEffects.Poison();
        game.growth.magnetSeconds = 8;
        game.attack = game.sprint = game.showAttackRange = true;
        game.hero->castRemaining = .2f;

        InventoryInterface::OpenInventory(game);
        const float poison = game.playerEffects.PoisonRemaining();
        const float tick = game.playerEffects.PoisonTickRemaining();
        require(game.Paused() && !game.attack && !game.sprint && !game.showAttackRange &&
                    game.hero->castRemaining == 0,
                "inventory_pauses_immediately_and_cancels_held_or_queued_player_attacks");
        require(!game.ReceiveDamage(100, true), "paused_player_rejects_direct_damage");
        game.Update(120);
        game.AdvancePlayerEffects(30);
        shot.Update(1);
        game.society.Update(game, 30);
        require(game.health == 1 && game.elapsed == 0 && game.society.simulationSeconds == 0 &&
                    game.playerEffects.PoisonRemaining() == poison &&
                    game.playerEffects.PoisonTickRemaining() == tick && game.growth.magnetSeconds == 8 &&
                    enemy.cooldown == 3 && enemy.windup == .4f && shot.position.x == position.x &&
                    shot.position.y == position.y,
                "menus_freeze_world_time_projectiles_windups_poison_and_buff_durations");
        game.Attack();
        require(game.hero->castRemaining == 0, "paused_game_cannot_start_a_cast_through_a_direct_call");
        require(game.inventory.Add(ItemId::HealingPotion) && game.UseItem(ItemId::HealingPotion) &&
                    game.health > 1 && game.Paused(),
                "inventory_items_remain_usable_while_combat_is_paused");
        InventoryInterface::OpenStatus(game);
        game.Update(30);
        require(game.Paused() && game.elapsed == 0 && game.playerEffects.PoisonRemaining() == poison,
                "switching_inventory_to_u_status_never_advances_combat");
        game.SetPaused(Game::PauseSource::Overlay, true);
        InventoryInterface::Close(game);
        require(game.Paused(), "closing_inventory_cannot_resume_another_open_overlay");
        game.SetPaused(Game::PauseSource::Overlay, false);
        game.Update(.02f);
        require(!game.Paused() && game.elapsed > 0 && game.elapsed < .03f &&
                    game.playerEffects.PoisonRemaining() < poison && shot.position.x > position.x,
                "closing_last_menu_resumes_only_the_current_frame_without_pause_time_catchup");

        auto& vendor = game.Spawn(Kind::FixedMerchant, {}, root.Id(), {400, 600});
        vendor.memory = FixedVendorBase;
        game.requestedShop = vendor.Id();
        InventoryInterface::OpenShop(game);
        const float health = game.health, elapsed = game.elapsed;
        game.Update(60);
        require(InventoryInterface::IsOpen() && game.Paused() && game.health == health &&
                    game.elapsed == elapsed,
                "shop_window_uses_the_same_simulation_pause_as_inventory_and_status");
        InventoryInterface::Close(game);

        Game background;
        background.headless = true;
        background.hero = &background.scene.Create<PlayerActor>(0, background);
        background.society.Initialize(background.memories);
        for (auto& pair : background.society.citizens)
        {
            pair.second.simulationDebt = 1;
        }
        background.farSimulation = std::make_unique<FarSimulation>();
        background.farSimulation->Submit(background);
        background.SetPaused(Game::PauseSource::Inventory, true);
        require(background.farSimulation->WaitReady(2000),
                "pause_does_not_block_on_background_worker_completion");
        require(!background.farSimulation->Poll(background), "paused_world_never_commits_worker_results");
        background.SetPaused(Game::PauseSource::Inventory, false);
        require(!background.farSimulation->Poll(background) &&
                    background.farSimulation->Stats().accepted == 0,
                "worker_snapshots_started_before_pause_are_invalidated_instead_of_committed_after_close");
        background.Shutdown();
    }
} // namespace Ashen
