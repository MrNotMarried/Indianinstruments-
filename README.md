# OpenSvar: open-source Indian instruments for Logic Pro and other DAWs

OpenSvar is a free, open-source virtual instrument plug-in with nine Indian
instruments. It runs as an **Audio Unit (AU)** in **Logic Pro** and GarageBand,
as a **VST3** in Ableton Live, Cubase, FL Studio, Reaper, Bitwig and others,
and as a **standalone app**.

New instances start in **Acoustic** mode, which plays recordings bundled inside
the plug-in. Pick **Modelled** in the Sound source menu for the original
physical models. Sessions saved by version 0.1 reopen with their original sound.
Both modes run fully offline.

![OpenSvar screenshot](docs/screenshot.png)

## Try the acoustic instruments

1. Load OpenSvar on a software instrument track in Logic Pro.
2. Choose **Acoustic - C# Teentaal** from the Preset menu. Press Play in Logic
   for the host-synced tabla. The Pa tanpura drone plays underneath, and the
   keyboard plays harmonium. The standalone app runs at 100 BPM by default.
3. Try the same phrase in **Acoustic** and **Modelled**. Change **First string**
   to Ma to audition the other tanpura tuning. For an exposed sitar line,
   turn up **Glide** and overlap two notes to play meend.

### Keep a vocal in key and cue a fill (0.3)

Choose the singer’s note under **Sa**, then switch on **Lock Sa**. Presets now
keep that tonic, including **Acoustic - C# Teentaal**. You can still change Sa
by hand. Logic remembers the switch and the tonic when you save the session.

With the taal player running, click **Fill to next Sam** any time before the
next cycle. The drummer plays a pickup over the last two matras and lands on
the cycle’s normal first bol. A late click plays the portion that still fits.
**Fill queued** shows that the request is active. A stop or timeline jump
cancels it. The same control works in the standalone app.

To place a repeatable cue in a Logic MIDI region, add **CC 80** at **127**
before the pickup. Set it back to **0** just afterwards to make a short pulse.
The region replays the cue on a bounce. A click on the plug-in is a live cue.

[Hear the tabla cue in Keherwa](docs/audio/Fill-to-Sam.mp3). The first cycle
plays straight. The second cycle picks up at 0:07 and lands on sam at 0:08.

[Listen to the acoustic ensemble](docs/audio/Acoustic-Ensemble.mp3) ·
[Hear the solo instruments](docs/audio/Acoustic-Solo-Showcase.mp3)

| Instrument | Acoustic sound and performance controls |
|---|---|
| Tabla | Alternate hand strikes are available for ten recorded stroke groups. Dhin combines a ringing treble stroke and bass stroke. The same bank serves the keyboard and all seven taals. |
| Dholak | Ge and the sliding Ghe use a recorded bass palm stroke. Na uses the recorded treble palm. Dha combines both heads. The other dholak articulations use the physical model. |
| Tanpura | Pa and Ma use four continuous cycles of a traditional tanpura from 2.8 to 6.0 seconds per cycle. Sa and cycle speed can be adjusted independently. Ni, Sa and extreme cycle speeds use individually recorded drone-string plucks from a Swar Sangam. Those plucks also supply the playable instrument. |
| Harmonium | 38 recorded keys with looped reeds and sustain-pedal support. Velocity controls playing level and Decay controls release. |
| Sitar | 26 recorded sitar notes with ringing tails, sympathetic resonance and controllable meend. |
| Shehnai and bansuri | 22 shehnai and 11 bansuri recordings with sustain loops, legato, pitch wheel and modulation. |
| Santoor | Holding a key plays a recorded mallet roll. |
| Sarod | Nine single strokes from Uma Guha playing Raga Sri. The original notes span G3–C♯5. Glide connects notes and pitches outside that register transpose the nearest recording. |

On sampled melodic voices, **Tone** controls brightness and **Colour** controls the attack.
The pitch map measures the sounding pitch of each selected recording. Keys
between recorded pitches use a nearby source. New pitches and playing levels
do not imply additional studio takes. Open **Sample credits** in the plug-in
for the musicians, source recordings, edits and licenses. The
[rhythm credits](assets/acoustic/rhythm/CREDITS.md) and
[melodic credits](assets/acoustic/melodic/CREDITS.md) are also available here.

## Physical models


