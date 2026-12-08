# SEQOSC operator manual

SEQOSC 0.0.1 for the M‑VAVE FM‑1. The sequencer is the oscillator.

## The idea in one minute

<p align="center"><img src="screenshots/boot.png" width="320" alt="The boot screen"></p>

A step sequencer goes round its steps, one after the other, and starts again. Usually it does that a few times a
bar. Let it go round **262 times a second** and you no longer hear steps: you hear a **tone**, C4, and the steps are
the **shape of its wave**. Sixteen steps that rise and fall like a sine sound like a sine; two steps, high and low,
sound like a square wave; the bits of a number sound like a number. **Change a step and the tone changes.**

That is SEQOSC. Every key plays the sequencer at the speed of its pitch.

Now turn the **SELECT** knob to the left: **ZOOM**. Each detent halves the speed. A few octaves down the tone
becomes a buzz, then a rattle, then single **clicks**: every step you hear on its own, louder the bigger the jump
into it. A key is a **tempo** now (an octave higher goes twice as fast), a chord a **polyrhythm**: C E G go round
4 against 5 against 6. Turn it back and the rhythm speeds up into a tone again.

The **BANK** is four resonant bands after the steps. At audio rate they lift some of the wave's harmonics and leave
the others out. Under ZOOM every click **strikes** them and they **ring**, at the pitch of the key you hold (TRACK on
KEY): a slowed chord rings its own chord.

Hold a chord, press SEL to keep it, and turn SELECT. Then try PRESETS: DATA CLICKS.

The colours: **white** is the steps, **cyan** the signal (the wave, the ZOOM, the bands), **red** the clicks and REC.

## On every page

```
C4 E4 G4                  [battery]     the page (HOME: the notes sounding)
C MAJOR                  ■ 1/128        the note line: the notes (or the key and scale on HOME); the ZOOM, and a
[ the picture ]                          light that flashes red on every click (cyan and steady at audio rate)
1 ZOOM              1/128                the four knobs, KNOB 1..4
2 SMOOTH            STEPS
3 BANK                  0
4 GLIDE               OFF
SELECT: ZOOM   HOME: LOUPE               what a button does here, or what just happened
```

The keys **glow** where the notes of the scale are, and the keys you hold (or HOLD keeps) are **lit**. Under ZOOM the
**SEQ** button flashes on every click.

## The panel

| Control | What it does |
| --- | --- |
| **Keys** | A **note**, snapped to the scale. Up to 6 at once (GLO: VOICES). Each one plays the pattern at its pitch: under ZOOM, at its tempo |
| **SELECT** (encoder) | **ZOOM**, on every page: a detent is an octave slower (left) or faster (right), from **AUDIO** to **1/16384**. The change glides, an octave in about 90 ms |
| **ALGORITHM** (encoder) | A **pattern** to start from (see below). It replaces the steps |
| **PRESETS** (encoder) | The **sounds**: 8 to start from, then USER 1..8 |
| **OCT+ / OCT−** | The keys an **octave** up / down (lit while not at the middle) |
| **SEL** | **HOLD**: the notes you hold stay when you let go. While HOLD is on, a key adds its note, or takes it away if it is there. SEL again lets go. **Hold SEL**: silence (and HOLD off). While recording: a step at **0** |
| **PLAY/STOP** | The pattern plays itself as a **melody** (SEQ 2). A MIDI clock's START does the same |
| **REC** | **Draws the pattern with the keys**: REC, then keys, each one the next step; REC again ends it |
| **HOME, SEQ, EDIT, ENV, LFO, ARP, FX, GLO** | Their page. Pressed again on their own page: **HOME** the LOUPE, **ARP** and **LFO** on / off, the others their second page |
| **SEQ** held on the SEQ page | A **new pattern**: a random walk, 6 to 32 steps |
| **EDIT** held on the EDIT page | **New bands**: new harmonics (or notes), RES and WIDTH |
| **SAVE** | Saves the sound into the USER slot you are on (or the last one you used), and the key, scale, voices and MIDI settings |
| **MASTER** | The volume |

## HOME: time, shape, colour

<p align="center"><img src="screenshots/home.png" width="320" alt="HOME at audio rate"> <img src="screenshots/clicks.png" width="320" alt="HOME zoomed to 1/128"></p>

Above: **the pattern**, a bar a step. When the voices go slowly enough to see (under ~40 steps a second), a mark
under the bars shows the step each voice is on. Below: **the sound itself**, as an oscilloscope draws it: a wave at
audio rate, single spikes (and their rings) under ZOOM.

