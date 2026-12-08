// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "Common.h"
#include "PcmBank.h"

namespace svar
{
enum class DrumKind;

/** Sample playback for one strike. Each membrane can ring and damp independently. */
class AcousticHit
{
public:
    void reset() noexcept { treble = {}; bass = {}; }
    bool start (DrumKind kind, int bol, uint32_t take, float velocity, float tone,
                float decayScale, float trebleHz, float bassHz, float hostRate) noexcept;
    bool isActive() const noexcept { return treble.clip || bass.clip; }
    void choke (bool trebleHead, bool bassHead) noexcept;
    void render (float* left, float* right, int frames, float bassBend) noexcept;

private:
    enum class Band { Full, Low, High };
    struct Head
    {
        const PcmClip* clip = nullptr;
        double cursor = 0.0, step = 0.0;
        float gain = 0.0f, decay = 1.0f;
        Band band = Band::Full;
        OnePole split, tone;
        float tick (double speed) noexcept;
    };
    Head treble, bass;
    float damp = 0.0f, slide = 0.0f, slideDepth = 0.0f, slideCoeff = 0.0f;
};

/** Work with the four physical strings as plucks so tuning and plucking speed are independent. */
class AcousticDrone
{
public:
    void reset() noexcept;
    bool hasStrings() const noexcept { return stringsReady; }
    bool selectCycle (int firstString, float sa, float secondsPerCycle, float hostRate) noexcept;
    bool pluck (int string, float frequency, float velocity, float hostRate) noexcept;
    void tick (float& left, float& right) noexcept;

private:
    struct Tail
    {
        const PcmClip* clip = nullptr;
        double cursor = 0.0, step = 0.0;
        float left = 0.0f, right = 0.0f;
        uint64_t serial = 0;
    };
    struct Performance
    {
        const PcmClip* clip = nullptr;
        double read = 0.0, joinFrom = 0.0, score = 0.0;
        double pitchStep = 1.0, timeStep = 1.0;
        int hop = 1, untilHop = 1, blend = 1, joinLeft = 0;
        float tick() noexcept;
        void align() noexcept;
        float sample (double pos) const noexcept;
    };
    Performance performance, fading;
    bool stringsReady = false;
    int selectedFirst = -2;
    float selectedSa = 0.0f, selectedCycle = 0.0f, selectedRate = 0.0f;
    int fadeLength = 1, fadeLeft = 0, activeTails = 0;
    std::array<Tail, 40> tails {};
    uint64_t serial = 0;
};
} // namespace svar
