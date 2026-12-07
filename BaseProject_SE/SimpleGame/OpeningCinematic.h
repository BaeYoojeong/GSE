#pragma once
#include <cstdint>

namespace OpeningCinematic
{
    struct State
    {
        bool active = false, videoReady = false;
        float elapsed = 0;
        std::uint64_t uploadedFrames = 0;
    };

    bool Start();
    void Shutdown();
    void Update(float seconds);
    void Render();
    bool Active();
    float RevealOpacity();
    bool Key(unsigned char key, bool down);
    bool PointerButton(float x, float y, bool down, bool valid);
    void PointerMove(float x, float y, bool valid);
    void ClearInput();
    State Inspect();
} // namespace OpeningCinematic
