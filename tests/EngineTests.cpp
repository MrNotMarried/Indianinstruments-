// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Headless tests for the DSP engine (no JUCE needed).
//   opensvar_tests            run the tests
//   opensvar_tests <dir>      also render a demo WAV of every instrument into <dir>

#include "../src/dsp/Engine.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <string>

using namespace svar;

namespace
{
int failures = 0;

#define CHECK(cond, ...)                                          \
    do {                                                          \
        if (! (cond)) {                                           \
            ++failures;                                           \
            std::printf ("  FAIL %s:%d: ", __FILE__, __LINE__);   \
            std::printf (__VA_ARGS__);                            \
            std::printf ("\n");                                   \
        }                                                         \
    } while (0)

struct Stereo
{
    std::vector<float> l, r;
    double sr = 48000.0;
    size_t size() const { return l.size(); }
};

/** Event-driven render helper. */
struct Session
{
    Engine engine;
    Stereo out;
    double sr;

    explicit Session (EngineParams p, double sampleRate = 48000.0) : sr (sampleRate)
    {
        engine.prepare (sampleRate, 512);
        engine.setParams (p);
        out.sr = sampleRate;
    }

    void run (double seconds)
    {
        const auto n = static_cast<size_t> (seconds * sr);
        const size_t start = out.l.size();
        out.l.resize (start + n, 0.0f);
        out.r.resize (start + n, 0.0f);
        size_t done = 0;
        while (done < n)
        {
            const int block = static_cast<int> (std::min<size_t> (256, n - done));
            engine.render (out.l.data() + start + done, out.r.data() + start + done, block);
            done += static_cast<size_t> (block);
        }
    }
};

bool allFinite (const Stereo& s)
{
    for (size_t i = 0; i < s.size(); ++i)
        if (! std::isfinite (s.l[i]) || ! std::isfinite (s.r[i]))
            return false;
    return true;
}

float peak (const Stereo& s, double from = 0, double to = 1.0e9)
{
    float p = 0;
    const auto a = static_cast<size_t> (from * s.sr), b = std::min (s.size(), static_cast<size_t> (to * s.sr));
    for (size_t i = a; i < b; ++i)
        p = std::max ({ p, std::abs (s.l[i]), std::abs (s.r[i]) });
    return p;
}

float rms (const Stereo& s, double from, double to)
{
    double acc = 0;
    const auto a = static_cast<size_t> (from * s.sr), b = std::min (s.size(), static_cast<size_t> (to * s.sr));
    for (size_t i = a; i < b; ++i)
        acc += 0.5 * (s.l[i] * s.l[i] + s.r[i] * s.r[i]);
    return b > a ? static_cast<float> (std::sqrt (acc / static_cast<double> (b - a))) : 0.0f;
}

/** Fundamental frequency by normalised autocorrelation with parabolic refinement. */
double estimatePitch (const Stereo& s, double from, double dur, double fMin = 50, double fMax = 1500)
{
    const auto a = static_cast<size_t> (from * s.sr);
    const auto n = static_cast<size_t> (dur * s.sr);
    std::vector<double> x (n);
    for (size_t i = 0; i < n; ++i)
        x[i] = s.l[a + i] + s.r[a + i];

    const int minLag = static_cast<int> (s.sr / fMax), maxLag = static_cast<int> (s.sr / fMin);
    std::vector<double> c (static_cast<size_t> (maxLag + 2), 0.0);
    const size_t w = n - static_cast<size_t> (maxLag) - 2;

    for (int lag = minLag; lag <= maxLag + 1; ++lag)
    {
        double num = 0, e1 = 0, e2 = 0;
        for (size_t i = 0; i < w; ++i)
        {
            num += x[i] * x[i + static_cast<size_t> (lag)];
            e1 += x[i] * x[i];
            e2 += x[i + static_cast<size_t> (lag)] * x[i + static_cast<size_t> (lag)];
        }
        c[static_cast<size_t> (lag)] = num / std::sqrt (e1 * e2 + 1e-20);
    }

    // first peak that is close to the global maximum (avoids octave errors)
    double best = -1;
    for (int lag = minLag + 1; lag <= maxLag; ++lag)
        best = std::max (best, c[static_cast<size_t> (lag)]);

    for (int lag = minLag + 1; lag <= maxLag; ++lag)
    {
        const double y0 = c[static_cast<size_t> (lag - 1)], y1 = c[static_cast<size_t> (lag)], y2 = c[static_cast<size_t> (lag + 1)];
        if (y1 >= y0 && y1 >= y2 && y1 > 0.9 * best)
        {
            const double denom = y0 - 2 * y1 + y2;
            const double shift = std::abs (denom) > 1e-12 ? 0.5 * (y0 - y2) / denom : 0.0;
            return s.sr / (lag + shift);
        }
    }
    return 0;
}

double cents (double f, double ref) { return 1200.0 * std::log2 (f / ref); }

void writeWav (const std::string& path, const Stereo& s)
{
    std::ofstream f (path, std::ios::binary);
    auto u32 = [&] (uint32_t v) { f.write (reinterpret_cast<const char*> (&v), 4); };
    auto u16 = [&] (uint16_t v) { f.write (reinterpret_cast<const char*> (&v), 2); };
    const auto frames = static_cast<uint32_t> (s.size());
    const auto rate = static_cast<uint32_t> (s.sr);
    f.write ("RIFF", 4); u32 (36 + frames * 4); f.write ("WAVE", 4);
    f.write ("fmt ", 4); u32 (16); u16 (1); u16 (2); u32 (rate); u32 (rate * 4); u16 (4); u16 (16);
    f.write ("data", 4); u32 (frames * 4);
    for (size_t i = 0; i < s.size(); ++i)
        for (float v : { s.l[i], s.r[i] })
            u16 (static_cast<uint16_t> (static_cast<int16_t> (std::clamp (v, -1.0f, 1.0f) * 32767.0f)));
}

EngineParams paramsFor (Instrument inst)
{
    EngineParams p;
    p.instrument = static_cast<int> (inst);
    return p;
}

//==============================================================================
void testEveryInstrumentIsSaneAndStops()
{
    std::printf ("every instrument: finite, audible, bounded, voices end\n");
    for (int i = 0; i < kNumInstruments; ++i)
    {
        Session s (paramsFor (static_cast<Instrument> (i)));
        for (int note : { 60, 64, 67 })
            s.engine.noteOn (note, 0.9f);
        s.run (1.0);
        for (int note : { 60, 64, 67 })
            s.engine.noteOff (note);
        s.run (1.0);

        const char* name = kInstrumentNames[i];
        CHECK (allFinite (s.out), "%s produced NaN/Inf", name);
        CHECK (rms (s.out, 0.0, 0.5) > 0.005f, "%s too quiet: rms %f", name, rms (s.out, 0.0, 0.5));
        CHECK (peak (s.out) < 1.2f, "%s too loud: peak %f", name, peak (s.out));

        s.run (25.0);
        CHECK (s.engine.getActiveVoiceCount() == 0, "%s voices did not end (%d active)", name, s.engine.getActiveVoiceCount());
        CHECK (rms (s.out, 26.0, 27.0) < 1.0e-4f, "%s not silent at the end: %f", name, rms (s.out, 26.0, 27.0));
        std::printf ("  %-10s rms %.3f peak %.3f\n", name, rms (s.out, 0.0, 0.5), peak (s.out));
    }
}

void testPitchAccuracy()
{
    std::printf ("pitch accuracy (12-TET)\n");
    const Instrument insts[] = { Instrument::Sitar, Instrument::Sarod, Instrument::Santoor, Instrument::Tanpura,
                                 Instrument::Bansuri, Instrument::Shehnai, Instrument::Harmonium };
    for (auto inst : insts)
    {
        for (int note : { 48, 57, 69, 76 })
        {
            auto p = paramsFor (inst);
            p.character = 0.0f; // no jawari / detune / beating
            p.vibrato = 0.0f;
            p.sympathetic = 0.0f;
            Session s (p);
            s.engine.noteOn (note, 0.8f);
            s.run (0.9);
            const double f = estimatePitch (s.out, 0.5, 0.35);
            const double ref = midiToHz (static_cast<float> (note));
            const double err = cents (f, ref);
            CHECK (std::abs (err) < 6.0, "%s note %d: %.2f Hz vs %.2f Hz (%.1f cents)",
                   kInstrumentNames[static_cast<int> (inst)], note, f, ref, err);
        }
    }
}

void testJustIntonationAndRaga()
{
    std::printf ("shruti tuning and raga snapping\n");
    {
        auto p = paramsFor (Instrument::Harmonium);
        p.character = 0.0f;
        p.just = true;
        p.tonic = 0; // C
        Session s (p);
        s.engine.noteOn (64, 0.8f); // Ga -> 5/4
        s.run (0.8);
        const double f = estimatePitch (s.out, 0.4, 0.35);
        const double expected = midiToHz (60.0f) * 5.0 / 4.0;
        CHECK (std::abs (cents (f, expected)) < 4.0, "just Ga %.2f Hz, expected %.2f Hz", f, expected);
    }
    {
        Tuning t;
        t.set (0, 11, false); // Bhupali on C: S R G P D
        CHECK (std::string (kRagas[11].name) == "Bhupali", "raga table order changed");
        CHECK (t.snap (65) == 64, "F should snap to E in Bhupali, got %d", t.snap (65));
        CHECK (t.snap (66) == 67, "F# should snap to G in Bhupali, got %d", t.snap (66));
        CHECK (t.snap (71) == 72, "B should snap up to Sa in Bhupali, got %d", t.snap (71));
        CHECK (t.snap (62) == 62, "D is in Bhupali");
        t.set (2, 2, false); // Yaman on D: tivra Ma = G#
        CHECK (t.isAllowed (68) && ! t.isAllowed (67), "Yaman on D should contain G# not G");
    }
    {
        // a snapped note must still be released by its original note-off
        auto p = paramsFor (Instrument::Harmonium);
        p.raga = 11;
        Session s (p);
        s.engine.noteOn (65, 0.8f);
        s.run (0.3);
        s.engine.noteOff (65);
        s.run (4.0);
        CHECK (s.engine.getActiveVoiceCount() == 0, "snapped note was not released");
    }
}

void testMeendGlide()
{
    std::printf ("meend: legato glide on sitar and bansuri\n");
    for (auto inst : { Instrument::Sitar, Instrument::Bansuri })
    {
        auto p = paramsFor (inst);
        p.glideMs = 120.0f;
        p.character = 0.0f;
        p.vibrato = 0.0f;
        p.sympathetic = 0.0f;
        p.decay = 1.0f;
        Session s (p);
        s.engine.noteOn (57, 0.9f);
        s.run (0.4);
        s.engine.noteOn (60, 0.9f); // legato: slide up a minor third
        s.run (0.9);
        const double f = estimatePitch (s.out, 0.95, 0.3);
        CHECK (std::abs (cents (f, midiToHz (60.0f))) < 8.0, "%s glide target %.2f Hz vs %.2f",
               kInstrumentNames[static_cast<int> (inst)], f, midiToHz (60.0f));
        CHECK (s.engine.getActiveVoiceCount() == 1, "%s legato should be monophonic", kInstrumentNames[static_cast<int> (inst)]);

        s.engine.noteOff (60); // back to the held note
        s.run (0.8);
        const double f2 = estimatePitch (s.out, 1.65, 0.3);
        CHECK (std::abs (cents (f2, midiToHz (57.0f))) < 8.0, "%s glide back %.2f Hz vs %.2f",
               kInstrumentNames[static_cast<int> (inst)], f2, midiToHz (57.0f));
    }
}

void testDrums()
{
    std::printf ("tabla / dholak: every bol\n");
    for (auto inst : { Instrument::Tabla, Instrument::Dholak })
    {
        for (int pc = 0; pc < 12; ++pc)
        {
            Session s (paramsFor (inst));
            s.engine.noteOn (48 + pc, 1.0f);
            s.run (0.5);
            const auto& bol = getBol (DrumKind::Tabla, pc);
            CHECK (allFinite (s.out), "%s %s NaN", kInstrumentNames[static_cast<int> (inst)], bol.name);
            CHECK (peak (s.out) > 0.02f, "%s %s silent (peak %f)", kInstrumentNames[static_cast<int> (inst)], bol.name, peak (s.out));
            CHECK (peak (s.out) < 1.2f, "%s %s too loud (peak %f)", kInstrumentNames[static_cast<int> (inst)], bol.name, peak (s.out));
        }

        // fast roll with mod wheel bend on the bayan
        Session s (paramsFor (inst));
        for (int i = 0; i < 64; ++i)
        {
            s.engine.modWheel (static_cast<float> (i % 16) / 15.0f);
            s.engine.noteOn (48 + (i * 5) % 12, 0.6f + 0.4f * static_cast<float> (i % 3) / 2.0f);
            s.run (0.06);
        }
        s.run (6.0);
        CHECK (allFinite (s.out) && peak (s.out) < 1.5f, "%s roll misbehaved (peak %f)", kInstrumentNames[static_cast<int> (inst)], peak (s.out));
        CHECK (s.engine.getActiveVoiceCount() == 0, "%s voices did not end", kInstrumentNames[static_cast<int> (inst)]);
    }
}

void testDroneAndSampleRates()
{
    std::printf ("tanpura drone and sample rates\n");
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        auto p = paramsFor (Instrument::Sitar);
        p.droneOn = true;
        p.tonic = 1; // C#
        Session s (p, rate);
        s.run (6.0);
        CHECK (allFinite (s.out), "drone NaN at %.0f", rate);
        CHECK (rms (s.out, 1.0, 6.0) > 0.005f, "drone too quiet at %.0f: %f", rate, rms (s.out, 1.0, 6.0));
        CHECK (peak (s.out) < 1.0f, "drone too loud at %.0f: %f", rate, peak (s.out));

        // a dense, loud sitar passage with full jawari and sympathetic strings
        p.droneOn = false;
        p.character = 1.0f;
        p.sympathetic = 1.0f;
        p.decay = 1.0f;
        Session t (p, rate);
        for (int i = 0; i < 40; ++i)
        {
            t.engine.noteOn (48 + (i * 7) % 24, 1.0f);
            t.run (0.05);
        }
        t.run (2.0);
        CHECK (allFinite (t.out), "sitar NaN at %.0f", rate);
        CHECK (peak (t.out) < 2.0f, "sitar stack too loud at %.0f: %f", rate, peak (t.out));
        std::printf ("  %6.0f Hz: drone rms %.3f, dense sitar peak %.3f\n", rate, rms (s.out, 1.0, 6.0), peak (t.out));
    }
}

