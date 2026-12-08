// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "dsp/Drum.h"
#include "dsp/Engine.h"

#include <cstdio>
#include <cstdlib>

using namespace svar;

namespace
{
    void check (bool passed, const char* message)
    {
        if (! passed)
        {
            std::fprintf (stderr, "Acoustic rhythm: %s\n", message);
            std::exit (1);
        }
    }

    double power (const std::vector<float>& channel)
    {
        double energy = 0.0;
        for (float value : channel) energy += value * value;
        return energy / channel.size();
    }

    std::vector<float> hit (int bol, unsigned take, float pressure, bool choke)
    {
        constexpr float sr = 44100.0f;
        const float treble = midiToHz (61.0f);
        AcousticHit voice;
        check (voice.start (DrumKind::Tabla, bol, take, 0.9f, 0.5f, 1.1f, treble, treble / 2.75f, sr),
               "a tabla articulation failed to select a recording");
        std::vector<float> l (17640), r (17640);
        constexpr int prior = 720;
        voice.render (l.data(), r.data(), prior, pressure);
        if (choke) voice.choke (true, true);
        voice.render (l.data() + prior, r.data() + prior, static_cast<int> (l.size()) - prior, pressure);
        return l;
    }

    void testTabla()
    {
        for (int bol = 0; bol < 12; ++bol)
            check (power (hit (bol, 0, 0, false)) > 1.0e-8, "a recorded bol was silent");
        const auto tin = hit (5, 0, 0, false);
        check (tin == hit (5, 0, 0, false), "stable score position produced a different take");
        check (tin != hit (5, 1, 0, false), "two successive Tin takes were identical");
        check (tin == hit (5, 4, 0, false), "the four-take rotation did not wrap");
        check (tin == hit (5, 0, 7.0f, false), "bayan pressure shifted the dayan");
        check (hit (0, 0, 0, false) != hit (0, 0, 7.0f, false), "bayan pressure had no effect");
        check (power (hit (5, 0, 0, true)) < power (tin) * 0.95, "closed stroke failed to damp the recording");
    }

    void testTaalTiming()
    {
        constexpr int sr = 48000, block = 64;
        for (int index = 0; index < kNumTaals; ++index)
        {
            TaalPlayer sampled, model;
            sampled.prepare (sr);
            model.prepare (sr);
            std::vector<StrokeEvent> acousticEvents, modelEvents;
            sampled.log = &acousticEvents;
            model.log = &modelEvents;
            TaalSettings s;
            s.on = true;
            s.followHost = false;
            s.taal = index;
            s.freeTempo = 137;
            s.variation = 0.85f;
            float left[block], right[block];
            auto render = [&] (TaalPlayer& player, bool acoustic)
            {
                s.acoustic = acoustic;
                for (int frame = 0; frame < sr * 8; frame += block)
                {
                    std::fill (left, left + block, 0.0f);
                    std::fill (right, right + block, 0.0f);
                    player.process (left, right, block, s);
                }
            };
            render (sampled, true);
            render (model, false);
            check (acousticEvents.size() == modelEvents.size() && ! acousticEvents.empty(), "taal lost a bol");
            for (size_t i = 0; i < acousticEvents.size(); ++i)
                check (acousticEvents[i].bol == modelEvents[i].bol && acousticEvents[i].matra == modelEvents[i].matra
                       && acousticEvents[i].velocity == modelEvents[i].velocity, "taal timing or accents changed");
        }
    }

    // Track Sa's fourth harmonic in a recorded Pa cycle. A tempo change
    // must not drag this partial away from the selected tonic.
    double observedHarmonic (int midi, float cycle)
    {
        constexpr int sr = 44100;
        AcousticDrone drone;
        const float sa = midiToHz (static_cast<float> (midi));
        check (drone.selectCycle (0, sa, cycle, sr), "no Pa cycle for tuning test");
        std::vector<float> audio (2 * sr);
        for (float& value : audio)
        {
            float right = 0.0f;
            drone.tick (value, right);
        }
        // A wider scan than the allowed error distinguishes correct tuning
        // from a peak simply landing at the boundary of the search window.
        double best = 0.0, observed = 0.0;
        for (int hz = static_cast<int> (4 * sa) - 14; hz <= static_cast<int> (4 * sa) + 14; ++hz)
        {
            double previous = 0.0, prior = 0.0;
            const double coefficient = 2.0 * std::cos (2.0 * 3.141592653589793 * hz / sr);
            for (size_t i = sr / 2; i < audio.size(); ++i)
            {
                const double next = audio[i] + coefficient * previous - prior;
                prior = previous;
                previous = next;
            }
            const double strength = previous * previous + prior * prior - coefficient * previous * prior;
            if (strength > best) { best = strength; observed = hz; }
        }
        return observed;
    }

    void testSourceTransition()
    {
        constexpr int sr = 48000, block = 16;
        TanpuraDrone drone;
        drone.prepare (sr);
        EngineParams p;
        p.droneOn = p.acoustic = true;
        p.droneLevel = 0.5f;
        float l[block], r[block];
        auto windowPower = [&] (int frames)
        {
            double energy = 0.0;
            for (int i = 0; i < frames; i += block)
            {
                std::fill (l, l + block, 0.0f);
                std::fill (r, r + block, 0.0f);
                drone.process (l, r, block, p, 1, 0.5f);
                for (const auto x : l) energy += x * x;
            }
            return energy / frames;
        };
        windowPower (sr / 2); // deliberately switch between the scheduled plucks
        p.acoustic = false;
        windowPower (sr / 10);
        check (windowPower (sr / 8) > 1.0e-6, "switching to modelled drone left a silent gap");
        p.acoustic = true;
        windowPower (sr / 10);
        check (windowPower (sr / 8) > 1.0e-6, "switching to acoustic drone left a silent gap");
    }

    void testDrone()
    {
        constexpr int sr = 44100;
        check (std::abs (observedHarmonic (49, 4.5f) - 4 * midiToHz (49)) < 5.0,
               "Pa cycle missed the selected tonic");
        check (std::abs (observedHarmonic (51, 5.5f) - 4 * midiToHz (51)) < 5.0,
               "slower Pa cycle failed to hold the transposed tonic");
        for (int first = 0; first < 2; ++first)
        {
            AcousticDrone drone;
            check (drone.selectCycle (first, midiToHz (49), 4.5f, sr), "Pa/Ma performance missing");
            std::vector<float> left (sr * 19);
            float maxJump = 0.0f;
            for (size_t i = 0; i < left.size(); ++i)
            {
                float right = 0.0f;
                drone.tick (left[i], right);
                if (i) maxJump = std::max (maxJump, std::abs (left[i] - left[i - 1]));
            }
            check (power (left) > 1.0e-6, "acoustic drone was silent");
            check (maxJump < 0.12f, "drone seam caused a discontinuity");
            check (! drone.selectCycle (2, midiToHz (49), 4.5f, sr), "Ni wrongly selected an existing Pa/Ma recording");
            check (! drone.selectCycle (0, midiToHz (49), 2.0f, sr), "extreme cycle speed should use independent plucks");
            drone.reset();
            float l = 0.0f, r = 0.0f;
            drone.tick (l, r);
            check (l == 0.0f && r == 0.0f, "reset left a drone tail sounding");
            for (int string = 0; string < 4; ++string)
                check (drone.pluck (string, midiToHz (49), 0.2f, sr), "recorded drone string missing");
        }
    }
}

int main()
{
    testTabla();
    testTaalTiming();
    testDrone();
    testSourceTransition();
    std::puts ("Acoustic rhythm tests passed.");
}
