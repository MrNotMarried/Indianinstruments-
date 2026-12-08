// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Engine.h"

namespace svar
{

Family familyOf (Instrument i) noexcept
{
    switch (i)
    {
        case Instrument::Sitar:
        case Instrument::Sarod:
        case Instrument::Santoor:
        case Instrument::Tanpura:   return Family::Pluck;
        case Instrument::Tabla:
        case Instrument::Dholak:    return Family::Drum;
        case Instrument::Bansuri:
        case Instrument::Shehnai:   return Family::Wind;
        case Instrument::Harmonium:
        case Instrument::Count:     break;
    }
    return Family::Reed;
}

namespace
{
    PluckVoice::Kind pluckKind (Instrument i) noexcept
    {
        switch (i)
        {
            case Instrument::Sarod:   return PluckVoice::Kind::Sarod;
            case Instrument::Santoor: return PluckVoice::Kind::Santoor;
            case Instrument::Tanpura: return PluckVoice::Kind::Tanpura;
            default:                  return PluckVoice::Kind::Sitar;
        }
    }

    float sympatheticScale (Instrument i) noexcept
    {
        switch (i)
        {
            case Instrument::Sitar:   return 1.0f;
            case Instrument::Sarod:   return 0.8f;
            case Instrument::Santoor: return 0.5f;
            case Instrument::Tanpura: return 0.3f;
            default:                  return 0.0f;
        }
    }