void testInstrumentSwitchMidNote()
{
    std::printf ("instrument switching while notes ring\n");
    Session s (paramsFor (Instrument::Sitar));
    for (int i = 0; i < kNumInstruments * 2; ++i)
    {
        auto p = paramsFor (static_cast<Instrument> (i % kNumInstruments));
        p.glideMs = (i % 3 == 0) ? 80.0f : 0.0f;
        s.engine.setParams (p);
        s.engine.noteOn (55 + i % 12, 0.9f);
        s.engine.pitchBend (static_cast<float> (i % 5) / 2.0f - 1.0f);
        s.run (0.1);
        s.engine.noteOff (55 + i % 12);
    }
    s.engine.allNotesOff();
    s.run (0.5);
    CHECK (allFinite (s.out), "NaN after switching");
}


//==============================================================================
/** Drives the engine block by block with a fake host transport. */
struct HostSim
{
    Session session;
    TransportInfo t;
    std::vector<StrokeEvent> log;

    HostSim (EngineParams p, double bpm, double startPpq, bool playing = true)
        : session (p)
    {
        t.valid = true;
        t.playing = playing;
        t.bpm = bpm;
        t.ppq = startPpq;
        session.engine.getTaalPlayer().log = &log;
    }

    void run (double seconds, int block = 512, double ppqError = 0.0)
    {
        const int blocks = static_cast<int> (seconds * session.sr / block);
        for (int b = 0; b < blocks; ++b)
        {
            session.engine.setTransport (t);
            session.run (static_cast<double> (block) / session.sr);
            if (t.playing)
                t.ppq += block * t.bpm / 60.0 / session.sr + ppqError;
        }
    }
};

