#include "DarkAgeGame.h"
#include "WorldActors.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <cmath>
#include <chrono>

namespace Ashen
{
    bool Game::Initialize(std::uint64_t initialSeed, bool newGame)
    {
        if (initialized)
        {
            Shutdown();
        }

        scene.Clear();
        hero = nullptr;
        chunks.clear();
        regions.clear();
        memories.clear();
        society = {};
        chapter = {};
        bosses = {};
        pauseSources = 0;
        pkEnabled = false;
        inputBlocked = false;
        seed = initialSeed
                   ? initialSeed
                   : static_cast<std::uint64_t>(std::chrono::system_clock::now().time_since_epoch().count());
        origin = {};
        checkpoint = {TownWorld::Towns()[TownWorld::StartingTown].center, {384, 656}};
        origin = checkpoint.chunk;
        life = {};
        deathCount = 0;
        deathHandled = false;
        growth = {};
        inventory = {};
        requestedShop = tradingMerchant = 0;
        requestedMap = -1;
        waypoints = {};
        exploration = {};
        pendingAtlasMigration = 0;
        healingCooldown = 0;
        stamina.Reset();
        playerEffects.Reset();
        health = MaxHealth();
        supplies = 3;
        camera = {};
        writable = storageHealthy = true;
        regionReadFailed = false;
        elapsed = attackTimer = immunity = saveTimer = noticeTimer = 0;
        dialogue.clear();
        CloseDialogue();
        ClearInput();
        hero = &scene.Create<PlayerActor>(0, *this);
        hero->position = checkpoint.local;
        const bool loaded = Load(newGame);
        if (newGame && !loaded)
        {
            scene.Clear();
            hero = nullptr;
            CloseStorage();
            return false;
        }
        deathHandled = Dead();
        society.Initialize(memories);
        exploration.Visit(PlayerLocation());
        if (pendingAtlasMigration && !Save())
        {
            // The old database remains intact when the atomic atlas migration cannot commit.
            scene.Clear();
            hero = nullptr;
            CloseStorage();
            return false;
        }
        chapter.Update(*this);
        camera = hero->position;
        Stream();
        initialized = true;
        try
        {
            farSimulation = std::make_unique<FarSimulation>();
        }
        catch (const std::exception& error)
        {
            farSimulation.reset();
            RenderProfiler::Event("npc_worker_unavailable",
                                  std::string(error.what()) + "; using_main_thread_fallback=1");
        }
        dirty = true;

        if (!headless)
        {
            monitor.Start(*this);
        }

        if (writable)
        {
            Save();
        }

        Notify(Dead() ? L"쓰러졌습니다. R로 은방울 성소에서 부활하세요."
               : LevelOneComplete()
                   ? chapter.Objective()
                   : L"은방울 성소에서 시작합니다 · 걸어간 길은 M 지도에 기록 · E 포탈 활성화");
        return true;
    }

    void Game::Notify(const std::wstring& text)
    {
        notice = text;
        noticeTimer = 6;
    }

    void Game::ClearInput()
    {
        for (bool& key : arrows)
        {
            key = false;
        }

        attack = false;
        showAttackRange = false;
        sprint = false;

        if (hero)
        {
            hero->moving = false;
        }
    }

    void Game::CloseDialogue()
    {
        dialogue.clear();
        conversation = 0;
    }

    void Game::Update(float seconds)
    {
        if (Paused())
        {
            ClearInput();
            // The monitor and UI remain responsive, but no simulation clock or combat timer advances.
            if (!headless && initialized)
            {
                monitor.Update(*this);
            }
            return;
        }
        const auto updateStarted = std::chrono::steady_clock::now();
        const auto autosave = [&]
        {
            if (!dirty || saveTimer < 5)
            {
                return;
            }
            const double updateMs =
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - updateStarted)
                    .count();
            // Avoid combining a society/streaming tick and a durable commit in one frame.
            // Busy scenes can defer for at most one simulation second; manual/death saves stay immediate.
            if (updateMs <= 2 || saveTimer >= 6)
            {
                Save();
            }
            else if (saveTimer < 5.02f)
            {
                RenderProfiler::Event("autosave_deferred", "update_budget_ms=" + std::to_string(updateMs));
            }
        };
        const float societySeconds = (std::max)(0.0f, seconds);
        seconds = (std::max)(0.0f, (std::min)(seconds, .05f));
        elapsed += seconds;
        noticeTimer -= seconds;

