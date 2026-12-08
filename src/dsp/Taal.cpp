// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Taal.h"

#include <sstream>

namespace svar
{

namespace
{
    // bol indices, matching the drum key map in Drum.cpp
    enum : int8_t { Ge = 0, Ke = 1, GheSlide = 2, Tit = 3, Na = 4, Tin = 5, Te = 6, Tun = 7, Ta = 8, Dha = 9, Dhin = 10, Ra = 11 };

    // Two strokes in the penultimate matra, then four strokes leading into sam.
    constexpr Matra tablaPickup[] = {
        { { Dha, Ge }, 2, { 0.80f, 0.60f } },
        { { Tit, Ra, Ke, Ta }, 4, { 0.76f, 0.62f, 0.68f, 0.83f } }
    };
    constexpr Matra dholakPickup[] = {
        { { Ge, Na }, 2, { 0.78f, 0.63f } },
        { { Dha, Na, Ge, Na }, 4, { 0.80f, 0.60f, 0.69f, 0.84f } }
    };

    std::vector<std::string> split (const std::string& s, char sep)
    {
        std::vector<std::string> out;
        std::string cur;
        for (char c : s)
        {
            if (c == sep)
            {
                out.push_back (cur);
                cur.clear();
            }
            else
            {
                cur += c;
            }
        }
        out.push_back (cur);
        return out;
    }

    ParsedTaal parse (const TaalDef& def)
    {
        ParsedTaal t;
        int vibhag = 0;

        for (const auto& section : split (def.theka, '|'))
        {
            std::istringstream words (section);
            std::string word;
            bool first = true;

            while (words >> word)
            {
                Matra m;
                std::string text;
                const auto parts = split (word, '.');
                m.count = static_cast<int8_t> (std::min<size_t> (parts.size(), 4));
                for (int k = 0; k < m.count; ++k)
                {
                    m.strokes[k] = static_cast<int8_t> (bolIndexFromName (parts[static_cast<size_t> (k)]));
                    text += parts[static_cast<size_t> (k)] == "-" ? "S" : parts[static_cast<size_t> (k)];
                }

                if (first)
                    t.vibhagStarts.push_back (t.length());
                first = false;

                t.matras.push_back (m);
                t.vibhagOf.push_back (vibhag);
                t.bolText.push_back (text);
            }
            ++vibhag;
        }

        std::istringstream marks (def.markers);
        std::string mark;
        while (marks >> mark)
            t.markers.push_back (mark);
        t.markers.resize (t.vibhagStarts.size(), "");
        return t;
    }

    uint64_t mix (uint64_t x) noexcept
    {
        // splitmix64 finaliser
        x += 0x9E3779B97F4A7C15ull;
        x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
        x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
        return x ^ (x >> 31);
    }

    /** Deterministic random number in [0, 1) for a position in the song. */
    float hash01 (int64_t cycle, int matra, int taal, int salt) noexcept
    {
        const uint64_t h = mix (static_cast<uint64_t> (cycle) * 0x9E3779B1ull
                                ^ mix (static_cast<uint64_t> (matra) * 131u + static_cast<uint64_t> (taal) * 7919u
                                       + static_cast<uint64_t> (salt) * 104729u));
        return static_cast<float> (h >> 40) / static_cast<float> (1ull << 24);
    }

    int64_t floorDiv (int64_t a, int64_t b) noexcept
    {
        int64_t q = a / b;
        if ((a % b != 0) && ((a < 0) != (b < 0)))
            --q;
        return q;
    }

