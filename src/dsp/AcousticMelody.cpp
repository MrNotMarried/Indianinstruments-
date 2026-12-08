// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "AcousticMelody.h"
#include "Engine.h"

namespace svar
{
namespace
{
const char* prefix (Instrument instrument) noexcept
{
    switch (instrument)
    {
        case Instrument::Harmonium: return "harmonium_";
        case Instrument::Shehnai:   return "shehnai_";
        case Instrument::Bansuri:   return "bansuri_";
        case Instrument::Santoor:   return "santoor_";
        case Instrument::Sitar:     return "sitar_";
        case Instrument::Sarod:     return "sarod_";
        case Instrument::Tanpura:   return "tanpura_";
        default:                    return nullptr;
    }
}

const PcmClip* nearestClip (Instrument instrument, float pitch) noexcept
{
    const PcmClip* nearest = nullptr;
    float distance = 1000.0f;
    auto consider = [&] (const PcmClip* clip)
    {
        if (!clip || clip->root < 0.0f) return;
        const float d = std::abs (pitch - clip->root);
        if (d < distance) { nearest = clip; distance = d; }
    };

    if (instrument == Instrument::Tanpura)
    {
        for (const char* name : { "tanpura_low_sa_1", "tanpura_pa_1", "tanpura_dha_1", "tanpura_sa_1" })
            consider (rhythmBank.find (name));
    }
    else if (const char* match = prefix (instrument))
    {
        const auto length = std::strlen (match);
        for (int i = 0; i < melodyBank.count; ++i)
            if (std::strncmp (melodyBank.clips[i].name, match, length) == 0)
                consider (&melodyBank.clips[i]);
    }
    return nearest;
}

bool usesSustainLoop (Instrument instrument) noexcept
{
    return instrument == Instrument::Harmonium || instrument == Instrument::Shehnai
        || instrument == Instrument::Bansuri || instrument == Instrument::Santoor;
}
} // namespace

bool AcousticMelody::supports (Instrument instrument) noexcept { return prefix (instrument) != nullptr; }

void AcousticMelody::prepare (float sampleRate) noexcept
{
    sr = std::max (8000.0f, sampleRate);
    retriggerFade = t60ToCoeff (0.004f, sr);
    onsetDecay = t60ToCoeff (0.20f, sr);
    reset();
}

void AcousticMelody::reset() noexcept
{
    voices.fill (Voice {});
    clock = 0;
}

void AcousticMelody::noteOn (Instrument instrument, int note, float pitch, float velocity, bool mono, bool legato) noexcept
{
    auto* voice = &voices.front();
    if (mono && legato && voice->clip && !voice->released)
    {
        retarget (note, pitch);
        return;
    }

    const auto* clip = nearestClip (instrument, pitch);
    if (!clip) return;

    if (!mono)
    {
        // Re-striking a key damps its previous voice. Otherwise pick a free or released voice first.
        auto sameKey = std::find_if (voices.begin(), voices.end(), [note] (const Voice& v)
        {
            return v.clip && v.note == note;
        });
        if (sameKey != voices.end())
            voice = &*sameKey;
        else
            voice = &*std::min_element (voices.begin(), voices.end(), [] (const Voice& a, const Voice& b)
            {
                if ((a.clip == nullptr) != (b.clip == nullptr)) return a.clip == nullptr;
                if (a.released != b.released) return a.released;
                return a.age < b.age;
            });
    }

    const float residual = voice->clip ? voice->last : 0.0f;
    *voice = {};
    voice->clip = clip;
    voice->instrument = instrument;
    voice->note = note;
    voice->target = voice->pitch = pitch;
    voice->step = (clip->rate / static_cast<double> (sr)) * std::exp2 ((pitch - clip->root) / 12.0f);
    voice->velocity = std::pow (clamp01 (velocity), 0.82f);
    voice->age = ++clock;
    voice->looped = usesSustainLoop (instrument);
    voice->residual = residual;
}

void AcousticMelody::retarget (int note, float pitch) noexcept
{
    auto& voice = voices.front();
    voice.note = note;
    voice.target = pitch;
}

void AcousticMelody::release (int note) noexcept
{
    for (auto& voice : voices)
        if (voice.note == note) voice.released = true;
}

void AcousticMelody::releaseAll() noexcept
{
    for (auto& voice : voices) voice.released = true;
}

int AcousticMelody::activeCount() const noexcept
{
    return static_cast<int> (std::count_if (voices.begin(), voices.end(), [] (const Voice& v) { return v.clip != nullptr; }));
}

void AcousticMelody::render (float* mono, int numSamples, const ToneSettings& settings, float pitchOffset, float glideCoeff) noexcept
{
    if (numSamples <= 0) return;
    for (auto& v : voices)
    {
        if (!v.clip) continue;
        const auto& clip = *v.clip;
        v.pitch += (v.target - v.pitch) * glideCoeff;
        const double step = (clip.rate / static_cast<double> (sr)) * std::exp2 ((v.pitch + pitchOffset - clip.root) / 12.0f);
        const double stepDelta = (step - v.step) / numSamples;
        const bool reed = v.instrument == Instrument::Harmonium || v.instrument == Instrument::Shehnai;
        const bool struck = v.instrument == Instrument::Santoor;
        const float cutoff = std::min (sr * 0.46f, 1500.0f * std::exp2 (3.0f * settings.tone));
        const float pole = std::exp (-kTwoPi * cutoff / sr);
        const float attackColour = settings.character - 0.5f;
        const float releaseSeconds = reed || v.instrument == Instrument::Bansuri ? lerp (0.06f, 0.55f, settings.decay)
            : (struck ? lerp (0.13f, 0.65f, settings.decay) : lerp (0.16f, 1.9f, settings.decay));
        const float damping = v.released ? t60ToCoeff (releaseSeconds, sr) : 1.0f;
        // Each sustained WAV is authored to wrap its end to 320 ms. Its crossfade is in the PCM.
        const int loopStart = static_cast<int> (std::lround (clip.rate * 0.32));
        for (int n = 0; n < numSamples; ++n)
        {
            if (v.position >= clip.frames - 1)
            {
                if (!v.looped || clip.frames <= loopStart + 1) { v = {}; break; }
                v.position = loopStart + std::fmod (v.position - (clip.frames - 1), clip.frames - 1 - loopStart);
            }
            const float input = clip.at (v.position);
            v.filtered = input + pole * (v.filtered - input);
            v.envelope *= damping;
            // Shape the recorded attack separately from the brightness of the whole note.
            // A connected meend keeps the original onset rather than starting a new attack.
            const float body = v.filtered + attackColour * v.onset * (0.65f * v.filtered + 0.50f * (input - v.filtered));
            v.last = v.residual + 0.65f * body * v.envelope * v.velocity;
            v.onset *= onsetDecay;
            mono[n] += v.last;
            v.residual *= retriggerFade;
            v.step += stepDelta;
            v.position += v.step;
            if (v.envelope < 0.0001f) { v = {}; break; }
        }
    }
}
} // namespace svar