EngineParams taalParams (int taal, float variation)
{
    auto p = paramsFor (Instrument::Sitar);
    p.taalOn = true;
    p.taal = taal;
    p.taalVariation = variation;
    return p;
}

void testMidiEdgeCases()
{
    std::printf ("MIDI edge cases: raga collisions, glide routing and boundary notes\n");
    for (int tonic = 0; tonic < 12; ++tonic)
        for (int raga = 0; raga < kNumRagas; ++raga)
        {
            Tuning t;
            t.set (tonic, raga, false);
            for (int note = 0; note < 128; ++note)
            {
                const int mapped = t.snap (note);
                CHECK (mapped >= 0 && mapped <= 127 && t.isAllowed (mapped),
                       "invalid snapped note: tonic %d raga %d note %d => %d", tonic, raga, note, mapped);
            }
        }

    for (bool acoustic : { false, true })
    {
        auto p = paramsFor (Instrument::Harmonium);
        p.acoustic = acoustic;
        p.raga = 11; // E and F both snap to E in C Bhupali
        Session chord (p);
        chord.engine.noteOn (64, 0.8f);
        chord.engine.noteOn (65, 0.8f);
        chord.run (0.2);
        chord.engine.noteOff (65);
        chord.run (2.0);
        CHECK (rms (chord.out, 1.6, 2.1) > 0.002f, "shared raga pitch must stay audible while E is held");
        chord.engine.noteOff (64);
        chord.run (8.0);
        CHECK (! chord.engine.getActiveVoiceCount(), "shared raga pitch must release after last key");

        p.instrument = static_cast<int> (Instrument::Bansuri);
        p.glideMs = 60.0f;
        Session mono (p);
        mono.engine.noteOn (64, 0.8f);
        mono.engine.noteOn (65, 0.8f);
        mono.run (0.2);
        mono.engine.noteOff (65);
        mono.run (2.0);
        CHECK (rms (mono.out, 1.6, 2.1) > 0.002f, "mono raga collision must not release the still-held key");
        mono.engine.noteOff (64);
        mono.run (8.0);
        CHECK (! mono.engine.getActiveVoiceCount(), "mono collision must release after last key");

        p.instrument = static_cast<int> (Instrument::Sitar);
        p.glideMs = 0.0f;
        Session sitar (p);
        sitar.engine.noteOn (64, 0.8f);
        sitar.run (0.1);
        p.glideMs = 90.0f;
        sitar.engine.setParams (p);
        CHECK (! sitar.engine.getActiveVoiceCount(), "poly to mono must clear incompatible voices");
        sitar.engine.noteOff (64);
        sitar.engine.noteOn (67, 0.8f);
        sitar.run (0.1);
        p.glideMs = 0.0f;
        sitar.engine.setParams (p);
        CHECK (! sitar.engine.getActiveVoiceCount(), "mono to poly must clear incompatible voices");
        sitar.engine.noteOff (67);
    }
}

