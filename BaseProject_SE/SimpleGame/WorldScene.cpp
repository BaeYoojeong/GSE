#include "WorldScene.h"
#include "DarkAgeGame.h"
#include "DarkAgeRenderer.h"
#include "PostProcessing.h"
#include "AssetCatalog.h"
#include "RenderProfiler.h"
#include "InventoryInterface.h"
#include "WorldMap.h"
#include "WorldLayout.h"
#include "TitleScreen.h"
#include "MagicalTheme.h"
#include <algorithm>
#include <cmath>
#include "WindowInput.h"
#include <sstream>

namespace
{
    Ashen::Game game;
    bool ready = false, playing = false, titleActive = true, wantClose = false;
    bool journal = false;
    bool census = false;
    bool objectives = false;
    bool atlas = false;
    int targetTown = -1;
    unsigned censusPage = 0;
    bool stressRun = false;
    const AshenRenderer::Color Gold = MagicalTheme::Lavender;

    void SyncUiPause()
    {
        const bool overlay =
            playing && !titleActive &&
            (journal || census || objectives || atlas || !game.dialogue.empty() || game.requestedShop != 0);
        game.SetPaused(Ashen::Game::PauseSource::Overlay, overlay);
    }

    struct PauseSync
    {
        ~PauseSync()
        {
            SyncUiPause();
        }
    };

    void ClosePanels()
    {
        InventoryInterface::Close(game);
        WorldMap::CancelDrag();
        journal = census = objectives = atlas = false;
        censusPage = 0;
        targetTown = -1;
        game.inputBlocked = false;
        game.ClearInput();
        SyncUiPause();
    }

    void EnterTitle()
    {
        if (!game.Save())
        {
            game.Notify(L"저장에 실패하여 타이틀로 돌아가지 못했습니다. F8로 다시 저장해 주세요.");
            return;
        }
        ClosePanels();
        game.Shutdown();
        WorldMap::Shutdown();
        playing = false;
        titleActive = true;
        TitleScreen::Open(Ashen::Game::HasSavedGame());
    }

    std::wstring Short(const std::wstring& text, std::size_t length = 18)
    {
        return text.size() > length ? text.substr(0, length - 1) + L"…" : text;
    }

    void Lines(float x, float y, const std::wstring& text, int size = 18)
    {
        std::wistringstream stream(text);
        std::wstring line;

        while (std::getline(stream, line))
        {
            AshenRenderer::Text(x, y, line, size);
            y += size + 10;
        }
    }

