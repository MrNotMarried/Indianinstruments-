# OpenSvar: open-source Indian instruments for Logic Pro and other DAWs

OpenSvar is a free, open-source virtual instrument plug-in with nine Indian
instruments. It runs as an **Audio Unit (AU)** in **Logic Pro** and GarageBand,
as a **VST3** in Ableton Live, Cubase, FL Studio, Reaper, Bitwig and others,
and as a **standalone app**.

The instruments are synthesised with physical modelling, so there is no sample
library to download, and everything (code and sound) is open source.

![OpenSvar screenshot](docs/screenshot.png)

## Instruments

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

The demos are rendered directly by the test program (`opensvar_tests demos/`),
with the tanpura drone on, except for the drums.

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
- Sustain pedal, velocity, 12 factory presets, a reverb and an on-screen
  sargam keyboard.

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

You need CMake 3.22+ and a C++17 compiler (Xcode on macOS, Visual Studio 2022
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
- An optional sample-based mode that loads a user's own recordings

## Licence

OpenSvar is licensed under the **GNU AGPL v3** (see [LICENSE](LICENSE)).
It is built with the [JUCE](https://juce.com) framework, which is used under
its AGPLv3 open-source licence. You may use the plug-in freely in your own
music, including commercial releases: the licence covers the software, not the
music you make with it.

"Svar" (स्वर) means *note* or *tone*.