    double positiveMod (double a, double b) noexcept
    {
        const double r = std::fmod (a, b);
        return r < 0 ? r + b : r;
    }
} // namespace

//==============================================================================
bool ParsedTaal::isVibhagStart (int m) const noexcept
{
    return std::find (vibhagStarts.begin(), vibhagStarts.end(), m) != vibhagStarts.end();
}

bool ParsedTaal::isKhali (int m) const noexcept
{
    const auto v = static_cast<size_t> (vibhagOf[static_cast<size_t> (m)]);
    return v < markers.size() && markers[v] == "0";
}

int bolIndexFromName (const std::string& name)
{
    if (name == "-" || name == "S")
        return -1;
    for (int i = 0; i < 12; ++i)
        if (name == getBol (DrumKind::Tabla, i).name)
            return i;
    return -1;
}

const ParsedTaal& getParsedTaal (int index)
{
    static const std::vector<ParsedTaal> parsed = []
    {
        std::vector<ParsedTaal> v;
        for (const auto& def : kTaals)
            v.push_back (parse (def));
        return v;
    }();
    return parsed[static_cast<size_t> (std::clamp (index, 0, kNumTaals - 1))];
}

void warmUpTaals()
{
    (void) getParsedTaal (0);
}

//==============================================================================
void TaalPlayer::prepare (float sampleRate)
{
    sr = sampleRate;
    for (auto& v : voices)
        v.prepare (sampleRate);
    rng.seed (0x7A1Au);
    warmUpTaals();
    reset();
}

void TaalPlayer::reset()
{
    for (auto& v : voices)
        v.reset();
    numPending = 0;
    running = wasOn = wasFollowingHost = false;
    transport = {};
    transportFresh = false;
    lastTaal = -1;
    lastMatrasPerQuarter = 1.0;
    lastKind = DrumKind::Tabla;
    strokeCounter = 0;
    sampleClock = 0;
    rng.seed (0x7A1Au);
    cancelFill();
    hostPpq = freePpq = lastEnd = 0.0;
    cyclePosition = 0.0;
}

void TaalPlayer::setTransport (const TransportInfo& t) noexcept
{
    transport = t;
    transportFresh = true;
}

Matra TaalPlayer::matraAt (int64_t absoluteMatra, const TaalSettings& s) const
{
    const auto& t = getParsedTaal (s.taal);
    const int len = t.length();
    const int64_t cycle = floorDiv (absoluteMatra, len);
    const int idx = static_cast<int> (absoluteMatra - cycle * len);

    const bool cuedCycle = fillSam && cycle == floorDiv (*fillSam, len) - 1;
    if (cuedCycle && idx >= len - 2)
        return (s.kind == DrumKind::Dholak ? dholakPickup : tablaPickup)[idx - (len - 2)];

    // Tihai: a phrase played three times whose last stroke lands on the next sam.
    // TitRaKeTa Dha - | TitRaKeTa Dha - | TitRaKeTa (Dha on sam), sixteen pulses over four matras.
    if (! cuedCycle && s.variation >= 0.5f && len >= 6)
    {
        const int every = s.variation >= 0.85f ? 2 : 4;
        if (((cycle % every) + every) % every == every - 1 && idx >= len - 4)
        {
            static constexpr int8_t pulses[16] = { Tit, Ra, Ke, Ta, Dha, -1, Tit, Ra, Ke, Ta, Dha, -1, Tit, Ra, Ke, Ta };
            const int j = idx - (len - 4);
            Matra m;
            m.count = 4;
            for (int k = 0; k < 4; ++k)
            {
                const int pulse = 4 * j + k;
                const int phrase = pulse < 6 ? 0 : (pulse < 12 ? 1 : 2);
                m.strokes[k] = pulses[pulse];
                m.velocity[k] = 0.66f + 0.1f * static_cast<float> (phrase) + (pulses[pulse] == Dha ? 0.12f : 0.0f);
            }
            return m;
        }
    }

    Matra m = t.matras[static_cast<size_t> (idx)];
    const float accent = idx == 0 ? 1.0f : (t.isVibhagStart (idx) ? 0.9f : 0.78f);
    for (int k = 0; k < 4; ++k)
        m.velocity[k] = k == 0 ? accent : 0.62f;

    // Ornaments: fill some single-stroke matras with extra bols
    if (s.variation > 0.0f && m.count == 1 && m.strokes[0] >= 0 && idx != 0
        && hash01 (cycle, idx, s.taal, 1) < s.variation * 0.45f)
    {
        if (hash01 (cycle, idx, s.taal, 2) < 0.6f)
        {
            m.count = 2;
            m.strokes[1] = t.isKhali (idx) ? Na : Ge;
            m.velocity[1] = 0.6f;
        }
        else
        {
            m.count = 4;
            m.strokes[1] = Tit;
            m.strokes[2] = Ra;
            m.strokes[3] = Ke;
            m.velocity[1] = 0.58f;
            m.velocity[2] = 0.5f;
            m.velocity[3] = 0.55f;
        }
    }

    // a little human variation in strength
    for (int k = 0; k < m.count; ++k)
        m.velocity[k] *= 1.0f + 0.06f * (2.0f * hash01 (cycle, idx, s.taal, 10 + k) - 1.0f);

    if (fillSam && absoluteMatra == *fillSam)
        m.velocity[0] = 1.0f; // Resolve on the taal's own bol, including Tin on Rupak.
    return m;
}

void TaalPlayer::schedule (double from, double to, int numSamples, const TaalSettings& s)
{
    const auto first = static_cast<int64_t> (std::floor (from));
    const auto last = static_cast<int64_t> (std::floor (to));
    const double span = to - from;

    for (int64_t am = first; am <= last; ++am)
    {
        const Matra m = matraAt (am, s);
        for (int k = 0; k < m.count; ++k)
        {
            const double when = static_cast<double> (am) + static_cast<double> (k) / static_cast<double> (m.count);
            if (when < from || when >= to || m.strokes[k] < 0)
                continue;

            const int offset = std::clamp (static_cast<int> ((when - from) / span * numSamples), 0, numSamples - 1);
            const int64_t cycle = floorDiv (am, getParsedTaal (s.taal).length());
            const bool inPickup = fillSam && am >= *fillSam - 2 && (am < *fillSam || (am == *fillSam && k == 0));
            const int humanise = inPickup ? 0 : static_cast<int> (hash01 (cycle, static_cast<int> (am % 997), s.taal, 20 + k) * 0.0015f * sr);

            if (numPending < static_cast<int> (pending.size()))
            {
                // Take selection follows the score, including through host seeks and bounces.
                const auto take = static_cast<uint32_t> (am) + static_cast<uint32_t> (k) + static_cast<uint32_t> (cycle);
                pending[static_cast<size_t> (numPending++)] = { sampleClock + offset + humanise, take, m.strokes[k], clamp01 (m.velocity[k]) };
            }

            if (log != nullptr)
                log->push_back ({ when, m.strokes[k], m.velocity[k] });
        }
    }
}

void TaalPlayer::trigger (int bol, float velocity, uint32_t take, const TaalSettings& s)
{
    const Bol& b = getBol (s.kind, bol);
    if (b.chokeTreble || b.chokeBass)
        for (auto& v : voices)
            if (v.isActive())
                v.choke (b.chokeTreble, b.chokeBass);

    int idx = 0;
    uint64_t oldest = UINT64_MAX;
    for (int i = 0; i < kVoices; ++i)
    {
        const auto& v = voices[static_cast<size_t> (i)];
        if (! v.isActive())
        {
            idx = i;
            break;
        }
        if (v.getStartTime() < oldest)
        {
            oldest = v.getStartTime();
            idx = i;
        }
    }

    DrumVoice::Settings ds;
    ds.kind = s.kind;
    ds.acoustic = s.acoustic;
    ds.take = take;
    const int dayanNote = s.tonic <= 6 ? 60 + s.tonic : 48 + s.tonic;
    ds.trebleFreq = midiToHz (static_cast<float> (dayanNote));
    ds.bassFreq = ds.trebleFreq / (s.kind == DrumKind::Tabla ? 2.75f : 2.4f);
    ds.tone = 0.55f;
    ds.decayScale = 1.1f;

    voices[static_cast<size_t> (idx)].trigger (48 + bol, velocity, ds, ++strokeCounter, rng);
}

void TaalPlayer::process (float* left, float* right, int numSamples, const TaalSettings& s)
{
    while (numSamples > kMaxBlock)
    {
        process (left, right, kMaxBlock, s);
        left += kMaxBlock;
        right += kMaxBlock;
        numSamples -= kMaxBlock;
    }

    if (! s.on)
    {
        cancelFill();
        running = false;
        wasOn = false;
        numPending = 0;
    }
    else
    {
        const bool useHost = s.followHost && transport.valid;
        double start, bpm;
        bool active;

        if (useHost)
        {
            if (transportFresh)
                hostPpq = transport.ppq;
            start = hostPpq;
            bpm = transport.bpm;
            active = transport.playing;
        }
        else
        {
            if (! wasOn || wasFollowingHost)
                freePpq = 0.0; // free-running: start on sam
            start = freePpq;
            bpm = s.freeTempo;
            active = true;
        }
        transportFresh = false;
        bpm = std::clamp (bpm, 10.0, 999.0);
        const double end = start + bpm / 60.0 * numSamples / sr;
        (useHost ? hostPpq : freePpq) = end;

        if (active)
        {
            const double p0 = start * s.matrasPerQuarter;
            const double p1 = end * s.matrasPerQuarter;
            double from = p0 - 1.0e-9;

            // Accept ordinary sub-beat clock jitter while discarding cues after a relocation.
            const bool gridChanged = useHost != wasFollowingHost || s.matrasPerQuarter != lastMatrasPerQuarter;
            const bool patternChanged = s.taal != lastTaal || s.kind != lastKind;
            if (gridChanged || patternChanged || std::abs (p0 - lastEnd) > 0.002)
                fillSam.reset();
            const int length = getParsedTaal (s.taal).length();
            const bool cueOnLanding = fillRequested && fillSam && p0 + 1.0e-9 >= static_cast<double> (*fillSam);
            if (fillRequested && ! fillSam)
            {
                // Tolerate sub-sample rounding when a MIDI cue falls exactly on sam.
                const auto matra = static_cast<int64_t> (std::floor (p0 + 1.0e-9));
                fillSam = (floorDiv (matra, length) + 1) * length;
            }
            fillRequested = false;

            // small differences between our clock and the host's are drift, not a jump:
            // continue where we left off so nothing is played twice or skipped
            if (running && ! gridChanged && std::abs (p0 - lastEnd) < 0.25)
                from = lastEnd;

            if (gridChanged || patternChanged || (running && std::abs (p0 - lastEnd) >= 0.25))
                numPending = 0; // discard humanised strokes left behind at the previous position
            if (p1 > from)
                schedule (from, p1, numSamples, s);

            if (fillSam && p1 > static_cast<double> (*fillSam))
            {
                if (cueOnLanding)
                    *fillSam += length; // A fresh command on sam cues the following cycle.
                else
                    fillSam.reset();
            }
            lastEnd = p1;
            running = true;
            cyclePosition = positiveMod (p1, length);
        }
        else
        {
            cancelFill();
            running = false;
            numPending = 0;
        }
        wasOn = true;
        wasFollowingHost = useHost;
        lastTaal = s.taal;
        lastKind = s.kind;
        lastMatrasPerQuarter = s.matrasPerQuarter;
    }

    // render, triggering each stroke at its exact sample
    std::fill (tmpL.begin(), tmpL.begin() + numSamples, 0.0f);
    std::fill (tmpR.begin(), tmpR.begin() + numSamples, 0.0f);

    int pos = 0;
    while (pos < numSamples)
    {
        for (int i = 0; i < numPending;)
        {
            if (pending[static_cast<size_t> (i)].at <= sampleClock + pos)
            {
                const auto& event = pending[static_cast<size_t> (i)];
                trigger (event.bol, event.velocity, event.take, s);
                pending[static_cast<size_t> (i)] = pending[static_cast<size_t> (--numPending)];
            }
            else
            {
                ++i;
            }
        }

        int next = numSamples;
        for (int i = 0; i < numPending; ++i)
            next = static_cast<int> (std::min<int64_t> (next, pending[static_cast<size_t> (i)].at - sampleClock));

        for (auto& v : voices)
            v.render (tmpL.data() + pos, tmpR.data() + pos, next - pos, 0.0f);
        pos = next;
    }

    const float gain = s.level * 1.3f;
    for (int i = 0; i < numSamples; ++i)
    {
        left[i] += tmpL[static_cast<size_t> (i)] * gain;
        right[i] += tmpR[static_cast<size_t> (i)] * gain;
    }

    sampleClock += numSamples;
}

} // namespace svar