| Instrument | How it is made | Character knob | Demo |
|---|---|---|---|
| **Sitar** | Karplus-Strong string with a *jawari* bridge model and up to 13 sympathetic (taraf) strings tuned to the raga | Jawari (buzz) | [mp3](docs/audio/Sitar.mp3) |
| **Sarod** | Fretless, metallic string pair with sympathetic strings | Metal | [mp3](docs/audio/Sarod.mp3) |
| **Santoor** | Three hammered strings per note that keep ringing | Course detune | [mp3](docs/audio/Santoor.mp3) |
| **Tanpura** | Long, buzzing jawari string (also available as an automatic drone) | Jawari | [mp3](docs/audio/Tanpura.mp3) |
| **Tabla** | Modal synthesis of the dayan (harmonic modes, tuned to Sa) and bayan (with pitch bends) | Bayan tune | [mp3](docs/audio/Tabla.mp3) |
| **Dholak** | Two-headed membrane model | Bass tune | [mp3](docs/audio/Dholak.mp3) |
| **Bansuri** | Bamboo flute with tonal breath noise, chiff and delayed vibrato | Breath | [mp3](docs/audio/Bansuri.mp3) |
| **Shehnai** | Double reed with nasal formants | Reed buzz | [mp3](docs/audio/Shehnai.mp3) |
| **Harmonium** | Free reeds: two beating banks plus an octave reed | Reed beating | [mp3](docs/audio/Harmonium.mp3) |

The individual demos in the table above illustrate Modelled mode. They are rendered directly by the test program (`opensvar_tests demos/`),
with the tanpura drone on, except for the drums.

## Taal player

A tabla (or dholak) player that follows Logic Pro's tempo and song position.
Turn it on and press play: **sam lands on bar 1** and stays locked to the
timeline when you loop, jump or change tempo. It plays alongside any
instrument and the tanpura drone, so a single OpenSvar track can carry a full
accompaniment. You can also use it on its own track.

| Taal | Matras | Vibhags | Theka |
|---|---|---|---|
| Teentaal | 16 | 4+4+4+4 (X 2 0 3) | Dha Dhin Dhin Dha &#124; Dha Dhin Dhin Dha &#124; Dha Tin Tin Ta &#124; Ta Dhin Dhin Dha |
| Ektaal | 12 | 2×6 (X 0 2 0 3 4) | Dhin Dhin &#124; DhaGe TiRaKiTa &#124; Tun Na &#124; Kat Ta &#124; DhaGe TiRaKiTa &#124; Dhin Na |
| Jhaptaal | 10 | 2+3+2+3 (X 2 0 3) | Dhin Na &#124; Dhin Dhin Na &#124; Tin Na &#124; Dhin Dhin Na |
| Rupak | 7 | 3+2+2 (0 1 2) | Tin Tin Na &#124; Dhin Na &#124; Dhin Na |
| Keherwa | 8 | 4+4 (X 0) | Dha Ge Na Ti &#124; Na Ke Dhin Na |
| Dadra | 6 | 3+3 (X 0) | Dha Dhin Na &#124; Dha Tin Na |
| Deepchandi | 14 | 3+4+3+4 (X 2 0 3) | Dha Dhin S &#124; Dha Ge Tin S &#124; Ta Tin S &#124; Dha Ge Dhin S |

- **One matra =** ½, ¼ or ⅛ note. With ¼ note, one matra is one beat, so
  Teentaal fills four bars of 4/4. Choose ⅛ note for a double-time (drut) feel,
  or ½ note for slow (vilambit) sections. For Rupak or Jhaptaal, set Logic's
  time signature to 7/4 or 10/4 (or 5/4) so bars line up with the cycle.
- **Variation** adds ornaments (DhaGe, TiRaKiTa fills). Above 50 % a **tihai**
  ends every 4th cycle and lands on sam; above 85 %, every 2nd cycle. The
  variations are generated from the song position, so a given bar always
  plays the same pattern, take after take and on bounce.
- **Tempo: Free** plays at its own tempo without the transport. The standalone
  app always runs free.
- The display shows the vibhags with their sam (X), tali (2, 3) and khali (0)
  marks, the theka bols, and the matra being played.
- The dayan is tuned to Sa, like the live tabla.

Demos: [Teentaal](docs/audio/Taal-Teentaal.mp3) ·
[Keherwa on dholak](docs/audio/Taal-Keherwa-Dholak.mp3) ·
[Rupak with sitar and tanpura](docs/audio/Taal-Rupak-with-Sitar.mp3)

## Features

- **Sa (tonic) selector.** Everything follows Sa: the tabla's dayan tunes to it,
  the tanpura drone plays Pa–Sa–Sa–Sa on it, and the keyboard labels the sargam
  from it.
- **Raga scale lock.** Choose a raga or thaat (Yaman, Bhairav, Bhairavi, Kafi,
  Khamaj, Todi, Marwa, Poorvi, Asavari, Bhupali, Durga, Malkauns, Hamsadhwani,
  Charukesi, Kirwani, Desh, Bilawal). Wrong notes snap to the nearest raga note.
- **Shruti tuning.** Switch from 12-tone equal temperament to just intonation
  relative to Sa (Pa = 3/2, Ga = 5/4 and so on).
- **Meend.** Pitch bend slides the note (range up to ±12 semitones). With
  **Glide** above 0, sitar and sarod become monophonic: hold a note and play
  another to slide the ringing string without re-plucking it. Bansuri and
  shehnai are always legato.
- **Gamak and vibrato.** The mod wheel adds gamak; for winds, vibrato fades in
  naturally on long notes.
- **Tanpura drone.** A self-playing four-string tanpura (first string Pa, Ma, Ni
  or Sa) you can play over with any instrument, with level and cycle speed.