    void Interface()
    {
        using namespace AshenRenderer;
        // Compact corner HUD leaves the village and the player readable in the widescreen center.
        Window(-114, 8, 294, 102);
        Text(-100, 20, L"겜도카", 22, MagicalTheme::Paper);
        Text(20, 23, L"Lv." + std::to_wstring(game.growth.level), 16, Gold);
        Panel(-100, 54, 264, 10, MagicalTheme::Deep);
        Panel(-98, 56, 260 * (std::clamp)(game.health / game.MaxHealth(), 0.f, 1.f), 6, MagicalTheme::Rose);
        Text(-100, 72,
             L"HP " + std::to_wstring(static_cast<int>(game.health)) + L" / " +
                 std::to_wstring(static_cast<int>(game.MaxHealth())),
             14);
        Text(68, 72, L"인연 " + std::to_wstring(game.memories.size()), 14, Gold);
        const float experience = game.growth.level == Ashen::Game::MaxLevel
                                     ? 1.f
                                     : static_cast<float>(game.growth.experience) / game.ExperienceNeeded();
        Panel(-100, 98, 264, 4, MagicalTheme::Deep);
        Panel(-100, 98, 264 * experience, 4, MagicalTheme::Lavender);

        Window(824, 8, 290, 86);
        Text(838, 20,
             L"동전 " + std::to_wstring(game.society.playerCoins) + L"  ·  별빛 물자 " +
                 std::to_wstring(game.supplies),
             15, MagicalTheme::Paper);
        Text(838, 44,
             Short(Ashen::FindItem(game.inventory.Equipped())->name) + L"  +" +
                 std::to_wstring(game.growth.weapon),
             14, Gold);
        Text(838, 68, game.pkEnabled ? L"PK ON · P 전환" : L"I 가방  U 장비  M 지도", 13,
             game.pkEnabled ? MagicalTheme::Rose : MagicalTheme::Muted);

        Window(824, 108, 290, 118);
        Text(838, 120, L"별빛 여정", 16, MagicalTheme::Paper);
        const auto direction = !game.LevelOneComplete() || game.chapter.Complete()
                                   ? game.VillageDirection(targetTown)
                                   : game.chapter.Direction(game);
        const std::wstring goal = game.Lesson();
        Text(838, 148, goal.substr(0, 18), 13, Gold);
        if (goal.size() > 18)
        {
            Text(838, 168, Short(goal.substr(18), 18), 13, Gold);
        }
        Text(838, 198, Short(direction, 17), 12, MagicalTheme::Muted);

        if (!game.StorageHealthy())
        {
            Window(18, 172, 760, 32);
            Text(28, 178, L"저장 오류 · 기록 보호를 위해 다음 삶으로의 진행이 제한됩니다. F8 재시도", 16,
                 Gold);
        }

        const auto& effects = game.PlayerEffects();
        if (!game.Dead() && !journal && !census && !objectives && !atlas && !InventoryInterface::IsOpen() &&
            (effects.Poisoned() || effects.HitRemaining() > 0))
        {
            const float top = game.StorageHealthy() ? 172.f : 210.f;
            const Color color = effects.Poisoned() ? Color{.59f, .88f, .35f, 1} : Gold;
            std::wstring status =
                effects.Poisoned()
                    ? L"중독 · " + std::to_wstring(static_cast<int>(std::ceil(effects.PoisonRemaining()))) +
                          L"초"
                    : L"피격 · 이동 속도 회복 중";
            if (effects.Poisoned() && effects.HitRemaining() > 0)
            {
                status += L" · 피격 감속";
            }
            Window(18, top, 320, 28);
            Text(28, top + 5, status, 14, color);
        }
        if (!game.notice.empty())
        {
            Window(30, 530, 940, 42);
            Text(44, 541, game.notice, 16, Gold);
        }

        if (!game.Dead() && game.dialogue.empty() && !journal && !census && !objectives && !atlas &&
            !InventoryInterface::IsOpen())
        {
            if (const auto* nearest = game.Nearest())
            {
                Window(190, 580, 620, 35);
                Text(204, 588, game.Description(*nearest), 17, Gold);
            }
        }

        Window(182, 638, 636, 48);
        Text(198, 652, L"Space 마법 · A 범위 · E 대화 · H 물약 · I 가방 · U 장비 · M 지도", 14);
        Text(-108, 675, L"방향키 이동 · C 달리기", 12, MagicalTheme::Muted);
        Text(854, 675, L"Esc 타이틀 · F8 저장 · F12 골드", 12, MagicalTheme::Muted);

        if (!game.dialogue.empty())
        {
            Window(54, 282, 892, 239);
            Panel(54, 282, 4, 239, Gold);
            const auto* partner =
                dynamic_cast<const Ashen::WorldActor*>(game.Scene().Find(game.conversation));
            const bool citizen = partner && partner->kind == Ashen::Kind::Citizen;
            Lines(76, 299, citizen ? game.society.Describe(partner->memory) : game.dialogue, 17);
            Text(76, 488,
                 game.choiceMade ? L"E / Esc 대화 닫기"
                                 : L"1 희망을 말한다   2 두려움을 말한다   3 분노를 말한다   E / Esc 닫기",
                 15, Gold);
        }

        if (journal)
        {
            Window(75, 104, 850, 414);
            Text(100, 125, L"살아온 방식이 다음 생명을 만듭니다", 25, Gold);
            Text(100, 169,
                 L"이번 삶 · 나눔 " + std::to_wstring(game.life.gifts) + L"  /  위협 제거 " +
                     std::to_wstring(game.life.kills) + L"  /  여행 " +
                     std::to_wstring(static_cast<int>(game.life.distance / 32)) + L"걸음",
                 18);
            Text(100, 202,
                 L"마음의 기록 · 희망 " + std::to_wstring(game.life.hope) + L"  /  두려움 " +
                     std::to_wstring(game.life.fear) + L"  /  분노 " + std::to_wstring(game.life.anger),
                 18);
            Text(100, 250, L"세계에 남은 최근의 삶", 19, Gold);
            int row = 0;

            for (auto it = game.memories.rbegin(); it != game.memories.rend() && row < 5; ++it, ++row)
            {
                const auto& memory = it->second;
                Text(100, 285 + row * 30.0f,
                     L"제" + std::to_wstring(memory.life.id) + L"의 삶 → " + game.NatureName(memory.nature) +
                         L"  ·  " + game.EmotionName(memory.emotion) + L"  ·  신뢰 " +
                         std::to_wstring(memory.bond),
                     17);
            }

            if (game.memories.empty())
            {
                Text(100, 292, L"아직 남겨진 생명이 없습니다. 당신은 어떤 삶을 살게 될까요?", 17);
            }

            Text(100, 478, L"Tab / Esc 닫기 · 창을 닫으면 게임 재개", 15, Gold);
        }

        if (census && !game.Dead())
        {
            Window(54, 145, 892, 470);
            Text(76, 159, game.society.Summary(), 20, Gold);
            Text(76, 195,
                 L"7개 마을 · 녹색 사냥꾼 / 붉은색 약탈자 / 금색 상인 / 청색 구도자 · 편지 표식: 전령·이사",
                 15);
            Lines(76, 224, game.society.Ledger(censusPage), 16);
            if (!game.society.recentEvents.empty())
            {
                Text(76, 457, game.society.recentEvents.front(), 16, Gold);
            }
            Text(76, 495,
                 L"현재 페이지 " + std::to_wstring(censusPage % game.society.PageCount() + 1) + L"/" +
                     std::to_wstring(game.society.PageCount()) + L" · [ / ] 이전·다음",
                 16);
            Text(76, 532, L"창을 열어 둔 동안 주민 행동과 전투가 일시정지됩니다.", 16);
            Text(76, 570, L"V / Esc 닫기 · 주민은 즉시 부활합니다 · 부활 직후 3초 보호", 16, Gold);
        }

        if (objectives && !game.Dead())
        {
            Window(54, 170, 892, 440);
            Lines(76, 185, game.chapter.Journal(), 15);
            Text(76, 580, L"Q / Esc 닫기 · 창을 닫으면 게임 재개", 15, Gold);
        }
        if (atlas && !game.Dead())
        {
            WorldMap::Render(game, targetTown);
        }
        if (game.Dead())
        {
            Panel(-140, -10, 1280, 720, {.045f, .025f, .12f, .72f});
            Window(150, 192, 700, 298);
            Text(190, 223, L"한 생명이 끝나고, 다른 생명이 시작됩니다", 27, Gold);
            const auto* memory = game.MemoryAt(game.life.id);

            if (memory)
            {
                Text(190, 282, L"당신의 삶은 “" + game.NatureName(memory->nature) + L"”에게 전승되었습니다.",
                     20);
                Text(190, 321,
                     L"남겨진 마음: " + game.EmotionName(memory->emotion) + L" · 이 생명은 세계에 남습니다.",
                     18);
            }

            Text(190, 373, L"R 별빛을 이어받아 다시 깨어나기", 21, Gold);
            Text(190, 419,
                 game.StorageHealthy() ? L"성장·무기 강화·인연·되살린 별빛 분수는 다음 삶에도 이어집니다."
                                       : L"기록 저장 실패 · 저장 위치를 확인한 뒤 R로 재시도하세요.",
                 16);
        }
    }
} // namespace