| Knob | | |
| --- | --- | --- |
| 1 | **ZOOM** | The same as the SELECT knob: **AUDIO**, 1/2, 1/4 .. 1/16384 |
| 2 | **SMOOTH** | **STEPS**: each step held until the next, square corners, bright and buzzy (and under ZOOM, sharp clicks). Up to **SLOPES**: a straight line from step to step, soft and dark (under ZOOM: hardly a click at all) |
| 3 | **BANK** | The four bands **together**, up or down, −36 .. +36 semitones |
| 4 | **GLIDE** | OFF, or a new note slides from the last one (with ZOOM: the tempo slides, an accelerando) |

**HOME pressed again**: the **LOUPE**. It jumps to audio rate (the ZOOM grows grey), so you hear the tone your clicks
are made of; press it again to fall back to your ZOOM. With the glide on ZOOM this is a swoop down and up.

## SEQ: the pattern

<p align="center"><img src="screenshots/seq.png" width="320" alt="The SEQ page"> <img src="screenshots/rec.png" width="320" alt="Recording a pattern with the keys"></p>

The pattern is up to **32 steps**, each a **level from −8 to +8**. All the voices play the same pattern.

| Knob | | |
| --- | --- | --- |
| 1 | **STEP** | Which step KNOB 2 sets (cyan in the picture) |
| 2 | **LEVEL** | That step's level, −8 .. +8 |
| 3 | **LENGTH** | 2 .. 32 steps. The new steps repeat the first ones (at twice the length the wave is there twice in a cycle: an octave up). Under ZOOM the cycle lasts as long whatever the LENGTH: more steps, faster clicks in the same bar |
| 4 | **MUTATE** | OFF, or the pattern **drifts**: now and then one step moves a level up or down, from once in 4 s to 60 times a second. The tone changes slowly, or bubbles; under ZOOM the rhythm evolves |