    /** Pick a free voice, else the oldest released one, else the oldest. */
    template <typename Array, typename IsReleased>
    int allocate (const Array& voices, IsReleased isReleased)
    {
        int best = 0;
        uint64_t bestTime = UINT64_MAX;
        bool bestReleased = false;

        for (int i = 0; i < static_cast<int> (voices.size()); ++i)
        {
            const auto& v = voices[static_cast<size_t> (i)];
            if (! v.isActive())
                return i;

            const bool rel = isReleased (v);
            if ((rel && ! bestReleased) || (rel == bestReleased && v.getStartTime() < bestTime))
            {
                best = i;
                bestTime = v.getStartTime();
                bestReleased = rel;
            }
        }
        return best;
    }
} // namespace

//==============================================================================
void SympatheticBank::prepare (float sampleRate)
{
    sr = sampleRate;
    for (size_t i = 0; i < strings.size(); ++i)
    {
        strings[i].prepare (sampleRate);
        panGains (-0.6f + 1.2f * static_cast<float> (i) / static_cast<float> (kStrings - 1), panL[i], panR[i]);
    }
}

void SympatheticBank::reset() noexcept
{
    for (auto& s : strings)
        s.reset();
}

void SympatheticBank::retune (const Tuning& tuning)
{
    // taraf strings start at Sa in the 4th octave and climb through the raga's notes
    int start = 60 + tuning.getTonic();
    if (start > 65)
        start -= 12;

    numActive = 0;
    for (int k = 0; k < 30 && numActive < kStrings; ++k)
    {
        const int note = start + k;
        if (! tuning.isAllowed (note))
            continue;

        auto& s = strings[static_cast<size_t> (numActive++)];
        s.setFrequency (midiToHz (tuning.pitchOf (note)));
        s.setDecay (3.5f);
        s.setDamping (0.45f);
        s.setJawari (0.35f);
    }
}

void SympatheticBank::process (const float* input, float* left, float* right, int numSamples, float amount) noexcept
{
    if (numActive == 0)
        return;

    constexpr float inputGain = 0.004f;
    const float outGain = amount * 0.9f;

    for (int n = 0; n < numSamples; ++n)
    {
        const float in = input[n] * inputGain;
        float l = 0.0f, r = 0.0f;
        for (int i = 0; i < numActive; ++i)
        {
            const float v = strings[static_cast<size_t> (i)].tick (in);
            l += v * panL[static_cast<size_t> (i)];
            r += v * panR[static_cast<size_t> (i)];
        }
        left[n]  += l * outGain;
        right[n] += r * outGain;
    }
}

//==============================================================================
void TanpuraDrone::prepare (float sampleRate)
{
    sr = sampleRate;
    const float pans[4] = { -0.35f, -0.12f, 0.12f, 0.35f };
    for (size_t i = 0; i < strings.size(); ++i)
    {
        strings[i].prepare (sampleRate);
        panGains (pans[i], panL[i], panR[i]);
    }
    dcL.setSampleRate (sampleRate);
    dcR.setSampleRate (sampleRate);
    rng.seed (0x51A7u);
    reset();
}

void TanpuraDrone::reset() noexcept
{
    for (auto& s : strings)
        s.reset();
    dcL.reset();
    dcR.reset();
    clock = 0.0;
    nextString = 0;
    recorded.reset();
    modelRinging = hadRecordedCycle = usedRecordedSource = false;
    acousticMix = 0.0f;
    lastSaNote = lastFirst = -1;
    levelSmoothed = 0.0f;
    wasOn = false;
}

void TanpuraDrone::process (float* left, float* right, int numSamples, const EngineParams& p, int tonic, float /*tone*/) noexcept
{
    if (! p.droneOn && ! wasOn)
        return;

    const bool starting = p.droneOn && ! wasOn;
    wasOn = true;

    // Sa of the drone sits in the 3rd octave (male tanpura range)
    const int saNote = tonic <= 5 ? 48 + tonic : 36 + tonic;
    const float sa = midiToHz (static_cast<float> (saNote));
    const float firstRatios[4] = { 3.0f / 4.0f, 2.0f / 3.0f, 15.0f / 16.0f, 1.0f };
    const float freqs[4] = { sa * firstRatios[std::clamp (p.droneFirst, 0, 3)],
                             sa * 1.0003f, sa * 0.9997f, sa * 0.5f };

    if (lastSaNote != saNote || lastFirst != p.droneFirst)
    {
        for (size_t i = 0; i < strings.size(); ++i)
        {
            strings[i].setFrequency (freqs[i]);
            strings[i].setDecay (i == 3 ? 12.0f : 9.0f);
            strings[i].setDamping (0.55f);
            strings[i].setJawari (0.85f);
        }
        lastSaNote = saNote;
        lastFirst = p.droneFirst;
    }

    const float cycle = std::clamp (p.droneCycle, 1.0f, 20.0f);
    const bool recordedCycle = recorded.selectCycle (p.acoustic ? p.droneFirst : -1, sa, cycle, sr);
    const bool recordedSource = p.acoustic && (recordedCycle || recorded.hasStrings());
    if (starting || (! recordedCycle && (hadRecordedCycle || recordedSource != usedRecordedSource)))
    {
        // When leaving a continuously played recording, start the first new
        // string during its fade rather than waiting for the next scheduled pluck.
        clock = 0.0;
        nextString = 0;
    }
    if (starting) acousticMix = recordedSource ? 1.0f : 0.0f;
    hadRecordedCycle = recordedCycle;
    usedRecordedSource = recordedSource;
    const float sourceRamp = 1.0f / (0.045f * sr);
    const float offsets[4] = { 0.0f, 0.22f, 0.44f, 0.66f };
    const float target = p.droneOn ? p.droneLevel : 0.0f;
    const float smooth = 1.0f - std::exp (-1.0f / (0.05f * sr));
    const double dt = 1.0 / sr;

    for (int n = 0; n < numSamples; ++n)
    {
        if (p.droneOn)
        {
            if (nextString < 4 && clock >= offsets[nextString] * cycle)
            {
                auto& s = strings[static_cast<size_t> (nextString)];
                const float strength = 0.22f * (0.9f + 0.1f * rng.next01());
                if (! recordedCycle && (! recordedSource || ! recorded.pluck (nextString, freqs[nextString], strength, sr)))
                {
                    s.pluck (strength, 0.35f, 0.25f, rng);
                    modelRinging = true;
                }
                ++nextString;
            }

            clock += dt;
            if (clock >= cycle)
            {
                clock -= cycle;
                nextString = 0;
            }
        }

        levelSmoothed += (target - levelSmoothed) * smooth;

        float l = 0.0f, r = 0.0f;
        if (modelRinging)
        {
            for (size_t i = 0; i < strings.size(); ++i)
            {
                const float v = strings[i].tick();
                l += v * panL[i];
                r += v * panR[i];
            }
        }

        float sampledL = 0.0f, sampledR = 0.0f;
        recorded.tick (sampledL, sampledR);
        if (recordedSource)
            acousticMix = std::min (1.0f, acousticMix + sourceRamp);
        else
            acousticMix = std::max (0.0f, acousticMix - sourceRamp);
        l = l * (1.0f - acousticMix) + sampledL * acousticMix;
        r = r * (1.0f - acousticMix) + sampledR * acousticMix;
        left[n]  += dcL.process (l) * levelSmoothed * 2.5f;
        right[n] += dcR.process (r) * levelSmoothed * 2.5f;
    }

    if (p.acoustic && modelRinging)
        modelRinging = std::any_of (strings.begin(), strings.end(), [] (const KarplusString& string)
        {
            return string.getEnvelope() > 1.0e-6f;
        });

    if (! p.droneOn && levelSmoothed < 1.0e-4f)
        reset();
}

//==============================================================================
void Engine::prepare (double sampleRate, int maxBlockSize)
{
    sr = sampleRate;
    const auto fsr = static_cast<float> (sampleRate);

    for (auto& v : plucks) v.prepare (fsr);
    for (auto& v : drums)  v.prepare (fsr);
    for (auto& v : reeds)  v.prepare (fsr);
    wind.prepare (fsr);
    melody.prepare (fsr);
    heldNotes.reserve (128);
    sympathetic.prepare (fsr);
    drone.prepare (fsr);
    taalPlayer.prepare (fsr);

    dryMono.assign (static_cast<size_t> (std::max (maxBlockSize, kControlBlock)), 0.0f);
    rng.seed (0xC0FFEEu);

    tuning.set (params.tonic, params.raga, params.just);
    sympathetic.retune (tuning);
    reset();
}

void Engine::reset()
{
    for (auto& v : plucks) v.reset();
    for (auto& v : drums)  v.reset();
    for (auto& v : reeds)  v.reset();
    wind.reset();
    melody.reset();
    sympathetic.reset();
    drone.reset();
    taalPlayer.reset();
    drumTakes.fill (0);
    keysDown.fill (false);
    sustainDown = false;
    bend = mod = vibratoPhase = 0.0f;
    heldNotes.clear();
    sustained.fill (false);
    for (int i = 0; i < 128; ++i)
        noteMap[static_cast<size_t> (i)] = i;
}

void Engine::setParams (const EngineParams& p)
{
    const bool wasMono = isMonoLegato();
    const bool voiceSourceChanged = p.instrument != params.instrument || p.acoustic != params.acoustic;
    const bool tuningChanged = p.tonic != params.tonic || p.raga != params.raga || p.just != params.just;

    params = p;
    params.instrument = std::clamp (params.instrument, 0, kNumInstruments - 1);

    if (tuningChanged)
    {
        tuning.set (params.tonic, params.raga, params.just);
        sympathetic.retune (tuning);
    }

    // A change between polyphonic and monophonic voice routing invalidates the
    // held-note stack. Clear old voices rather than orphan their note-offs.
    if (voiceSourceChanged || wasMono != isMonoLegato())
    {
        for (auto& v : plucks) v.reset();
        for (auto& v : drums)  v.reset();
        for (auto& v : reeds)  v.reset();
        wind.reset();
        melody.reset();
        sympathetic.reset();
        heldNotes.clear();
        keysDown.fill (false);
        sustained.fill (false);
    }
}

ToneSettings Engine::toneSettings() const noexcept
{
    return { clamp01 (params.tone), clamp01 (params.decay), clamp01 (params.character) };
}

int Engine::mapNote (int note) const noexcept
{
    return familyOf (getInstrument()) == Family::Drum ? note : tuning.snap (note);
}

bool Engine::usesSampledMelody() const noexcept
{
    return params.acoustic && AcousticMelody::supports (getInstrument());
}

bool Engine::isMonoLegato() const noexcept
{
    const auto inst = getInstrument();
    if (familyOf (inst) == Family::Wind)
        return true;
    return (inst == Instrument::Sitar || inst == Instrument::Sarod) && params.glideMs > 0.5f;
}

//==============================================================================
void Engine::noteOn (int note, float velocity)
{
    if (note < 0 || note > 127)
        return;
    if (velocity <= 0.0f)
    {
        noteOff (note);
        return;
    }

    velocity = clamp01 (velocity);
    const int mapped = mapNote (note);
    const auto key = static_cast<size_t> (note);
    if (keysDown[key] && noteMap[key] != mapped)
        noteOff (note); // release the old mapped pitch on a retrigger after retuning
    keysDown[key] = true;
    noteMap[key] = mapped;
    sustained[static_cast<size_t> (mapped)] = false;
    ++noteCounter;

    const auto inst = getInstrument();
    const auto ts = toneSettings();

    if (usesSampledMelody())
    {
        if (isMonoLegato())
            monoNoteOn (note, mapped, velocity);
        else
            melody.noteOn (inst, mapped, tuning.pitchOf (mapped), velocity, false, false);
        return;
    }

    switch (familyOf (inst))
    {
        case Family::Drum:
        {
            const Bol& bol = getBol (inst == Instrument::Tabla ? DrumKind::Tabla : DrumKind::Dholak, note);
            if (bol.chokeTreble || bol.chokeBass)
                for (auto& v : drums)
                    if (v.isActive())
                        v.choke (bol.chokeTreble, bol.chokeBass);

            DrumVoice::Settings s;
            s.kind = inst == Instrument::Tabla ? DrumKind::Tabla : DrumKind::Dholak;
            const int t = tuning.getTonic();
            const int dayanNote = t <= 6 ? 60 + t : 48 + t;
            s.trebleFreq = midiToHz (static_cast<float> (dayanNote));
            const float bassTune = (params.character - 0.5f) * 12.0f;
            s.bassFreq = s.trebleFreq / (s.kind == DrumKind::Tabla ? 2.75f : 2.4f) * std::exp2 (bassTune / 12.0f);
            s.tone = params.tone;
            s.acoustic = params.acoustic;
            s.take = drumTakes[static_cast<size_t> (note % 12)]++;
            s.decayScale = lerp (0.4f, 2.0f, params.decay);

            const int idx = allocate (drums, [] (const DrumVoice&) { return false; });
            drums[static_cast<size_t> (idx)].trigger (note, velocity, s, noteCounter, rng);
            break;
        }

        case Family::Wind:
        case Family::Pluck:
        {
            if (isMonoLegato())
            {
                monoVelocity = velocity;
                monoNoteOn (note, mapped, velocity);
                break;
            }

            // re-pluck a string that is already sounding this note (santoor tremolo, repeated notes)
            int idx = -1;
            for (int i = 0; i < kMaxVoices; ++i)
                if (plucks[static_cast<size_t> (i)].isActive() && plucks[static_cast<size_t> (i)].getNote() == mapped)
                    idx = i;

            if (idx < 0)
                idx = allocate (plucks, [] (const PluckVoice& v) { return v.isReleased(); });

            plucks[static_cast<size_t> (idx)].start (pluckKind (inst), mapped, tuning.pitchOf (mapped), velocity, ts, noteCounter, rng);
            break;
        }

        case Family::Reed:
        {
            int idx = -1;
            for (int i = 0; i < kMaxVoices; ++i)
                if (reeds[static_cast<size_t> (i)].isActive() && reeds[static_cast<size_t> (i)].getNote() == mapped)
                    idx = i;
            if (idx < 0)
                idx = allocate (reeds, [] (const ReedVoice& v) { return v.isReleased(); });

            reeds[static_cast<size_t> (idx)].start (mapped, tuning.pitchOf (mapped), velocity, noteCounter, rng);
            break;
        }
    }
}

void Engine::monoNoteOn (int note, int mapped, float velocity)
{
    heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), note), heldNotes.end());
    heldNotes.push_back (note);
    const bool legato = heldNotes.size() > 1;
    const float pitch = tuning.pitchOf (mapped);
    const auto inst = getInstrument();

    if (usesSampledMelody())
    {
        melody.noteOn (inst, mapped, pitch, velocity, true, legato);
        return;
    }

    if (familyOf (inst) == Family::Wind)
    {
        wind.start (inst == Instrument::Bansuri ? WindVoice::Kind::Bansuri : WindVoice::Kind::Shehnai,
                    pitch, velocity, legato && wind.isGateOn());
        return;
    }

    auto& v = plucks[0];
    if (legato && v.isActive() && ! v.isReleased())
    {
        // meend: slide the sounding string to the new note without re-plucking
        v.setTargetPitch (pitch);
        v.setNote (mapped);
    }
    else
    {
        v.start (pluckKind (inst), mapped, pitch, velocity, toneSettings(), noteCounter, rng);
    }
}