bool WorldScene::Initialize(bool benchmark, bool stress)
{
    ClosePanels();
    wantClose = false;
    playing = false;
    titleActive = !benchmark;
    if (!AshenRenderer::Initialize())
    {
        return false;
    }
    ready = true;
    stressRun = stress;
    if (benchmark)
    {
        game.headless = !stress;
        playing = game.Initialize(20261110);
        if (RenderProfiler::Environment("ASHEN_BENCHMARK_WORKERS") != "1")
        {
            game.farSimulation.reset();
        }
        return playing;
    }
    TitleScreen::Initialize();
    TitleScreen::Open(Ashen::Game::HasSavedGame());
    return true;
}

void WorldScene::Shutdown()
{
    InventoryInterface::Close(game);
    WorldMap::Shutdown();
    game.Shutdown();
    TitleScreen::Shutdown();
    AshenRenderer::Shutdown();
    playing = false;
    ready = false;
}

void WorldScene::Render()
{
    if (!ready)
    {
        return;
    }

    if (titleActive)
    {
        TitleScreen::Render();
        return;
    }
    AshenRenderer::World(game);
    Interface();
    InventoryInterface::Render(game);
    if (game.Paused() && !game.Dead())
    {
        AshenRenderer::Window(338, 8, 324, 34);
        AshenRenderer::CenteredText(338, 16, 324, L"일시정지 · 창을 닫으면 재개", 14, MagicalTheme::Paper);
    }
    AshenRenderer::EndFrame();
}

