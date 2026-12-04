# SEQOSC

<p align="center">
  <img src="docs/screenshots/boot.png" width="320" alt="SEQOSC boot screen: sixteen step-sequencer bars that are one cycle of a sine, the wave in cyan through their tops, a row of clicks under them">
  <img src="docs/screenshots/home.png" width="320" alt="HOME page at audio rate: the pattern as bars, the sound as an oscilloscope draws it">
</p>
<p align="center">
  <img src="docs/screenshots/clicks.png" width="320" alt="HOME page zoomed to 1/128: the pattern is a rhythm now, each voice's step marked under it">
  <img src="docs/screenshots/bank.png" width="320" alt="BANK page: the four resonant bands over the pattern's harmonics">
</p>

> [!WARNING]
> **Not tested on a real FM‑1 yet.** SEQOSC has only been tested on a computer. Install it on your FM‑1 at your own
> risk, and keep the stock firmware or another firmware ready to flash back.

SEQOSC is an instrument where **the sequencer is the oscillator**, for the **M‑VAVE FM‑1**.

A step sequencer of up to 32 steps runs so fast that **one time round the pattern is one cycle of the wave**: play
C4 and it goes round 262 times a second. The steps *are* the waveform. Change a step and the tone changes.

Then turn **ZOOM** down. Octave by octave the sequencer slows, until every step is a **click** of its own, louder the
bigger the jump. Now a key is a **tempo** (an octave up goes twice as fast) and a chord is a **polyrhythm** (C E G:
4 against 5 against 6). Four resonant bands, tuned to the harmonics of the key you hold, **ring** every time a click
strikes them: a slowed chord rings its own chord. Pitch becomes rhythm and rhythm becomes pitch, at the turn of one
knob: clicks, sine pings and data, as in the music of Alva Noto and the Raster label.

- **The pattern (SEQ)**: STEP, LEVEL, LENGTH and **MUTATE** (the wave drifts, a step at a time). **REC** and play
  keys: a **melody becomes a waveform**, low keys low, high keys high. Hold SEQ: a new pattern.
- **ALGORITHM**: 14 patterns to start from: SINE, TRIANGLE, SAW, SQUARE, PULSE, SPIKE, STAIRS and waves made of
  numbers: **BINARY**, **RULE 30** (a cellular automaton), **PRIMES**, **FIBONACCI**, **MORSE** ("SEQ"), NOISE, DUST.
- **ZOOM** on the SELECT knob, on every page: from AUDIO to 1/16384, gliding. **HOME again: the LOUPE**, a jump to
  audio rate and back. **SMOOTH**: steps (bright, square corners) .. slopes (soft).
- **The BANK (EDIT)**: four resonant band‑passes. **KEY**: each on a harmonic of the note (x1/4 .. x32);
  **FIXED**: each on a note of its own. RES up to Q 400, MIX, WIDTH (bands left and right).
- **PLAY**: the same pattern plays itself as a **melody** (its levels are notes of the scale, a 0 is a rest), and
  every note of it is made of the pattern too.
- **ARP** with **SELF**: the pattern picks the arp's notes and rests. **ENV** with TO BANK and TO PITCH (a zap, a
  sweep that falls into place). **LFO** on PITCH, **ZOOM** (a tape stop), BANK, SMOOTH, LEVEL.
- **ECHO, HALL and CRUSH** in parallel. 8 sounds and 8 USER slots. One page per button, no menus inside menus.
- **6 voices**, and a **time guard**: SEQOSC times its own audio, and if a block ever runs long it lets the oldest
  voice go (GLO 2 shows the LOAD).
- **Dinghy inside**: MIDI clock sync, MIDI in (notes, snapped to the scale) and out, USB audio, FM‑1 Mirror, the
  backup page; it also builds for the SMK‑37.

[Read the operator manual](docs/OPERATOR-MANUAL.md) · [Credits and licenses](LICENSING.md) · [Changelog](CHANGELOG.md)

**Version 0.0.1** builds as `seqosc_0.0.1.fwsc` (on the `build` branch). The host tests pass. It has **not yet been
installed on a physical FM‑1**.

## How many voices

Each voice is one pattern oscillator (with anti‑aliased corners) and four resonant band‑passes, every frame. On the
computer (`tests/run_host.sh`, the audio counted by Valgrind) a voice costs about **225 instructions a frame**, and
ECHO + HALL + CRUSH about 380 together: **6 voices with every effect on come to ~1650–1750**, 5 to ~1450–1520,
4 to ~1230–1290.
Dinghy's yardstick is sloopDX's engines, which sit at 1000–1500 there and fit the FM‑1's audio interrupt. So SEQOSC
has **6**, the most that can plausibly fit, and it watches its own time on the FM‑1: if a block takes more than
85 % of its 5.8 ms (or 3/4 three blocks running), the oldest voice is let go in ~20 ms, and the voices come back one by one when there is room
again. GLO 2 shows the **LOAD** and how many voices it has **ROOM FOR**. GLO's VOICES sets fewer, if you like.

## Build

SEQOSC builds like [Dinghy](https://github.com/zvenson/dinghy), the platform it is written on: Python 3 with Pillow,
the JieLi toolchain (`tools/get_toolchain.sh`) and three files of the JieLi AC79 SDK, then `sh build.sh` (macOS:
through Docker). `sh tests/run_host.sh` runs SEQOSC on your computer: the screens as PNG, the sound as WAV
(`tests/scripts/tour.txt` is a tour). Every push to `main` builds the package on GitHub and leaves it on the `build`
branch.

## Credits

SEQOSC is written on [Dinghy](https://github.com/zvenson/dinghy) by zvenson (its platform, MIDI clock sync, MIDI,
mirror and backup kit), which carries the [Felucca](https://github.com/hugelton/Felucca) and
[SLOOP](https://github.com/isod89/sloop-fm1) platform work. The delay, the hall, the scales and the look of the pages
come from [LOOPHEADS](https://github.com/jaak-stjaaques/LOOPHEADS-public), [BUOY](https://github.com/jaak-stjaaques/BUOY),
[PLUMB](https://github.com/jaak-stjaaques/Plumb), [CLEPSYDRA](https://github.com/jaak-stjaaques/Clepsydra), SWELL and
[NAUTILUS](https://github.com/jaak-stjaaques/Nautilus). The screen font is [IBM Plex Mono](https://github.com/IBM/plex).
The resonators are Andrew Simper's state‑variable filters (Cytomic); the anti‑aliased corners are polyBLEP. Running a
sequencer at audio rate is an old modular trick (a Buchla 248 or a Serge sequencer driven by an oscillator); rule 30
is Stephen Wolfram's.

The firmware is distributed under [GPL-3.0-only](LICENSE). The [full credits](LICENSING.md) keep the upstream notices
and list the separately licensed assets.