void Engine::monoNoteOff()
{
    const auto inst = getInstrument();
    const bool isWind = familyOf (inst) == Family::Wind;

    if (! heldNotes.empty())
    {
        const int back = noteMap[static_cast<size_t> (heldNotes.back())];
        const float pitch = tuning.pitchOf (back);
        if (usesSampledMelody())
            melody.retarget (back, pitch);
        else if (isWind)
            wind.setTargetPitch (pitch);
        else
        {
            plucks[0].setTargetPitch (pitch);
            plucks[0].setNote (back);
        }
        return;
    }

    if (usesSampledMelody())
        melody.releaseAll();
    else if (isWind)
        wind.release();
    else
        plucks[0].release();
}

void Engine::noteOff (int note)
{
    if (note < 0 || note > 127)
        return;

    const auto key = static_cast<size_t> (note);
    if (! keysDown[key])
        return; // unmatched note-off or a voice routing change
    keysDown[key] = false;
    const int mapped = noteMap[key];
    const auto fam = familyOf (getInstrument());

    if (fam == Family::Drum)
        return;

    if (isMonoLegato())
    {
        const auto it = std::find (heldNotes.begin(), heldNotes.end(), note);
        if (it == heldNotes.end())
            return;
        const bool wasLast = (it + 1) == heldNotes.end();
        heldNotes.erase (it);
        if (wasLast || heldNotes.empty())
            monoNoteOff();
        return;
    }

    // Two distinct physical keys may snap to the same raga pitch. Keep it
    // sounding until the last key assigned to that pitch is released.
    for (size_t k = 0; k < keysDown.size(); ++k)
        if (keysDown[k] && noteMap[k] == mapped)
            return;

    if (sustainDown)
    {
        sustained[static_cast<size_t> (mapped)] = true;
        return;
    }

    if (usesSampledMelody())
        melody.release (mapped);
    else if (fam == Family::Pluck)
    {
        for (auto& v : plucks)
            if (v.isActive() && v.getNote() == mapped && ! v.isReleased())
                v.release();
    }
    else if (fam == Family::Reed)
    {
        for (auto& v : reeds)
            if (v.isActive() && v.getNote() == mapped && ! v.isReleased())
                v.release();
    }
}

