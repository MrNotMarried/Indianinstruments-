// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "KarplusString.h"

namespace svar
{

/** Settings shared by the melodic voices, refreshed at control rate. */
struct ToneSettings
{
    float tone = 0.5f;      // brightness
    float decay = 0.5f;     // sustain / release length
    float character = 0.5f; // instrument specific (jawari, breath, reed beating ...)
};

//==============================================================================
/** Sitar, sarod, santoor and tanpura: one to three Karplus-Strong strings per voice. */
class PluckVoice
{
public:
    enum class Kind { Sitar, Sarod, Santoor, Tanpura };

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        for (auto& s : strings)
            s.prepare (sampleRate);
        dc.setSampleRate (sampleRate);
        reset();
    }

    void reset() noexcept
    {
        for (auto& s : strings)
            s.reset();
        active = false;
        released = false;
        note = -1;
        dc.reset();
    }

    void start (Kind k, int midiNote, float pitch, float velocity, const ToneSettings& ts, uint64_t time, Rng& rng)
    {
        kind = k;
        note = midiNote;
        startTime = time;
        currentPitch = targetPitch = pitch;
        released = false;
        active = true;
        silentBlocks = 0;
        update (ts, 0.0f);

        const float bright = clamp01 (0.25f + 0.55f * ts.tone + 0.35f * velocity - 0.15f);
        const float amp = 0.18f + 0.32f * velocity;

        switch (kind)
        {
            case Kind::Sitar:
                strings[0].pluck (amp, bright, 0.09f, rng);
                break;
            case Kind::Sarod:
                strings[0].pluck (amp, clamp01 (bright + 0.15f), 0.13f, rng);
                strings[1].pluck (amp * 0.25f, bright, 0.2f, rng);
                break;
            case Kind::Tanpura:
                strings[0].pluck (amp, bright * 0.6f, 0.25f, rng);
                break;
            case Kind::Santoor:
                for (int i = 0; i < 3; ++i)
                    strings[static_cast<size_t> (i)].strike (amp * 0.33f, clamp01 (0.3f + 0.5f * ts.tone + 0.3f * velocity),
                                                             0.12f + 0.03f * static_cast<float> (i), rng);
                break;
        }
    }

    void setTargetPitch (float pitch) noexcept { targetPitch = pitch; }

    void release() noexcept { released = true; }

    /** Called once per control block before render(). */
    void update (const ToneSettings& ts, float pitchOffset) noexcept
    {
        float t60 = 1.0f, damping = 0.5f, jawari = 0.0f;
        const float freq0 = midiToHz (currentPitch + pitchOffset);
        // higher strings die away sooner
        const float keyScale = std::pow (std::clamp (220.0f / freq0, 0.25f, 4.0f), 0.35f);

        switch (kind)
        {
            case Kind::Sitar:
                t60 = lerp (1.5f, 9.0f, ts.decay) * keyScale;
                damping = lerp (0.85f, 0.15f, ts.tone);
                jawari = ts.character;
                break;
            case Kind::Sarod:
                t60 = lerp (1.5f, 10.0f, ts.decay) * keyScale;
                damping = lerp (0.7f, 0.05f, ts.tone);
                jawari = ts.character * 0.25f;
                break;
            case Kind::Tanpura:
                t60 = lerp (4.0f, 14.0f, ts.decay) * keyScale;
                damping = lerp (0.9f, 0.35f, ts.tone);
                jawari = 0.4f + 0.6f * ts.character;
                break;
            case Kind::Santoor:
                t60 = lerp (1.5f, 8.0f, ts.decay) * keyScale;
                damping = lerp (0.8f, 0.2f, ts.tone);
                jawari = 0.0f;
                break;
        }

        // the jawari moves energy into upper partials where it is absorbed sooner;
        // lengthen the decay so the note keeps its sustain
        t60 *= 1.0f + 0.8f * jawari;

        if (released)
        {
            // santoor strings keep ringing; the others are damped by the hand
            const float releaseT60 = kind == Kind::Santoor ? lerp (0.8f, 4.0f, ts.decay)
                                                           : lerp (0.15f, 1.5f, ts.decay);
            t60 = std::min (t60, releaseT60);
        }

        const int numStrings = kind == Kind::Santoor ? 3 : (kind == Kind::Sarod ? 2 : 1);
        const float courseDetune = kind == Kind::Santoor ? ts.character * 0.12f : 0.015f; // semitones

        for (int i = 0; i < numStrings; ++i)
        {
            auto& s = strings[static_cast<size_t> (i)];
            const float detune = numStrings == 1 ? 0.0f : courseDetune * (static_cast<float> (i) - 0.5f * static_cast<float> (numStrings - 1));
            s.setFrequency (midiToHz (currentPitch + pitchOffset + detune));
            s.setDecay (t60);
            s.setDamping (damping);
            s.setJawari (jawari);
        }
    }

    void glide (float coeff) noexcept { currentPitch += (targetPitch - currentPitch) * coeff; }

