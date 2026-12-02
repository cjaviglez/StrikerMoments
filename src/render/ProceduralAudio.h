#pragma once

#include "raylib.h"

namespace soccer {

// Generates crisp procedural retro-arcade sound effects directly in memory
// (zero external .wav asset dependencies). Supports live master volume (0.0 - 1.0)
// and mute toggle, and safely degrades to no-op if audio hardware is unavailable.
class ProceduralAudio {
public:
    void init(bool enableAudio);
    void shutdown();

    void setVolume(float volume); // [0.0f, 1.0f]
    float getVolume() const { return volume_; }

    void setMuted(bool muted);
    bool isMuted() const { return muted_; }
    float getEffectiveVolume() const { return muted_ ? 0.0f : volume_; }

    void playKick();
    void playGoalCheer();
    void playPostClang();
    void playSaveThud();
    void playWhistle();
    void playClick();

private:
    bool ready_ = false;
    float volume_ = 0.80f;
    bool muted_ = false;

    Sound kick_{};
    Sound cheer_{};
    Sound clang_{};
    Sound save_{};
    Sound whistle_{};
    Sound click_{};

    void applyVolume();
    static Sound synthTone(float durationSec, float freqStart, float freqEnd, float noiseMix, float gain);
};

} // namespace soccer
