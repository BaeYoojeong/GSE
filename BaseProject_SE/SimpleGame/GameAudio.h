#pragma once
#include <string>

namespace GameAudio
{
    enum class Music : int
    {
        Silent = -1,
        Title,
        Field,
        Town,
        StarLion,
        RoseQueen,
        TideSerpent,
        ForestStag,
        SanctuaryGuardian,
        AmethystGolem,
        MeadowGryphon,
        FrostMoth,
        LunarTurtle,
        SunScorpion,
        WindOwl,
        DawnDragon,
        Count
    };

    enum class Cue : unsigned
    {
        Click,
        Confirm,
        Open,
        Close,
        Purchase,
        Error,
        Victory,
        Defeat,
        Count
    };

    // Public calls run on the game thread. Device work and WAV loading run on the audio worker.
    void Initialize();
    void Shutdown();
    void Tick();
    void Select(Music music, bool duck = false);
    Music BossMusic(unsigned town);
    void Play(Cue cue);
    void SetFocused(bool focused);
    void ToggleMute();
    void AdjustMusic(int steps);
    void AdjustEffects(int steps);
    std::wstring Status();
} // namespace GameAudio
