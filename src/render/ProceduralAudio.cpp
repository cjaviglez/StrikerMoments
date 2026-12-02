#include "render/ProceduralAudio.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace soccer {

Sound ProceduralAudio::synthTone(float durationSec, float freqStart, float freqEnd, float noiseMix, float gain) {
    const int sampleRate = 22050;
    const int frameCount = static_cast<int>(sampleRate * durationSec);
    std::vector<int16_t> samples(frameCount, 0);

    float phase = 0.0f;
    uint32_t lcg = 1337u;
    for (int i = 0; i < frameCount; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(frameCount);
        float env = std::sin(std::min(1.0f, t * 18.0f) * 1.5707f) * std::pow(1.0f - t, 1.35f);
        float freq = freqStart + (freqEnd - freqStart) * t;
        phase += 6.2831853f * freq / static_cast<float>(sampleRate);
        float tone = std::sin(phase);

        lcg = lcg * 1664525u + 1013904223u;
        float noise = (static_cast<float>(lcg & 0xFFFFu) / 32768.0f) - 1.0f;

        float val = ((1.0f - noiseMix) * tone + noiseMix * noise) * env * gain;
        val = std::clamp(val, -1.0f, 1.0f);
        samples[i] = static_cast<int16_t>(val * 32000.0f);
    }

    Wave wave{};
    wave.frameCount = static_cast<unsigned int>(frameCount);
    wave.sampleRate = static_cast<unsigned int>(sampleRate);
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = samples.data();

    return LoadSoundFromWave(wave);
}

void ProceduralAudio::init(bool enableAudio) {
    if (!enableAudio) {
        ready_ = false;
        return;
    }
    InitAudioDevice();
    if (!IsAudioDeviceReady()) {
        ready_ = false;
        return;
    }

    kick_    = synthTone(0.14f, 180.0f, 52.0f, 0.25f, 0.75f);
    cheer_   = synthTone(0.65f, 520.0f, 880.0f, 0.45f, 0.45f);
    clang_   = synthTone(0.32f, 920.0f, 640.0f, 0.12f, 0.65f);
    save_    = synthTone(0.16f, 240.0f, 110.0f, 0.35f, 0.65f);
    whistle_ = synthTone(0.26f, 2400.0f, 2550.0f, 0.05f, 0.30f);
    click_   = synthTone(0.06f, 640.0f, 860.0f, 0.05f, 0.35f);
    ready_ = true;
}

void ProceduralAudio::shutdown() {
    if (!ready_) return;
    UnloadSound(kick_);
    UnloadSound(cheer_);
    UnloadSound(clang_);
    UnloadSound(save_);
    UnloadSound(whistle_);
    UnloadSound(click_);
    CloseAudioDevice();
    ready_ = false;
}

void ProceduralAudio::playKick()      { if (ready_) PlaySound(kick_); }
void ProceduralAudio::playGoalCheer() { if (ready_) PlaySound(cheer_); }
void ProceduralAudio::playPostClang() { if (ready_) PlaySound(clang_); }
void ProceduralAudio::playSaveThud()  { if (ready_) PlaySound(save_); }
void ProceduralAudio::playWhistle()   { if (ready_) PlaySound(whistle_); }
void ProceduralAudio::playClick()     { if (ready_) PlaySound(click_); }

} // namespace soccer
