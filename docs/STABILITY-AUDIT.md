# OpenSvar 0.3.1 stability audit

Based on performance-controls at c2450a66b612e8d02940f0ed5f497019dd290237. Changes are isolated in a debug branch.

- Keep physical MIDI key ownership separate from snapped raga pitches, including mono legato note ordering, so releasing one mapped key cannot release another.
- Reset lead voices on crossing the poly/mono meend boundary; held notes must be retriggered after this change. Unmatched note-offs are ignored.
- Reset stale controller/key state when preparing/resetting the engine.
- Snap to valid MIDI notes at both keyboard boundaries instead of clamping an out-of-range candidate to a forbidden scale note.
- Re-anchor the taal scheduler on clock/grid switches and discard queued strokes on pattern changes. Reset stale transport on prepare.
- Regression tests cover 27,648 scale mappings, both sound sources for shared-key note releases and glide routing, and a host-to-free clock switch near zero.

Remaining validation: actual Logic Pro live playback and offline bounce on Apple Silicon; listening for clicks when changing routing; CPU profiling at low buffers; more expressive recordings. Automated checks do not prove musical realism. No new samples or public release are included.