void testTaalClockSwitch()
{
    auto p = taalParams (4, 0.0f);
    HostSim h (p, 120.0, 0.03);
    h.run (0.04, 128); // previous host position is less than 0.25 matra
    h.log.clear();
    p.taalFollowHost = false;
    h.session.engine.setParams (p);
    h.run (0.04, 128);
    CHECK (! h.log.empty() && h.log.front().matra == 0.0 && h.log.front().bol == 9,
           "switching host to free clock must start on sam even near PPQ zero");
}

void testCuedFills()
{
    std::printf ("one-shot fills to sam\n");
    for (int taal = 0; taal < kNumTaals; ++taal)
        for (int drum = 0; drum < 2; ++drum)
        {
            auto p = taalParams (taal, 0.0f);
            p.taalDrum = drum;
            const int len = getParsedTaal (taal).length();
            // Start just before the pickup. A duplicate command must not arm another cycle.
            HostSim h (p, 240.0, len - 2.25);
            h.session.engine.requestFillToSam();
            h.run (0.03, 128);
            CHECK (h.session.engine.isFillQueued(), "fill armed for taal %d drum %d", taal, drum);
            h.session.engine.requestFillToSam();
            h.run (0.8, 331);
            const int tabla[] = { 9, 0, 3, 11, 1, 8 };
            const int dholak[] = { 0, 4, 9, 4, 0, 4 };
            const double offsets[] = { -2, -1.5, -1, -0.75, -0.5, -0.25 };
            const auto first = std::find_if (h.log.begin(), h.log.end(), [len] (const auto& e) { return e.matra >= len - 2; });
            bool pickupAndLanding = h.log.end() - first >= 7;
            for (int i = 0; pickupAndLanding && i < 6; ++i)
                pickupAndLanding = first[i].matra == len + offsets[i]
                                && first[i].bol == (drum ? dholak : tabla)[i];
            CHECK (pickupAndLanding && first[6].matra == len && first[6].velocity == 1.0f
                   && first[6].bol == getParsedTaal (taal).matras.front().strokes[0],
                   "one complete pickup and native sam for taal %d drum %d", taal, drum);
            CHECK (! h.session.engine.isFillQueued(), "fill disarmed on sam");
        }

    // A cue in the last half matra leaves just the last subdivision; negative host PPQ is legal.
    HostSim late (taalParams (3, 0.0f), 120.0, -0.4);
    late.session.engine.requestFillToSam();
    late.run (0.3, 128);
    CHECK (late.log.size() == 2 && late.log[0].matra == -0.25 && late.log[1].matra == 0
           && late.log[1].bol == 5, "late Rupak pickup resolves to Tin at zero");
    late.run (3.6, 256);
    CHECK (std::none_of (late.log.begin() + std::min<size_t> (2, late.log.size()), late.log.end(),
                         [] (const auto& e) { return e.matra != std::floor (e.matra); }),
           "subsequent cycle uses the regular theka");

    // Cancel stale cues on edits to the clock/grid, transport, and rhythm selection.
    auto p = taalParams (5, 0.0f);
    HostSim h (p, 120.0, 0.0);
    auto arm = [&] { h.session.engine.requestFillToSam(); h.run (0.02, 128); };
    auto cancelled = [&] (const char* why)
    {
        h.run (0.02, 128);
        CHECK (! h.session.engine.isFillQueued(), "cue cancelled on %s", why);
    };
    arm(); h.t.ppq = 3.0; cancelled ("forward seek");
    arm(); h.t.ppq = 0.0; cancelled ("loop");
    arm(); h.t.playing = false; cancelled ("stop");
    arm(); CHECK (! h.session.engine.isFillQueued(), "ignore cues while stopped");
    h.t.playing = true;
    arm(); p.taal = 4; h.session.engine.setParams (p); cancelled ("taal change");
    arm(); p.taalMatrasPerQuarter = 2.0; h.session.engine.setParams (p); cancelled ("matra size change");
    arm(); p.taalDrum = 1; h.session.engine.setParams (p); cancelled ("drum change");
    arm(); p.taalFollowHost = false; h.session.engine.setParams (p); cancelled ("clock change");
    arm(); h.session.engine.cancelTaalFill(); cancelled ("explicit cancel");
    arm(); p.taalOn = false; h.session.engine.setParams (p); cancelled ("player off");
    arm(); CHECK (! h.session.engine.isFillQueued(), "ignore cues while taal is off");

    p = taalParams (5, 0.0f);
    p.taalFollowHost = false;
    p.taalTempo = 240.0;
    Session freeRun (p);
    std::vector<StrokeEvent> events;
    freeRun.engine.getTaalPlayer().log = &events;
    freeRun.engine.requestFillToSam();
    freeRun.run (1.5); // exactly one six-matra cycle
    freeRun.engine.requestFillToSam();
    freeRun.run (0.05);
    CHECK (events.size() == 11 && events[10].matra == 6 && events[10].velocity == 1.0f
           && freeRun.engine.isFillQueued(), "standalone pickup and re-cue on sam");
    freeRun.run (1.5);
    CHECK (events.size() == 21 && events.back().matra == 12 && events.back().velocity == 1.0f
           && ! freeRun.engine.isFillQueued(), "second free-tempo landing");
}

