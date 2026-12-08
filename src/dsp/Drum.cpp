// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Drum.h"

namespace svar
{

namespace
{
    // Tabla dayan: loaded membrane with near-harmonic modes (C.V. Raman, 1934)
    constexpr float kTablaTreble[6] = { 1.0f, 2.0f, 2.99f, 4.01f, 5.03f, 6.1f };
    // Tabla bayan: loaded, but less harmonic
    constexpr float kTablaBass[6]   = { 1.0f, 1.52f, 2.03f, 2.49f, 2.97f, 3.55f };
    // Dholak treble head: closer to an ideal circular membrane
    constexpr float kDholakTreble[6] = { 1.0f, 1.59f, 2.14f, 2.30f, 2.65f, 2.92f };
    constexpr float kDholakBass[6]   = { 1.0f, 1.50f, 1.98f, 2.44f, 2.83f, 3.30f };

    constexpr HeadStroke none {};

    constexpr HeadStroke ge { true, { 1.0f, 0.35f, 0.18f, 0.08f, 0.04f, 0.02f },
                                    { 1.5f, 0.7f, 0.5f, 0.35f, 0.25f, 0.2f }, 0.25f, 0.03f, 0.02f, 0.0f };
    constexpr HeadStroke geSlide { true, { 1.0f, 0.35f, 0.18f, 0.08f, 0.04f, 0.02f },
                                         { 1.8f, 0.8f, 0.5f, 0.35f, 0.25f, 0.2f }, 0.25f, 0.03f, 0.02f, 4.0f };
    constexpr HeadStroke ke { true, { 0.6f, 0.4f, 0.3f, 0.2f, 0.1f, 0.05f },
                                    { 0.05f, 0.04f, 0.04f, 0.03f, 0.03f, 0.02f }, 0.55f, 0.5f, 0.03f, 0.0f };

    constexpr HeadStroke na { true, { 0.25f, 1.0f, 0.75f, 0.5f, 0.3f, 0.15f },
                                    { 0.5f, 1.1f, 0.9f, 0.7f, 0.5f, 0.35f }, 0.85f, 0.12f, 0.008f, 0.0f };
    constexpr HeadStroke ta { true, { 0.3f, 1.0f, 0.75f, 0.5f, 0.3f, 0.15f },
                                    { 0.15f, 0.33f, 0.27f, 0.21f, 0.15f, 0.1f }, 0.85f, 0.2f, 0.01f, 0.0f };
    constexpr HeadStroke tin { true, { 0.8f, 0.9f, 0.45f, 0.25f, 0.1f, 0.05f },
                                     { 0.9f, 1.0f, 0.8f, 0.5f, 0.35f, 0.25f }, 0.6f, 0.06f, 0.01f, 0.0f };
    constexpr HeadStroke tun { true, { 1.0f, 0.2f, 0.08f, 0.03f, 0.0f, 0.0f },
                                     { 1.6f, 0.5f, 0.35f, 0.25f, 0.2f, 0.2f }, 0.35f, 0.03f, 0.01f, 0.0f };
    constexpr HeadStroke tit { true, { 0.5f, 0.6f, 0.5f, 0.35f, 0.2f, 0.1f },
                                     { 0.07f, 0.06f, 0.05f, 0.05f, 0.04f, 0.03f }, 0.7f, 0.35f, 0.015f, 0.0f };
    constexpr HeadStroke te { true, { 0.7f, 0.5f, 0.35f, 0.2f, 0.1f, 0.05f },
                                    { 0.08f, 0.06f, 0.05f, 0.04f, 0.03f, 0.03f }, 0.5f, 0.3f, 0.015f, 0.0f };
    constexpr HeadStroke ra { true, { 0.4f, 0.4f, 0.3f, 0.2f, 0.1f, 0.05f },
                                    { 0.06f, 0.05f, 0.04f, 0.04f, 0.03f, 0.03f }, 0.45f, 0.25f, 0.012f, 0.0f };