void WorldScene::Update(float seconds)
{
    if (ready && titleActive)
    {
        TitleScreen::Update(seconds);
        const auto action = TitleScreen::TakeAction();
        if (action == TitleScreen::Action::Exit)
        {
            wantClose = true;
        }
        else if (action == TitleScreen::Action::Continue || action == TitleScreen::Action::NewGame)
        {
            ClosePanels();
            game.headless = false;
            const bool initialized = game.Initialize(0, action == TitleScreen::Action::NewGame);
            if (initialized && game.StorageHealthy())
            {
                playing = true;
                titleActive = false;
                game.ClearInput();
            }
            else
            {
                game.Shutdown();
                TitleScreen::Open(Ashen::Game::HasSavedGame());
                TitleScreen::Error(L"게임 기록을 열거나 저장하지 못했습니다.");
            }
        }
        return;
    }
    if (ready && playing)
    {
        InventoryInterface::Update(game);
        if (game.requestedMap >= 0 && !game.Dead())
        {
            const int selected = game.requestedMap;
            InventoryInterface::Close(game);
            journal = census = objectives = false;
            atlas = true;
            targetTown = selected;
            WorldMap::FocusPlayer(game);
            game.requestedMap = -1;
            game.ClearInput();
        }
        game.inputBlocked = journal || census || objectives || atlas || InventoryInterface::IsOpen();
        SyncUiPause();
        game.Update(seconds);
        InventoryInterface::Update(game);
        if (!atlas || game.Dead())
        {
            WorldMap::CancelDrag();
        }
        if (game.Dead())
        {
            journal = census = objectives = atlas = false;
            game.inputBlocked = false;
        }
        SyncUiPause();
    }
}

void WorldScene::Resize(int width, int height)
{
    AshenRenderer::Resize(width, height);
}

void WorldScene::ClearInput()
{
    TitleScreen::ClearInput();
    InventoryInterface::CancelPointer();
    WorldMap::CancelDrag();
    game.ClearInput();
}

void WorldScene::Arrow(SpecialKey key, bool down)
{
    if (ready && titleActive)
    {
        TitleScreen::Arrow(key, down);
        return;
    }

    if (!ready)
    {
        return;
    }

    if (down)
    {
        auto& fx = PostProcessing::Options();

        switch (key)
        {
        case SpecialKey::F12:
            game.GrantDebugGold();
            return;
        case SpecialKey::F1:
            fx.enabled = !fx.enabled;
            game.Notify(fx.enabled ? L"후처리 켜짐 · Bloom/비넷/블러는 개별 설정을 따릅니다."
                                   : L"연출 효과 꺼짐 · HDR 톤 매핑은 유지합니다.");
            return;
        case SpecialKey::F2:
            fx.bloom = !fx.bloom;
            game.Notify(fx.bloom ? L"Bloom 켜짐" : L"Bloom 꺼짐 · 광원의 중심부만 남습니다.");
            return;
        case SpecialKey::F3:
            fx.vignette = !fx.vignette;
            game.Notify(fx.vignette ? L"비넷 켜짐" : L"비넷 꺼짐");
            return;
        case SpecialKey::F4:
            fx.edgeBlur = !fx.edgeBlur;
            game.Notify(fx.edgeBlur ? L"가장자리 블러 켜짐" : L"가장자리 블러 꺼짐");
            return;
        case SpecialKey::F5:
        case SpecialKey::F6:
            fx.exposure =
                (std::max)(.25f, (std::min)(4.0f, fx.exposure + (key == SpecialKey::F5 ? -.05f : .05f)));
            game.Notify(L"HDR 노출 " + std::to_wstring(static_cast<int>(fx.exposure * 100 + .5f)) + L"%");
            return;
        case SpecialKey::F7:
            PostProcessing::Reset();
            game.Notify(L"선명한 기본값 복원 · HDR/Bloom/비넷 켜짐 · 가장자리 블러 꺼짐");
            return;
        case SpecialKey::F10:
            AssetCatalog::ExportBlender();
            game.Notify(L"Blender 자산 내보내기를 요청했습니다. 완료 후 자동 반영됩니다.");
            return;
        case SpecialKey::F9:
            AssetCatalog::Reload();
            game.Notify(AssetCatalog::Status());
            return;
        case SpecialKey::F8:
            game.Notify(game.Save() ? L"삶과 세계의 기록을 저장했습니다."
                                    : L"저장 실패 · 저장 폴더를 확인하세요.");
            return;
        }
    }

    if (InventoryInterface::Arrow(key, down))
    {
        return;
    }
    if (key >= SpecialKey::Left && key <= SpecialKey::Down)
    {
        game.arrows[static_cast<unsigned>(key) - static_cast<unsigned>(SpecialKey::Left)] =
            down && !journal && !census && !objectives && !atlas && game.dialogue.empty();
    }
}

