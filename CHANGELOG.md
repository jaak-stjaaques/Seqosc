# Changelog

## 0.0.1

The first SEQOSC: the sequencer is the oscillator.

- A pattern of up to 32 steps (levels −8 .. +8) is the waveform: one time round is one cycle. SMOOTH from STEPS
  (held, with polyBLEP corners) to SLOPES (straight lines). Up to 6 voices, every key snapped to the scale (48 scales).
- ZOOM (the SELECT knob, on every page; HOME's KNOB 1) slows every voice by octaves, AUDIO .. 1/16384, gliding:
  the steps become clicks, a key a tempo, a chord a polyrhythm. HOME again: the LOUPE (audio rate and back).
- The BANK: four resonant band-passes (TPT state-variable filters), on harmonics of the note (KEY, x1/4 .. x32) or
  on notes of their own (FIXED); RES (Q 0.7 .. 400), MIX, WIDTH; BANK moves all four. A tone passes through them at
  its own level; under ZOOM each click makes them ring about as high as the click.
- SEQ: STEP, LEVEL, LENGTH, MUTATE (the wave drifts). REC: keys draw the pattern (a melody becomes a waveform). Hold
  SEQ: a new pattern. ALGORITHM: 14 patterns (SINE .. RULE 30, PRIMES, FIBONACCI, MORSE, DUST).
- PLAY: the pattern plays itself as a melody (SEQ 2: RATE, RANGE, GATE, ROTATE); its 0s are rests.
- ENV with TO BANK and TO PITCH (falling into place over the DECAY). LFO on PITCH, ZOOM (±8 octaves: a tape stop),
  BANK, SMOOTH, LEVEL. ARP: UP, DOWN, UP-DOWN, RANDOM, SELF (the pattern picks the notes and the rests).
- ECHO, HALL and CRUSH (GRIT), in parallel; DRY. 8 sounds and 8 USER slots.
- A time guard: if the audio takes more than 85 % of its time (or 3/4, three blocks running), the oldest voice is let go; GLO 2 shows the LOAD.
- Dinghy inside: MIDI clock sync, MIDI in and out, USB audio, FM-1 Mirror, backup; it builds for the SMK-37 too.
