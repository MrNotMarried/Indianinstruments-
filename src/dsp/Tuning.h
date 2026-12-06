// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "Common.h"

#include <initializer_list>

namespace svar
{

/** A raga (or thaat) expressed as the set of allowed semitone degrees above Sa.
    Bit i of `mask` set => degree i (0 = Sa, 7 = Pa) is allowed. */
struct Raga
{
    const char* name;
    uint16_t mask;
};

constexpr uint16_t degrees (std::initializer_list<int> ds)
{
    uint16_t m = 0;
    for (int d : ds)
        m = static_cast<uint16_t> (m | (1u << d));
    return m;
}

//  Degrees:     0  1  2  3  4  5  6  7  8  9 10 11
//  Sargam:      S  r  R  g  G  m  M  P  d  D  n  N
inline constexpr Raga kRagas[] = {
    { "Chromatic (no raga)",     0x0FFF },
    { "Bilawal (Major)",         degrees ({ 0, 2, 4, 5, 7, 9, 11 }) },
    { "Yaman / Kalyan",          degrees ({ 0, 2, 4, 6, 7, 9, 11 }) },
    { "Khamaj",                  degrees ({ 0, 2, 4, 5, 7, 9, 10 }) },
    { "Kafi",                    degrees ({ 0, 2, 3, 5, 7, 9, 10 }) },
    { "Asavari",                 degrees ({ 0, 2, 3, 5, 7, 8, 10 }) },
    { "Bhairavi",                degrees ({ 0, 1, 3, 5, 7, 8, 10 }) },
    { "Bhairav",                 degrees ({ 0, 1, 4, 5, 7, 8, 11 }) },
    { "Poorvi",                  degrees ({ 0, 1, 4, 6, 7, 8, 11 }) },
    { "Marwa",                   degrees ({ 0, 1, 4, 6, 7, 9, 11 }) },
    { "Todi",                    degrees ({ 0, 1, 3, 6, 7, 8, 11 }) },
    { "Bhupali",                 degrees ({ 0, 2, 4, 7, 9 }) },
    { "Durga",                   degrees ({ 0, 2, 5, 7, 9 }) },
    { "Malkauns",                degrees ({ 0, 3, 5, 8, 10 }) },
    { "Hamsadhwani",             degrees ({ 0, 2, 4, 7, 11 }) },
    { "Charukesi",               degrees ({ 0, 2, 4, 5, 7, 8, 10 }) },
    { "Kirwani",                 degrees ({ 0, 2, 3, 5, 7, 8, 11 }) },
    { "Desh",                    degrees ({ 0, 2, 5, 7, 9, 10, 11 }) },
};

inline constexpr int kNumRagas = static_cast<int> (sizeof (kRagas) / sizeof (kRagas[0]));

/** Short sargam syllables for the 12 degrees above Sa
    (lower case = komal, upper case = shuddha, "M" = tivra Ma). */
inline constexpr const char* kSargamShort[12] = { "S", "r", "R", "g", "G", "m", "M", "P", "d", "D", "n", "N" };

/** Just-intonation ratios used when "Shruti" tuning is selected. */
inline constexpr float kJustRatios[12] = {
    1.0f,          16.0f / 15.0f, 9.0f / 8.0f,  6.0f / 5.0f,
    5.0f / 4.0f,   4.0f / 3.0f,   45.0f / 32.0f, 3.0f / 2.0f,
    8.0f / 5.0f,   5.0f / 3.0f,   9.0f / 5.0f,  15.0f / 8.0f,
};

inline int degreeOf (int note, int tonic) noexcept { return ((note - tonic) % 12 + 12) % 12; }

class Tuning
{
public:
    void set (int newTonic, int newRaga, bool newJust) noexcept
    {
        tonic = ((newTonic % 12) + 12) % 12;
        raga  = std::clamp (newRaga, 0, kNumRagas - 1);
        just  = newJust;
    }

    int getTonic() const noexcept { return tonic; }
    int getRaga() const noexcept { return raga; }
    bool isJust() const noexcept { return just; }
    uint16_t mask() const noexcept { return kRagas[raga].mask; }

    bool isAllowed (int note) const noexcept { return ((static_cast<unsigned> (mask()) >> static_cast<unsigned> (degreeOf (note, tonic))) & 1u) != 0; }

    /** Snap a MIDI note onto the nearest note of the raga (ties resolve downwards). */
    int snap (int note) const noexcept
    {
        if (isAllowed (note))
            return note;

        for (int d = 1; d <= 6; ++d)
        {
            if (isAllowed (note - d)) return std::clamp (note - d, 0, 127);
            if (isAllowed (note + d)) return std::clamp (note + d, 0, 127);
        }
        return note;
    }

    /** Offset in semitones from 12-TET for a degree when just intonation is on. */
    float justOffset (int degree) const noexcept
    {
        return 12.0f * std::log2 (kJustRatios[degree]) - static_cast<float> (degree);
    }

    /** Pitch (fractional MIDI note) of an integer note under the current tuning. */
    float pitchOf (int note) const noexcept
    {
        const float p = static_cast<float> (note);
        return just ? p + justOffset (degreeOf (note, tonic)) : p;
    }

private:
    int tonic = 0;
    int raga  = 0;
    bool just = false;
};

} // namespace svar
