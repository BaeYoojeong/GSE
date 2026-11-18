#include "AcceptanceChecks.h"
#include "TitleScreen.h"
#include "RegionDatabase.h"
#include <map>

namespace Ashen
{
    void AcceptanceChecks::TitleFlow(const std::filesystem::path& directory,
                                     const std::function<void(bool, const char*)>& require)
    {
        // No window, renderer or normal profile is opened by these checks.
        TitleScreen::Open(false);
        TitleScreen::Key('\r', true);
        require(TitleScreen::TakeAction() == TitleScreen::Action::NewGame,
                "title_without_save_starts_on_new_game");
        TitleScreen::Arrow(WorldScene::SpecialKey::Up, true);
        TitleScreen::Key('\r', true);
        require(TitleScreen::TakeAction() == TitleScreen::Action::Exit,
                "disabled_continue_is_skipped_by_keyboard");
        TitleScreen::Open(true);
        TitleScreen::Key(' ', true);
        require(TitleScreen::TakeAction() == TitleScreen::Action::Continue,
                "title_with_save_defaults_to_continue");
        TitleScreen::PointerButton(100, 500, true, true);
        TitleScreen::PointerButton(800, 200, false, true);
        require(TitleScreen::TakeAction() == TitleScreen::Action::None,
                "title_requires_press_and_release_on_same_button");
        TitleScreen::PointerButton(100, 500, true, true);
        TitleScreen::ClearInput();
        TitleScreen::PointerButton(100, 500, false, true);
        require(TitleScreen::TakeAction() == TitleScreen::Action::None,
                "focus_loss_cancels_pending_title_click");

        RegionDatabase active;
        const auto path = directory / L"title-reset.sqlite3";
        const auto backupPath = directory / L"title-before-new.sqlite3";
        const std::map<ChunkKey, Region> regions = {{{2, -3}, {}}};
        require(active.Open(path.wstring()) && active.Commit("previous-core", regions, 0),
                "title_reset_fixture_is_isolated_in_self_test_directory");
        require(RegionDatabase::ContainsCore(path.wstring()), "continue_detects_an_actual_saved_core");
        require(active.Backup(backupPath.wstring()) && active.Reset(),
                "new_game_can_backup_then_atomically_reset_core_and_regions");
        std::string text;
        bool found = true;
        require(active.ReadCore(text, found) && !found && active.StoredRegions() == 0,
                "new_game_removes_previous_world_core_and_region_state");
        require(!RegionDatabase::ContainsCore(path.wstring()), "empty_database_does_not_enable_continue");
        RegionDatabase backup;
        require(backup.Open(backupPath.wstring()) && backup.ReadCore(text, found) && found &&
                    text == "previous-core" && backup.StoredRegions() == 1,
                "new_game_backup_retains_old_core_and_regions_including_wal");
        TitleScreen::Open(false);
    }
} // namespace Ashen
