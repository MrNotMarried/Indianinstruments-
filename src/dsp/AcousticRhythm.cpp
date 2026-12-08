// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "AcousticRhythm.h"
#include "Drum.h"

namespace svar
{
namespace
{
    // All variations for a bol are adjacent in the sorted bank.
    const PcmClip* takeOf (const char* prefix, uint32_t take) noexcept
    {
        const size_t length = std::strlen (prefix);
        const auto end = rhythmBank.clips + rhythmBank.count;
        const auto first = std::lower_bound (rhythmBank.clips, end, prefix,
            [] (const PcmClip& clip, const char* key) { return std::strcmp (clip.name, key) < 0; });
        int count = 0;
        while (first + count != end && std::strncmp (first[count].name, prefix, length) == 0)
            ++count;
        return count ? first + take % static_cast<uint32_t> (count) : nullptr;
    }
}

bool AcousticHit::start (DrumKind kind, int bol, uint32_t take, float velocity, float tone,
                         float decayScale, float trebleHz, float bassHz, float hostRate) noexcept
{
    reset();
    if (! rhythmBank.count)
        return false;

    static constexpr const char* tabla[] = { "tabla_ge_", "tabla_ke_", "tabla_ge_", "tabla_tit_",
        "tabla_na_", "tabla_tin_", "tabla_te_", "tabla_tun_", "tabla_ta_", "tabla_dha_", nullptr, "tabla_ra_" };
    const bool isTabla = kind == DrumKind::Tabla;
    const PcmClip *high = nullptr, *low = nullptr;
    bol = (bol % 12 + 12) % 12;
    if (isTabla)
    {
        if (bol == 10) // Dhin = ringing Tin on the dayan and open Ge on the bayan
        {
            high = takeOf ("tabla_tin_", take);
            low = takeOf ("tabla_ge_", take);
            if (! high || ! low)
                return false;
        }
        else
        {
            const auto* clip = takeOf (tabla[bol], take);
            if (bol > 2) high = clip;
            if (bol < 3 || bol == 9) low = clip;
        }
    }
    else
    {
        // The two dholak recordings are open palm strokes. Keep the existing
        // physical models for the closed, fingertip and muted articulations.
        if (bol == 0 || bol == 2 || bol == 9)
            low = takeOf ("dholak_bass_", take);
        if (bol == 4 || bol == 9)
            high = takeOf ("dholak_treble_", take);
    }
    if (! high && ! low)
        return false;

    const float bassTune = bassHz / (trebleHz / (isTabla ? 2.75f : 2.4f));
    const bool split = high && high == low;
    auto startHead = [&] (Head& head, const PcmClip* clip, float pitchScale, Band band)
    {
        if (! clip)
            return;
        head.clip = clip;
        const float reference = midiToHz (clip->root >= 0.0f ? clip->root : 61.0f);
        head.step = static_cast<double> (clip->rate) / hostRate * trebleHz / reference * pitchScale;
        head.gain = 0.84f * std::pow (clamp01 (velocity), 1.25f);
        if (high && low && ! split)
            head.gain *= 0.80f;
        // At the centre, retain the recorded decay. Short settings damp the head.
        const float extraDamping = std::max (0.0f, 1.0f / std::max (0.12f, decayScale) - 0.70f);
        head.decay = std::exp (-3.0f * extraDamping / hostRate);
        head.band = band;
        head.split.setCutoff (trebleHz * 0.68f, hostRate);
        head.tone.setCutoff (1800.0f + 18000.0f * clamp01 (tone), hostRate);
    };
    startHead (treble, high, 1.0f, split ? Band::High : Band::Full);
    startHead (bass, low, bassTune, split ? Band::Low : Band::Full);
    damp = t60ToCoeff (0.048f, hostRate);
    slide = 0.0f;
    slideDepth = bol == 2 ? std::exp2 (4.0f / 12.0f) - 1.0f : 0.0f;
    slideCoeff = 1.0f - std::exp (-1.0f / (0.12f * hostRate));
    return true;
}

float AcousticHit::Head::tick (double speed) noexcept
{
    if (! clip)
        return 0.0f;
    float sample = clip->at (cursor);
    if (band == Band::Low) sample = split.lowpass (sample);
    if (band == Band::High) sample = split.highpass (sample);
    const float out = tone.lowpass (sample) * gain;
    cursor += speed;
    gain *= decay;
    if (cursor >= clip->frames || gain < 0.000025f)
        clip = nullptr;
    return out;
}

void AcousticHit::choke (bool trebleHead, bool bassHead) noexcept
{
    if (trebleHead) treble.decay = std::min (treble.decay, damp);
    if (bassHead)   bass.decay = std::min (bass.decay, damp);
}

void AcousticHit::render (float* left, float* right, int frames, float bassBend) noexcept
{
    const double bassStep = bass.step * std::exp2 (std::clamp (bassBend, -36.0f, 36.0f) / 12.0f);
    for (int i = 0; i < frames; ++i)
    {
        const float t = treble.tick (treble.step);
        const float b = bass.tick (bassStep * (1.0f + slide * slideDepth));
        slide += (1.0f - slide) * slideCoeff;
        left[i] += t * 0.64f + b * 0.77f;
        right[i] += t * 0.77f + b * 0.64f;
    }
}

// The Pa/Ma assets each span four real cycles. Short, phase-aligned overlaps
// keep the source tuning and the requested plucking tempo independent.
void AcousticDrone::reset() noexcept
{
    tails.fill ({});
    performance = {};
    fading = {};
    stringsReady = rhythmBank.find ("tanpura_sa_1") && rhythmBank.find ("tanpura_low_sa_1")
                && rhythmBank.find ("tanpura_pa_1") && rhythmBank.find ("tanpura_dha_1");
    selectedFirst = -2;
    fadeLeft = activeTails = 0;
    serial = 0;
}

bool AcousticDrone::selectCycle (int first, float sa, float secondsPerCycle, float hostRate) noexcept
{
    if (first == selectedFirst && sa == selectedSa && secondsPerCycle == selectedCycle && hostRate == selectedRate)
        return performance.clip != nullptr;
    selectedFirst = first;
    selectedSa = sa;
    selectedCycle = secondsPerCycle;
    selectedRate = hostRate;

    const PcmClip* clip = nullptr;
    if (first == 0 || first == 1)
        clip = rhythmBank.find (first == 0 ? "tanpura_cycle_pa_1" : "tanpura_cycle_ma_1");
    // Very fast or slow cycles sound cleaner as independently timed recorded plucks.
    if (secondsPerCycle < 2.8f || secondsPerCycle > 6.0f)
        clip = nullptr;
    if (performance.clip != clip)
    {
        fading = performance;
        performance = {};
        performance.clip = clip;
        if (clip)
        {
            performance.hop = std::max (1, static_cast<int> (0.065f * hostRate));
            performance.blend = std::max (1, static_cast<int> (0.020f * hostRate));
            performance.untilHop = performance.hop;
            if (fading.clip)
                performance.read = performance.score = fading.score / fading.clip->frames * clip->frames;
        }
        fadeLeft = fadeLength = std::max (1, static_cast<int> (0.060f * hostRate));
    }
    if (! clip)
        return false;
    performance.pitchStep = static_cast<double> (clip->rate) / hostRate * sa / midiToHz (clip->root);
    performance.timeStep = clip->frames / (4.0 * secondsPerCycle * hostRate);
    return true;
}

float AcousticDrone::Performance::sample (double pos) const noexcept
{
    if (pos < 0.0) pos += clip->frames;
    if (pos >= clip->frames) pos -= clip->frames;
    if (pos >= clip->frames - 1)
        return lerp (clip->pcm (clip->frames - 1), clip->pcm (0), static_cast<float> (pos - (clip->frames - 1))) / 32768.0f;
    return clip->at (pos);
}

void AcousticDrone::Performance::align() noexcept
{
    if (std::abs (read - score) < 0.5)
    {
        untilHop = hop;
        return;
    }
    // Align the new window on the ringing waveform near its tempo-locked
    // position. A coarse then fine search favours the nearest equal match.
    const int radius = static_cast<int> (clip->rate * 0.015f);
    const int stride = std::max (1, clip->rate / 4000);
    const double spacing = clip->rate * 0.00046;
    std::array<float, 28> reference {};
    for (size_t i = 0; i < reference.size(); ++i)
        reference[i] = sample (read + static_cast<double> (i) * spacing);
    double best = -1.0e25;
    int offset = 0;
    auto check = [&] (int candidate)
    {
        double inner = 0.0, energy = 1.0e-12;
        for (size_t i = 0; i < reference.size(); ++i)
        {
            const float x = sample (score + candidate + static_cast<double> (i) * spacing);
            inner += x * reference[i];
            energy += x * x;
        }
        const double match = inner / std::sqrt (energy) - 1.0e-7 * std::abs (candidate);
        if (match > best) { best = match; offset = candidate; }
    };
    for (int i = -radius; i <= radius; i += stride) check (i);
    const int coarse = offset;
    for (int i = coarse - stride + 1; i < coarse + stride; ++i) check (i);
    joinFrom = read;
    read = score + offset;
    if (read < 0.0) read += clip->frames;
    if (read >= clip->frames) read -= clip->frames;
    joinLeft = blend;
    untilHop = hop;
}

float AcousticDrone::Performance::tick() noexcept
{
    if (! clip)
        return 0.0f;
    if (untilHop == 0)
        align();
    float value = sample (read);
    if (joinLeft > 0)
    {
        float t = 1.0f - static_cast<float> (joinLeft) / static_cast<float> (blend);
        t *= t * (3.0f - 2.0f * t);
        value = lerp (sample (joinFrom), value, t);
        joinFrom += pitchStep;
        if (joinFrom >= clip->frames) joinFrom -= clip->frames;
        --joinLeft;
    }
    read += pitchStep;
    score += timeStep;
    if (read >= clip->frames) read -= clip->frames;
    if (score >= clip->frames) score -= clip->frames;
    --untilHop;
    return value;
}

bool AcousticDrone::pluck (int string, float frequency, float velocity, float hostRate) noexcept
{
    // Use the nearest recorded string for the first string's Pa / Ma / Ni / Sa.
    // The two middle Sa strings and the low Sa have different physical timbres.
    static constexpr const char* names[] = { "tanpura_pa_1", "tanpura_dha_1", "tanpura_sa_1", "tanpura_low_sa_1" };
    const PcmClip* clip = rhythmBank.find (names[string == 3 ? 3 : (string == 0 ? 0 : 2)]);
    if (string == 0)
    {
        const float pitch = 69.0f + 12.0f * std::log2 (frequency / 440.0f);
        for (const auto* name : names)
        {
            const auto* candidate = rhythmBank.find (name);
            if (candidate && candidate->root >= 0.0f
                && (! clip || std::abs (pitch - candidate->root) < std::abs (pitch - clip->root)))
                clip = candidate;
        }
    }
    if (! clip || clip->root < 0.0f)
        return false;

    auto it = std::find_if (tails.begin(), tails.end(), [] (const Tail& v) { return ! v.clip; });
    if (it == tails.end())
        it = std::min_element (tails.begin(), tails.end(), [] (const Tail& a, const Tail& b) { return a.serial < b.serial; });
    if (! it->clip) ++activeTails;
    it->clip = clip;
    it->cursor = 0.0;
    it->step = static_cast<double> (clip->rate) / hostRate * frequency / midiToHz (clip->root);
    const float pan = -0.30f + static_cast<float> (string) * 0.20f;
    panGains (pan, it->left, it->right);
    it->left *= velocity;
    it->right *= velocity;
    it->serial = ++serial;
    return true;
}

void AcousticDrone::tick (float& left, float& right) noexcept
{
    if (performance.clip || fadeLeft)
    {
        float sample = performance.tick();
        if (fadeLeft > 0)
        {
            sample = lerp (sample, fading.tick(), static_cast<float> (fadeLeft) / static_cast<float> (fadeLength));
            if (--fadeLeft == 0) fading = {};
        }
        left += 0.21f * sample;
        right += 0.21f * sample;
    }
    if (activeTails == 0) return;
    for (auto& v : tails)
    {
        if (! v.clip)
            continue;
        const float sample = v.clip->at (v.cursor);
        left += sample * v.left;
        right += sample * v.right;
        v.cursor += v.step;
        if (v.cursor >= v.clip->frames)
        {
            v.clip = nullptr;
            --activeTails;
        }
    }
}
} // namespace svar
