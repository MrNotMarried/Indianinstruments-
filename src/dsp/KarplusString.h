// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "Common.h"

namespace svar
{

/**
    Extended Karplus-Strong string with:
      - Hermite-interpolated fractional delay (accurate tuning, smooth meend/glide)
      - one-zero loop filter for frequency dependent damping
      - a "jawari" bridge model: the effective string length depends on the
        instantaneous displacement (as when a string wraps over the curved
        bridge of a sitar or tanpura), plus a soft barrier. This continuously
        moves energy to upper partials and gives the characteristic buzz.
*/
class KarplusString
{
public:
    static constexpr int kSize = 16384;
    static constexpr int kMask = kSize - 1;

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        jawariDepth = 1.5f * sampleRate / 48000.0f; // in samples, scaled to stay constant in time
        buffer.assign (kSize, 0.0f);
        scratch.assign (kSize, 0.0f);
        reset();
    }

    void reset() noexcept
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        writePos = 0;
        prevSample = 0.0f;
        lastOut = 0.0f;
        envelope = 0.0f;
    }

    void setFrequency (float hz) noexcept
    {
        frequency = std::clamp (hz, 20.0f, sr * 0.22f);
        period = sr / frequency;
        updateLoopGain();
    }

    float getFrequency() const noexcept { return frequency; }

    /** Time for the string to decay by 60 dB at its fundamental. */
    void setDecay (float t60Seconds) noexcept
    {
        t60 = std::max (t60Seconds, 0.01f);
        updateLoopGain();
    }

    /** 0 = bright (no loop filtering) ... 1 = dark (two-point average). */
    void setDamping (float amount) noexcept { smoothing = 0.5f * clamp01 (amount); }

    void setJawari (float amount) noexcept { jawari = clamp01 (amount); }

    /** Plucked excitation: shaped noise + triangle displacement. */
    void pluck (float amplitude, float brightness, float position, Rng& rng)
    {
        const int len = std::clamp (static_cast<int> (period + 0.5f), 4, kSize - 8);
        const int pluckAt = std::clamp (static_cast<int> (position * static_cast<float> (len)), 1, len - 2);

        OnePole lp;
        lp.setCutoff (300.0f + brightness * brightness * 9000.0f, sr);

        for (int i = 0; i < len; ++i)
        {
            const float tri = i < pluckAt ? static_cast<float> (i) / static_cast<float> (pluckAt)
                                          : static_cast<float> (len - i) / static_cast<float> (len - pluckAt);
            scratch[static_cast<size_t> (i)] = lp.lowpass (0.55f * tri + 0.45f * rng.next());
        }

        // a second pass in reverse keeps the shape zero-phase-ish and smooths it further
        lp.reset();
        for (int i = len - 1; i >= 0; --i)
            scratch[static_cast<size_t> (i)] = lp.lowpass (scratch[static_cast<size_t> (i)]);

        inject (len, amplitude);
    }

    /** Hammered excitation (santoor): a narrow smooth bump. */
    void strike (float amplitude, float hardness, float position, Rng& rng)
    {
        const int len = std::clamp (static_cast<int> (period + 0.5f), 4, kSize - 8);
        const float widthSeconds = 0.00025f + (1.0f - hardness) * 0.0018f;
        const int width = std::clamp (static_cast<int> (widthSeconds * sr), 2, std::max (2, len / 2));
        const int start = std::clamp (static_cast<int> (position * static_cast<float> (len)), 0, len - width);

        for (int i = 0; i < len; ++i)
        {
            float v = 0.0f;
            if (i >= start && i < start + width)
                v = std::sin (kPi * static_cast<float> (i - start) / static_cast<float> (width));
            scratch[static_cast<size_t> (i)] = v + 0.04f * rng.next();
        }

        inject (len, amplitude);
    }

    /** One output sample; `input` is added into the loop (for resonators). */
    float tick (float input = 0.0f) noexcept
    {
        // jawari: displacement-dependent effective length
        const float mod = jawari * jawariDepth * fastTanh (std::abs (lastOut) * 6.0f);
        const float delay = std::max (3.0f, period - smoothing - mod);

        const float pos = static_cast<float> (writePos) - delay;
        const float fl = std::floor (pos);
        const int i = static_cast<int> (fl);
        const float f = pos - fl;

        const float xm1 = buffer[static_cast<size_t> ((i - 1) & kMask)];
        const float x0  = buffer[static_cast<size_t> (i & kMask)];
        const float x1  = buffer[static_cast<size_t> ((i + 1) & kMask)];
        const float x2  = buffer[static_cast<size_t> ((i + 2) & kMask)];

        // 4-point, 3rd-order Hermite
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        const float y = ((c3 * f + c2) * f + c1) * f + x0;

        float v = ((1.0f - smoothing) * y + smoothing * prevSample) * loopGain;
        prevSample = y;

        // soft symmetric barrier: larger jawari => stronger nonlinearity
        if (jawari > 0.0f)
            v = v / (1.0f + jawari * 0.12f * v * v);

        v += input;
        buffer[static_cast<size_t> (writePos)] = v;
        writePos = (writePos + 1) & kMask;

        lastOut = v;
        const float a = std::abs (v);
        envelope = a > envelope ? a : envelope * 0.9997f;
        return v;
    }

    /** Rough amplitude of the string, used to detect silence. */
    float getEnvelope() const noexcept { return envelope; }

private:
    void updateLoopGain() noexcept
    {
        // gain per trip around the loop so that the fundamental decays 60 dB in t60
        loopGain = std::pow (10.0f, -3.0f * period / (sr * t60));
        loopGain = std::min (loopGain, 0.99995f);
    }

    void inject (int len, float amplitude)
    {
        float mean = 0.0f, peak = 1.0e-6f;
        for (int i = 0; i < len; ++i)
            mean += scratch[static_cast<size_t> (i)];
        mean /= static_cast<float> (len);
        for (int i = 0; i < len; ++i)
        {
            scratch[static_cast<size_t> (i)] -= mean;
            peak = std::max (peak, std::abs (scratch[static_cast<size_t> (i)]));
        }

        const float gain = amplitude / peak;
        // the samples about to be read are the `len` most recently written ones
        for (int i = 0; i < len; ++i)
        {
            auto& s = buffer[static_cast<size_t> ((writePos - len + i) & kMask)];
            s = s * 0.5f + scratch[static_cast<size_t> (i)] * gain;
        }

        envelope = std::max (envelope, amplitude);
    }

    float sr = 48000.0f;
    std::vector<float> buffer, scratch;
    int writePos = 0;

    float frequency = 220.0f, period = 218.0f, t60 = 4.0f, loopGain = 0.999f;
    float smoothing = 0.25f, jawari = 0.0f, jawariDepth = 1.5f;
    float prevSample = 0.0f, lastOut = 0.0f, envelope = 0.0f;
};

} // namespace svar
