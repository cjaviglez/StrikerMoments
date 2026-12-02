#pragma once

#include "raylib.h"

namespace soccer {

// Generates crisp procedural retro-arcade sound effects directly in memory
// (zero external .wav asset dependencies). Safely degrades to no-op if audio
// hardware is unavailable (e.g., headless environments).
class ProceduralAudio {
public:
    void init(bool enableAudio);
    void shutdown();

    void playKick();
    void playGoalCheer();
    void playPostClang();
    void playSaveThud();
    void playWhistle();
    void playClick();

private:
    bool ready_ = false;
    Sound kick_{};
    Sound cheer_{};
    Sound clang_{};
    Sound save_{};
    Sound whistle_{};
    Sound click_{};

    static Sound synthTone(float durationSec, float freqStart, float freqEnd, float noiseMix, float gain);
};

} // namespace soccer
