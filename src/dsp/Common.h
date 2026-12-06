// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace svar
{

constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;

inline float midiToHz (float pitch) noexcept { return 440.0f * std::exp2 ((pitch - 69.0f) / 12.0f); }

/** Per-sample multiplier that decays by 60 dB in t60 seconds. */
inline float t60ToCoeff (float t60, float sampleRate) noexcept
{
    return std::exp (-6.907755f / (std::max (t60, 1.0e-4f) * sampleRate));
}

inline float clamp01 (float x) noexcept { return std::clamp (x, 0.0f, 1.0f); }

inline float lerp (float a, float b, float t) noexcept { return a + (b - a) * t; }

/** Cheap tanh approximation, accurate enough for saturation. */
inline float fastTanh (float x) noexcept
{
    x = std::clamp (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

/** Small, fast, deterministic noise source (LCG). Output in [-1, 1). */
struct Rng
{
    uint32_t state = 0x9E3779B9u;

    void seed (uint32_t s) noexcept { state = s ? s : 0x9E3779B9u; }

    float next() noexcept
    {
        state = state * 1664525u + 1013904223u;
        return static_cast<float> (state >> 8) * (1.0f / 8388608.0f) - 1.0f;
    }

    /** Uniform in [0, 1). */
    float next01() noexcept { return 0.5f * (next() + 1.0f); }
};

/** One-pole low-pass. */
struct OnePole
{
    float a = 0.0f, z = 0.0f;

    void setCutoff (float hz, float sampleRate) noexcept
    {
        hz = std::clamp (hz, 1.0f, 0.49f * sampleRate);
        a  = std::exp (-kTwoPi * hz / sampleRate);
    }

    float lowpass (float x) noexcept  { z = x + a * (z - x); return z; }
    float highpass (float x) noexcept { return x - lowpass (x); }
    void reset() noexcept { z = 0.0f; }
};

/** Topology-preserving-transform state variable filter (Zavalishin). */
struct Svf
{
    float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0;
    float ic1 = 0, ic2 = 0;
    float lp = 0, bp = 0, hp = 0;

    void set (float cutoff, float q, float sampleRate) noexcept
    {
        cutoff = std::clamp (cutoff, 10.0f, 0.45f * sampleRate);
        g  = std::tan (kPi * cutoff / sampleRate);
        k  = 1.0f / std::max (q, 0.05f);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    void process (float v0) noexcept
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2;
        bp = v1;
        hp = v0 - k * v1 - v2;
    }

    void reset() noexcept { ic1 = ic2 = lp = bp = hp = 0.0f; }
};

/** DC blocking high-pass. */
struct DcBlocker
{
    float x1 = 0, y1 = 0, r = 0.995f;

    void setSampleRate (float sampleRate) noexcept { r = std::exp (-kTwoPi * 10.0f / sampleRate); }

    float process (float x) noexcept
    {
        const float y = x - x1 + r * y1;
        x1 = x;
        y1 = y;
        return y;
    }

    void reset() noexcept { x1 = y1 = 0.0f; }
};

/** PolyBLEP residual for band-limited sawtooth / pulse oscillators. */
inline float polyBlep (float t, float dt) noexcept
{
    if (t < dt)
    {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt)
    {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

/** Equal-power pan: pan in [-1, 1]. */
inline void panGains (float pan, float& l, float& r) noexcept
{
    const float angle = (std::clamp (pan, -1.0f, 1.0f) + 1.0f) * 0.25f * kPi;
    l = std::cos (angle);
    r = std::sin (angle);
}

} // namespace svar
