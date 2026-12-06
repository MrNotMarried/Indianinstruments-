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
void renderDemos (const std::string& dir)
{
    std::printf ("rendering demos into %s\n", dir.c_str());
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

    if (argc > 1)
        renderDemos (argv[1]);

    if (failures == 0)
        std::printf ("ALL TESTS PASSED\n");
    else
        std::printf ("%d FAILURE(S)\n", failures);
    return failures == 0 ? 0 : 1;
}
