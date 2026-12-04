# NAUTILUS operator manual

NAUTILUS 0.0.1 for the M‑VAVE FM‑1. An instrument that climbs for ever.

## The idea in one minute

<p align="center"><img src="screenshots/boot.png" width="320" alt="The boot screen"></p>

In 1964 Roger Shepard made a tone out of **eight sine waves an octave apart**, and played it through a **window**: the
middle ones loud, the highest and the lowest fading to nothing. Raise every partial a little: the top one fades out, a
new one fades in at the bottom, and after an octave you are exactly where you began. But all the way, it sounded as if
it **went up**. Play a scale on it and it climbs for ever.

NAUTILUS is made of those tones. **Every note is a pitch class**, not a pitch: a C is every C at once. And everything
that moves is built to move for ever:

- **The CLIMB** walks every voice up (or down) the scale, without end.
- **OCT+ / OCT−** walk it by hand, and the **SELECT** knob, an endless knob, walks it a step a detent.
- **The arp** can speed up for ever (**ACCEL**: Risset's rhythm), and its **SPIRAL** starts every round a step higher.
- **The SEQ** loop can rise a step every time round (**SPIRAL**).

None of it ever leaves. A nautilus grows like that: chamber after chamber, every turn the same shape, bigger.

Hold a chord, press SEL to keep it, and listen. Then turn KNOB 1 on the HOME page.

The shell's colours carry the idea on the screen: **pearl** is the voices, **coral** is the climb, **sea** is the air
the effects make.

## On every page

```
C E G                     [battery]     the page (HOME: the notes sounding)
C MAJOR                  ////////       the note line: the notes (or the key and scale on HOME), and the barber pole:
[ the picture ]                          it turns right as the stairs climb, left as they fall, and stands still with them
1 CLIMB            UP 1/4                the four knobs, KNOB 1..4
2 WALK              STEPS
3 CENTER               F4
4 WIDTH           4.9 OCT
OCT+ UP   OCT- DOWN   SEL HOLD           what a button does here, or what just happened
```

The keys **glow** where the notes of the scale are, and the keys you hold (or HOLD keeps) are **lit**. OCT+ glows
while the stairs climb, OCT− while they fall; each flashes on a step.

## The panel

| Control | What it does |
| --- | --- |
| **Keys** | A **note**, snapped to the scale: every key plays (a key between two notes of the scale plays the nearer one, the lower at a tie). Up to 4 at once (GLO: VOICES). The octave of a key does not matter: a Shepard tone has every octave |
| **OCT+** | **One step up the stairs**: every voice, to the next note of the scale. **Held**: on up, a step every 1/16 (SLIDE: smoothly, an octave a bar) |
| **OCT−** | **One step down**; held, on down |
| **SELECT** (encoder) | **Walks the stairs**: a step a detent, up clockwise, down the other way. It never ends |
| **ALGORITHM** (encoder) | The **engine**: PEARL, REED, WIND |
| **PRESETS** (encoder) | The **sounds**: 8 to start from, then USER 1..8 |
| **SEL** | **HOLD**: the notes you hold stay when you let go. While HOLD is on, a key adds its note, or takes it away if it is there. SEL again lets go. **Hold SEL**: silence (and HOLD off). While recording: a **rest** |
| **PLAY/STOP** | Plays the **SEQ**. A MIDI clock's START does the same |
| **REC** | Records the **SEQ**: REC, then play the notes one by one (SEL for a rest), then REC again |
| **HOME, EDIT, ENV, LFO, ARP, SEQ, FX, GLO** | Their page. Pressed again on their own page: **HOME** makes the climb **stand still** (or go on), **LFO** turns the LFO on or off, **ARP** starts or stops the arp, **FX** and **GLO** show their second page |
| **EDIT** held on the EDIT page | A **new voice**: a random engine, window, envelope and LFO |
| **SEQ** held on the SEQ page | Clears the SEQ |
| **SAVE** | Saves the sound into the USER slot you are on (or the last one you used), and the key, scale, voices and MIDI settings |
| **MASTER** | The volume |

## HOME: the shell

<p align="center"><img src="screenshots/home.png" width="320" alt="The HOME page"></p>

On the left, **a nautilus**: a spiral that makes **one turn an octave**, the key at the top. Every partial of every voice
is a **pearl** on it, at its note's angle, as big as the window lets it be loud. A voice's eight partials lie on one
ray, a whorl apart. As the voice climbs, its pearls turn round and move outward; the outer ones shrink away and new
ones grow at the heart.

On the right, **the window**: the dotted bell is what you hear, low to high. The lines are the partials. As the notes
climb they march to the right and fade, and come back in from the left. Each voice has its colour: pearl, coral, sea,
lilac.

| Knob | | |
| --- | --- | --- |
| 1 | **CLIMB** | How fast, and which way, the stairs go: **STILL**, or **UP** / **DOWN** a step every **8 BARS, 4 BARS, 2 BARS, 1 BAR, 1/2, 1/4, 1/8, 1/16, 1/32**, at the TEMPO. In SLIDE: a semitone in that time |
| 2 | **WALK** | **STEPS**: the voices jump to the next note of the scale. **GLIDES**: they glide there over most of the step. **SLIDE**: they slide on and on, smoothly, out of the scale and back in (Risset's endless glissando) |
| 3 | **CENTER** | Where the window sits: E2 (dark, deep) .. F#6 (bright, airy) |
| 4 | **WIDTH** | How many octaves you hear: 2 (a focused, almost ordinary note) .. 8 (the whole shell, the strongest illusion) |

**HOME pressed again**: the climb **stands still** (the barber pole stops, the CLIMB turns grey). Again: it goes on.
OCT+, OCT− and SELECT still walk the stairs while it stands still.

## EDIT: the voice

<p align="center"><img src="screenshots/edit.png" width="320" alt="The EDIT page"></p>

The picture is one partial's wave, as KNOB 1 turns it. A voice is eight of them, an octave apart.

| Engine | | 1 |
| --- | --- | --- |
| **PEARL** | Pure sines: the classic Shepard tone. Turned up, each partial grows an organ's **mixture**: the twelfth and the seventeenth (a quint and a tierce) | **OVERTONES**: PURE .. a full mixture |
| **REED** | Sines that grow into a soft saw (eight harmonics), like a reed organ | **BITE** |
| **WIND** | Each partial is a narrow band of noise: a wind that whistles in tune | **BREATH**: a whistle (narrow) .. a hiss (wide) |

High up, the overtones fade by themselves, so nothing turns harsh or aliases.

| Knob | | |
| --- | --- | --- |
| 2 | **STRETCH** | OFF (true octaves), or octaves a little wide, up to 30 cents: the partials beat and shimmer, like a piano's |
| 3 | **DRIFT** | Every partial of every voice drifts slowly on its own, up to 10 cents: the tone breathes |
| 4 | **SPREAD** | MONO, or each partial sits left or right by where it is in its octave: next partials on opposite sides, and as a note climbs, its partials **swing across** you |

## ENV: the envelope

| Knob | | |
| --- | --- | --- |
| 1 | **ATTACK** | 5 ms .. 20 s |
| 2 | **DECAY** | 5 ms .. 20 s, down to SUSTAIN |
| 3 | **SUSTAIN** | 0 .. 100 % |
| 4 | **RELEASE** | 5 ms .. 20 s, after you let go |

The bars on the right of the picture are the voices now.

## LFO

| Knob | | |
| --- | --- | --- |
| 1 | **TARGET** | **TIDE** (the window moves up and down, up to two octaves: the sound brightens and darkens like a tide), **WIDTH** (the window opens and closes), **VIBRATO**, **TREMOLO**, or **SPIN** (the partials' places, left and right, turn round you; DEPTH widens them) |
| 2 | **RATE** | 0.02 .. 10 Hz |
| 3 | **DEPTH** | How much (turning it up switches the LFO on) |
| 4 | **SHAPE** | SINE, TRIANGLE, **RISE** (a ramp up: on TIDE, a brightening that starts again and again), **FALL**, RANDOM |

LFO pressed again on its page: on / off.

## ARP

<p align="center"><img src="screenshots/arp.png" width="320" alt="The ARP page"></p>

The arp plays the notes you hold (or HOLD keeps, or the SEQ plays), one at a time. **ARP pressed again**: on / off.

| Pattern | |
| --- | --- |
| **UP**, **DOWN**, **UP‑DOWN**, **RANDOM** | As you know them. On Shepard tones, **UP** really never comes down |
| **SPIRAL** | Up, and every round starts **a step higher** than the last: for ever |
| **PARADOX** | Each note, then the note a **tritone** away: half an octave, exactly between up and down. Different people hear it go different ways (the tritone paradox) |

| Knob | | |
| --- | --- | --- |
| 1 | **PATTERN** | as above |
| 2 | **RATE** | 1/4 .. 1/32, at the TEMPO |
| 3 | **ACCEL** | **OFF**, or the **Risset rhythm**: **FASTER 1..5** (it speeds up for ever) or **SLOWER 1..5** (it slows down for ever); the number is how fast. Three layers of pulses run an octave of tempo apart: as they all speed up, the fastest fades out and a slow one fades in, so you never arrive. The picture shows the three layers, the loud one big |
| 4 | **GATE** | How long each note holds: 5 .. 100 % of a step |

## SEQ

<p align="center"><img src="screenshots/seq.png" width="320" alt="The SEQ page"></p>

**REC**, play notes one by one (SEL: a rest), **REC** again. **PLAY** plays it, round and round. Up to 16 steps.
While it plays, the keys still play over it.

| Knob | | |
| --- | --- | --- |
| 1 | **RATE** | How long each step is: 1/16 .. 1 BAR |
| 2 | **STEPS** | How many (turn it down to trim the end) |
| 3 | **SPIRAL** | OFF, or every time round the loop starts **UP** (or **DOWN**) 1..7 steps of the scale: a tune that rises for ever. The boxes show the notes of the round it is on |
| 4 | **GATE** | How long each step holds; **TIED** at 100 % |

With the ARP on, the SEQ's note goes to the arp.

## FX

| Knob | FX | FX 2 (FX pressed again) |
| --- | --- | --- |
| 1 | **ECHO** | **FEEDBACK**: how long the echoes go on |
| 2 | **TIME**: the echo, 1/32 .. 1/4 D, at the TEMPO | **HALL SIZE** |
| 3 | **HALL** | **DRY**: the voices themselves (0 %: only the effects) |
| 4 | **SHIMMER**: every repeat **rises**, and fades up there | **RISE**: AN OCTAVE or A FIFTH |

The three run side by side (in parallel), each hearing the voices on its own.

## GLO

| Knob | GLO | GLO 2 (GLO pressed again) |
| --- | --- | --- |
| 1 | **KEY** (or press a key on this page) | **MIDI CH** (OMNI, 1..16) |
| 2 | **SCALE**: 48 scales, from MAJOR and MINOR to the pentatonics, the modes, Japanese, ragas, Slendro, just intonation | **SYNC**: AUTO (a MIDI clock leads) or INTERNAL |
| 3 | **VOICES**: 1 (MONO: a new note glides from the last) .. 4 | |
| 4 | **TEMPO** | |

The key, the scale and the voices are the music, not the sound: they stay when you load another sound. A key changed
while notes sound: they glide to the new key.

## The sounds

| | |
| --- | --- |
| **ENDLESS STAIR** | PEARL, the classic: up a step every 1/4. Hold a chord and SEL |
| **RISSET FALL** | PEARL with a little mixture, a slow SLIDE down, the partials spinning round you |
| **CATHEDRAL** | PEARL with a full mixture, gliding up every 2 bars, a big hall |
| **TRADE WIND** | WIND, sliding slowly up, the TIDE coming in and out |
| **BARBER POLE** | REED, sliding up fast, spread wide and spinning: the barber pole |
| **FOREVER FASTER** | PEARL, the arp at 1/16, faster for ever |
| **PARADOX** | REED, the arp in tritones, the stairs going down |
| **DEEP CHAMBER** | PEARL, dark and narrow, stretched octaves, gliding down, a shimmer a fifth up |

## MIDI

- **In**: notes (snapped to the scale, like the keys), CC 7 the volume, program changes the sound, the sustain pedal,
  all notes off, the clock and transport.
- **Out**: the notes as they start, on the MIDI channel (OMNI: channel 1), in the octave of middle C (a Shepard tone
  has no octave; where the CLIMB has taken it when it starts).
- USB audio, FM‑1 Mirror and the backup page are Dinghy's.

## Installing, and getting back

NAUTILUS installs like any FM‑1 firmware (the Firmware Hub, or `tools/fm1_install.py`). **Hold OCT−** while switching
on for the USB rescue, where any firmware can be installed again.
