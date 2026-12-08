// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "Common.h"
#include "PcmBank.h"

namespace svar
{
enum class Instrument;
struct ToneSettings;

/** Sample voices share immutable PCM. Performance controls use fractional MIDI pitch. */
class AcousticMelody
{
public:
    static bool supports (Instrument instrument) noexcept;

    void prepare (float sampleRate) noexcept;
    void reset() noexcept;
    void noteOn (Instrument instrument, int note, float pitch, float velocity, bool mono, bool legato) noexcept;
    void retarget (int note, float pitch) noexcept;
    void release (int note) noexcept;
    void releaseAll() noexcept;
    int activeCount() const noexcept;
    void render (float* mono, int numSamples, const ToneSettings& settings, float pitchOffset, float glideCoeff) noexcept;

private:
    struct Voice
    {
        const PcmClip* clip = nullptr;
        Instrument instrument {};
        int note = -1;
        bool released = false, looped = false;
        uint64_t age = 0;
        double position = 0.0, step = 1.0;
        float pitch = 0.0f, target = 0.0f, velocity = 0.0f, envelope = 1.0f;
        float onset = 1.0f, filtered = 0.0f, last = 0.0f, residual = 0.0f;
    };

    std::array<Voice, 16> voices {};
    uint64_t clock = 0;
    float sr = 48000.0f, retriggerFade = 0.98f, onsetDecay = 0.999f;
};
} // namespace svar