**REC** draws a pattern **with the keys**: press REC (it goes to this page), then keys, one after the other: each key
is the **next step**, its level by where it is on the keyboard: the lowest key (F3) is −8, the middle one (F#4) 0,
the highest (G5) +8. **SEL** is a step at 0. The wave changes as you play (after the second key), up to 32 steps. REC
again: done. **So a melody becomes a waveform.**

**Hold SEQ**: a new pattern, a random walk.

The **title** says where the pattern came from (SINE, RULE 30 .., or DRAWN once you have changed it).

### ALGORITHM: patterns to start from

| | |
| --- | --- |
| **SINE** | 16 steps, one cycle of a sine. Under ZOOM: soft clicks that swell and fall |
| **TRIANGLE**, **SAW** | 16 steps. SAW: one big click a cycle (the jump back down), small ones on the way up |
| **SQUARE** | 2 steps, high and low: the purest square, two clicks a cycle |
| **PULSE** | 8 steps, a narrow pulse |
| **SPIKE** | 16 steps, one high, the rest 0: one tick a cycle (a metronome under ZOOM, a thin buzz at audio rate) |
| **STAIRS** | 4 steps up: a sawtooth in four stairs |
| **BINARY** | the 16 bits of a number: 1 high, 0 low (a new number each time) |
| **RULE 30** | a row of Wolfram's rule‑30 cellular automaton, 32 cells: order and chaos at once |
| **PRIMES** | 2, 3, 5, 7, 11 .. each taken modulo 17, around 0: 32 steps |
| **FIBONACCI** | 1, 1, 2, 3, 5, 8 .. modulo 17: 24 steps |
| **MORSE** | "S E Q" in Morse code: on high, off low, 28 steps |
| **NOISE** | 16 random levels |
| **DUST** | 32 steps, mostly 0, a few clicks here and there |

### SEQ 2: the melody (SEQ pressed again)

<p align="center"><img src="screenshots/melody.png" width="320" alt="SEQ 2, the melody"></p>

**PLAY** plays the **same pattern** as a **melody** at the TEMPO: each step's level is a note of the scale above the
key (an octave above the lowest key's), a step at **0 is a rest**. And every note it plays is made of the pattern,
too: the wave is the tune is the wave.

| Knob | | |
| --- | --- | --- |
| 1 | **RATE** | 1/32 .. 1/2 a step |
| 2 | **RANGE** | How far the top level (+8) reaches: 1 .. 16 steps of the scale (the bottom level as far down) |
| 3 | **GATE** | How long each note holds; **TIED** at 100 % |
| 4 | **ROTATE** | Turns the pattern a step along, every step one place on (at audio rate you hear nothing; under ZOOM and in the melody the rhythm turns) |

The keys still play over the melody. With the ARP on, the melody's note goes to the arp.

## EDIT: the bank

<p align="center"><img src="screenshots/bank.png" width="320" alt="The BANK page"> <img src="screenshots/bank2.png" width="320" alt="BANK 2: RES, MIX, TRACK and WIDTH"> <img src="screenshots/ring.png" width="320" alt="BANK 2 under ZOOM"></p>

Four resonant **band‑passes**, side by side, after the steps. The picture runs from 30 Hz (left) to 16 kHz (right):
in grey the **harmonics** the pattern makes on the note sounding (C4 when none does), in cyan the **four bands**,
numbered. Where a band meets a harmonic, that harmonic comes through.

| Knob | EDIT | EDIT 2 (EDIT pressed again) |
| --- | --- | --- |
| 1 | **BAND 1** | **RES**: how narrow the bands are, Q 0.7 (wide, gentle) .. Q 400 (a single ringing line) |
| 2 | **BAND 2** | **MIX**: DRY (only the steps) .. 100 % (only the bands) |
| 3 | **BAND 3** | **TRACK**: **KEY** or **FIXED** |
| 4 | **BAND 4** | **WIDTH**: bands 1 and 3 to the left, 2 and 4 to the right; MONO .. wide |

- **TRACK on KEY**: each band sits on a **harmonic of the note**: x1/4, x1/3, x1/2, x1, x2, x3 .. x16, x18, x20, x24,
  x32. Play another key and the bands move with it. Under ZOOM this is the magic: the clicks ring **at the pitch of
  the key**, so a chord slowed down rings its chord, and x1 x3 x5 x7 rings like a clarinet's overtones.
- **TRACK on FIXED**: each band is a **note of its own**, C1 .. C9, whatever you play: formants, or a chord that every
  click rings, whichever key plays the rhythm.

How loud the bands are follows how fast the steps go. For a **tone**, a band passes a harmonic just as loud as it
was (a pure SINE pattern has hardly any harmonics: try SAW, BINARY or RULE 30). For **clicks**, a band rings after
each click about as high as the click, at any pitch and any RES: a higher RES only rings longer.

**Hold EDIT**: new bands (and a new RES and WIDTH).

## ENV: the envelope

<p align="center"><img src="screenshots/env.png" width="320" alt="The ENVELOPE page"> <img src="screenshots/env2.png" width="320" alt="ENVELOPE 2: TO BANK and TO PITCH"></p>

| Knob | ENV | ENV 2 (ENV pressed again) |
| --- | --- | --- |
| 1 | **ATTACK**, 2 ms .. 20 s | **TO BANK**: the bands start this far off (−48 .. +48 semitones) and fall into place in the DECAY time: a sweep, a "pew" |
| 2 | **DECAY**, 2 ms .. 20 s, down to SUSTAIN | **TO PITCH**: the note starts this far off and falls into place in the DECAY time: a zap, a kick (under ZOOM: the rhythm starts fast and slows into its tempo) |
| 3 | **SUSTAIN** | |
| 4 | **RELEASE**, after you let go | |

The bars on the right of the picture are the voices now. Under ZOOM a long RELEASE lets the clicks go on after you let
go of the key.

## LFO

<p align="center"><img src="screenshots/lfo.png" width="320" alt="The LFO page"></p>

| Knob | | |
| --- | --- | --- |
| 1 | **TARGET** | **PITCH** (vibrato; under ZOOM the tempo sways, and the bands with it), **ZOOM** (the speed alone, ±8 octaves: the bands stay on the key. Slow and deep, it is a **tape stop** and start), **BANK** (the four bands sweep), **SMOOTH** (steps and slopes in turn), **LEVEL** (tremolo) |
| 2 | **RATE** | 0.02 .. 20 Hz |
| 3 | **DEPTH** | How much (turning it up switches the LFO on) |
| 4 | **SHAPE** | SINE, TRIANGLE, RISE, FALL, SQUARE, RANDOM |

LFO pressed again on its page: on / off.

## ARP

<p align="center"><img src="screenshots/arp.png" width="320" alt="The ARP page"></p>

The arp plays the notes you hold (or HOLD keeps, or the melody plays), one at a time; each note restarts the pattern
from its first step. **ARP pressed again**: on / off.

| Knob | | |
| --- | --- | --- |
| 1 | **PATTERN** | **UP**, **DOWN**, **UP‑DOWN**, **RANDOM**, and **SELF**: the **pattern** picks: step by step, its level chooses the note (low level, low note), and a step at 0 is a rest. The picture shows SELF's rhythm, big dots the high levels |
| 2 | **RATE** | 1/4 .. 1/48, at the TEMPO |
| 3 | **OCTAVES** | 1 .. 4 |
| 4 | **GATE** | How long each note holds: 5 .. 100 % of a step |

## FX

<p align="center"><img src="screenshots/fx.png" width="320" alt="The FX page: the oscillator into DRY, ECHO, HALL and CRUSH"> <img src="screenshots/fx2.png" width="320" alt="FX 2: FEEDBACK, HALL SIZE, DRY and GRIT"></p>

| Knob | FX | FX 2 (FX pressed again) |
| --- | --- | --- |
| 1 | **ECHO** | **FEEDBACK**: how long the echoes go on |
| 2 | **TIME**: the echo, 1/32 .. 1/4 D, at the TEMPO | **HALL SIZE** |
| 3 | **HALL** | **DRY**: the voices themselves (0 %: only the effects) |
| 4 | **CRUSH**: a broken digital twin, mixed in | **GRIT**: how broken: fewer bits, a lower rate |

The three run side by side (in parallel), each hearing the voices on its own.

## GLO

<p align="center"><img src="screenshots/glo.png" width="320" alt="The GLO page: the key and scale on a keyboard"> <img src="screenshots/glo2.png" width="320" alt="GLO 2: MIDI CH, SYNC, LOAD and ROOM FOR"></p>

| Knob | GLO | GLO 2 (GLO pressed again) |
| --- | --- | --- |
| 1 | **KEY** (or press a key on this page) | **MIDI CH** (OMNI, 1..16) |
| 2 | **SCALE**: 48 scales, from MAJOR and MINOR to the pentatonics, the modes, Japanese, ragas, Slendro, just intonation | **SYNC**: AUTO (a MIDI clock leads) or INTERNAL |
| 3 | **VOICES**: 1 (MONO: a new note while a key is down takes over without a new attack; with GLIDE it slides there) .. 6 | **LOAD**: how much of its time the audio takes |
| 4 | **TEMPO** (the arp, the melody, the echo) | **ROOM FOR**: how many voices the time allows now |

The key, the scale and the voices are the music, not the sound: they stay when you load another sound.

**Six voices** is the most that can plausibly fit the FM‑1's audio interrupt (each voice is a pattern oscillator and
four resonators, every frame: see the README). SEQOSC times its own audio: if a block takes more than 85 % of its
time (or 3/4, three blocks running), the oldest voice is let go (in ~20 ms), and the voices come back one by one once there is room again.
GLO 2 shows it: LOAD in red over 75 %, ROOM FOR in red when it is fewer than VOICES.

## The sounds

| | |
| --- | --- |
| **SINE TONE** | The SINE pattern a little rounded, the bands on x1 x2 x3 x5. The place to start: turn SELECT |
| **DATA CLICKS** | A number's bits, ZOOM 1/128: clicks ringing on x1 x2 x4 x8, echoed. Hold a chord |
| **RULE 30** | The cellular automaton as a rhythm, ringing on x1 x3 x5 x7, a hall |
| **GLASS PULSE** | SPIKE at 1/64: one tick and its echo, struck glass |
| **SUB SAW** | A 16‑step saw at audio rate, a zap at the start of each note, a glide |
| **MORSE ARP** | "SEQ" in Morse, the arp on SELF: the code picks the notes, the top one for a dot or a dash, the bottom one between |
| **PRIME CLOCK** | The primes at 1/512, ringing a fixed chord (C5 E5 G5 B5): one key is a slow clock |
| **TAPE STOP** | STAIRS, the LFO on ZOOM: from a tone down to clicks and back, again and again |

## MIDI

- **In**: notes (snapped to the scale; on the channel of GLO 2, or OMNI), the sustain pedal, pitch bend (±2
  semitones: under ZOOM a bend bends the tempo), CC 7 (volume), all notes off, program change (a sound), the clock
  and START / STOP (PLAY: the melody). Over USB and the TRS jack.
- **Out** (USB): the notes the keys, the melody and the arp play.

## Updating, the backup, the mirror

As every Dinghy firmware: [the Firmware Hub](https://thefirmwarehub.com) installs it; OCT− held while switching on is
the USB rescue. The backup page and FM‑1 Mirror work as in Dinghy.