        if (noticeTimer <= 0)
        {
            notice.clear();
        }

        saveTimer += seconds;
        healingCooldown = (std::max)(0.0f, healingCooldown - seconds);
        const bool wasAlive = !Dead();
        AdvancePlayerEffects(societySeconds);
        immunity = (std::max)(0.0f, immunity - seconds);
        society.Update(*this, societySeconds);
        UpdateEnemyRespawns((std::min)(societySeconds, .5f));
        if (wasAlive && Dead())
        {
            Die();
        }

        if (Dead())
        {
            scene.Update(seconds);
            if (!headless)
            {
                monitor.Update(*this);
            }
            autosave();

            return;
        }

        if (!dialogue.empty() || inputBlocked)
        {
            ClearInput();
        }

        attackTimer = (std::max)(0.0f, attackTimer - seconds);

        if (growth.magnetSeconds > 0)
        {
            growth.magnetSeconds = (std::max)(0.0f, growth.magnetSeconds - seconds);
            dirty = true;
        }

        scene.Update(seconds);

        if (health <= 0)
        {
            Die();
        }

        chapter.Update(*this);
        bosses.Update(*this);
        const float amount = 1 - std::exp(-seconds * 9);
        camera.x += (hero->position.x - camera.x) * amount;
        camera.y += (hero->position.y - camera.y) * amount;

        autosave();
        if (!headless)
        {
            monitor.Update(*this);
        }
    }

    void Game::Die()
    {
        if (deathHandled)
        {
            return;
        }
        deathHandled = true;
        health = 0;
        deathCount = (std::min)(MaximumDeaths, deathCount + 1);
        ClearProjectiles();
        playerEffects.Reset();
        chapter.ResetBattle(*this, "death");
        bosses.ResetBattle(*this, "death");
        ClearInput();
        CloseDialogue();
        dirty = true;
        const bool saved = Save();
        Notify(saved ? L"쓰러졌습니다. R로 은방울 성소에서 부활하세요."
                     : L"사망 상태 저장에 실패했습니다. F8 또는 R로 다시 저장하세요.");
    }

    void Game::Respawn()
    {
        if (!Dead() || !hero)
        {
            return;
        }
        if (!Save())
        {
            Notify(L"저장에 실패했습니다. 저장 위치를 확인한 뒤 F8 또는 R로 재시도하세요.");
            return;
        }
        if (farSimulation)
        {
            farSimulation->Invalidate();
        }
        requestedShop = tradingMerchant = 0;
        requestedMap = -1;
        healingCooldown = 0;
        stamina.Reset();
        playerEffects.Reset();
        ClearProjectiles();
        health = MaxHealth();
        deathHandled = false;
        pkEnabled = false;
        hero->motion = hero->previousMotion = WorldActor::Motion::Idle;
        hero->motionSeconds = hero->previousMotionSeconds = hero->jumpRemaining = hero->turnRemaining = 0;
        hero->blendSeconds = 1;
        hero->flash = 0;
        origin = checkpoint.chunk;
        hero->position = checkpoint.local;
        camera = hero->position;
        immunity = 3;
        attackTimer = 0;
        ClearInput();
        Stream();
        dirty = true;
        Notify(Save() ? L"은방울 성소에서 부활했습니다. 장비와 모험 진행은 유지됩니다."
                      : L"부활했지만 저장에 실패했습니다. F8로 재시도하세요.");
    }

    void Game::Shutdown()
    {
        if (farSimulation)
        {
            farSimulation->WaitReady(250);
            farSimulation->Poll(*this);
            farSimulation.reset();
        }
        monitor.Stop();
        if (initialized)
        {
            Save();
        }

        initialized = false;
        pauseSources = 0;
        scene.Clear();
        chunks.clear();
        solids.clear();
        hero = nullptr;
        CloseStorage();
    }
} // namespace Ashen
