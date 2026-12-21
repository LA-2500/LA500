# LA500 (Open500) OS v3.6

Operating system for the **Akai MPC500**: Standalone OS (Akai OS 1.31 modified with 13 tools built in), made on the [Open500](https://github.com/M45K/open500) platform. The tools start by themselves at every power-on; there are no WAV files to load. Replaced pages keep the original MPC500 page one entry away (ENTER DEFAULT). Flashing the factory OS removes LA OS completely; the bootloader is never modified.

## Download

| | |
|---|---|
| **[⬇ OS patcher (HTML)](../../releases/latest/download/Open500-LA-OS-Patcher.html)** | Makes `LA500v36.bin` from Akai OS 1.31, on your computer |
| **[⬇ Quick Start (PDF)](../../releases/latest/download/Open500-LA-Quick-Start.pdf)** | Installation and technical specifications |
| **[⬇ Manual (PDF)](../../releases/latest/download/Open500-Manual-LA-OS-v3.6.pdf)** | Full reference for every tool |

The earlier version with WAV add-ons is [LA v3.1](../../releases/tag/v3.1).

## New in v3.6

**MPC60 pitching.** When a pad is tuned up or down, the MPC500 now steps from sample to sample like the MPC60, instead of smoothing between samples (interpolation). Tuned samples sound grittier and brighter. It is always on and applies to every tuned pad, also in existing projects. Pads at their original pitch sound the same as before.

## New in v3.5

TC 3000 (TIMING CORRECT) now follows the MPC3000 exactly, as measured on the MPC3000's own OS at every swing setting:

- **Every swing setting from 50 to 75 %.** Before, only seven were offered.
- **1/8 at 66 %** was one tick late.
- **The choice of step.** A note goes to the step nearest to where swing puts it, when you record and with DO IT. Before, loosely played notes could land on the wrong step.

The SP-1200 swing type is unchanged.

## New in v3.4

- **Built into the OS.** Install once. Nothing to load after power-on, and loading a project does not remove the tools.
- **Print FX: 24 more effects.** 13 effects after the Ensoniq ASR-10 (reverbs, delays, chorus, phaser, flanger, rotary speaker, distortion, wah), Juno chorus, vinyl simulator, isolator, phaser, and 7 EQs (parametric, kick, snare, hi-hat, clap, tom, 808).
- **Version screen.** MODE + PAD 8 (OTHER), Version shows the LA OS version.
- **SHIFT + ERASE** installs the tools again from flash if something misbehaves.

## Install

1. **Make the OS file.** Open the OS patcher and drop Akai's unmodified `mpc500.bin` (OS 1.31, 514,732 bytes) onto it. Save `LA500v36.bin` (792,720 bytes).
2. **Copy it to the card root.** Remove every other `.bin` file from the card root first.
3. **Flash.** Hold SHIFT and power on. The screen offers OS version 1.31, which is correct: press REC and wait until it has finished. Power off and on.

Updating from v3.4 or v3.5: the same three steps, starting from the original Akai file. Remove the older `LA500v34.bin` or `LA500v35.bin` from the card.

Updating from LA v3.1 or older: start from the original Akai file again, and delete the old add-on folder from the card. Projects saved with the add-on files still work; the files are ignored.

Full procedure and troubleshooting: the [Quick Start](../../releases/latest/download/Open500-LA-Quick-Start.pdf).

## Tools

| Tool | Access | Function |
|---|---|---|
| Program | MODE + PAD 6 | All pad parameters of the current program on one page; Purge |
| Trim | MODE + PAD 5 | Trim with Q-Link slider snapping to transients; extract region to a new pad |
| Zone | Other / Trim | Zone a sample by pressing pads during playback |
| Song | MODE + PAD 12 | Song construction from the pads |
| Seq Edit | MODE + PAD 10 | Sequence length change (with duplicate); bar copy |
| Track | TRACK | Track type, MIDI channel, track select |
| TC 3000 | TIMING CORRECT | MPC3000 or SP-1200 timing correct and swing; shift existing notes |
| 25 Levels | Other | 12 Levels over 25 semitones from a MIDI keyboard |
| S500 | MODE + PAD 4 | Record menu: Audio Track, S500 Input, S500 Convert, Resample, MPC Record |
| Audio Track | Record / Other | Audio recording aligned to bar 1 of the sequence; Resample |
| Pad FX | MODE + PAD 9 | Effects menu |
| Print FX | Pad FX | Offline render of a pad through one of 27 effects to a new sample |
| Master | Pad FX | Master EQ and compressor on the output; Input FX (delay, modulation, reverb) |

Other = MODE + PAD 8. Every tool is also listed there.

## Specifications

| | |
|---|---|
| Target | Akai MPC500, OS 1.31 |
| OS file | Factory image 514,732 bytes; output 792,720 bytes. Open500 loader (1,295 bytes at 0x103EC, over an all-zero region), 4-byte hook pointer at 0x2B328, three small data edits for the Version screen, 277,988 bytes appended. OS size and CRC-32 recomputed. Output verified by SHA-256. No Akai code is distributed. |
| Tools | Stored in flash, installed in working RAM at power-on. The new Print FX effects run from flash. |
| S500 | Anti-alias: 4th-order Butterworth low-pass at 0.45 × rate. Rate: 7.0–44.1 kHz in 0.5 kHz steps, plus 11.25, 26.04 (default) and 29.76 kHz; exact fractional sample-and-hold. Bits: 16/12/8. Optional normalise before quantisation. Pitch-up 0 to +24 semitones. Mono output. |
| TC 3000 | TIMING CORRECT | MPC3000 or SP-1200 timing correct and swing; shift existing notes |

## Source

Tool sources: `sdk/examples/` (for example `python sdk/examples/s500.py` builds and tests one tool in the emulator). SDK, assembler and emulator: `sdk/`. OS build: `firmware/build_standalone.py`, its test `firmware/test_standalone.py`, the patcher page `firmware/build_patcher.py`; Print FX effects in C: `firmware/fxrom/`. Quick Start source: `guide/quickstart.html`. Original Open500 README: `OPEN500-README.md`.

## Contact

Lanny C (LA). Questions and bug reports: doctorbnetwork@gmail.com

Video: [youtube.com/@DoctorbNetwork](https://www.youtube.com/@DoctorbNetwork)

## Licence and Credits

- Built on [Open500](https://github.com/M45K/open500) by M45K and contributors. Open500 and these tools: GNU GPL v3 (`LICENSE`).
- MPC, MPC500, MPC3000 and the S-series are trademarks of Akai Professional. This project is not affiliated with or endorsed by Akai.
