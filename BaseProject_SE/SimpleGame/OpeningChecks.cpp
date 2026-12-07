#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "AcceptanceChecks.h"
#include "OpeningTimeline.h"
#include "CinematicMovie.h"
#include <chrono>
#include <fstream>
#include <limits>
#include <iostream>

namespace Ashen
{
    void AcceptanceChecks::Opening(const std::filesystem::path& directory,
                                   const std::function<void(bool, const char*)>& require)
    {
        using OpeningCinematic::Timeline;
        Timeline timeline;
        timeline.Start();
        timeline.Advance(-1);
        timeline.Advance(std::numeric_limits<float>::quiet_NaN());
        require(timeline.Active() && timeline.Elapsed() == 0, "opening_ignores_invalid_frame_time");
        timeline.Advance(100);
        require(timeline.Elapsed() <= .1f, "opening_caps_resume_time_instead_of_skipping_the_movie");
        timeline.Start();
        for (unsigned frame = 0; frame < 1321; ++frame)
        {
            timeline.Advance(1.f / 60);
        }
        require(!timeline.Active() && timeline.Progress() == 1,
                "opening_finishes_naturally_after_its_finite_timeline");
        for (unsigned char key : {static_cast<unsigned char>(27), static_cast<unsigned char>(' '),
                                  static_cast<unsigned char>('\r')})
        {
            timeline.Start();
            require(timeline.Key(key, true) && !timeline.Active(), "opening_supports_keyboard_skip");
            require(timeline.Key(key, true) && timeline.Key(key, false) && !timeline.Key(key, true),
                    "opening_consumes_skip_key_repeats_and_release_before_title_input");
        }
        timeline.Start();
        timeline.PointerButton(900, 40, true, true);
        timeline.PointerButton(200, 300, false, true);
        require(timeline.Active(), "opening_skip_requires_release_inside_the_button");
        timeline.PointerButton(900, 40, true, true);
        timeline.ClearInput();
        timeline.PointerButton(900, 40, false, true);
        require(timeline.Active(), "losing_focus_cancels_the_pending_opening_skip_click");
        timeline.PointerButton(900, 40, true, false);
        timeline.PointerButton(900, 40, false, false);
        require(timeline.Active(), "letterbox_or_invalid_pointer_positions_cannot_skip_the_opening");
        timeline.PointerButton(900, 40, true, true);
        timeline.PointerButton(900, 40, false, true);
        require(!timeline.Active(), "opening_skip_button_finishes_on_a_complete_valid_click");

        wchar_t executable[32768] = {};
        require(GetModuleFileNameW(nullptr, executable, 32768) != 0,
                "opening_can_locate_its_deployed_assets");
        const auto path = std::filesystem::path(executable).parent_path() / L"Assets/Cinematics/Opening.mp4";
        require(std::filesystem::is_regular_file(path) && std::filesystem::file_size(path) < 32 * 1024 * 1024,
                "the_real_opening_movie_is_deployed_and_has_a_bounded_asset_size");
        CinematicMovie movie(path);
        CinematicMovie::Frame image;
        const bool decoded = movie.WaitForFrame(image, 5000);
        if (!decoded) std::cerr << "[OpeningCheck] " << movie.Inspect().error << " ready=" << movie.Inspect().ready << '\n';
        require(decoded, "media_foundation_decodes_the_real_opening_movie");
        const auto information = movie.Inspect();
        require(information.width == 960 && information.height == 540 && information.duration > 21.8 &&
                    information.duration < 22.3 && !information.failed,
                "opening_movie_has_the_authored_dimensions_and_duration");
        require(image.rgba.size() == static_cast<std::size_t>(960 * 540 * 4),
                "video_frames_use_a_bounded_rgba_buffer");
        auto writeFrame = [&](const char* name)
        {
            std::ofstream file(directory / name, std::ios::binary);
            file << "P6\n" << image.width << ' ' << image.height << "\n255\n";
            for (std::size_t pixel = 0; pixel < image.rgba.size(); pixel += 4)
            {
                file.write(reinterpret_cast<const char*>(image.rgba.data() + pixel), 3);
            }
        };
        writeFrame("opening-decoded-first.ppm");
        movie.Request(8);
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(8);
        while (image.seconds < 7.95 && std::chrono::steady_clock::now() < deadline)
        {
            if (!movie.WaitForFrame(image, 1000))
            {
                break;
            }
        }
        require(image.seconds >= 7.95 && image.seconds <= 8.1,
                "asynchronous_video_decode_tracks_requested_playback_time");
        writeFrame("opening-decoded-market.ppm");
        movie.Request(23);
        const auto endDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (!movie.Inspect().finished && std::chrono::steady_clock::now() < endDeadline)
        {
            movie.WaitForFrame(image, 1000);
        }
        const auto ended = movie.Inspect();
        require(ended.finished && ended.eof && !ended.failed && ended.frames >= 500 && ended.frames <= 530,
                "the_complete_movie_decodes_to_eof_without_an_unbounded_queue_or_codec_failure");
        CinematicMovie missing(directory / L"nonexistent-opening.mp4");
        CinematicMovie::Frame absent;
        require(!missing.WaitForFrame(absent, 5000) && missing.Inspect().failed,
                "missing_video_reports_failure_without_requiring_a_window_or_hanging");
    }
} // namespace Ashen