void WorldScene::Key(unsigned char key, bool down)
{
    if (ready && titleActive)
    {
        TitleScreen::Key(key, down);
        return;
    }

    if (!ready)
    {
        return;
    }

    PauseSync sync;
    if (InventoryInterface::Key(game, key, down))
    {
        return;
    }
    if (key == 'a' || key == 'A')
    {
        game.showAttackRange = down && !game.Dead() && !game.Paused() && !game.inputBlocked && !journal &&
                               !census && !objectives && !atlas && game.dialogue.empty();
        return;
    }
    if (key == 'c' || key == 'C')
    {
        game.sprint = down && !game.inputBlocked && !journal && !census && !objectives && !atlas &&
                      game.dialogue.empty();
        return;
    }
    if (key == ' ')
    {
        game.attack = down && !journal && !census && !objectives && !atlas && game.dialogue.empty();
        return;
    }

    if (!down)
    {
        return;
    }

    if ((key == 'i' || key == 'I' || key == 'u' || key == 'U') && !game.Dead())
    {
        journal = census = objectives = atlas = false;
        if (key == 'u' || key == 'U')
        {
            InventoryInterface::OpenStatus(game);
        }
        else
        {
            InventoryInterface::OpenInventory(game);
        }
        return;
    }
    if ((key == 'q' || key == 'Q' || key == 'm' || key == 'M') && !game.Dead() && game.dialogue.empty())
    {
        const bool quest = key == 'q' || key == 'Q';
        const bool open = quest ? !objectives : !atlas;
        journal = census = objectives = atlas = false;
        if (quest)
        {
            objectives = open;
        }
        else
        {
            atlas = open;
            if (open)
            {
                WorldMap::FocusPlayer(game);
            }
        }
        WorldMap::CancelDrag();
        game.inputBlocked = open;
        game.ClearInput();
        return;
    }
    if (atlas && (key == 'f' || key == 'F' || key == 'g' || key == 'G'))
    {
        if (key == 'f' || key == 'F')
        {
            WorldMap::FocusPlayer(game);
        }
        else
        {
            WorldMap::Overview();
        }
        return;
    }
    if (atlas && key >= '0' && key <= '9')
    {
        const int town = static_cast<int>(key - '1');
        if (town < 0)
        {
            targetTown = -1;
        }
        else if (game.waypoints.Active(static_cast<unsigned>(town)))
        {
            targetTown = town;
            WorldMap::Focus(Ashen::Waypoints::Position(static_cast<unsigned>(town)));
        }
        else
        {
            targetTown = -1;
            game.Notify(L"아직 발견하지 못한 포탈입니다. 현장에서 E로 활성화하세요.");
        }
        return;
    }
    if (atlas && key == '\r')
    {
        if (targetTown >= 0 && game.TravelToWaypoint(static_cast<unsigned>(targetTown)))
        {
            atlas = false;
            game.inputBlocked = false;
        }
        return;
    }
    if (key == '\t' && !game.Dead() && game.dialogue.empty() && !census)
    {
        objectives = atlas = false;
        journal = !journal;
        game.ClearInput();
        return;
    }

    if (key == 27)
    {
        if (!journal && !census && !objectives && !atlas && game.dialogue.empty())
        {
            EnterTitle();
            return;
        }
        journal = census = objectives = atlas = false;
        game.inputBlocked = false;

        if (!game.dialogue.empty())
        {
            game.Interact();
        }

        game.ClearInput();
        return;
    }

    if ((key == 'v' || key == 'V') && !game.Dead() && game.dialogue.empty())
    {
        objectives = atlas = false;
        census = !census;
        journal = objectives = atlas = false;
        game.inputBlocked = census;
        game.ClearInput();
        return;
    }
    if (census && (key == '[' || key == ']'))
    {
        const unsigned pages = game.society.PageCount();
        censusPage = (censusPage + (key == ']' ? 1 : pages - 1)) % pages;
        return;
    }
    if (journal || census || objectives || atlas)
    {
        return;
    }
    if (key == 'p' || key == 'P')
    {
        game.TogglePK();
    }
    if (key == 'e' || key == 'E')
    {
        game.Interact();
    }

    if ((key == 'h' || key == 'H') && game.dialogue.empty())
    {
        game.UseItem(Ashen::ItemId::HealingPotion);
        return;
    }
    if (key == 'g' || key == 'G')
    {
        game.Give();
    }

    if (key == 'r' || key == 'R')
    {
        game.ContinueLife();
    }

    if (key >= '1' && key <= '3')
    {
        game.ChooseEmotion(static_cast<Ashen::Emotion>(key - '1'));
    }
}