    // pitch class -> bol. C = Ge ... B = Ra  (identical in every octave)
    const Bol kBols[12] = {
        { "Ge",   none, ge,      false, false },
        { "Ke",   none, ke,      false, true  },
        { "Ghe~", none, geSlide, false, false },
        { "Tit",  tit,  none,    true,  false },
        { "Na",   na,   none,    false, false },
        { "Tin",  tin,  none,    false, false },
        { "Te",   te,   none,    true,  false },
        { "Tun",  tun,  none,    false, false },
        { "Ta",   ta,   none,    false, false },
        { "Dha",  na,   ge,      false, false },
        { "Dhin", tin,  ge,      false, false },
        { "Ra",   ra,   none,    true,  false },
    };
} // namespace

const Bol& getBol (DrumKind, int pitchClass) noexcept
{
    return kBols[((pitchClass % 12) + 12) % 12];
}

void DrumVoice::setupHead (Mode* modes, const HeadStroke& hs, const float* ratios, float baseFreq,
                           float velocity, float decayScale) noexcept
{
    for (int m = 0; m < kModes; ++m)
    {
        auto& md = modes[m];
        md.ratio = ratios[m];
        // harder hits excite upper modes more strongly
        const float upper = m == 0 ? 1.0f : lerp (0.6f, 1.0f, velocity);
        md.amp = hs.amps[m] * upper;
        md.t60 = hs.t60s[m] * decayScale;
        md.r = t60ToCoeff (md.t60, sr);
        md.y1 = md.y2 = 0.0f;
        md.set (baseFreq * md.ratio, sr);
    }
}

void DrumVoice::trigger (int midiNote, float velocity, const Settings& s, uint64_t time, Rng& sharedRng)
{
    const Bol& bol = getBol (s.kind, midiNote);
    note = midiNote;
    startTime = time;
    active = true;
    age = 0;
    recorded.reset();
    if (s.acoustic && recorded.start (s.kind, midiNote, s.take, velocity, s.tone, s.decayScale,
                                      s.trebleFreq, s.bassFreq, sr))
        return;
    rng.seed (static_cast<uint32_t> (sharedRng.next01() * 4.0e9f) | 1u);

    const bool tabla = s.kind == DrumKind::Tabla;
    trebleRatios = tabla ? kTablaTreble : kDholakTreble;
    bassRatios   = tabla ? kTablaBass : kDholakBass;

    const float trebleDecay = s.decayScale * (tabla ? 1.0f : 0.55f);
    const float bassDecay   = s.decayScale * (tabla ? 1.0f : 0.7f);

    float maxT60 = 0.05f;
    auto pulseLength = [&] (float hardness)
    {
        const float h = clamp01 (0.55f * hardness + 0.25f * s.tone + 0.2f * velocity);
        return std::max (2, static_cast<int> (lerp (0.004f, 0.00025f, h) * sr));
    };

    for (auto& m : treble) m.y1 = m.y2 = 0.0f;
    for (auto& m : bass)   m.y1 = m.y2 = 0.0f;

    trebleOn = bol.treble.active;
    if (trebleOn)
    {
        setupHead (treble, bol.treble, trebleRatios, s.trebleFreq, velocity, trebleDecay);
        trebleExc = trebleExcLen = pulseLength (bol.treble.hardness);
        trebleGain = velocity;
        for (auto& m : treble) maxT60 = std::max (maxT60, m.t60);
    }

    bassOn = bol.bass.active;
    if (bassOn)
    {
        bassFreq = s.bassFreq;
        bassSlide = bol.bass.slide;
        slideEnv = 0.0f;
        slideCoeff = 1.0f - std::exp (-1.0f / (0.12f * sr));
        lastBassPitch = -1000.0f;
        setupHead (bass, bol.bass, bassRatios, bassFreq, velocity, bassDecay);
        bassExc = bassExcLen = pulseLength (bol.bass.hardness);
        bassGain = velocity;
        for (auto& m : bass) maxT60 = std::max (maxT60, m.t60);
    }

    const float noiseAmt = std::max (bol.treble.active ? bol.treble.noise : 0.0f,
                                      bol.bass.active ? bol.bass.noise : 0.0f);
    const float noiseDecay = std::max (bol.treble.active ? bol.treble.noiseDecay : 0.0f,
                                       bol.bass.active ? bol.bass.noiseDecay : 0.0f);
    noiseLevel = noiseAmt * velocity * (tabla ? 1.0f : 1.3f);
    noiseEnv = 1.0f;
    noiseCoeff = std::exp (-1.0f / (std::max (noiseDecay, 0.002f) * sr));
    noiseLp.setCutoff (1500.0f + s.tone * 7000.0f, sr);

    lifetime = static_cast<int> ((maxT60 * 1.2f + 0.05f) * sr);
}

void DrumVoice::choke (bool trebleHead, bool bassHead) noexcept
{
    if (recorded.isActive())
    {
        recorded.choke (trebleHead, bassHead);
        return;
    }
    auto damp = [this] (Mode* modes)
    {
        const float rNew = t60ToCoeff (0.06f, sr);
        for (int m = 0; m < kModes; ++m)
        {
            auto& md = modes[m];
            if (md.r > rNew && md.r > 0.0f)
            {
                md.a1 *= rNew / md.r;
                md.a2 = -rNew * rNew;
                md.r = rNew;
            }
        }
    };

    if (trebleHead && trebleOn) damp (treble);
    if (bassHead && bassOn)     damp (bass);
    lifetime = std::min (lifetime, age + static_cast<int> (0.4f * sr));
}

void DrumVoice::render (float* left, float* right, int numSamples, float bassPitchSemis) noexcept
{
    if (! active)
        return;

    if (recorded.isActive())
    {
        recorded.render (left, right, numSamples, bassPitchSemis);
        active = recorded.isActive();
        return;
    }

    constexpr float trebleGainOut = 0.32f, bassGainOut = 0.5f;
    float tl, tr, bl, br;
    panGains (0.2f, tl, tr);
    panGains (-0.2f, bl, br);

    for (int n = 0; n < numSamples; ++n)
    {
        if (bassOn && (n & 15) == 0)
        {
            const float pitch = slideEnv * bassSlide + bassPitchSemis;
            if (std::abs (pitch - lastBassPitch) > 0.001f)
            {
                lastBassPitch = pitch;
                const float f = bassFreq * std::exp2 (pitch / 12.0f);
                for (auto& m : bass)
                {
                    const float w = kTwoPi * std::clamp (f * m.ratio, 10.0f, 0.45f * sr) / sr;
                    m.a1 = 2.0f * m.r * std::cos (w);
                    m.b = m.amp * std::sin (w);
                }
            }
        }

        float t = 0.0f, b = 0.0f;

        if (trebleOn)
        {
            float x = 0.0f;
            if (trebleExc > 0)
            {
                const int k = trebleExcLen - trebleExc;
                x = trebleGain * (1.0f - std::cos (kTwoPi * (static_cast<float> (k) + 0.5f) / static_cast<float> (trebleExcLen)))
                    / static_cast<float> (trebleExcLen);
                --trebleExc;
            }
            for (auto& m : treble)
                t += m.process (x);
        }

        if (bassOn)
        {
            float x = 0.0f;
            if (bassExc > 0)
            {
                const int k = bassExcLen - bassExc;
                x = bassGain * (1.0f - std::cos (kTwoPi * (static_cast<float> (k) + 0.5f) / static_cast<float> (bassExcLen)))
                    / static_cast<float> (bassExcLen);
                --bassExc;
            }
            for (auto& m : bass)
                b += m.process (x);
            slideEnv += (1.0f - slideEnv) * slideCoeff;
        }

        const float noise = noiseLp.lowpass (rng.next()) * noiseEnv * noiseLevel;
        noiseEnv *= noiseCoeff;

        t *= trebleGainOut;
        b *= bassGainOut;
        left[n]  += t * tl + b * bl + noise * 0.7f;
        right[n] += t * tr + b * br + noise * 0.7f;

        ++age;
    }

    if (age > lifetime)
    {
        active = false;
    }
    else if (age > static_cast<int> (0.05f * sr))
    {
        float energy = 0.0f;
        for (auto& m : treble) energy += std::abs (m.y1) + std::abs (m.y2);
        for (auto& m : bass)   energy += std::abs (m.y1) + std::abs (m.y2);
        if (energy < 1.0e-5f && noiseEnv * noiseLevel < 1.0e-5f)
            active = false;
    }
}

} // namespace svar
