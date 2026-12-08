// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "AcousticMelody.h"
#include "Drum.h"
#include "Taal.h"
#include "Tuning.h"
#include "Voices.h"

namespace svar
{

enum class Instrument
{
    Sitar, Sarod, Santoor, Tanpura, Tabla, Dholak, Bansuri, Shehnai, Harmonium, Count
};

enum class Family { Pluck, Drum, Wind, Reed };

inline constexpr const char* kInstrumentNames[] = {
    "Sitar", "Sarod", "Santoor", "Tanpura", "Tabla", "Dholak", "Bansuri", "Shehnai", "Harmonium"
};

/** The label of the instrument-specific "Character" control. */
inline constexpr const char* kCharacterNames[] = {
    "Jawari", "Metal", "Course Detune", "Jawari", "Bayan Tune", "Bass Tune", "Breath", "Reed Buzz", "Reed Beating"
};

inline constexpr int kNumInstruments = static_cast<int> (Instrument::Count);

Family familyOf (Instrument i) noexcept;

/** All user-facing parameters, as plain values. */
struct EngineParams
{
    int instrument = 0;
    int tonic = 0;          // 0 = C ... 11 = B
    int raga = 0;
    bool just = false;

    float tone = 0.5f, decay = 0.5f, character = 0.5f;
    float sympathetic = 0.35f;
    float glideMs = 0.0f;   // > 0 makes sitar/sarod monophonic with meend between legato notes
    float vibrato = 0.2f;
    int bendRange = 2;

    bool droneOn = false;
    float droneLevel = 0.5f;
    float droneCycle = 4.5f; // seconds per Pa-Sa-Sa-Sa cycle
    int droneFirst = 0;      // 0 Pa, 1 Ma, 2 Ni, 3 Sa

    bool taalOn = false;
    int taal = 0;            // index into kTaals
    int taalDrum = 0;        // 0 tabla, 1 dholak
    float taalLevel = 0.7f;
    float taalVariation = 0.25f;
    double taalMatrasPerQuarter = 1.0;
    bool taalFollowHost = true;
    double taalTempo = 100.0; // used when not following the host
    bool acoustic = false;
};

//==============================================================================
/** Sympathetic (taraf) strings tuned to the notes of the raga. */
class SympatheticBank
{
public:
    static constexpr int kStrings = 13;

    void prepare (float sampleRate);
    void retune (const Tuning& tuning);
    void process (const float* input, float* left, float* right, int numSamples, float amount) noexcept;
    void reset() noexcept;

private:
    std::array<KarplusString, kStrings> strings;
    std::array<float, kStrings> panL {}, panR {};
    int numActive = 0;
    float sr = 48000.0f;
};

//==============================================================================
/** Self-playing tanpura drone that can sit under any instrument. */
class TanpuraDrone
{
public:
    void prepare (float sampleRate);
    void reset() noexcept;
    void process (float* left, float* right, int numSamples, const EngineParams& p, int tonic, float tone) noexcept;

private:
    AcousticDrone recorded;
    std::array<KarplusString, 4> strings;
    std::array<float, 4> panL {}, panR {};
    DcBlocker dcL, dcR;
    Rng rng;
    float sr = 48000.0f;
    double clock = 0.0;     // seconds within the cycle
    int nextString = 0;
    float levelSmoothed = 0.0f;
    bool wasOn = false;
    bool modelRinging = false, hadRecordedCycle = false, usedRecordedSource = false;
    float acousticMix = 0.0f;
    int lastSaNote = -1, lastFirst = -1;
};

//==============================================================================
class Engine
{
public:
    static constexpr int kMaxVoices = 16;
    static constexpr int kControlBlock = 16;

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    void setParams (const EngineParams& p);
    const EngineParams& getParams() const noexcept { return params; }

    // MIDI-style events
    void noteOn (int note, float velocity);
    void noteOff (int note);
    void pitchBend (float normalised);   // -1 .. 1
    void modWheel (float value01);
    void sustainPedal (bool down);
    void allNotesOff();

    /** Host tempo and song position at the start of the next block. */
    void setTransport (const TransportInfo& t) noexcept { taalPlayer.setTransport (t); }

    void requestFillToSam() noexcept { taalPlayer.requestFillToSam(); }
    void cancelTaalFill() noexcept { taalPlayer.cancelFill(); }
    bool isFillQueued() const noexcept { return taalPlayer.isFillQueued(); }
    bool isTaalRunning() const noexcept { return taalPlayer.isRunning(); }
    double getTaalPosition() const noexcept { return taalPlayer.getCyclePosition(); }
    TaalPlayer& getTaalPlayer() noexcept { return taalPlayer; }

    /** Renders and ADDS into the two output channels. */
    void render (float* left, float* right, int numSamples);

    const Tuning& getTuning() const noexcept { return tuning; }
    Instrument getInstrument() const noexcept { return static_cast<Instrument> (params.instrument); }

    /** Number of currently sounding voices (for tests / metering). */
    int getActiveVoiceCount() const noexcept;

private:
    void renderBlock (float* left, float* right, int numSamples);
    ToneSettings toneSettings() const noexcept;
    int mapNote (int note) const noexcept;
    bool isMonoLegato() const noexcept;
    bool usesSampledMelody() const noexcept;
    void monoNoteOn (int note, int mapped, float velocity);
    void monoNoteOff();

    double sr = 48000.0;
    EngineParams params;
    Tuning tuning;
    Rng rng;
    uint64_t noteCounter = 0;

    std::array<PluckVoice, kMaxVoices> plucks;
    std::array<DrumVoice, kMaxVoices> drums;
    std::array<uint32_t, 12> drumTakes {};
    std::array<ReedVoice, kMaxVoices> reeds;
    WindVoice wind;
    AcousticMelody melody;

    SympatheticBank sympathetic;
    TanpuraDrone drone;
    TaalPlayer taalPlayer;

    // which (snapped) note each incoming MIDI note started, for matching note-offs
    std::array<int, 128> noteMap {};
    std::array<bool, 128> keysDown {}; // physical MIDI keys, not snapped pitches
    std::vector<int> heldNotes;      // mono legato stack of physical keys
    std::array<bool, 128> sustained {};
    bool sustainDown = false;

    float bend = 0.0f, mod = 0.0f;
    float vibratoPhase = 0.0f;
    float monoVelocity = 0.8f;

    std::vector<float> dryMono;
};

} // namespace svar
