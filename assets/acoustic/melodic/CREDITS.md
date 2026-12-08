# OpenSvar acoustic melody recordings

The recordings below retain their listed licenses. OpenSvar folds the sources to mono, trims leading silence, sets playing levels and resamples them to 32 kHz/16-bit PCM. The sampler changes playback speed to follow the keyboard, raga tuning, pitch bend and glide. Measured source pitches are recorded in roots.tsv. Plucked string samples are faded at the end. Held harmonium, shehnai, bansuri and santoor samples have crossfaded sustain loops.

## Sitar and shehnai

Dr. Narayan Bhagawan Raikar contributed both instruments to the Discord SFZ General MIDI bank. The instrument-specific readmes identify the license as CC0 1.0. OpenSvar uses all 26 standard Str-series sitar FLAC files and 22 Shn-series shehnai FLAC files. The WAV filename retains the source stem.

- Source revision 7a9c478fe331f94f246d33332f0adedb25bbbe27
- Sitar source and license: https://github.com/sfzinstruments/Discord-SFZ-GM-Bank/tree/7a9c478fe331f94f246d33332f0adedb25bbbe27/Discord%20GM/Melodic/105-Sitar
- Shehnai source and license: https://github.com/sfzinstruments/Discord-SFZ-GM-Bank/tree/7a9c478fe331f94f246d33332f0adedb25bbbe27/Discord%20GM/Melodic/112-Shanai
- CC0: https://creativecommons.org/publicdomain/zero/1.0/

## Harmonium

Harmonium Samples – All Keys and Drones by Donya Quick, recorded in the Euterpea Studio at Yale University, is CC0. OpenSvar uses the edited single-key WAV files from the Tone.js Instruments collection by Nicholaus P. Brosowsky, released under CC BY 3.0. Thirty-eight source keys are included. Use of the recordings and the preparation described above does not imply endorsement.

- Original: https://freesound.org/people/donyaquick/sounds/330410/
- Edited WAV files: https://github.com/nbrosowsky/tonejs-instruments/tree/622c2f1c32c8cfce4158ddc3eb26e518ddef37e5/samples/harmonium
- Edited collection license: https://github.com/nbrosowsky/tonejs-instruments/blob/622c2f1c32c8cfce4158ddc3eb26e518ddef37e5/README.md#license
- CC BY 3.0: https://creativecommons.org/licenses/by/3.0/

## Bansuri

Indian bamboo flute recordings by Sankalp Gulati (sankalp), shared under CC BY 4.0, and Flute Sargams by roguentropy, shared under CC0. OpenSvar adapted eleven pitch-labelled excerpts from FluteWizard's edited MP3s. FluteWizard sliced the notes from recordings and scaled levels. OpenSvar created sustain loops and used the reported tuning offsets to map these notes to concert pitch. Sources for each file follow.

- bansuri_64: https://freesound.org/people/sankalp/sounds/179695/
- bansuri_66, 68, 69, 71, 73 and 75: https://freesound.org/people/sankalp/sounds/179693/
- bansuri_76: https://freesound.org/people/sankalp/sounds/179696/
- bansuri_83: https://freesound.org/people/sankalp/sounds/179694/
- bansuri_78 and 79: https://freesound.org/people/roguentropy/sounds/844538/
- Edition and cut list: https://github.com/veeragoni/flutewizard/blob/690763eaa44b522c539f815a33038745174d86ec/scripts/build-samples.mjs
- CC BY 4.0: https://creativecommons.org/licenses/by/4.0/
- CC0: https://creativecommons.org/publicdomain/zero/1.0/

## Santoor

India Santoor by batchku. The performer recorded single-pitch rolls on an Indian santoor with contact microphones. OpenSvar takes short sections of nine recordings, including the played attack and mallet rolls. The source files are dedicated under CC0 1.0. The WAV filenames retain each Freesound ID. The source was the Freesound high-quality MP3 preview of each original AIFF.

- Pack: https://freesound.org/people/batchku/packs/581/
- Freesound recordings: 10665, 10666, 10668, 10669, 10672, 10673, 10674, 10676 and 10677 (https://freesound.org/s/10665/).
- CC0: https://creativecommons.org/publicdomain/zero/1.0/

Manual tanpura uses the drone strings credited in the rhythm recording credits.

## Sarod

**Uma Guha**, sarod, recorded by **Deb Roy** in 1995. Source: “Raga Sri (a Twilight Raga)”, track 6 of *Concert in the Park*, Internet Multicasting Service. The publisher released the album under the Creative Commons Attribution 4.0 International licence. The samples are single strokes excerpted from a performance in the musician's home. They contain the instrument's sympathetic strings, natural pitch inflections and some room sound. [Publisher, recording and licence](https://archive.org/details/RTFM-Fair) · [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)

OpenSvar independently cut the nine excerpts below from the publisher's track06 MP3. The stroke selections and pitch estimates shown by SangeetCentral guided the edits. OpenSvar matched the strokes to the publisher's audio, mixed to mono, reduced low-frequency room rumble, trimmed the boundaries, applied short fades, balanced levels, measured the playable pitches and converted to 32 kHz mono 16-bit PCM. [SangeetCentral sarod study and stroke guide](https://www.sangeetcentral.com/explore/instruments/sarod)

| Bundled file | Stroke | Time in publisher's track | Playback root |
|---|---|---|---|
| `sarod_55.wav` | pa-low | 181.847–184.049 s | 196.80 Hz |
| `sarod_59.wav` | ni-low | 15.507–17.958 s | 248.98 Hz |
| `sarod_60.wav` | sa | 9.706–12.108 s | 262.96 Hz |
| `sarod_61.wav` | re-komal | 4.189–6.244 s | 276.92 Hz |
| `sarod_64.wav` | ga | 154.962–156.675 s | 330.89 Hz |
| `sarod_66.wav` | ma-tivra | 162.387–163.506 s | 371.98 Hz |
| `sarod_67.wav` | pa | 288.065–289.487 s | 397.48 Hz |
| `sarod_72.wav` | sa-high | 333.733–334.829 s | 526.44 Hz |
| `sarod_73.wav` | re-komal-high | 330.659–331.548 s | 553.47 Hz |