    void render (float* out, int numSamples) noexcept
    {
        const int numStrings = kind == Kind::Santoor ? 3 : (kind == Kind::Sarod ? 2 : 1);
        float env = 0.0f;

        for (int n = 0; n < numSamples; ++n)
        {
            float v = 0.0f;
            for (int i = 0; i < numStrings; ++i)
                v += strings[static_cast<size_t> (i)].tick();
            out[n] += dc.process (v);
        }

        for (int i = 0; i < numStrings; ++i)
            env = std::max (env, strings[static_cast<size_t> (i)].getEnvelope());

        silentBlocks = env < 2.0e-4f ? silentBlocks + 1 : 0;
        if (silentBlocks > 64)
            active = false;
    }

    bool isActive() const noexcept { return active; }
    bool isReleased() const noexcept { return released; }
    int getNote() const noexcept { return note; }
    void setNote (int n) noexcept { note = n; }
    uint64_t getStartTime() const noexcept { return startTime; }

private:
    float sr = 48000.0f;
    Kind kind = Kind::Sitar;
    std::array<KarplusString, 3> strings;
    DcBlocker dc;
    bool active = false, released = false;
    int note = -1, silentBlocks = 0;
    uint64_t startTime = 0;
    float currentPitch = 60.0f, targetPitch = 60.0f;
};

//==============================================================================
/** Bansuri (bamboo flute) and shehnai (double reed). Monophonic with legato glide. */
class WindVoice
{
public:
    enum class Kind { Bansuri, Shehnai };

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        reset();
    }

    void reset() noexcept
    {
        active = false;
        gate = false;
        env = 0.0f;
        phase = 0.0f;
        breathBp.reset();
        f1.reset();
        f2.reset();
        toneLp.reset();
        hpNoise.reset();
    }

    void start (Kind k, float pitch, float velocity, bool legato) noexcept
    {
        kind = k;
        targetPitch = pitch;
        if (! legato || ! active)
        {
            currentPitch = pitch;
            vibratoRamp = 0.0f;
            chiff = 1.0f;
        }
        level = 0.35f + 0.65f * velocity;
        gate = true;
        active = true;
    }

    void setTargetPitch (float pitch) noexcept { targetPitch = pitch; }
    void release() noexcept { gate = false; }
    bool isActive() const noexcept { return active; }
    bool isGateOn() const noexcept { return gate; }

    void glide (float coeff) noexcept { currentPitch += (targetPitch - currentPitch) * coeff; }

    /** pitchMod: bend + vibrato in semitones. */
    void update (const ToneSettings& ts, float pitchMod, int blockLen) noexcept
    {
        freq = midiToHz (currentPitch + pitchMod);
        settings = ts;

        const float attack  = kind == Kind::Bansuri ? 0.06f : 0.03f;
        const float releaseT = lerp (0.05f, 0.6f, ts.decay);
        attackCoeff  = 1.0f - std::exp (-1.0f / (attack * sr));
        releaseCoeff = 1.0f - std::exp (-1.0f / (releaseT * sr));

        vibratoRamp = std::min (1.0f, vibratoRamp + static_cast<float> (blockLen) / (0.6f * sr));

        if (kind == Kind::Bansuri)
        {
            breathBp.set (freq, 6.0f, sr);
            chiffBp.set (freq * 3.0f, 2.0f, sr);
            toneLp.setCutoff (freq * lerp (2.0f, 7.0f, ts.tone), sr);
            hpNoise.setCutoff (3000.0f, sr);
        }
        else
        {
            const float shift = lerp (0.85f, 1.2f, ts.character);
            f1.set (1150.0f * shift, 3.5f, sr);
            f2.set (2700.0f * shift, 4.5f, sr);
            toneLp.setCutoff (lerp (1800.0f, 9000.0f, ts.tone), sr);
        }
    }

    float getVibratoRamp() const noexcept { return vibratoRamp; }

    void render (float* out, int numSamples, Rng& rng) noexcept
    {
        if (! active)
            return;

        const float dt = freq / sr;

        for (int n = 0; n < numSamples; ++n)
        {
            env += ((gate ? 1.0f : 0.0f) - env) * (gate ? attackCoeff : releaseCoeff);

            phase += dt;
            if (phase >= 1.0f)
                phase -= 1.0f;

            float v = 0.0f;
            const float noise = rng.next();

            if (kind == Kind::Bansuri)
            {
                const float h = settings.tone;
                const float s1 = std::sin (kTwoPi * phase);
                const float s2 = std::sin (2.0f * kTwoPi * phase);
                const float s3 = std::sin (3.0f * kTwoPi * phase);
                float tone = s1 + (0.08f + 0.2f * h) * s2 + (0.02f + 0.08f * h) * s3;
                tone = toneLp.lowpass (tone) * 1.3f;

                breathBp.process (noise);
                chiffBp.process (noise);
                const float breath = settings.character;
                const float tonalBreath = breathBp.bp * 0.9f;
                const float airy = hpNoise.highpass (noise) * 0.08f;

                v = tone * (1.0f - 0.35f * breath) + breath * (tonalBreath + airy) * 0.8f;
                v = v * env + chiffBp.bp * chiff * 0.5f * env;
                chiff *= 0.9985f;
            }
            else
            {
                float saw = 2.0f * phase - 1.0f;
                saw -= polyBlep (phase, dt);
                const float reed = saw + settings.character * 0.15f * noise;
                f1.process (reed);
                f2.process (reed);
                v = toneLp.lowpass (0.35f * reed + 1.1f * f1.bp + 0.8f * f2.bp) * 0.6f;
                v *= env;
            }

            out[n] += v * level * 0.45f;
        }

        if (! gate && env < 1.0e-4f)
            active = false;
    }

