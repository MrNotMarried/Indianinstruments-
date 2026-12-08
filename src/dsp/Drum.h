// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "AcousticRhythm.h"

namespace svar
{

/** A decaying two-pole resonator: one vibrational mode of a drum head. */
struct Mode
{
    float a1 = 0, a2 = 0, b = 0;
    float y1 = 0, y2 = 0;
    float r = 0, amp = 0, t60 = 1, ratio = 1;

    void set (float freq, float sampleRate) noexcept
    {
        const float w = kTwoPi * std::clamp (freq, 10.0f, 0.45f * sampleRate) / sampleRate;
        a1 = 2.0f * r * std::cos (w);
        a2 = -r * r;
        b = amp * std::sin (w);
    }

    float process (float x) noexcept
    {
        const float y = a1 * y1 + a2 * y2 + b * x;
        y2 = y1;
        y1 = y;
        return y;
    }
};

/** Which membrane(s) a stroke (bol) excites and how. */
struct HeadStroke
{
    bool active = false;
    float amps[6] {};
    float t60s[6] {};
    float hardness = 0.5f; // 0 soft (wide pulse) .. 1 hard
    float noise = 0.0f;    // amount of slap noise
    float noiseDecay = 0.02f;
    float slide = 0.0f;    // semitones of pitch rise over the first ~300 ms (bayan "ghe")
};

struct Bol
{
    const char* name;
    HeadStroke treble; // dayan (tabla) / right head
    HeadStroke bass;   // bayan (tabla) / left head
    bool chokeTreble = false;
    bool chokeBass = false;
};

enum class DrumKind { Tabla, Dholak };

/** Key map: pitch class -> bol (same in every octave). */
const Bol& getBol (DrumKind kind, int pitchClass) noexcept;

/** One drum hit on a two-headed drum, rendered with modal synthesis. */
class DrumVoice
{
public:
    static constexpr int kModes = 6;

    void prepare (float sampleRate) noexcept
    {
        sr = sampleRate;
        reset();
    }

    void reset() noexcept
    {
        active = false;
        for (auto& m : treble) m = {};
        for (auto& m : bass)   m = {};
        trebleExc = bassExc = 0;
        noiseEnv = 0;
        age = 0;
        recorded.reset();
    }

    bool isActive() const noexcept { return active; }
    int getNote() const noexcept { return note; }
    uint64_t getStartTime() const noexcept { return startTime; }

    struct Settings
    {
        DrumKind kind = DrumKind::Tabla;
        float trebleFreq = 277.0f; // tuned to Sa
        float bassFreq = 98.0f;
        float tone = 0.5f;         // brightness of the stroke
        float decayScale = 1.0f;
        bool acoustic = false;
        uint32_t take = 0;
    };

    void trigger (int midiNote, float velocity, const Settings& s, uint64_t time, Rng& rng);

    /** Damp a ringing head (e.g. Ke closes the bayan). */
    void choke (bool trebleHead, bool bassHead) noexcept;

    /** bassPitchSemis: live bayan pitch offset (mod wheel / pitch bend). */
    void render (float* left, float* right, int numSamples, float bassPitchSemis) noexcept;

private:
    void setupHead (Mode* modes, const HeadStroke& hs, const float* ratios, float baseFreq,
                    float velocity, float decayScale) noexcept;

    AcousticHit recorded;
    float sr = 48000.0f;
    bool active = false;
    int note = -1;
    uint64_t startTime = 0;

    Mode treble[kModes], bass[kModes];
    const float* trebleRatios = nullptr;
    const float* bassRatios = nullptr;
    bool trebleOn = false, bassOn = false;

    // exciters: raised-cosine pulses
    int trebleExc = 0, trebleExcLen = 1;
    int bassExc = 0, bassExcLen = 1;
    float trebleGain = 0, bassGain = 0;

    float noiseEnv = 0, noiseCoeff = 0, noiseLevel = 0;
    OnePole noiseLp;
    Rng rng;

    float bassFreq = 100.0f, bassSlide = 0.0f, slideEnv = 0.0f, slideCoeff = 0.0f;
    float lastBassPitch = -1000.0f;
    int age = 0, lifetime = 0;
};

} // namespace svar