void testTaal()
{
    std::printf ("taal player\n");

    // every theka parses, matra counts match the names, vibhag markers line up
    for (int i = 0; i < kNumTaals; ++i)
    {
        const auto& t = getParsedTaal (i);
        const std::string name = kTaals[i].name;
        const int expected = std::stoi (name.substr (name.find ('(') + 1));
        CHECK (t.length() == expected, "%s has %d matras", kTaals[i].name, t.length());
        CHECK (t.markers.size() == t.vibhagStarts.size(), "%s marker count", kTaals[i].name);
        for (const auto& word : { std::string (kTaals[i].theka) })
        {
            std::string tok;
            for (char c : word + " ")
            {
                if (c == ' ' || c == '.' || c == '|')
                {
                    CHECK (tok.empty() || tok == "-" || bolIndexFromName (tok) >= 0, "%s: unknown bol '%s'", kTaals[i].name, tok.c_str());
                    tok.clear();
                }
                else
                    tok += c;
            }
        }
    }

    // free-running at 120 bpm, one matra per beat: Teentaal theka exactly on the grid
    {
        auto p = taalParams (0, 0.0f);
        p.taalFollowHost = false;
        p.taalTempo = 120.0;
        Session s (p);
        std::vector<StrokeEvent> log;
        s.engine.getTaalPlayer().log = &log;
        s.run (8.0 - 0.001);
        CHECK (log.size() == 16, "free Teentaal: %zu strokes in one cycle", log.size());
        const auto& theka = getParsedTaal (0);
        for (size_t i = 0; i < log.size() && i < 16; ++i)
        {
            CHECK (std::abs (log[i].matra - static_cast<double> (i)) < 1e-9, "stroke %zu at matra %f", i, log[i].matra);
            CHECK (log[i].bol == theka.matras[i].strokes[0], "stroke %zu bol %d", i, log[i].bol);
        }
        CHECK (allFinite (s.out) && rms (s.out, 0.0, 8.0) > 0.01f, "taal audible (rms %f)", rms (s.out, 0.0, 8.0));
        CHECK (peak (s.out) < 1.0f, "taal peak %f", peak (s.out));
    }

    // host sync: starting mid-cycle at ppq 3.5, the first stroke is matra 4 (Dha), on time
    {
        HostSim h (taalParams (0, 0.0f), 100.0, 3.5);
        h.run (1.0);
        CHECK (! h.log.empty() && std::abs (h.log[0].matra - 4.0) < 1e-9, "first synced stroke at %f",
               h.log.empty() ? -1.0 : h.log[0].matra);
        CHECK (! h.log.empty() && h.log[0].bol == 9, "first synced stroke should be Dha");

        // find the onset in the audio: the stroke is due 0.5 beat = 0.3 s after the start
        size_t onset = 0;
        for (size_t i = 0; i < h.session.out.size(); ++i)
            if (std::abs (h.session.out.l[i]) > 1.0e-4f) { onset = i; break; }
        const double onsetMs = 1000.0 * static_cast<double> (onset) / h.session.sr;
        CHECK (onsetMs > 299.0 && onsetMs < 303.0, "synced onset at %.2f ms, expected 300-301.5 ms", onsetMs);
    }

    // a loop in the host (jump back to bar 1) plays sam immediately, without doubling
    {
        HostSim h (taalParams (0, 0.0f), 120.0, 0.0);
        h.run (3.9);   // up to ppq 7.8
        const size_t before = h.log.size();
        h.t.ppq = 0.0; // loop back
        h.run (0.2);
        CHECK (h.log.size() > before && std::abs (h.log[before].matra) < 1e-9 && h.log[before].bol == 9,
               "loop restart should play Dha on sam");
        CHECK (before == 8, "8 strokes before the loop, got %zu", before);
    }

    // stopped transport: silence
    {
        HostSim h (taalParams (0, 0.5f), 120.0, 0.0, false);
        h.run (2.0);
        CHECK (h.log.empty(), "stopped host should not play (%zu strokes)", h.log.size());
        CHECK (rms (h.session.out, 0.0, 2.0) < 1.0e-6f, "stopped host should be silent");
    }

    // host clock drifting against ours: no double or missing strokes
    for (double drift : { 0.0004, -0.0004 })
    {
        HostSim h (taalParams (4, 0.0f), 97.0, 0.0);
        h.run (20.0, 333, drift);
        bool increasing = true;
        for (size_t i = 1; i < h.log.size(); ++i)
            increasing = increasing && h.log[i].matra > h.log[i - 1].matra;
        CHECK (increasing, "strokes must stay strictly ordered with drift %f", drift);
        const double lastPpq = h.t.ppq;
        const size_t expected = static_cast<size_t> (std::floor (lastPpq - 1e-9)) + 1; // Keherwa: one stroke per matra
        CHECK (h.log.size() == expected || h.log.size() + 1 == expected, "drift %f: %zu strokes, expected ~%zu",
               drift, h.log.size(), expected);
    }

    // variation: deterministic, adds strokes, and puts a tihai before sam
    {
        HostSim a (taalParams (0, 1.0f), 120.0, 0.0), b (taalParams (0, 1.0f), 120.0, 0.0);
        a.run (16.0);
        b.run (16.0, 256);
        // compare the two full cycles; the run ends right at the next sam, where rounding decides inclusion
        auto firstTwoCycles = [] (const std::vector<StrokeEvent>& log)
        {
            std::vector<StrokeEvent> out;
            for (const auto& e : log)
                if (e.matra < 31.5)
                    out.push_back (e);
            return out;
        };
        const auto la = firstTwoCycles (a.log), lb = firstTwoCycles (b.log);
        bool same = la.size() == lb.size();
        for (size_t i = 0; same && i < la.size(); ++i)
            same = std::abs (la[i].matra - lb[i].matra) < 1e-9 && la[i].bol == lb[i].bol;
        CHECK (same, "variation must be identical on every play (%zu vs %zu strokes)", a.log.size(), b.log.size());
        CHECK (a.log.size() > 40, "variation should add strokes (%zu in 2 cycles)", a.log.size());

        int tihaiRa = 0;
        for (const auto& e : a.log)
            if (e.matra >= 28.0 && e.matra < 32.0 && e.bol == 11)
                ++tihaiRa;
        CHECK (tihaiRa == 3, "tihai before the 3rd sam should contain three TitRaKeTa (Ra count %d)", tihaiRa);
    }

    // everything at once stays clean
    {
        auto p = taalParams (1, 0.8f);
        p.droneOn = true;
        p.taalDrum = 1;
        p.taalMatrasPerQuarter = 2.0;
        HostSim h (p, 140.0, -1.0);
        for (int i = 0; i < 30; ++i)
        {
            h.session.engine.noteOn (55 + (i * 5) % 17, 1.0f);
            h.run (0.1);
        }
        CHECK (allFinite (h.session.out), "taal + drone + sitar NaN");
        CHECK (peak (h.session.out) < 1.6f, "taal + drone + sitar too loud: %f", peak (h.session.out));
    }
}