void Engine::pitchBend (float normalised) { bend = std::clamp (normalised, -1.0f, 1.0f); }
void Engine::modWheel (float value01)     { mod = clamp01 (value01); }

void Engine::sustainPedal (bool down)
{
    sustainDown = down;
    if (down)
        return;

    for (int n = 0; n < 128; ++n)
    {
        if (! sustained[static_cast<size_t> (n)])
            continue;
        sustained[static_cast<size_t> (n)] = false;
        melody.release (n);
        for (auto& v : plucks)
            if (v.isActive() && v.getNote() == n)
                v.release();
        for (auto& v : reeds)
            if (v.isActive() && v.getNote() == n)
                v.release();
    }
}

void Engine::allNotesOff()
{
    for (auto& v : plucks) if (v.isActive()) v.release();
    for (auto& v : reeds)  if (v.isActive()) v.release();
    wind.release();
    melody.releaseAll();
    heldNotes.clear();
    keysDown.fill (false);
    sustained.fill (false);
    sustainDown = false;
}

int Engine::getActiveVoiceCount() const noexcept
{
    int count = melody.activeCount() + (wind.isActive() ? 1 : 0);
    for (auto& v : plucks) count += v.isActive() ? 1 : 0;
    for (auto& v : drums)  count += v.isActive() ? 1 : 0;
    for (auto& v : reeds)  count += v.isActive() ? 1 : 0;
    return count;
}

