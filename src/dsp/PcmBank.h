// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace svar
{
// The build packs authored PCM into read-only storage. All voices share these samples.
struct PcmClip
{
    const char* name;
    // One spare terminator per 4096-byte literal. Short literals keep C++
    // compiler memory and MSVC string sizes bounded for large instruments.
    const char (*data)[4097];
    int frames;
    int rate;
    float root; // MIDI pitch, or -1 when a mapping supplies the pitch

    float pcm (int index) const noexcept
    {
        const char* bytes = data[index >> 11] + 2 * (index & 2047);
        const int low = static_cast<unsigned char> (bytes[0]);
        const int high = (static_cast<unsigned char> (bytes[1]) ^ 128) - 128;
        return static_cast<float> (high * 256 + low);
    }

    float at (double frame) const noexcept
    {
        if (frame < 0.0 || frame >= frames)
            return 0.0f;
        const int i = static_cast<int> (frame);
        const float a = pcm (i);
        const float b = i + 1 < frames ? pcm (i + 1) : 0.0f;
        return (a + static_cast<float> (frame - i) * (b - a)) * (1.0f / 32768.0f);
    }
};

struct PcmBank
{
    const PcmClip* clips;
    int count;

    const PcmClip* find (const char* stem) const noexcept
    {
        if (count == 0)
            return nullptr;
        const auto end = clips + count;
        const auto it = std::lower_bound (clips, end, stem, [] (const PcmClip& clip, const char* key)
        {
            return std::strcmp (clip.name, key) < 0;
        });
        return it != end && std::strcmp (it->name, stem) == 0 ? it : nullptr;
    }
};

extern const PcmBank rhythmBank;
extern const PcmBank melodyBank;
} // namespace svar