//==============================================================================
void testAcousticPlayback()
{
    std::printf ("acoustic playback, release and source changes\n");
    for (int i = 0; i < kNumInstruments; ++i)
    {
        auto p = paramsFor (static_cast<Instrument> (i));
        p.acoustic = true;
        p.sympathetic = 0;
        Session s (p);
        s.engine.noteOn (61, 0.82f);
        s.run (0.5);
        CHECK (allFinite (s.out) && rms (s.out, 0.0, 0.5) > 0.001, "%s acoustic patch silent", kInstrumentNames[i]);
        s.engine.noteOff (61);
        s.run (12.0);
        CHECK (s.engine.getActiveVoiceCount() == 0, "%s acoustic voice stuck", kInstrumentNames[i]);
        s.engine.noteOn (61, 0.9f);
        s.run (0.05);
        p.acoustic = false;
        s.engine.setParams (p);
        CHECK (s.engine.getActiveVoiceCount() == 0, "%s left a voice after changing source", kInstrumentNames[i]);
    }

    auto p = paramsFor (Instrument::Harmonium);
    p.vibrato = p.sympathetic = 0.0f;
    Session model (p);
    model.engine.noteOn (64, 0.85f);
    model.run (0.5);
    p.acoustic = true;
    Session recorded (p);
    recorded.engine.noteOn (64, 0.85f);
    recorded.run (0.5);
    CHECK (recorded.out.l != model.out.l, "harmonium acoustic mode did not change the sound");
    recorded.engine.sustainPedal (true);
    recorded.engine.noteOff (64);
    recorded.run (3.0);
    CHECK (rms (recorded.out, 2.5, 3.5) > 0.003f, "recorded harmonium stops under sustain pedal");
    recorded.engine.sustainPedal (false);
    recorded.run (4.0);
    CHECK (recorded.engine.getActiveVoiceCount() == 0, "recorded harmonium sustain pedal stuck");

    for (auto inst : { Instrument::Sitar, Instrument::Shehnai })
    {
        auto q = paramsFor (inst);
        q.acoustic = true;
        q.glideMs = 100.0f;
        Session solo (q, 96000.0);
        solo.engine.noteOn (61, 0.8f);
        solo.run (0.15);
        solo.engine.noteOn (65, 0.9f);
        solo.run (0.15);
        solo.engine.noteOff (65);
        solo.run (0.1);
        CHECK (solo.engine.getActiveVoiceCount() == 1, "acoustic legato lost the held note");
        solo.engine.allNotesOff();
        solo.run (8.0);
        CHECK (allFinite (solo.out) && !solo.engine.getActiveVoiceCount(), "acoustic legato stuck");
    }
}