//==============================================================================
void Engine::render (float* left, float* right, int numSamples)
{
    int offset = 0;
    while (offset < numSamples)
    {
        const int len = std::min (kControlBlock, numSamples - offset);
        renderBlock (left + offset, right + offset, len);
        offset += len;
    }
}

void Engine::renderBlock (float* left, float* right, int numSamples)
{
    const auto fsr = static_cast<float> (sr);
    const auto inst = getInstrument();
    const auto fam = familyOf (inst);
    const auto ts = toneSettings();

    const float bendSemis = bend * static_cast<float> (params.bendRange);

    const float vibratoRate = inst == Instrument::Shehnai ? 6.0f : 5.3f;
    vibratoPhase += kTwoPi * vibratoRate * static_cast<float> (numSamples) / fsr;
    if (vibratoPhase > kTwoPi)
        vibratoPhase -= kTwoPi;
    const float lfo = std::sin (vibratoPhase);

    const float glideCoeff = params.glideMs > 0.5f
                                 ? 1.0f - std::exp (-static_cast<float> (numSamples) / (params.glideMs * 0.001f * fsr))
                                 : 1.0f;

    float* dry = dryMono.data();
    std::fill (dry, dry + numSamples, 0.0f);

    if (usesSampledMelody())
    {
        float depth = 0.0f;
        if (fam == Family::Wind)
            depth = params.vibrato * 0.35f + mod * 0.9f;
        if (fam == Family::Pluck)
            depth = params.vibrato * 0.08f + mod * 0.7f;

        melody.render (dry, numSamples, ts, bendSemis + lfo * depth, glideCoeff);
        for (int n = 0; n < numSamples; ++n)
        {
            left[n]  += dry[n] * 0.75f;
            right[n] += dry[n] * 0.75f;
        }
        const float amount = params.sympathetic * sympatheticScale (inst);
        if (fam == Family::Pluck && amount > 0.0f)
            sympathetic.process (dry, left, right, numSamples, amount);
    }
    else switch (fam)
    {
        case Family::Pluck:
        {
            const float pitchMod = bendSemis + lfo * (mod * 0.7f + params.vibrato * 0.08f);
            for (auto& v : plucks)
            {
                if (! v.isActive())
                    continue;
                v.glide (glideCoeff);
                v.update (ts, pitchMod);
                v.render (dry, numSamples);
            }

            for (int n = 0; n < numSamples; ++n)
            {
                left[n]  += dry[n] * 0.75f;
                right[n] += dry[n] * 0.75f;
            }

            const float amount = params.sympathetic * sympatheticScale (inst);
            if (amount > 0.0f)
                sympathetic.process (dry, left, right, numSamples, amount);
            break;
        }

        case Family::Drum:
        {
            const float bassPitch = mod * 7.0f + bendSemis;
            for (auto& v : drums)
                v.render (left, right, numSamples, bassPitch);
            break;
        }

        case Family::Wind:
        {
            if (wind.isActive())
            {
                wind.glide (glideCoeff);
                const float depth = wind.getVibratoRamp() * params.vibrato * 0.35f + mod * 0.9f;
                wind.update (ts, bendSemis + lfo * depth, numSamples);
                wind.render (dry, numSamples, rng);
            }
            for (int n = 0; n < numSamples; ++n)
            {
                left[n]  += dry[n] * 0.75f;
                right[n] += dry[n] * 0.75f;
            }
            break;
        }

        case Family::Reed:
        {
            for (auto& v : reeds)
            {
                if (! v.isActive())
                    continue;
                v.update (ts, bendSemis);
                v.render (dry, numSamples);
            }
            for (int n = 0; n < numSamples; ++n)
            {
                left[n]  += dry[n] * 0.75f;
                right[n] += dry[n] * 0.75f;
            }
            break;
        }
    }

    drone.process (left, right, numSamples, params, tuning.getTonic(), params.tone);

    TaalSettings ts2;
    ts2.on = params.taalOn;
    ts2.acoustic = params.acoustic;
    ts2.taal = std::clamp (params.taal, 0, kNumTaals - 1);
    ts2.kind = params.taalDrum == 1 ? DrumKind::Dholak : DrumKind::Tabla;
    ts2.level = params.taalLevel;
    ts2.variation = params.taalVariation;
    ts2.matrasPerQuarter = params.taalMatrasPerQuarter;
    ts2.followHost = params.taalFollowHost;
    ts2.freeTempo = params.taalTempo;
    ts2.tonic = tuning.getTonic();
    taalPlayer.process (left, right, numSamples, ts2);
}

} // namespace svar
