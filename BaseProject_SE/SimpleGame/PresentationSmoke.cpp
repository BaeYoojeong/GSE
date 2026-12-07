#include "PresentationSmoke.h"
#include "OpeningCinematic.h"
#include "Dependencies/glew.h"
#define GLFW_INCLUDE_NONE
#include "Dependencies/GLFW/upstream/include/GLFW/glfw3.h"
#include "DarkAgeGame.h"
#include "GameAudio.h"
#include "RenderProfiler.h"
#include "WorldScene.h"
#include "ThirdParty/json.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <vector>

namespace PresentationSmoke
{
    int Run(GLFWwindow* window, const std::filesystem::path& output)
    {
        using Json = nlohmann::json;
        Json report = {{"schema", "gemdoka_presentation_smoke_1"},
                       {"checks", Json::array()},
                       {"passed", false},
                       {"isolated_profile", true},
                       {"images", Json::array()}};
        std::vector<RenderProfiler::Diagnostic> events;
        RenderProfiler::BeginCapture(events);

        struct EndCapture
        {
            ~EndCapture()
            {
                RenderProfiler::EndCapture();
            }
        } capture;

        auto require = [&](bool passed, const char* name)
        {
            report["checks"].push_back({{"name", name}, {"passed", passed}});
            if (!passed)
            {
                throw std::runtime_error(name);
            }
        };
        auto event = [&](const char* category, const char* part)
        {
            return std::any_of(
                events.begin(), events.end(), [&](const auto& value)
                { return value.category == category && value.detail.find(part) != std::string::npos; });
        };
        auto draw = [&]
        {
            RenderProfiler::BeginFrame();
            WorldScene::Render();
            glfwSwapBuffers(window);
            RenderProfiler::EndFrame();
        };
        auto pump = [&](unsigned frames)
        {
            for (unsigned i = 0; i < frames; ++i)
            {
                glfwPollEvents();
                // Test the normal foreground audio path without exposing a desktop window.
                GameAudio::SetFocused(true);
                WorldScene::Update(1.f / 60);
                draw();
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
        };
        auto key = [](unsigned char value)
        {
            WorldScene::Key(value, true);
            WorldScene::Key(value, false);
        };
        auto image = [&](const char* filename)
        {
            RenderProfiler::BeginFrame();
            WorldScene::Render();
            int width = 0, height = 0;
            glfwGetFramebufferSize(window, &width, &height);
            std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 3);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadBuffer(GL_BACK);
            glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
            std::ofstream file(output / filename, std::ios::binary);
            file << "P6\n" << width << ' ' << height << "\n255\n";
            for (int row = height - 1; row >= 0; --row)
            {
                file.write(
                    reinterpret_cast<const char*>(pixels.data() + static_cast<std::size_t>(row) * width * 3),
                    width * 3);
            }
            file.close();
            glfwSwapBuffers(window);
            RenderProfiler::EndFrame();
            require(file.good() && glGetError() == GL_NO_ERROR,
                    "presentation_frame_readback_has_no_graphics_error");
            report["images"].push_back(filename);
        };
        try
        {
            require(!Ashen::Game::HasSavedGame(), "fresh_presentation_profile_starts_without_a_save");
            const auto titleTime = WorldScene::SimulationTime();
            require(OpeningCinematic::Active(), "normal_startup_enters_the_opening_before_the_title");
            pump(45);
            require(OpeningCinematic::Inspect().videoReady && OpeningCinematic::Inspect().uploadedFrames > 0,
                    "the_opening_uploads_actual_decoded_movie_frames");
            image("00-opening.ppm");
            require(WorldScene::SimulationTime() == titleTime && !Ashen::Game::HasSavedGame(),
                    "the_opening_does_not_initialize_or_advance_a_player_world");
            WorldScene::Key(' ', true);
            WorldScene::Key(' ', true);
            pump(3);
            require(!OpeningCinematic::Active() && !Ashen::Game::HasSavedGame(),
                    "skipping_and_holding_space_cannot_also_start_a_new_game");
            WorldScene::Key(' ', false);
            require(OpeningCinematic::Start(), "opening_can_be_replayed_in_the_isolated_ui_check");
            WorldScene::PointerMove(900, 40, true);
            WorldScene::PointerButton(900, 40, true, true);
            WorldScene::PointerButton(900, 40, false, true);
            pump(3);
            require(!OpeningCinematic::Active() && !Ashen::Game::HasSavedGame(),
                    "the_visible_skip_button_reaches_the_title_without_clicking_its_menu");
            require(OpeningCinematic::Start(), "natural_completion_fixture_starts_the_real_movie");
            for (unsigned wait = 0; wait < 1600 && OpeningCinematic::Active(); ++wait)
            {
                pump(1);
            }
            report["opening_natural_elapsed"] = OpeningCinematic::Inspect().elapsed;
            report["opening_uploaded_frames"] = OpeningCinematic::Inspect().uploadedFrames;
            require(!OpeningCinematic::Active() && OpeningCinematic::Inspect().uploadedFrames > 100 &&
                        OpeningCinematic::Inspect().elapsed == 22 &&
                        event("opening_finished", "natural_end_to_title") &&
                        WorldScene::SimulationTime() == titleTime && !Ashen::Game::HasSavedGame(),
                    "the_complete_movie_returns_to_title_without_starting_or_advancing_the_world");
            require(!event("opening_unavailable", ""), "the_real_opening_never_uses_a_missing_movie_or_decoder_fallback");
            pump(100);
            require(WorldScene::SimulationTime() == titleTime, "title_does_not_advance_world_simulation");
            image("01-title.ppm");
            require(event("audio_ready", "XAudio2"), "audio_device_initializes_during_real_title_startup");
            require(event("audio_music", "Music/title.wav"), "title_music_starts_on_the_audio_device");
            key('\r');
            pump(20);
            require(Ashen::Game::HasSavedGame() && WorldScene::SimulationTime() > titleTime,
                    "new_game_from_title_creates_a_profile_and_starts_the_world");
            image("02-world.ppm");
            key('i');
            pump(4);
            require(WorldScene::InspectInput().itemPanel, "inventory_opens_from_the_real_world_adapter");
            const auto inventoryTime = WorldScene::SimulationTime();
            pump(8);
            require(WorldScene::SimulationTime() == inventoryTime, "open_inventory_freezes_world_time");
            image("03-inventory.ppm");
            key('i');
            pump(5);
            require(!WorldScene::InspectInput().itemPanel && WorldScene::SimulationTime() > inventoryTime,
                    "closing_inventory_resumes_the_world");
            key('u');
            pump(5);
            require(WorldScene::InspectInput().itemPanel, "character_status_and_wardrobe_open");
            image("04-character.ppm");
            key('u');
            key('m');
            pump(4);
            const auto mapTime = WorldScene::SimulationTime();
            pump(8);
            require(WorldScene::SimulationTime() == mapTime && !WorldScene::InspectInput().itemPanel,
                    "world_map_opens_and_pauses_the_simulation");
            image("05-map.ppm");
            key('m');
            pump(5);
            const auto volume = GameAudio::Status();
            WorldScene::Arrow(WorldScene::SpecialKey::F11, true);
            WorldScene::Arrow(WorldScene::SpecialKey::F11, false);
            require(GameAudio::Status() != volume, "global_audio_mute_is_wired_to_f11");
            WorldScene::Arrow(WorldScene::SpecialKey::F11, true);
            WorldScene::Arrow(WorldScene::SpecialKey::F11, false);
            require(GameAudio::Status() == volume, "unmuting_restores_the_previous_audio_settings");
            key('-');
            key('=');
            key(',');
            key('.');
            require(GameAudio::Status() == volume,
                    "independent_music_and_effect_volume_keys_restore_exactly");
            pump(70);
            require(event("audio_music", "Music/town.wav"),
                    "entering_the_starting_town_switches_background_music");
            require(event("audio_cue", "confirm.wav") && event("audio_cue", "open.wav") &&
                        event("audio_cue", "close.wav"),
                    "confirmation_and_menu_cues_are_submitted_to_real_source_voices");
            require(!event("audio_asset_failed", "") && !event("audio_voice_failed", "") &&
                        !event("audio_worker_failed", "") && !event("audio_device_reset", ""),
                    "presentation_audio_has_no_asset_voice_or_device_errors");
            WorldScene::Arrow(WorldScene::SpecialKey::F8, true);
            WorldScene::Arrow(WorldScene::SpecialKey::F8, false);
            key(27);
            pump(5);
            require(!OpeningCinematic::Active(), "returning_from_the_world_does_not_replay_the_opening");
            const auto savedTime = WorldScene::SimulationTime();
            pump(8);
            require(WorldScene::SimulationTime() == savedTime && Ashen::Game::HasSavedGame(),
                    "escape_saves_and_returns_to_a_stationary_title");
            image("06-continue-title.ppm");
            key('\r');
            pump(12);
            require(WorldScene::SimulationTime() > savedTime,
                    "continue_reloads_the_saved_world_and_resumes_play");
            key(27);
            pump(4);
            key(27);
            key('\r');
            pump(2);
            require(WorldScene::WantsClose(), "title_exit_requests_a_clean_shutdown");
            report["passed"] = true;
        }
        catch (const std::exception& error)
        {
            report["error"] = error.what();
        }
        report["audio_cues_started"] = std::count_if(events.begin(), events.end(), [](const auto& value)
                                                     { return value.category == "audio_cue"; });
        std::ofstream reportFile(output / L"presentation_smoke.json");
        reportFile << report.dump(2);
        std::cout << "[PresentationSmoke] " << report.dump() << '\n';
        return report["passed"].get<bool>() ? 0 : 1;
    }
} // namespace PresentationSmoke