void renderAcousticEnsemble (const std::string& dir)
{
    auto p = paramsFor (Instrument::Harmonium);
    p.acoustic = true;
    p.tonic = 1;
    p.droneOn = p.taalOn = true;
    p.droneLevel = 0.48f;
    p.taalLevel = 0.65f;
    p.taalVariation = 0.10f;
    p.taalFollowHost = false;
    p.taalTempo = 100.0;
    p.sympathetic = 0;
    Session s (p, 44100.0);
    s.run (9.6); // A full cycle of Teentaal with the Pa drone.
    const int phrase[] = { 61, 65, 68, 70, 68, 65, 63, 61 };
    for (int voice = 0; voice < 2; ++voice)
    {
        if (voice == 1)
        {
            p.instrument = static_cast<int> (Instrument::Sitar);
            p.sympathetic = 0.32f;
            p.glideMs = 90.0f;
            s.engine.setParams (p);
        }
        for (int note : phrase)
        {
            s.engine.noteOn (note, 0.78f);
            s.run (0.96);
            s.engine.noteOff (note);
            s.run (0.24);
        }
    }
    p.droneOn = p.taalOn = false;
    s.engine.setParams (p);
    s.run (1.2);
    writeWav (dir + "/OpenSvar-Acoustic-Ensemble.wav", s.out);
}