private:
    float sr = 48000.0f;
    Kind kind = Kind::Bansuri;
    bool active = false, gate = false;
    float env = 0.0f, level = 1.0f, attackCoeff = 0.01f, releaseCoeff = 0.01f;
    float phase = 0.0f, freq = 440.0f;
    float currentPitch = 60.0f, targetPitch = 60.0f;
    float vibratoRamp = 0.0f, chiff = 0.0f;
    ToneSettings settings;
    Svf breathBp, chiffBp, f1, f2;
    OnePole toneLp, hpNoise;
};

//==============================================================================
/** Harmonium: free reeds (two beating banks plus an octave reed) through a key-tracked filter. */
class ReedVoice
{
public:
    void prepare (float sampleRate)
    {
        sr = sampleRate;
        reset();
    }

    void reset() noexcept
    {
        active = false;
        gate = false;
        env = 0.0f;
        lp.reset();
        note = -1;
    }

    void start (int midiNote, float pitch, float velocity, uint64_t time, Rng& rng) noexcept
    {
        note = midiNote;
        startTime = time;
        currentPitch = pitch;
        level = 0.5f + 0.5f * velocity;
        gate = true;
        active = true;
        released = false;
        // random start phases avoid identical attack transients on every key
        phA = rng.next01();
        phB = rng.next01();
        phC = rng.next01();
    }

    void release() noexcept { gate = false; released = true; }
    bool isActive() const noexcept { return active; }
    bool isReleased() const noexcept { return released; }
    int getNote() const noexcept { return note; }
    uint64_t getStartTime() const noexcept { return startTime; }

    void update (const ToneSettings& ts, float pitchMod) noexcept
    {
        const float pitch = currentPitch + pitchMod;
        fA = midiToHz (pitch);
        fB = midiToHz (pitch + ts.character * 0.16f); // the "musette" beating between reed banks
        fC = midiToHz (pitch + 12.0f); // 4' reed an octave above
        lp.set (std::min (fA * lerp (3.0f, 24.0f, ts.tone), 14000.0f), 0.7f, sr);
        attackCoeff  = 1.0f - std::exp (-1.0f / (0.035f * sr));
        releaseCoeff = 1.0f - std::exp (-1.0f / (lerp (0.04f, 0.5f, ts.decay) * sr));
    }

    void render (float* out, int numSamples) noexcept
    {
        if (! active)
            return;

        const float dA = fA / sr, dB = fB / sr, dC = fC / sr;

        for (int n = 0; n < numSamples; ++n)
        {
            env += ((gate ? 1.0f : 0.0f) - env) * (gate ? attackCoeff : releaseCoeff);

            phA += dA; if (phA >= 1.0f) phA -= 1.0f;
            phB += dB; if (phB >= 1.0f) phB -= 1.0f;
            phC += dC; if (phC >= 1.0f) phC -= 1.0f;

            const float v = 0.55f * reedWave (phA, dA) + 0.45f * reedWave (phB, dB) + 0.2f * reedWave (phC, dC);
            lp.process (v);
            out[n] += lp.lp * env * level * 0.16f;
        }

        if (! gate && env < 1.0e-4f)
            active = false;
    }

private:
    /** Free reed: mostly sawtooth with a narrow-pulse component. */
    static float reedWave (float ph, float dt) noexcept
    {
        float saw = 2.0f * ph - 1.0f - polyBlep (ph, dt);
        float ph2 = ph + 0.7f;
        if (ph2 >= 1.0f) ph2 -= 1.0f;
        float saw2 = 2.0f * ph2 - 1.0f - polyBlep (ph2, dt);
        return 0.7f * saw + 0.3f * (saw - saw2);
    }

    float sr = 48000.0f;
    bool active = false, gate = false, released = false;
    int note = -1;
    uint64_t startTime = 0;
    float env = 0.0f, level = 1.0f, attackCoeff = 0.01f, releaseCoeff = 0.01f;
    float currentPitch = 60.0f;
    float phA = 0, phB = 0, phC = 0, fA = 440, fB = 440, fC = 880;
    Svf lp;
};

} // namespace svar