void WorldScene::Pointer(float x, float y)
{
    PauseSync sync;
    if (!ready || !atlas || game.Dead() || InventoryInterface::IsOpen())
    {
        return;
    }
    const int town = WorldMap::Hit(game, x, y);
    if (town >= 0)
    {
        targetTown = town;
    }
    else if (WorldMap::TravelButton(x, y) && targetTown >= 0 &&
             game.TravelToWaypoint(static_cast<unsigned>(targetTown)))
    {
        atlas = false;
        game.inputBlocked = false;
    }
}

void WorldScene::PointerButton(float x, float y, bool down, bool valid)
{
    PauseSync sync;
    if (ready && titleActive)
    {
        TitleScreen::PointerButton(x, y, down, valid);
        return;
    }
    if (ready && InventoryInterface::IsOpen())
    {
        InventoryInterface::PointerButton(game, x, y, down, valid);
        return;
    }
    if (!ready || !atlas || game.Dead() || InventoryInterface::IsOpen())
    {
        WorldMap::CancelDrag();
        return;
    }
    if (!valid)
    {
        if (!down)
        {
            WorldMap::CancelDrag();
        }
        return;
    }
    if (down)
    {
        if (!WorldMap::BeginDrag(x, y))
        {
            Pointer(x, y);
        }
    }
    else if (WorldMap::EndDrag(x, y))
    {
        Pointer(x, y);
    }
}

void WorldScene::PointerMove(float x, float y, bool valid)
{
    if (ready && titleActive)
    {
        TitleScreen::PointerMove(x, y, valid);
        return;
    }
    if (ready && InventoryInterface::IsOpen())
    {
        InventoryInterface::PointerMove(game, x, y, valid);
        return;
    }
    if (valid && ready && atlas && !game.Dead())
    {
        WorldMap::Drag(x, y);
    }
}

void WorldScene::Scroll(float x, float y, double steps)
{
    if (ready && InventoryInterface::IsOpen())
    {
        InventoryInterface::Scroll(game, x, y, steps);
        return;
    }
    if (ready && atlas && !game.Dead())
    {
        WorldMap::Zoom(x, y, steps);
    }
}

void WorldScene::BenchmarkStep(unsigned frame)
{
    game.health = game.MaxHealth();
    game.ClearInput();
    game.arrows[frame / 180 % 4] = !stressRun;
    game.Update(1.f / 60.f);
    if (stressRun)
    {
        game.BenchmarkTraverse(frame);
    }
}

WorldScene::InputState WorldScene::InspectInput()
{
    return {{{game.arrows[0], game.arrows[1], game.arrows[2], game.arrows[3]}},
            game.attack,
            game.sprint,
            InventoryInterface::IsOpen(),
            game.showAttackRange};
}

double WorldScene::SimulationTime()
{
    return game.society.simulationSeconds;
}

bool WorldScene::WantsClose()
{
    return wantClose;
}