void renderDemos (const std::string& dir)
{
    std::printf ("rendering demos into %s\n", dir.c_str());
    renderAcousticEnsemble (dir);
    // a short Yaman phrase: N R G M D N S'
    const int phrase[] = { 59, 62, 64, 66, 69, 71, 72, 71, 69, 66, 64, 62, 60 };

    for (int i = 0; i < kNumInstruments; ++i)
    {
        auto inst = static_cast<Instrument> (i);
        auto p = paramsFor (inst);
        p.raga = 2; // Yaman
        p.droneOn = familyOf (inst) != Family::Drum && inst != Instrument::Tanpura;
        p.droneLevel = 0.35f;
        if (inst == Instrument::Bansuri || inst == Instrument::Shehnai)
            p.glideMs = 60.0f;
        Session s (p);
        s.run (0.6);

        if (familyOf (inst) == Family::Drum)
        {
            // Teentaal theka: Dha Dhin Dhin Dha | Dha Dhin Dhin Dha | Dha Tin Tin Ta | Ta Dhin Dhin Dha
            const int theka[] = { 9, 10, 10, 9, 9, 10, 10, 9, 9, 5, 5, 8, 8, 10, 10, 9 };
            for (int rep = 0; rep < 2; ++rep)
                for (int b : theka)
                {
                    s.engine.noteOn (48 + b, 0.85f);
                    s.run (0.3);
                }
            s.run (1.5);
        }
        else
        {
            for (int note : phrase)
            {
                s.engine.noteOn (note, 0.85f);
                s.run (0.38);
                s.engine.noteOff (note);
                s.run (familyOf (inst) == Family::Wind || inst == Instrument::Harmonium ? 0.02 : 0.0);
            }
            s.run (3.0);
        }

        std::string name = kInstrumentNames[i];
        writeWav (dir + "/" + name + ".wav", s.out);
    }

    // taal player demos: free tempo, with variation so the tihai appears
    struct TaalDemo { const char* file; int taal; int drum; double bpm; double mpq; float variation; bool sitar; };
    const TaalDemo taalDemos[] = {
        { "Taal-Teentaal", 0, 0, 160.0, 1.0, 0.6f, false },
        { "Taal-Keherwa-Dholak", 4, 1, 100.0, 2.0, 0.6f, false },
        { "Taal-Rupak-with-Sitar", 3, 0, 150.0, 1.0, 0.4f, true },
    };
    for (const auto& d : taalDemos)
    {
        auto p = paramsFor (Instrument::Sitar);
        p.raga = 2;
        p.taalOn = true;
        p.taal = d.taal;
        p.taalDrum = d.drum;
        p.taalFollowHost = false;
        p.taalTempo = d.bpm;
        p.taalMatrasPerQuarter = d.mpq;
        p.taalVariation = d.variation;
        p.droneOn = d.sitar;
        p.droneLevel = 0.3f;
        Session s (p);
        const double cycleSeconds = getParsedTaal (d.taal).length() / d.mpq * 60.0 / d.bpm;
        if (d.sitar)
        {
            const int phrase[] = { 59, 62, 64, 66, 64, 62, 60, 62, 64, 66, 69, 71, 72, 71, 69, 66, 64, 62 };
            for (int note : phrase)
            {
                s.engine.noteOn (note, 0.85f);
                s.run (cycleSeconds * 4.0 / 18.0);
            }
        }
        else
        {
            s.run (cycleSeconds * 4.0);
        }
        s.run (1.5);
        writeWav (dir + "/" + d.file + ".wav", s.out);
    }
}
} // namespace

int main (int argc, char** argv)
{
    testEveryInstrumentIsSaneAndStops();
    testPitchAccuracy();
    testJustIntonationAndRaga();
    testMeendGlide();
    testDrums();
    testDroneAndSampleRates();
    testInstrumentSwitchMidNote();
    testTaal();
    testCuedFills();
    testMidiEdgeCases();
    testTaalClockSwitch();
    testAcousticPlayback();

    if (argc > 1)
        renderDemos (argv[1]);

    if (failures == 0)
        std::printf ("ALL TESTS PASSED\n");
    else
        std::printf ("%d FAILURE(S)\n", failures);
    return failures == 0 ? 0 : 1;
}
