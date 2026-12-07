#pragma once
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

class CinematicMovie
{
  public:
    struct Frame
    {
        unsigned width = 0, height = 0;
        double seconds = 0;
        std::vector<unsigned char> rgba;
    };

    struct Status
    {
        bool ready = false, failed = false, finished = false, eof = false;
        unsigned width = 0, height = 0;
        std::uint64_t frames = 0;
        double duration = 0;
        std::string error;
    };

    explicit CinematicMovie(const std::filesystem::path& movie);
    ~CinematicMovie();
    CinematicMovie(const CinematicMovie&) = delete;
    CinematicMovie& operator=(const CinematicMovie&) = delete;
    void Request(double seconds);
    void Stop();
    bool TakeFrame(Frame& frame);
    bool WaitForFrame(Frame& frame, unsigned milliseconds);
    Status Inspect() const;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
