# OpenSvar acoustic rhythm recording credits

## Tabla

“Tabla strokes dataset” by Subodh Deolekar (2020), performed by professional tabla players on a set tuned to C♯. Used under Creative Commons Attribution 4.0 International. The attribution and licence apply to the recordings and their edited copies. [Original dataset](https://zenodo.org/records/4327350) · [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)

The bolbox project selected unclipped takes, mixed stereo to mono, trimmed silence, and faded the ends. OpenSvar uses takes 1–4 from each of ten groups in that selection. OpenSvar trimmed the start against each hit's transient, faded the boundaries, and applied a common gain per stroke group using the balance in the bolbox kit. The four takes of each stroke retain their relative dynamics. All files are 44.1 kHz mono 16-bit PCM. [Intermediate kit and provenance at the imported revision](https://github.com/sreshtalluri/bolbox/tree/72d43188aaf5fc6c364f581d565cda3482f648ef/kits/deolekar-tabla)

The four source names in each row correspond, in order, to the four numbered OpenSvar WAVs. Bol names in the left column are the playing positions in OpenSvar. The dataset uses abbreviated class names. OpenSvar maps its short, closed `Tr` stroke to Ra. Dhin combines separate Tin and Ge recordings. Ghe uses the open bass stroke for its pitch slide.

| OpenSvar bol | Original Zenodo filenames for takes 1 to 4 |
|---|---|
| Dha | `Dh_Test06.wav`, `Dh_Test11.wav`, `Dh_Test16.wav`, `Dh_Test21.wav` |
| Ge | `Ge_Test06.wav`, `Ge_Test11.wav`, `Ge_Test16.wav`, `Ge_Test21.wav` |
| Ke | `Ka_Test06.wav`, `Ka_Test11.wav`, `Ka_Test16.wav`, `Ka_Test21.wav` |
| Na | `Na_Test02.wav`, `Na_Test03.wav`, `Na_Test04.wav`, `Na_Test05.wav` |
| Ta | `Ta_Test01.wav`, `Ta_Test06.wav`, `Ta_Test12.wav`, `Ta_Test17.wav` |
| Tin | `Tin_Test01.wav`, `Tin_Test06.wav`, `Tin_Test12.wav`, `Tin_Test17.wav` |
| Tun | `Tu_Test01.wav`, `Tu_Test06.wav`, `Tu_Test12.wav`, `Tu_Test17.wav` |
| Tit | `Ti_Test01.wav`, `Ti_Test06.wav`, `Ti_Test12.wav`, `Ti_Test17.wav` |
| Te | `T_Test01.wav`, `T_Test06.wav`, `T_Test12.wav`, `T_Test17.wav` |
| Ra | `Tr_Test01.wav`, `Tr_Test06.wav`, `Tr_Test11.wav`, `Tr_Test17.wav` |

## Tanpura drone recordings

“Acoustic Tanpura 4” (Pa tuning) and “Acoustic Tanpura 5” (Ma tuning) by Sankalp Gulati, credited on Freesound as **sankalp**. The recordist describes a close-miked large tanpura with the jawari thread in place, recorded at the Tapan music centre tuning demonstration in Barcelona. Used under Creative Commons Attribution 4.0 International. [Acoustic Tanpura 4](https://freesound.org/people/sankalp/sounds/153263/) · [Acoustic Tanpura 5](https://freesound.org/people/sankalp/sounds/153265/) · [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)

OpenSvar decoded the Freesound HQ MP3 previews, downmixed them to mono, selected four successive cycles, matched the playback level, and crossfaded the last 360 milliseconds into the waveform preceding the start of each loop. The exported files use 44.1 kHz mono 16-bit PCM. Each loop can repeat without a silent gap. The player can transpose it from its measured Sa.

| Bundled file | Source sound | Window in source | Measured Sa |
|---|---|---|---|
| `tanpura_cycle_pa_1.wav` | 153263 | 15.935–31.292 s | about 138.86 Hz |
| `tanpura_cycle_ma_1.wav` | 153265 | 21.650–37.928 s | about 138.67 Hz |

## Individual drone string plucks

Four recordings by **luckylittleraven**, dedicated under CC0 1.0 Universal. The artist recorded the four tanpura strings of a Swar Sangam, which combines drone strings and a swarmandal. These sources supply individually controllable plucks. OpenSvar decoded the MP3 copies, mixed to mono, trimmed the starts and tails, applied brief boundary fades, and balanced string levels. [Source pack](https://freesound.org/people/luckylittleraven/packs/23512/) · [Intermediate audio provenance](https://github.com/SimardeepSG/tabla_app/blob/b4e7a176e7c977c783f1f98894a080661638793d/ATTRIBUTIONS.md) · [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/)

| Bundled file | Freesound source | Measured pitch |
|---|---|---|
| `tanpura_sa_1.wav` | [C sharp, 416605](https://freesound.org/people/luckylittleraven/sounds/416605/) | 138.25 Hz |
| `tanpura_low_sa_1.wav` | [Low C sharp, 416597](https://freesound.org/people/luckylittleraven/sounds/416597/) | 69.29 Hz |
| `tanpura_pa_1.wav` | [G sharp, 416598](https://freesound.org/people/luckylittleraven/sounds/416598/) | 103.68 Hz |
| `tanpura_dha_1.wav` | [A sharp, 416606](https://freesound.org/people/luckylittleraven/sounds/416606/) | 116.35 Hz |

## Dholak

“DHOLAK (BASS SKIN)” and “DHOLAK (TREBLE SKIN)” by **curesforbrokenhearts**, dedicated under CC0 1.0 Universal. OpenSvar used the Freesound HQ MP3 previews of one palm strike on each head, mixed the channels to mono, trimmed silence, set the peaks to 0.65 full scale, and faded the boundaries. [Bass skin, 536872](https://freesound.org/people/curesforbrokenhearts/sounds/536872/) · [Treble skin, 536871](https://freesound.org/people/curesforbrokenhearts/sounds/536871/) · [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/)
