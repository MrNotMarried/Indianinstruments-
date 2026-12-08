// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "Drum.h"

#include <optional>
#include <string>

namespace svar
{

/** A taal written the way it is taught:
      matras separated by spaces, vibhags by '|',
      several bols inside one matra joined with '.', '-' is a rest. */
struct TaalDef
{
    const char* name;
    const char* theka;
    const char* markers; // one per vibhag: X = sam, 0 = khali, numbers = tali
};

inline constexpr TaalDef kTaals[] = {
    { "Teentaal (16)",   "Dha Dhin Dhin Dha | Dha Dhin Dhin Dha | Dha Tin Tin Ta | Ta Dhin Dhin Dha", "X 2 0 3" },
    { "Ektaal (12)",     "Dhin Dhin | Dha.Ge Tit.Ra.Ke.Ta | Tun Na | Ke Ta | Dha.Ge Tit.Ra.Ke.Ta | Dhin Na", "X 0 2 0 3 4" },
    { "Jhaptaal (10)",   "Dhin Na | Dhin Dhin Na | Tin Na | Dhin Dhin Na", "X 2 0 3" },
    { "Rupak (7)",       "Tin Tin Na | Dhin Na | Dhin Na", "0 1 2" },
    { "Keherwa (8)",     "Dha Ge Na Tit | Na Ke Dhin Na", "X 0" },
    { "Dadra (6)",       "Dha Dhin Na | Dha Tin Na", "X 0" },
    { "Deepchandi (14)", "Dha Dhin - | Dha Ge Tin - | Ta Tin - | Dha Ge Dhin -", "X 2 0 3" },
};

inline constexpr int kNumTaals = static_cast<int> (sizeof (kTaals) / sizeof (kTaals[0]));

/** One matra: up to four evenly spaced strokes (bol index 0..11, or -1 for a rest). */
struct Matra
{
    int8_t strokes[4] { -1, -1, -1, -1 };
    int8_t count = 1;
    float velocity[4] { 0, 0, 0, 0 };
};

struct ParsedTaal
{
    std::vector<Matra> matras;
    std::vector<int> vibhagOf;          // vibhag index of every matra
    std::vector<int> vibhagStarts;      // first matra of each vibhag
    std::vector<std::string> markers;   // per vibhag
    std::vector<std::string> bolText;   // per matra, for display ("Dha", "TitRaKeTa" ...)

    int length() const noexcept { return static_cast<int> (matras.size()); }
    bool isVibhagStart (int m) const noexcept;
    bool isKhali (int m) const noexcept; // matra lies in a khali vibhag
};

/** Parsed once; call warmUpTaals() off the audio thread before first use. */
const ParsedTaal& getParsedTaal (int index);
void warmUpTaals();

/** Bol name ("Dha", "Na", "Ke" ...) to drum key / bol index, or -1. */
int bolIndexFromName (const std::string& name);

/** Host transport for one processing block. */
struct TransportInfo
{
    bool valid = false;   // host supplied a position and tempo
    bool playing = false;
    double ppq = 0.0;     // quarter notes since the start of the song
    double bpm = 120.0;
};

struct TaalSettings
{
    bool on = false;
    int taal = 0;
    DrumKind kind = DrumKind::Tabla;
    float level = 0.7f;
    float variation = 0.25f;
    double matrasPerQuarter = 1.0;
    bool followHost = true;
    double freeTempo = 100.0;
    int tonic = 0;
    bool acoustic = false;
};

/** For tests: every stroke the player triggers. */
struct StrokeEvent
{
    double matra;       // absolute matra position
    int bol;
    float velocity;
};

/** Plays the theka of a taal, locked to the host's tempo and song position. */
class TaalPlayer
{
public:
    static constexpr int kVoices = 12;
    static constexpr int kMaxBlock = 64;

    void prepare (float sampleRate);
    void reset();

    /** Call once per host block, before rendering it. */
    void setTransport (const TransportInfo& t) noexcept;

    /** Audio-thread command. Quantised against the clock of the next rendered sample. */
    void requestFillToSam() noexcept { fillRequested = true; }
    void cancelFill() noexcept { fillRequested = false; fillSam.reset(); }
    bool isFillQueued() const noexcept { return fillSam.has_value(); }

    /** Renders (adds) numSamples <= kMaxBlock samples. */
    void process (float* left, float* right, int numSamples, const TaalSettings& s);

    bool isRunning() const noexcept { return running; }
    /** Current matra within the cycle, e.g. 4.5 = halfway through the 5th matra. */
    double getCyclePosition() const noexcept { return cyclePosition; }

    /** The strokes of one (absolute) matra, including variations and tihais. */
    Matra matraAt (int64_t absoluteMatra, const TaalSettings& s) const;

    std::vector<StrokeEvent>* log = nullptr;

private:
    void schedule (double from, double to, int numSamples, const TaalSettings& s);
    void trigger (int bol, float velocity, uint32_t take, const TaalSettings& s);

    struct Pending
    {
        int64_t at;
        uint32_t take;
        int bol;
        float velocity;
    };

    float sr = 48000.0f;
    std::array<DrumVoice, kVoices> voices;
    std::array<Pending, 64> pending {};
    int numPending = 0;
    Rng rng;
    uint64_t strokeCounter = 0;
    int64_t sampleClock = 0;

    TransportInfo transport;
    bool transportFresh = false;
    double hostPpq = 0.0, freePpq = 0.0;
    double lastEnd = 0.0;
    bool running = false, wasOn = false, wasFollowingHost = false;
    double cyclePosition = 0.0;
    bool fillRequested = false;
    std::optional<int64_t> fillSam; // absolute matra of the one-shot landing
    int lastTaal = -1;
    double lastMatrasPerQuarter = 1.0;
    DrumKind lastKind = DrumKind::Tabla;

    std::array<float, kMaxBlock> tmpL {}, tmpR {};
};

} // namespace svar