- **Tabla bols on the keyboard**, the same in every octave:

  | C | C# | D | D# | E | F | F# | G | G# | A | A# | B |
  |---|---|---|---|---|---|---|---|---|---|---|---|
  | Ge | Ke | Ghe~ (slide) | Tit | Na | Tin | Te | Tun | Ta | Dha | Dhin | Ra |

  The mod wheel or pitch bend presses the bayan (ghe gamak). Ke, Tit, Te and Ra
  damp the ringing head, like a real hand.
- Sustain pedal, velocity, 12 factory presets, a reverb, an on-screen
  sargam keyboard and a resizable window (drag the corner).

## Install

### macOS / Logic Pro

1. Download **OpenSvar-macOS.zip** from the
   [Releases](../../releases) page, or from the latest successful run on the
   [Actions](../../actions) tab (Artifacts section). It is a universal
   binary for Apple Silicon and Intel, macOS 11 or later.
2. Unzip it, right-click **install-macos.command** and choose **Open**.
3. In Logic Pro: **New Track → Software Instrument → Instrument slot →
   AU Instruments → OpenSvar → OpenSvar**.

The build is not notarised by Apple, so the installer removes the macOS
quarantine flag. If Logic does not list the plug-in, open **Logic Pro →
Settings → Plug-in Manager**, select OpenSvar and click **Reset & Rescan
Selection**. See [packaging/INSTALL-macOS.txt](packaging/INSTALL-macOS.txt)
for a manual install.

### Windows

Download **OpenSvar-Windows.zip** and copy `OpenSvar.vst3` to
`C:\Program Files\Common Files\VST3\`.

### Linux

Download **OpenSvar-Linux.tar.gz** and copy `OpenSvar.vst3` to `~/.vst3/`.

## Build from source

You need CMake 3.22+, Python 3 for embedding the bundled recordings, and a C++17 compiler (Xcode on macOS, Visual Studio 2022
on Windows). CMake downloads [JUCE](https://juce.com) automatically.

```bash
git clone https://github.com/MrNotMarried/Indianinstruments-.git
cd Indianinstruments-
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release        # DSP tests
```

The plug-ins end up in `build/OpenSvar_artefacts/Release/` (`AU/`, `VST3/`,
`Standalone/`). On Linux, install the packages listed in
[.github/workflows/build.yml](.github/workflows/build.yml) first.

Useful options:

| Option | Default | Meaning |
|---|---|---|
| `-DJUCE_DIR=/path/to/JUCE` | – | use a local JUCE checkout instead of downloading |
| `-DOPENSVAR_BUILD_PLUGIN=OFF` | ON | build only the DSP engine and tests (no JUCE needed) |
| `-DOPENSVAR_BUILD_HOST_TEST=ON` | OFF | build a small VST3 host that loads and stress-tests the plug-in |

## Testing

Every push builds on macOS, Windows and Linux in GitHub Actions and runs:

- `opensvar_tests`: headless DSP tests covering pitch accuracy within 6 cents,
  raga snapping, shruti ratios, meend glides, every tabla bol, the drone,
  the taal player (sample-accurate sync to the host, loops, a stopped
  transport, clock drift, repeatable variations and tihais),
  sample rates from 44.1 to 192 kHz, voice clean-up, and NaN/overload checks.
- `opensvar_host_test` (Linux): loads the built VST3 like a DAW would, and
  checks every instrument, presets, state save/restore, automation and MIDI
  stress at block sizes from 1 to 1024, and the editor.
- **auval** (Apple's Audio Unit validator, the same check Logic Pro runs) and
  **pluginval** on the AU and VST3.

## Project layout

```
src/dsp/          plain C++17 synthesis engine (no dependencies)
  KarplusString.h   string model with jawari
  Drum.*            modal tabla / dholak
  Voices.h          plucked, wind and reed voices
  Engine.*          voices, raga/shruti tuning, sympathetic strings, tanpura drone
  Taal.*            taal definitions and the host-synced taal player
  Tuning.h          ragas, sargam, just intonation
src/Plugin*.cpp   JUCE plug-in wrapper and user interface
tests/            DSP tests and VST3 host test
packaging/        macOS installer script
```

## Contributing

Ideas that would help most:

- Tuning the sound of each instrument by ear (the models have plenty of
  parameters in `Voices.h` and `Drum.cpp`)
- More ragas, with their characteristic shrutis (for example the ati-komal Re of Todi)
- Sarangi, esraj, veena, mridangam and ghatam models
- MPE support for expressive meend
- User-imported sample banks

## Licence

OpenSvar's software is licensed under the **GNU AGPL v3** (see [LICENSE](LICENSE)).
It is built with the [JUCE](https://juce.com) framework, which is used under
its AGPLv3 open-source licence. The software licence covers the plug-in code. You can use OpenSvar to make commercial music.

The third-party recordings retain the individual Creative Commons licenses in the sample credits.

"Svar" (स्वर) means *note* or *tone*.
