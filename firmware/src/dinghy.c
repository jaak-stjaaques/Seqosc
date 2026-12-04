/* SPDX-License-Identifier: GPL-3.0-only */
/* SEQOSC: an FM-1 firmware on Dinghy. The sequencer is the oscillator.
 *
 * A step sequencer of up to 32 steps runs so fast that one time round is one cycle of a wave: the steps are the
 * waveform, and a key sets how fast it goes round. Draw a new pattern and the tone changes. ZOOM slows it down, by
 * octaves, until every step is a click of its own; four resonant bands ring when the clicks strike them, at the pitch
 * of the key. Pitch becomes rhythm, a chord a polyrhythm, a pattern a timbre and (PLAY) a melody.
 *
 *   HOME  ZOOM (audio .. a click a second), SMOOTH (steps .. slopes), BANK (the four bands together), GLIDE.
 *         HOME again: the LOUPE, from your ZOOM to audio rate and back
 *   SEQ   the pattern: STEP, LEVEL, LENGTH, MUTATE. SEQ again: the melody PLAY makes (RATE, RANGE, GATE, ROTATE).
 *         Hold SEQ: a new pattern. REC: play keys, each one the next step (low key low, high key high)
 *   EDIT  the bank: BAND 1..4 (a harmonic of the note, or a note of its own). EDIT again: RES, MIX, TRACK, WIDTH.
 *         Hold EDIT: new bands
 *   ENV   ATTACK, DECAY, SUSTAIN, RELEASE. ENV again: TO BANK, TO PITCH (they fall into place in the DECAY time)
 *   LFO   TARGET (PITCH, ZOOM, BANK, SMOOTH, LEVEL), RATE, DEPTH, SHAPE. LFO again: on / off
 *   ARP   PATTERN (UP .. RANDOM, SELF: the pattern picks the notes), RATE, OCTAVES, GATE. ARP again: on / off
 *   FX    ECHO, TIME, HALL, CRUSH (FX again: FEEDBACK, HALL SIZE, DRY, GRIT)
 *   GLO   KEY (or press a key), SCALE, VOICES, TEMPO (GLO again: MIDI CH, SYNC)
 *   SELECT ZOOM, on every page. ALGORITHM: a pattern to start from (SINE .. RULE 30, PRIMES, MORSE). PRESETS: sounds
 *   PLAY  the pattern plays itself as a melody (its levels: notes of the scale; a 0: a rest)
 *   SEL   HOLD: the notes stay; hold SEL: silence. OCT+ / OCT-: the keys an octave up / down
 *
 * The files: seqosc.h (the pattern oscillator, the bank, the arp; the audio interrupt), effects.h (echo, hall, crush
 * in parallel), scale.h (48 scales), this file (the notes, the keys, the patterns, the sounds, the pages). platform.c
 * and the kit_*.h are Dinghy's. */
#include <stdint.h>
#define APP_NAME "SEQOSC"
static void app_idle(void);
static void clock_rt(uint32_t st);
#define LCD_IDLE app_idle                       /* while the screen's DMA runs: MIDI in */
#define MIDI_RT_HOOK(st) clock_rt(st)           /* clock and transport as they arrive: kit_clock.h */
#define LCD_MIRROR 1                            /* FM-1 Mirror: kit_mirror.h */
#define CV_MAX (240u * 150u)
#define BACKUP_TAG0 'S'
#define BACKUP_TAG1 'Q'
#include "platform.c"

#include "kit_clock.h"
#include "scale.h"
#include "seqosc.h"
#include "effects.h"

static void live_note(uint32_t on, uint32_t note, uint32_t vel);
static void live_panic(void);
static void midi_program(uint32_t p);
#define MIDI_NOTE(on, note, vel) live_note(on, note, vel)
#define MIDI_PANIC() live_panic()
#define MIDI_PROGRAM(p) midi_program(p)
#include "kit_midi.h"

/* ------------------------------------------------------------------------------------------------ the sound */
static int32_t output_level(int32_t sample)
{
    int32_t m = sample < 0 ? -sample : sample;  /* a soft ceiling (as LOOPHEADS) */
    if (m > 20000) {
        int32_t excess = m - 20000;
        m = 20000 + 12000 * excess / (12000 + excess);
    }
    return sample < 0 ? -m : m;
}

#ifndef SEQOSC_HOST_LOAD_US
#define SEQOSC_HOST_LOAD_US 0u                  /* (the host has no clock to time itself by: a load to test the guard) */
#endif
__attribute__((noinline)) static void app_audio(int32_t *out, uint32_t frames)
{
#ifndef DINGHY_HOST
    uint32_t t0 = fm1_ticks();
#endif
    clock_audio(frames);
    bend_now = bend_q12() >> 4;                 /* 1/4096 -> 1/256 semitone */
    voices_block(out, frames);
    for (uint32_t i = 0; i < 2u * frames; i++) out[i] = mul15(out[i], 11000);
    effects_process(out, frames);
    int32_t vol = midi_vol_q15();
    for (uint32_t i = 0; i < 2u * frames; i++) out[i] = (output_level(out[i]) * vol) >> 15;
    for (uint32_t i = 0; i < SCOPE_N && i < frames; i++) scope[i] = (int16_t)((out[2u * i] + out[2u * i + 1u]) >> 1);
    scope_seq++;
#ifndef DINGHY_HOST
    load_guard((fm1_ticks() - t0) / FM1_TICKS_PER_US, frames);
#else
    load_guard(SEQOSC_HOST_LOAD_US, frames);
#endif
}

#include "kit_mirror.h"
#define BACKUP_STOP() (live_panic(), clock_stop())
#include "kit_backup.h"

/* ---------------------------------------------------------------------------------------------- settings
 * The key, the scale and the voices are the music, not the sound: they stay when another sound is loaded, and SAVE
 * keeps them with the MIDI settings. */
#define LONG_MS 700u
#define EDIT_HOLD_MS 400u
#define SET_VER 1u
static struct { uint8_t ver, ch, sync_int, tempo, key, scale, voices, pad; } set = {SET_VER, 0, 0, 100, 0, 1, VOICES_MAX, 0};

static char *put_num(char *p, int32_t v, int sign)
{
    char tmp[12];
    uint32_t n = 0, u = (uint32_t)(v < 0 ? -v : v);
    if (v < 0) *p++ = '-';
    else if (sign && v > 0) *p++ = '+';
    do { tmp[n++] = (char)('0' + u % 10u); u /= 10u; } while (u);
    while (n) *p++ = tmp[--n];
    *p = 0;
    return p;
}

static char *put_str(char *p, const char *s)
{
    while (*s) *p++ = *s++;
    *p = 0;
    return p;
}

static const char *const pc_names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static char *note_name(char *b, int32_t note)   /* "A4" */
{
    note = clampi(note, 0, 127);
    return put_num(put_str(b, pc_names[note % 12]), note / 12 - 1, 0);
}

static void scale_apply(void)
{
    scale_select(set.scale);
    scale_now.transpose = (int8_t)set.key;
    retune_seq++;
}

static int32_t lowest_note(void) { return 53; }   /* F3, the lowest key */

/* ------------------------------------------------------------------------------------------ the patterns
 * ALGORITHM: a pattern to start from. The plain waves, and some made of numbers: a sequence of numbers is a waveform
 * here, and at a slow ZOOM a rhythm of clicks. */
enum { SH_SINE, SH_TRIANGLE, SH_SAW, SH_SQUARE, SH_PULSE, SH_SPIKE, SH_STAIRS, SH_BINARY, SH_RULE30, SH_PRIMES,
       SH_FIBONACCI, SH_MORSE, SH_NOISE, SH_DUST, SH_DRAWN, SHAPES = SH_DRAWN };
static const char *const shape_names[SHAPES + 1] = {"SINE", "TRIANGLE", "SAW", "SQUARE", "PULSE", "SPIKE", "STAIRS",
    "BINARY", "RULE 30", "PRIMES", "FIBONACCI", "MORSE", "NOISE", "DUST", "DRAWN"};
static uint32_t pat_seed = 0x9E3779B9u;

static int8_t lvl_clamp(int32_t v) { return (int8_t)clampi(v, -LVL_MAX, LVL_MAX); }

static void shape_make(patch_t *p, uint8_t sh)
{
    static const int8_t sine16[16] = {0, 3, 6, 7, 8, 7, 6, 3, 0, -3, -6, -7, -8, -7, -6, -3};
    uint32_t n = 16, i;
    int8_t *l = p->lvl;
    for (i = 0; i < STEPS_MAX; i++) l[i] = 0;
    switch (sh) {
    case SH_SINE: for (i = 0; i < 16u; i++) l[i] = sine16[i]; break;
    case SH_TRIANGLE: for (i = 0; i < 16u; i++) l[i] = lvl_clamp(i < 8u ? -8 + (int32_t)i * 16 / 7 : 8 - (int32_t)(i - 8u) * 16 / 7); break;
    case SH_SAW: for (i = 0; i < 16u; i++) l[i] = lvl_clamp(-8 + ((int32_t)i * 16 + 7) / 15); break;
    case SH_SQUARE: n = 2; l[0] = 8; l[1] = -8; break;
    case SH_PULSE: n = 8; for (i = 0; i < 8u; i++) l[i] = i < 2u ? 8 : -3; break;
    case SH_SPIKE: n = 16; l[0] = 8; break;
    case SH_STAIRS: n = 4; l[0] = -8; l[1] = -3; l[2] = 3; l[3] = 8; break;
    case SH_BINARY: {                           /* the bits of a number: 1 high, 0 low */
        uint32_t v = (rnd_next(&pat_seed) << 16 | rnd_next(&pat_seed)) | 1u;
        for (i = 0; i < 16u; i++) l[i] = (v >> i & 1u) ? 8 : -8;
        break;
    }
    case SH_RULE30: {                           /* Wolfram's rule 30, one row of 32 cells after 15 generations */
        uint32_t c = 1u << 16;
        for (uint32_t g = 0; g < 15u; g++) {
            uint32_t L = c << 1 | c >> 31, R = c >> 1 | c << 31;
            c = L ^ (c | R);
        }
        n = 32;
        for (i = 0; i < 32u; i++) l[i] = (c >> i & 1u) ? 8 : -5;
        break;
    }
    case SH_PRIMES: {                           /* 2, 3, 5, 7, 11 ...: each one modulo 17, around 0 */
        uint32_t k = 0, q = 2;
        n = 32;
        while (k < 32u) {
            uint32_t pr = 1;
            for (uint32_t d = 2; d * d <= q; d++) if (q % d == 0u) { pr = 0; break; }
            if (pr) l[k++] = (int8_t)((int32_t)(q % 17u) - 8);
            q++;
        }
        break;
    }
    case SH_FIBONACCI: {                        /* 1, 1, 2, 3, 5, 8 ... modulo 17, around 0 */
        uint32_t a = 1, b = 1;
        n = 24;
        for (i = 0; i < 24u; i++) { l[i] = (int8_t)((int32_t)a - 8); uint32_t c = (a + b) % 17u; a = b; b = c; }
        break;
    }
    case SH_MORSE: {                            /* S E Q in Morse code: on high, off low */
        static const char m[] = "1010100010001110111010111000";
        n = sizeof m - 1u;
        for (i = 0; i < n; i++) l[i] = m[i] == '1' ? 8 : -8;
        break;
    }
    case SH_NOISE: for (i = 0; i < 16u; i++) l[i] = (int8_t)((int32_t)(rnd_next(&pat_seed) % 17u) - 8); break;
    case SH_DUST:                               /* a few clicks, here and there */
        n = 32;
        for (i = 0; i < 32u; i++) { uint32_t r = rnd_next(&pat_seed) % 100u; l[i] = r < 12u ? 8 : r < 18u ? -8 : 0; }
        break;
    default: break;
    }
    p->len = (uint8_t)n;
    p->shape = sh;
}

static void pattern_random(patch_t *p)          /* hold SEQ: a new pattern, a random walk (a waveform, not noise) */
{
    static const uint8_t lens[6] = {6, 8, 12, 16, 24, 32};
    uint32_t n = lens[rnd_next(&pat_seed) % 6u];
    int32_t v = (int32_t)(rnd_next(&pat_seed) % 17u) - 8, wild = (int32_t)(rnd_next(&pat_seed) % 3u);
    for (uint32_t i = 0; i < STEPS_MAX; i++) {
        if (i < n) {
            v += (int32_t)(rnd_next(&pat_seed) % (5u + 4u * (uint32_t)wild)) - (2 + 2 * wild);
            if (v > 8 || v < -8) v = v > 8 ? 16 - v : -16 - v;
            p->lvl[i] = lvl_clamp(v);
        } else p->lvl[i] = 0;
    }
    p->len = (uint8_t)n;
    p->shape = SH_DRAWN;
}

/* ------------------------------------------------------------------------------------------------- the sounds
 * 8 to start from and 8 USER slots that SAVE fills. A sound is the pattern, the bank, the envelope, the LFO, the arp,
 * the melody's settings and the FX. */
#define FACTORY 8u
#define USERS 8u
static const char *const factory_names[FACTORY] = {
    "SINE TONE", "DATA CLICKS", "RULE 30", "GLASS PULSE", "SUB SAW", "MORSE ARP", "PRIME CLOCK", "TAPE STOP"
};

static void factory_make(uint8_t i, patch_t *p)
{
    static const patch_t base = {
        {0}, 16, SH_SINE, 0, 40, 0, 0,
        {3, 4, 5, 7}, {60, 64, 67, 71}, 40, 35, TRACK_KEY, 60,
        4, 50, 80, 45, 0, 0,
        LT_PITCH, 30, 0, LS_SINE, 0, 0, AP_UP, 3,
        1, 60, 0, 1,
        7, 60, 0, 5,
        25, 0, 40, 60,
        90, 50, {0, 0}
    };
    *p = base;
    switch (i) {
    case 0:                                     /* SINE TONE: a 16-step sine, a little rounded, the bank on 1 2 3 5 */
        shape_make(p, SH_SINE);
        p->smooth = 55; p->mix = 30; p->res = 35; p->hall = 20;
        break;
    case 1:                                     /* DATA CLICKS: a number's bits, slowed to clicks, ringing on 1 2 4 8 */
        shape_make(p, SH_BINARY);
        p->zoom = 7; p->smooth = 0; p->band_h[0] = 3; p->band_h[1] = 4; p->band_h[2] = 6; p->band_h[3] = 10;
        p->res = 72; p->mix = 70; p->width = 90; p->attack = 0; p->decay = 60; p->sustain = 100; p->release = 55;
        p->echo = 22; p->echo_time = 6; p->feedback = 45; p->hall = 25;
        break;
    case 2:                                     /* RULE 30: a cellular automaton as a rhythm, the bands on 1 3 5 7 */
        shape_make(p, SH_RULE30);
        p->zoom = 7; p->smooth = 0; p->band_h[0] = 3; p->band_h[1] = 5; p->band_h[2] = 7; p->band_h[3] = 9;
        p->res = 80; p->mix = 75; p->width = 100; p->attack = 0; p->sustain = 100; p->release = 60;
        p->hall = 35; p->size = 70;
        break;
    case 3:                                     /* GLASS PULSE: one click a cycle; struck glass, echoed */
        shape_make(p, SH_SPIKE);
        p->zoom = 6; p->smooth = 0; p->band_h[0] = 3; p->band_h[1] = 6; p->band_h[2] = 8; p->band_h[3] = 12;
        p->res = 95; p->mix = 80; p->width = 80; p->attack = 0; p->decay = 70; p->sustain = 100; p->release = 60;
        p->echo = 30; p->echo_time = 6; p->feedback = 50;
        break;
    case 4:                                     /* SUB SAW: a 16-step saw, a zap at the start, a glide */
        shape_make(p, SH_SAW);
        p->smooth = 10; p->glide = 25; p->mix = 45; p->res = 55; p->band_h[0] = 3; p->band_h[1] = 4; p->band_h[2] = 5;
        p->band_h[3] = 6; p->env_pitch = 12; p->decay = 30; p->sustain = 70; p->release = 30; p->hall = 10;
        break;
    case 5:                                     /* MORSE ARP: S E Q in Morse, the arp led by the pattern itself */
        shape_make(p, SH_MORSE);
        p->smooth = 0; p->arp_on = 1; p->arp_pattern = AP_SELF; p->arp_rate = 3; p->arp_oct = 2; p->gate = 70;
        p->mix = 25; p->res = 60; p->decay = 45; p->sustain = 90; p->release = 30; p->echo = 30; p->echo_time = 6;
        p->crush = 20; p->bits = 40;
        break;
    case 6:                                     /* PRIME CLOCK: the primes, very slow, ringing a fixed chord */
        shape_make(p, SH_PRIMES);
        p->zoom = 9; p->smooth = 0; p->track = TRACK_FIXED; p->band_n[0] = 72; p->band_n[1] = 76; p->band_n[2] = 79;
        p->band_n[3] = 83; p->res = 92; p->mix = 90; p->width = 100; p->attack = 0; p->sustain = 100; p->release = 70;
        p->hall = 45; p->size = 85;
        break;
    default:                                    /* TAPE STOP: the LFO slows it from a tone down to clicks and back */
        shape_make(p, SH_STAIRS);
        p->zoom = 4; p->smooth = 10; p->lfo_on = 1; p->lfo_target = LT_ZOOM; p->lfo_rate = 16; p->lfo_depth = 50;
        p->lfo_shape = LS_TRIANGLE; p->mix = 55; p->res = 70; p->band_h[0] = 3; p->band_h[1] = 5; p->band_h[2] = 7;
        p->band_h[3] = 10; p->sustain = 100; p->release = 50; p->echo = 20; p->echo_time = 7;
        break;
    }
}

static struct { uint32_t magic; patch_t user[USERS]; } store;
#define PRESET_MAGIC 0x53514F31u                /* "SQO1" */
#define PRESET_BLOB 0u
static uint8_t preset, last_user = FACTORY;

static void preset_name(uint8_t p, char *b)
{
    if (p < FACTORY) { put_str(b, factory_names[p]); return; }
    put_str(b, "USER ");
    b[5] = (char)('1' + p - FACTORY);
    b[6] = 0;
}

#define ECHOS 9u
static int patch_ok(const patch_t *s)           /* a sound read from flash, checked value by value */
{
    for (uint32_t i = 0; i < STEPS_MAX; i++) if (s->lvl[i] < -LVL_MAX || s->lvl[i] > LVL_MAX) return 0;
    for (uint32_t b = 0; b < BANDS; b++) if (s->band_h[b] >= HARMS || s->band_n[b] < 24u || s->band_n[b] > 120u) return 0;
    return s->len >= 2u && s->len <= STEPS_MAX && s->shape <= SHAPES && s->zoom <= ZOOM_MAX && s->smooth <= 100 &&
           s->bank >= -36 && s->bank <= 36 && s->glide <= 100 && s->res <= 100 && s->mix <= 100 && s->track < TRACKS &&
           s->width <= 100 && s->attack <= 100 && s->decay <= 100 && s->sustain <= 100 && s->release <= 100 &&
           s->env_bank >= -48 && s->env_bank <= 48 && s->env_pitch >= -48 && s->env_pitch <= 48 &&
           s->lfo_target < LFO_TARGETS && s->lfo_rate <= 100 && s->lfo_depth <= 100 && s->lfo_shape < LFO_SHAPES &&
           s->lfo_on <= 1 && s->arp_on <= 1 && s->arp_pattern < ARP_PATTERNS && s->arp_rate < ARP_RATES &&
           s->arp_oct >= 1 && s->arp_oct <= 4 && s->gate >= 5 && s->gate <= 100 && s->mutate <= 100 && s->seq_rate < 5 &&
           s->seq_range >= 1 && s->seq_range <= 16 && s->seq_gate >= 10 && s->seq_gate <= 100 && s->echo <= 100 &&
           s->echo_time < ECHOS && s->hall <= 100 && s->crush <= 100 && s->feedback <= 90 && s->size <= 100 &&
           s->dry <= 100 && s->bits <= 100;
}

static void preset_load(uint8_t p)
{
    if (p >= FACTORY + USERS) p = 0;
    preset = p;
    patch_t next;
    if (p < FACTORY) factory_make(p, &next);
    else next = store.user[p - FACTORY];
    if (!patch_ok(&next)) factory_make(p % FACTORY, &next);
    pat = next;
    if (p >= FACTORY) last_user = p;
}

static void presets_init(void)
{
    if (blob_load(PRESET_BLOB, &store, sizeof store) < 0 || store.magic != PRESET_MAGIC) {
        store.magic = PRESET_MAGIC;
        for (uint32_t i = 0; i < USERS; i++) factory_make((uint8_t)i, &store.user[i]);
    }
    for (uint32_t i = 0; i < USERS; i++) if (!patch_ok(&store.user[i])) factory_make((uint8_t)i, &store.user[i]);
}

static void midi_program(uint32_t p) { preset_load((uint8_t)(p % (FACTORY + USERS))); }

/* ------------------------------------------------------------------------------------- the derived settings */
static const uint8_t echo_clocks[ECHOS] = {3, 4, 6, 8, 9, 12, 18, 24, 36};
static const char *const echo_names[ECHOS] = {"1/32", "1/16 T", "1/16", "1/8 T", "1/16 D", "1/8", "1/8 D", "1/4", "1/4 D"};
static const uint8_t seq_ticks[5] = {3, 6, 12, 24, 48};
static const char *const seq_rate_names[5] = {"1/32", "1/16", "1/8", "1/4", "1/2"};

static uint32_t blocks_of(uint32_t ms) { uint32_t b = ms * 2756u / 1000u; return b ? b : 1u; }
static uint32_t lfo_mhz(void)                   /* 0.02 .. 20 Hz, in thousandths */
{
    uint32_t e = pat.lfo_rate * 10u * 768u / 100u, oct = e / 768u;
    return ((20u * (exp2_q30[e % 768u] >> 14)) >> 16) << oct;
}
static uint32_t bpm_now(void) { uint32_t b = (clock_bpm10() + 5u) / 10u; return b < 30u ? 30u : b > 300u ? 300u : b; }
static uint32_t res_q(void)                     /* Q x 10: 0.7 .. 400, evenly on a log scale */
{
    uint32_t e = pat.res * 2810u / 100u;        /* (log2(4000 / 7) = 9.16 octaves; 9.16 x 3072 / 10 = 2810) */
    return 7u * exp2_q16(e * 10u) >> 16;
}
static uint8_t loupe;                           /* HOME again: audio rate for now, your ZOOM again after */
static int32_t zoom_oct(void) { return loupe ? 0 : pat.zoom; }

static void sound_publish(void)
{
    atk_step = ENV_ONE / (int32_t)blocks_of(time_ms[pat.attack]);
    dec_fall = (int32_t)fall_q24[pat.decay > 99u ? 99u : pat.decay];
    sus_lvl = ENV_ONE / 100 * pat.sustain;   /* (no 64-bit division on the chip: no libgcc) */
    rel_fall = (int32_t)fall_q24[pat.release > 99u ? 99u : pat.release];
    smooth_q15 = pat.smooth * 327;
    zoom_aim = zoom_oct() * OCT_Q8;
    /* GLIDE: 0 off; up to ~2 s (a block's step of the way, Q15) */
    glide_k = pat.glide ? (int32_t)(32767u / (1u + (uint32_t)pat.glide * pat.glide / 18u)) : 32767;
    uint32_t q10 = res_q();
    k_q16 = (int32_t)(655360u / (q10 ? q10 : 1u));
    /* MIX: a crossfade, the bank's side a little louder (four bands keep less than the whole wave) */
    mix_q15 = pat.mix * 327;
    dry_q15_v = 32767 - mix_q15;
    bank_q15_v = mul15(mix_q15, 45875);
    int32_t w = pat.width * 327;                /* bands 1, 3 to the left, 2, 4 to the right */
    pan_a = 23170 + mul15(w, 9597);             /* (cos / sin pan, roughly) */
    pan_b = 23170 - mul15(w, 23170);
    bank_q8 = pat.bank * 256;
    env_bank_q8 = pat.env_bank * 256;
    env_pitch_q8 = pat.env_pitch * 256;
    lfo_inc = lfo_mhz() * 97392u / 1000u;
    lfo_on_now = pat.lfo_on;
    uint32_t bpm = bpm_now(), tick = 110250u / bpm;   /* frames a tick (24 a quarter) */
    arp_tick_frames = arp_div[pat.arp_rate % ARP_RATES] * tick;
    voices_now = set.voices;
    /* the FX */
    static uint32_t previous = ~0u, hall_prev = ~0u;
    dry_q15 = pat.dry * 327;
    crush_q15 = pat.crush * 327;
    crush_hold = 1 + pat.bits * 23 / 100;
    crush_shift = 4 + pat.bits * 9 / 100;
    uint32_t hs = (uint32_t)pat.hall | (uint32_t)pat.size << 8;
    if (hs != hall_prev) { hall_prev = hs; hall_configure(pat.hall != 0, (uint8_t)(40u + pat.size * 70u / 100u), 40, pat.hall); }
    uint32_t state = bpm | (uint32_t)pat.echo_time << 9 | (uint32_t)pat.feedback << 13 | (uint32_t)pat.echo << 20;
    if (state == previous) return;
    previous = state;
    delay_configure(pat.echo != 0, delay_tempo_samples(bpm, echo_clocks[pat.echo_time % ECHOS]), pat.feedback, pat.echo);
}

/* ---------------------------------------------------------------------------------------------- the notes
 * What sounds is a set of steps of the scale: the keys held, the notes HOLD keeps, MIDI's, the melody's. Without the
 * arp each step is a voice (the set's changes become note on / off for the interrupt); with it, the set is what the
 * arp plays. A step is kept as a bit: steps -64 .. 63. */
#define STEP_LO (-64)
typedef struct { uint32_t w[4]; } stepset_t;
static void ss_add(stepset_t *s, int32_t st) { st -= STEP_LO; if (st >= 0 && st < 128) s->w[st >> 5] |= 1u << (st & 31); }
static void ss_del(stepset_t *s, int32_t st) { st -= STEP_LO; if (st >= 0 && st < 128) s->w[st >> 5] &= ~(1u << (st & 31)); }
static int ss_has(const stepset_t *s, int32_t st) { st -= STEP_LO; return st >= 0 && st < 128 && (s->w[st >> 5] >> (st & 31) & 1u); }
static int ss_same(const stepset_t *a, const stepset_t *b) { for (int i = 0; i < 4; i++) if (a->w[i] != b->w[i]) return 0; return 1; }

static stepset_t keys_set, hold_set, midi_set, sounding;
static uint8_t hold_on;
static int32_t seq_note = -999;                 /* the melody's note sounding now (-999: none) */
static uint8_t midi_held[128 / 8];
static int32_t midi_step_of[128];
static uint8_t last_out = 0;                    /* the last note sent out (MIDI): the arp's */

static void ev_push(uint8_t type, uint8_t id, int32_t step, int32_t vel)
{
    if (ev_w - ev_r >= EV_N) return;
    note_ev_t *e = &ev_q[ev_w % EV_N];
    e->type = type; e->id = id; e->step = (int16_t)step; e->vel = (int16_t)vel;
    ev_w++;
}

static uint8_t midi_out_note(int32_t step) { return scale_step_note(step + scale_now.octave * (int32_t)scale_now.size); }
static uint8_t sent_note[128];

static stepset_t published;
static uint8_t arp_was_on;
static void notes_update(void)
{
    stepset_t want = keys_set;
    for (int i = 0; i < 4; i++) want.w[i] |= hold_set.w[i] | midi_set.w[i];
    if (seq_note != -999) ss_add(&want, seq_note);
    uint32_t ch = midi_out_ch();
    if (pat.arp_on) {
        if (!arp_was_on || !ss_same(&want, &published)) {
            int16_t list[ARP_MAX];
            uint32_t n = 0;
            for (int32_t st = 0; st < 128 && n < ARP_MAX; st++) if (want.w[st >> 5] >> (st & 31) & 1u) list[n++] = (int16_t)(st + STEP_LO);
            uint32_t had = arp_n;
            arp_n = 0;
            for (uint32_t i = 0; i < n; i++) arp_list[i] = list[i];
            arp_n = n;
            if (!had && n) arp_restart = 1;
            published = want;
        }
        if (!arp_was_on) { ev_push(EV_ALL_OFF, 0, 0, 0); sounding = (stepset_t){{0}}; arp_restart = 1; }
        arp_was_on = 1;
        arp_on_now = 1;
        return;
    }
    if (arp_was_on) { arp_was_on = 0; arp_on_now = 0; arp_n = 0; ev_push(EV_ALL_OFF, 0, 0, 0); }
    for (int32_t st = 0; st < 128; st++) {
        uint32_t a = want.w[st >> 5] >> (st & 31) & 1u, b = sounding.w[st >> 5] >> (st & 31) & 1u;
        if (a == b) continue;
        int32_t step = st + STEP_LO;
        if (b) { ev_push(EV_OFF, (uint8_t)st, 0, 0); if (sent_note[st]) midi_send(0x80u | ch, sent_note[st], 0); sent_note[st] = 0; }
        else { ev_push(EV_ON, (uint8_t)st, step, 30000); sent_note[st] = midi_out_note(step); midi_send(0x90u | ch, sent_note[st], 100); }
    }
    sounding = want;
}

static void midi_all_off(void)                  /* every note this sent, off */
{
    uint32_t ch = midi_out_ch();
    for (uint32_t i = 0; i < 128u; i++) if (sent_note[i]) { midi_send(0x80u | ch, sent_note[i], 0); sent_note[i] = 0; }
    if (last_out) { midi_send(0x80u | ch, last_out, 0); last_out = 0; }
}

static void arp_switched(void)                  /* ARP on or off: the set plays again from nothing */
{
    midi_all_off();
    ev_push(EV_ALL_OFF, 0, 0, 0);
    sounding = (stepset_t){{0}};
    arp_restart = 1;
}

static void midi_arp_out(void)                  /* the arp's notes out over MIDI (the interrupt can't send) */
{
    static uint32_t mo_r;
    uint32_t ch = midi_out_ch();
    while (mo_r != mo_w) {
        if (last_out) midi_send(0x80u | ch, last_out, 0);
        last_out = mo_note[mo_r % MIDI_OUT_N];
        midi_send(0x90u | ch, last_out, 100);
        mo_r++;
    }
}

/* ------------------------------------------------------------------- PLAY: the pattern as a melody, too
 * The same steps, slow: each level a note of the scale above the key (RANGE: how far the top level reaches), a 0 a
 * rest. Every note it plays is made of the pattern too. */
static int32_t seq_pos = -1;                    /* the step the melody is on (-1: stopped) */
static void seq_poll(void)
{
    uint32_t len = pat.len;
    if (!clk_run || len < 2u) { seq_pos = -1; seq_note = -999; return; }
    uint32_t per = seq_ticks[pat.seq_rate % 5u], t = clk_tick, i = t / per;
    seq_pos = (int32_t)(i % len);
    uint32_t in = t % per, on = pat.seq_gate >= 100u || in * 100u < per * pat.seq_gate;
    int32_t l = pat.lvl[seq_pos], sz = scale_now.size ? scale_now.size : 7;
    int32_t off = (l * (int32_t)pat.seq_range * 2 + (l < 0 ? -LVL_MAX : LVL_MAX)) / (2 * LVL_MAX);
    seq_note = !l || !on ? -999 : sz + off;     /* (around the key, an octave above the lowest key's) */
}

/* -------------------------------------------------------------------------- REC: a melody becomes a waveform
 * REC, then keys: each key the next step, its height by where it is on the keyboard (F3 -8 .. G5 +8); SEL a 0. The
 * wave grows as you play, and REC again ends it. */
static uint8_t rec_on;
static int8_t rec_buf[STEPS_MAX];
static uint32_t rec_n;
static void rec_step(int32_t level)
{
    if (rec_n >= STEPS_MAX) { for (uint32_t i = 1; i < STEPS_MAX; i++) rec_buf[i - 1u] = rec_buf[i]; rec_n = STEPS_MAX - 1u; }
    rec_buf[rec_n++] = lvl_clamp(level);
    if (rec_n >= 2u) {
        for (uint32_t i = 0; i < STEPS_MAX; i++) pat.lvl[i] = i < rec_n ? rec_buf[i] : 0;
        pat.len = (uint8_t)rec_n;
        pat.shape = SH_DRAWN;
    }
}
static int32_t key_level(uint32_t k) { return ((int32_t)k * 16 + 13) / 26 - 8; }

/* --------------------------------------------------------------------- MUTATE: the pattern drifts, step by step */
static void mutate_poll(uint32_t now)
{
    static uint32_t next;
    if (!pat.mutate) { next = now; return; }
    if ((int32_t)(now - next) < 0) return;
    uint32_t ms = 4000u * 65536u / exp2_q16(pat.mutate * 8u * 3072u / 100u);   /* 4 s .. 16 ms */
    next = now + (ms ? ms : 1u);
    uint32_t len = pat.len >= 2u ? pat.len : 2u, i = rnd_next(&pat_seed) % len;
    int32_t d = (int32_t)(rnd_next(&pat_seed) % 2u) * 2 - 1;
    if (pat.mutate > 70u && rnd_next(&pat_seed) % 3u == 0u) d *= 3;
    int32_t v = pat.lvl[i] + d;
    if (v > LVL_MAX || v < -LVL_MAX) v = pat.lvl[i] - d;
    pat.lvl[i] = lvl_clamp(v);
    pat.shape = SH_DRAWN;
}

/* ---------------------------------------------------------------------------------------------- MIDI in */
static void live_note(uint32_t on, uint32_t note, uint32_t vel)
{
    (void)vel;
    note &= 127u;
    if (on) {
        midi_held[note / 8u] |= (uint8_t)(1u << (note % 8u));
        midi_step_of[note] = scale_note_step((int32_t)note) - scale_now.octave * (int32_t)scale_now.size;
        ss_add(&midi_set, midi_step_of[note]);
    } else if (midi_held[note / 8u] >> (note % 8u) & 1u) {
        midi_held[note / 8u] &= (uint8_t)~(1u << (note % 8u));
        int32_t st = midi_step_of[note], still = 0;
        for (uint32_t n = 0; n < 128u; n++) if ((midi_held[n / 8u] >> (n % 8u) & 1u) && midi_step_of[n] == st) still = 1;
        if (!still) ss_del(&midi_set, st);
    }
}
static void live_panic(void)
{
    for (uint32_t i = 0; i < sizeof midi_held; i++) midi_held[i] = 0;
    midi_set = hold_set = (stepset_t){{0}};
    hold_on = 0;
    midi_all_off();
    ev_push(EV_ALL_OFF, 0, 0, 0);
    sounding = (stepset_t){{0}};
    arp_n = 0;
}

/* -------------------------------------------------------------------------------------------- the screen
 * As LOOPHEADS, BUOY, PLUMB, CLEPSYDRA, SWELL, NAUTILUS: IBM Plex Mono, the title and the battery on top, the NOTE LINE
 * under it on every page (the notes, and the ZOOM with a light that flashes on every click), a picture, the four knobs
 * numbered underneath, a hint at the bottom. The colours are a laboratory's: white steps on black, the signal in cyan,
 * the clicks and REC in red. */
#include "ui_font.h"
#include "seqosc_boot_logo.h"

#define C_BG RGB(6, 6, 9)
#define C_KEY RGB(238, 240, 242)
#define C_LIGHT RGB(238, 240, 242)
#define C_GREY RGB(128, 132, 140)
#define C_OFF RGB(128, 132, 140)
#define C_FAINT RGB(62, 64, 72)
#define C_RULE RGB(36, 38, 46)
#define C_GRAPH RGB(20, 21, 26)
#define C_SIG RGB(0, 214, 255)
#define C_SIG_DIM RGB(0, 72, 98)
#define C_RED RGB(255, 56, 48)
#define C_RED_DIM RGB(104, 28, 28)
#define UI_LEFT 15u
#define UI_WIDTH 210u
#define UI_FOOTER_Y 218u
#define UI_BATTERY_WIDTH 27u
#define LINE_Y 46u
#define PIC_Y 66u
#define PIC_H 64u
#define ROW_Y 136u
#define ROW_H 19u
#define BOOT_LOGO_MS 1800u
#define BOX_X 8u
#define BOX_W 224                               /* (signed: it meets negative distances) */

static const uint16_t voice_colour[8] = {C_SIG, C_LIGHT, C_RED, RGB(150, 120, 255), RGB(255, 196, 40), RGB(80, 230, 140),
                                         RGB(255, 120, 200), RGB(170, 200, 210)};

enum { P_HOME, P_ARP, P_SEQ, P_EDIT, P_ENV, P_LFO, P_FX, P_GLO };
static uint8_t seq_page2, edit_page2, env_page2, fx_page2, glo_page2;
static uint8_t cursor;                          /* SEQ: the step KNOB 2 sets */

static void ui_text(uint32_t x, uint32_t y, uint32_t width, const felucca_font_t *font, const char *text, uint16_t color, int align)
{
    draw_text_box_bg(x, y, width, font, text, color, align, C_BG);
}
static void ui_divider(uint32_t y, uint16_t color) { lcd_fill(UI_LEFT, y, UI_WIDTH, 1, color); }
static void ui_footer(const char *hint, uint16_t color) { ui_text(UI_LEFT, UI_FOOTER_Y, UI_WIDTH, &UI_SMALL, hint, color, 1); }

static void ui_row(uint32_t knob, const char *label, const char *value, uint16_t value_colour)
{
    char n[3] = {(char)('1' + knob), ' ', 0};
    cv_begin(UI_WIDTH, UI_BODY.h, C_BG);
    if (*label) {
        int32_t x = cv_text(0, 0, &UI_BODY, n, C_OFF, C_BG);
        cv_text(x, 0, &UI_BODY, label, C_KEY, C_BG);
        cv_text((int32_t)UI_WIDTH - text_w(&UI_BODY, value), 0, &UI_BODY, value, value_colour, C_BG);
    }
    cv_blit(UI_LEFT, ROW_Y + knob * ROW_H);
}

#if !BOARD_SMK37
static uint8_t read_battery_level(uint32_t now)
{
    static uint32_t last_read;
    static int32_t average;
    static uint8_t level = UINT8_MAX;
    if (now - last_read >= 250u) {
        last_read = now;
        int32_t raw = fm1_adc_read(FM1_ADC_BATT);
        if (raw > 0) {
            average = average ? average + (raw * 16 - average) / 4 : raw * 16;
            level = average >= 591 * 16 ? 3 : average >= 561 * 16 ? 2 : average >= 531 * 16 ? 1 : 0;
        }
    }
    return level;
}

static void draw_battery(uint8_t level)
{
    uint16_t outline = level == UINT8_MAX ? C_RULE : C_OFF;
    cv_begin(UI_BATTERY_WIDTH, 12, C_BG);
    cv_rect(0, 0, 24, 12, outline);
    cv_rect(1, 1, 22, 10, C_BG);
    cv_rect(24, 4, 3, 4, outline);
    if (level != UINT8_MAX)
        for (uint32_t i = 0; i < level; i++) cv_rect(3 + i * 6, 3, 5, 6, C_SIG);
    cv_blit(UI_LEFT + UI_WIDTH - UI_BATTERY_WIDTH, 17);
}
#endif

static void draw_boot_logo(void)
{
    lcd_fill(0, 0, 240, 240, C_BG);
    uint32_t run = 0, remaining = 0;
    uint16_t color = 0;
    for (uint32_t y = 0; y < BOOT_LOGO_HEIGHT; y += cv_h) {
        cv_begin(BOOT_LOGO_WIDTH, BOOT_LOGO_HEIGHT - y, C_BG);
        uint16_t *pixel = cv_px;
        uint32_t pixels = cv_w * cv_h;
        while (pixels) {
            if (!remaining) {
                remaining = boot_logo_runs[run++];
                color = swap16(boot_logo_runs[run++]);
            }
            uint32_t count = remaining < pixels ? remaining : pixels;
            remaining -= count;
            pixels -= count;
            while (count--) *pixel++ = color;
        }
        cv_blit(BOOT_LOGO_X, BOOT_LOGO_Y + y);
    }
    ui_text(UI_LEFT, 214, UI_WIDTH, &UI_SMALL, "v" APP_VER, C_OFF, 1);
}

static void fmt(char *b, int32_t v, const char *unit) { put_str(put_num(b, v, 0), unit); }
static void fmt_ms(char *b, uint32_t ms)
{
    if (ms < 1000u) { fmt(b, (int32_t)ms, " MS"); return; }
    char *p = put_num(b, (int32_t)(ms / 1000u), 0);
    if (ms < 10000u && ms % 1000u) { *p++ = '.'; *p++ = (char)('0' + ms % 1000u / 100u); }
    put_str(p, " S");
}
static void fmt_hz(char *b, uint32_t mhz)
{
    char *p;
    if (mhz < 1000u) { p = put_str(b, "0."); *p++ = (char)('0' + mhz / 100u); *p++ = (char)('0' + mhz / 10u % 10u); put_str(p, " HZ"); return; }
    p = put_num(b, (int32_t)(mhz / 1000u), 0);
    *p++ = '.'; *p++ = (char)('0' + mhz % 1000u / 100u);
    put_str(p, " HZ");
}
static void fmt_semis(char *b, int32_t st) { if (!st) put_str(b, "0"); else put_str(put_num(b, st, 1), " ST"); }

static const char *zoom_text(char *b, int32_t z)   /* "AUDIO", "1/2" .. "1/16384" */
{
    if (!z) return "AUDIO";
    put_num(put_str(b, "1/"), 1 << z, 0);
    return b;
}

/* the steps a second the lowest voice sounding makes (x 10), or C4's: for the screen */
static uint32_t pitch_ref(void)
{
    int32_t p = 0;
    for (uint32_t k = 0; k < VOICES_MAX; k++) if (k < set.voices && vc[k].level_now > 300 && (!p || vc[k].pitch < p)) p = vc[k].pitch;
    return p ? (uint32_t)p : 60u * 256u;
}
static uint32_t steps_per_s10(int32_t pitch)
{
    uint32_t inc = cycle_inc(pitch - zoom_now);
    return (uint32_t)(((uint64_t)inc * pat.len * 441000u) >> 32);
}

static uint16_t dim(uint16_t c, int32_t a)      /* a colour at a (Q15) of its brightness, over the background */
{
    int32_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31, br = 0, bg = 0, bb = 1;
    r = br + (r - br) * a / 32767; g = bg + (g - bg) * a / 32767; b = bb + (b - bb) * a / 32767;
    return (uint16_t)(r << 11 | g << 5 | b);
}

static char *notes_text(char *b, uint32_t max_names)   /* the notes sounding, by name: "C4 E4 G4" */
{
    uint32_t n = 0;
    int32_t seen[VOICES_MAX];
    char *q = b;
    *q = 0;
    for (uint32_t k = 0; k < VOICES_MAX && n < max_names; k++) {
        if (vc[k].level_now < 600 || k >= set.voices) continue;
        int32_t note = (vc[k].target + 128) >> 8, dup = 0;
        for (uint32_t i = 0; i < n; i++) if (seen[i] == note) dup = 1;
        if (dup) continue;
        seen[n] = note;
        if (n++) q = put_str(q, " ");
        q = note_name(q, note);
    }
    return b;
}

/* --- the NOTE LINE, on every page: the notes (HOME: the key and the scale); the ZOOM and its click light */
static uint32_t clicks_total(void)
{
    uint32_t c = 0;
    for (uint32_t k = 0; k < VOICES_MAX; k++) if (vc[k].level_now > 300) c += vc[k].clicks;
    return c;
}
static uint8_t click_flash;
static void draw_note_line(uint8_t page)
{
    char b[40], z[16];
    cv_begin(UI_WIDTH, 16, C_BG);
    if (page == P_HOME) {
        char *q = put_str(b, pc_names[set.key % 12u]);
        q = put_str(q, " ");
        int32_t x = cv_text(0, 1, &UI_SMALL, b, C_LIGHT, C_BG);
        cv_text(x, 1, &UI_SMALL, scales[scale_now.scale].name, C_OFF, C_BG);
    } else {
        notes_text(b, 3);
        cv_text(0, 1, &UI_SMALL, *b ? b : "-", C_LIGHT, C_BG);
    }
    const char *zt = zoom_text(z, zoom_oct());
    int32_t w = text_w(&UI_SMALL, zt), x0 = (int32_t)UI_WIDTH - w;
    cv_rect(x0 - 70, 0, 70 + w, 16, C_BG);
    cv_text(x0, 1, &UI_SMALL, zt, loupe ? C_LIGHT : C_SIG, C_BG);
    /* the light: red for a moment on every click (under ZOOM), cyan and steady at audio rate */
    int32_t cx = x0 - 10;
    uint16_t lc = zoom_oct() == 0 ? C_SIG_DIM : click_flash ? C_RED : C_RED_DIM;
    cv_rect(cx - 3, 5, 6, 6, lc);
    cv_blit(UI_LEFT, LINE_Y);
}

/* --- HOME: the pattern, and what comes out. Above, the steps as bars, each voice's step marked when it is slow
 * enough to see; below, the sound itself, as an oscilloscope draws it */
static void draw_bars(int32_t x0, int32_t y0, int32_t w, int32_t h, uint8_t sel, int32_t cur, uint8_t rec)
{
    uint32_t len = pat.len >= 2u ? pat.len : 2u;
    int32_t mid = y0 + h / 2, unit = (h / 2 - 1), bw = w / (int32_t)len, gap = bw > 4 ? 1 : 0;
    cv_rect(x0, mid, w, 1, C_RULE);
    for (uint32_t i = 0; i < len; i++) {
        int32_t l = pat.lvl[i], bx = x0 + (int32_t)i * w / (int32_t)len, bh = l * unit / LVL_MAX;
        uint16_t c = rec ? C_RED : sel && (int32_t)i == cur ? C_SIG : C_LIGHT;
        if (sel && (int32_t)i == cur) cv_rect(bx, y0, bw - gap, h, C_GRAPH);
        if (bh > 0) cv_rect(bx, mid - bh, bw - gap, bh, c);
        else if (bh < 0) cv_rect(bx, mid + 1, bw - gap, -bh, c);
        else cv_rect(bx, mid - 1, bw - gap, 3, dim(c, 16000));
    }
}

static void draw_home_pic(void)
{
    cv_begin(BOX_W, PIC_H, C_BG);
    uint32_t len = pat.len >= 2u ? pat.len : 2u;
    draw_bars(0, 0, BOX_W, 30, 0, -1, rec_on);
    for (uint32_t k = 0; k < VOICES_MAX; k++) {  /* where each voice is: a mark under its step, when slow enough */
        if (k >= set.voices || vc[k].level_now < 300) continue;
        if (steps_per_s10(vc[k].pitch) > 400u) continue;
        int32_t bx = (int32_t)vc[k].idx * BOX_W / (int32_t)len, bw = BOX_W / (int32_t)len;
        cv_rect(bx, 31 + (int32_t)(k % 2u) * 2, bw > 2 ? bw - 1 : 1, 2, voice_colour[k]);
    }
    /* the scope: 256 frames (5.8 ms), from a rising zero crossing when it is a tone */
    int32_t y0 = 35, h = PIC_H - y0, mid = y0 + h / 2, peak = 2000, start = 0;
    for (uint32_t i = 0; i < SCOPE_N; i++) { int32_t a = scope[i] < 0 ? -scope[i] : scope[i]; if (a > peak) peak = a; }
    for (uint32_t i = 1; i < SCOPE_N / 2u; i++) if (scope[i - 1u] < 0 && scope[i] >= 0) { start = (int32_t)i; break; }
    int32_t span = (int32_t)SCOPE_N - start, prev = mid;
    cv_rect(0, mid, BOX_W, 1, C_GRAPH);
    for (int32_t x = 0; x < BOX_W; x++) {
        int32_t s = scope[start + x * span / BOX_W], y = mid - s * (h / 2 - 1) / peak;
        if (x) cv_line(x - 1, prev, x, y, C_SIG);
        prev = y;
    }
    cv_blit(BOX_X, PIC_Y);
}

static void draw_home_rows(void)
{
    char v[24];
    ui_row(0, "ZOOM", zoom_text(v, pat.zoom), loupe ? C_OFF : C_SIG);
    fmt(v, pat.smooth, "%");
    ui_row(1, "SMOOTH", pat.smooth == 0 ? "STEPS" : pat.smooth >= 100 ? "SLOPES" : v, C_LIGHT);
    fmt_semis(v, pat.bank);
    ui_row(2, "BANK", v, C_LIGHT);
    fmt_ms(v, (1u + pat.glide * pat.glide / 18u) * 1088u / 1000u);   /* (most of the way there: 3 time constants) */
    ui_row(3, "GLIDE", pat.glide ? v : "OFF", C_LIGHT);
}

/* --- SEQ: the pattern, big; the cursor (KNOB 1) in cyan; the step the melody is on underlined */
static void draw_seq_pic(void)
{
    cv_begin(UI_WIDTH, PIC_H, C_BG);
    if (seq_page2) {
        /* the melody: each step a note, a rest where the level is 0 */
        uint32_t len = pat.len;
        int32_t bw = (int32_t)UI_WIDTH / (int32_t)len, mid = PIC_H / 2 - 4;
        cv_rect(0, mid, UI_WIDTH, 1, C_RULE);
        for (uint32_t i = 0; i < len; i++) {
            int32_t l = pat.lvl[i], x = (int32_t)i * (int32_t)UI_WIDTH / (int32_t)len;
            int32_t off = (l * (int32_t)pat.seq_range * 2 + (l < 0 ? -LVL_MAX : LVL_MAX)) / (2 * LVL_MAX), y = mid - off * 26 / 16;
            uint8_t cur = (int32_t)i == seq_pos;
            if (l) cv_rect(x, y - 1, bw > 3 ? bw - 2 : 1, 3, cur ? C_SIG : C_LIGHT);
            else cv_rect(x, mid - 1, 1, 3, C_FAINT);
        }
        cv_text(0, PIC_H - 13, &UI_SMALL, clk_run ? "PLAYING" : "PLAY: THE WAVE AS A MELODY", clk_run ? C_SIG : C_OFF, C_BG);
    } else {
        draw_bars(0, 0, UI_WIDTH, PIC_H - 8, !rec_on, cursor, rec_on);
        uint32_t len = pat.len;
        if (seq_pos >= 0) {
            int32_t bx = seq_pos * (int32_t)UI_WIDTH / (int32_t)len, bw = (int32_t)UI_WIDTH / (int32_t)len;
            cv_rect(bx, PIC_H - 5, bw > 2 ? bw - 1 : 1, 2, C_SIG);
        } else if (vc[0].level_now > 300 && steps_per_s10(vc[0].pitch) <= 400u) {
            int32_t bx = (int32_t)vc[0].idx * (int32_t)UI_WIDTH / (int32_t)len, bw = (int32_t)UI_WIDTH / (int32_t)len;
            cv_rect(bx, PIC_H - 5, bw > 2 ? bw - 1 : 1, 2, C_RED);
        }
    }
    cv_blit(UI_LEFT, PIC_Y);
}

static void draw_seq_rows(void)
{
    char v[24];
    if (seq_page2) {
        ui_row(0, "RATE", seq_rate_names[pat.seq_rate % 5u], C_LIGHT);
        fmt(v, pat.seq_range, pat.seq_range == 1 ? " STEP" : " STEPS");
        ui_row(1, "RANGE", v, C_LIGHT);
        fmt(v, pat.seq_gate, "%");
        ui_row(2, "GATE", pat.seq_gate >= 100 ? "TIED" : v, C_LIGHT);
        ui_row(3, "ROTATE", "< TURN >", C_SIG);
        return;
    }
    char *p = put_num(v, cursor + 1, 0);
    p = put_str(p, " / ");
    put_num(p, pat.len, 0);
    ui_row(0, "STEP", v, C_SIG);
    put_num(v, pat.lvl[cursor % STEPS_MAX], 1);
    ui_row(1, "LEVEL", v, C_SIG);
    fmt(v, pat.len, " STEPS");
    ui_row(2, "LENGTH", v, C_LIGHT);
    fmt(v, pat.mutate, "%");
    ui_row(3, "MUTATE", pat.mutate ? v : "OFF", pat.mutate ? C_RED : C_LIGHT);
}

/* --- EDIT: the bank over the pattern's spectrum. The harmonics of the note (C4 when none sounds), as the steps make
 * them, in grey; the four bands' curves in cyan, numbered. Left to right: 30 Hz .. 16 kHz */
static int32_t spec_mag[64];                    /* the pattern's harmonics 1..64 (Q15 of the strongest) */
static uint32_t spec_state = ~0u;
static uint32_t isqrt(uint32_t v)
{
    uint32_t r = 0, bit = 1u << 30;
    while (bit > v) bit >>= 2;
    while (bit) { if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; } else r >>= 1; bit >>= 2; }
    return r;
}
static void spectrum_update(void)
{
    uint32_t h = 2166136261u, len = pat.len;
    for (uint32_t i = 0; i < len; i++) h = (h ^ (uint8_t)pat.lvl[i]) * 16777619u;
    h = (h ^ len ^ (uint32_t)pat.smooth << 8) * 16777619u;
    if (h == spec_state) return;
    spec_state = h;
    /* the steps' own spectrum repeats every len harmonics; holding each step (STEPS) weighs it by sinc(k / len),
     * the straight lines (SLOPES) by sinc^2 */
    uint32_t turn = 0xFFFFFFFFu / len, half = 0x7FFFFFFFu / len;
    int32_t raw[STEPS_MAX], mx = 1;
    for (uint32_t k = 0; k < len; k++) {
        int64_t re = 0, im = 0;
        for (uint32_t i = 0; i < len; i++) {
            uint32_t a = (k * i % len) * turn;
            re += (int64_t)pat.lvl[i] * sinq(a + 0x40000000u);
            im -= (int64_t)pat.lvl[i] * sinq(a);
        }
        int32_t r = (int32_t)(re >> 10), q = (int32_t)(im >> 10);
        raw[k] = (int32_t)isqrt((uint32_t)(((int64_t)r * r + (int64_t)q * q) >> 2));
    }
    for (uint32_t k = 1; k <= 64u; k++) {
        int32_t sn = sinq((k % (2u * len)) * half);   /* sin(pi k / len) */
        int32_t sinc = ((sn < 0 ? -sn : sn) * (int32_t)len / (int32_t)k) * 318 / 1000;   /* (x 1/pi; 32-bit only) */
        sinc = clampi(sinc, 0, 32767);
        int32_t w = sinc - mul15(sinc - mul15(sinc, sinc), pat.smooth * 327);
        spec_mag[k - 1u] = mul15(raw[k % len], w);
        if (spec_mag[k - 1u] > mx) mx = spec_mag[k - 1u];
    }
    uint32_t sh = 0;
    while ((mx >> sh) > 65535) sh++;
    for (uint32_t k = 0; k < 64u; k++) spec_mag[k] = (spec_mag[k] >> sh) * 32767 / ((mx >> sh) ? (mx >> sh) : 1);
}

static int32_t pitch_x(int32_t p)               /* a pitch (Q8) -> x across the picture: MIDI 23 (30 Hz) .. 131 */
{
    return (p - 23 * 256) * BOX_W / (108 * 256);
}

static int32_t band_pitch(uint32_t b, int32_t note_q8)
{
    return (pat.track == TRACK_KEY ? note_q8 + harm_q8[pat.band_h[b] % HARMS] : pat.band_n[b] * 256) + pat.bank * 256;
}

static void draw_edit_pic(void)
{
    cv_begin(BOX_W, PIC_H, C_BG);
    spectrum_update();
    int32_t note = (int32_t)pitch_ref(), base = PIC_H - 2, hgt = PIC_H - 14;
    cv_rect(0, base + 1, BOX_W, 1, C_RULE);
    int32_t zq = zoom_now, cyc = note - zq;
    uint8_t slow = zq > 4 * OCT_Q8;
    for (uint32_t k = 1; k <= 64u; k++) {       /* the harmonics, as the steps make them */
        int32_t x = pitch_x(cyc + hk_q8[k - 1u]);
        if (x < 0 || x >= BOX_W) continue;
        int32_t a = spec_mag[k - 1u] * hgt / 32767;
        if (a > 0) cv_rect(x, base - a, 1, a + 1, slow ? C_FAINT : C_GREY);
    }
    /* the bands: |H| = 1 / sqrt(1 + Q^2 (r - 1/r)^2), r the frequency over the band's */
    uint32_t q10 = res_q();
    for (uint32_t b = 0; b < BANDS; b++) {
        int32_t bp = band_pitch(b, note), bx = pitch_x(bp), prev = base;
        for (int32_t x = 0; x < BOX_W; x++) {
            int32_t d = (x - bx) * (108 * 256) / BOX_W, ad = d < 0 ? -d : d;
            uint32_t r = exp2_q16((uint32_t)(ad < 14 * OCT_Q8 ? ad : 14 * OCT_Q8)), t = r - 0xFFFFFFFFu / r;   /* r - 1/r, Q16 */
            uint32_t t8 = (uint32_t)(((uint64_t)t * (q10 * 6554u)) >> 24);  /* x Q (q10 / 10), Q8 */
            if (t8 > 4096u) t8 = 4096u;
            uint32_t s = isqrt(65536u + t8 * t8);                           /* Q8 */
            int32_t y = base - (int32_t)((uint32_t)hgt * 256u / (s ? s : 1u));
            if (x) cv_line(x - 1, prev, x, y, C_SIG);
            prev = y;
        }
        char n[2] = {(char)('1' + b), 0};
        cv_text(clampi(bx - 3, 0, BOX_W - 8), 0, &UI_SMALL, n, C_SIG, C_BG);
    }
    cv_blit(BOX_X, PIC_Y);
}

static void band_text(char *v, uint32_t b)
{
    if (pat.track == TRACK_KEY) put_str(v, harm_names[pat.band_h[b] % HARMS]);
    else note_name(v, pat.band_n[b]);
}

static void draw_edit_rows(void)
{
    char v[16];
    if (edit_page2) {
        uint32_t q = res_q();
        char *p = put_str(v, "Q ");
        p = put_num(p, (int32_t)(q / 10u), 0);
        if (q < 100u) { *p++ = '.'; *p++ = (char)('0' + q % 10u); *p = 0; }
        ui_row(0, "RES", v, C_SIG);
        fmt(v, pat.mix, "%");
        ui_row(1, "MIX", pat.mix ? v : "DRY", C_LIGHT);
        ui_row(2, "TRACK", track_names[pat.track % TRACKS], C_LIGHT);
        fmt(v, pat.width, "%");
        ui_row(3, "WIDTH", pat.width ? v : "MONO", C_LIGHT);
        return;
    }
    static const char *const names[BANDS] = {"BAND 1", "BAND 2", "BAND 3", "BAND 4"};
    for (uint32_t b = 0; b < BANDS; b++) { band_text(v, b); ui_row(b, names[b], v, C_SIG); }
}

/* --- ENV */
static void draw_env_pic(void)
{
    cv_begin(UI_WIDTH, PIC_H, C_BG);
    int32_t base = PIC_H - 6, top = 6, W = (int32_t)UI_WIDTH, h = base - top;
    cv_rect(0, base, W, 1, C_RULE);
    int32_t xa = 2 + pat.attack * 60 / 100, xd = xa + 4 + pat.decay * 50 / 100, xs = W - 70, xr = xs + 6 + pat.release * 60 / 100;
    int32_t ys = base - h * pat.sustain / 100, prev = base;
    for (int32_t x = 0; x < W; x++) {
        int32_t y;
        if (x <= xa) y = base - h * x / (xa ? xa : 1);
        else if (x <= xd) y = top + (ys - top) * (x - xa) / (xd - xa ? xd - xa : 1);
        else if (x <= xs) y = ys;
        else if (x <= xr) y = ys + (base - ys) * (x - xs) / (xr - xs ? xr - xs : 1);
        else y = base;
        cv_rect(x, y, 1, base - y, C_GRAPH);
        if (x) cv_line(x - 1, prev, x, y, env_page2 ? C_FAINT : C_LIGHT);
        prev = y;
    }
    if (env_page2) {                            /* TO BANK / TO PITCH: from that far off, into place over the DECAY */
        int32_t amt[2] = {pat.env_bank, pat.env_pitch};
        uint16_t col[2] = {C_SIG, C_RED};
        for (uint32_t m = 0; m < 2u; m++) {
            int32_t py = PIC_H / 2, prv = py - amt[m] * 26 / 48;
            for (int32_t x = 0; x < W; x++) {
                int32_t f = x <= xa ? 32767 : x >= xd + 20 ? 0 : 32767 - (x - xa) * 32767 / (xd + 20 - xa);
                int32_t y = py - mul15(amt[m] * 26 / 48, f);
                if (x) cv_line(x - 1, prv, x, y, col[m]);
                prv = y;
            }
        }
    }
    for (uint32_t k = 0; k < VOICES_MAX; k++) {  /* the voices now */
        if (k >= set.voices) continue;
        int32_t lv = vc[k].level_now, y = base - h * lv / 32767;
        if (lv > 200) cv_rect(W - 42 + (int32_t)k * 7, y, 5, base - y, voice_colour[k]);
    }
    cv_blit(UI_LEFT, PIC_Y);
}

static void draw_env_rows(void)
{
    char v[16];
    if (env_page2) {
        fmt_semis(v, pat.env_bank);
        ui_row(0, "TO BANK", pat.env_bank ? v : "OFF", C_SIG);
        fmt_semis(v, pat.env_pitch);
        ui_row(1, "TO PITCH", pat.env_pitch ? v : "OFF", C_RED);
        ui_row(2, "", "", C_KEY);
        ui_row(3, "", "", C_KEY);
        return;
    }
    fmt_ms(v, time_ms[pat.attack]);
    ui_row(0, "ATTACK", v, C_LIGHT);
    fmt_ms(v, time_ms[pat.decay]);
    ui_row(1, "DECAY", v, C_LIGHT);
    fmt(v, pat.sustain, "%");
    ui_row(2, "SUSTAIN", v, C_LIGHT);
    fmt_ms(v, time_ms[pat.release]);
    ui_row(3, "RELEASE", v, C_LIGHT);
}

/* --- LFO: its shape, and where it is */
static void draw_lfo_pic(void)
{
    cv_begin(UI_WIDTH, PIC_H, C_BG);
    int32_t mid = PIC_H / 2, depth = pat.lfo_on ? pat.lfo_depth : 0, prev = mid;
    uint16_t c = depth ? C_LIGHT : C_FAINT;
    static const int16_t rnd[8] = {12000, -20000, 26000, -6000, 18000, -28000, 4000, -14000};
    for (uint32_t x = 0; x < UI_WIDTH; x++) {
        uint32_t ph = x * (0xFFFFFFFFu / UI_WIDTH);
        int32_t v;
        switch (pat.lfo_shape) {
        case LS_TRIANGLE: { int32_t t = (int32_t)(ph >> 16); v = t < 32768 ? t * 2 - 32767 : (65535 - t) * 2 - 32767; break; }
        case LS_RISE: v = (int32_t)(ph >> 16) - 32768; break;
        case LS_FALL: v = 32767 - (int32_t)(ph >> 16); break;
        case LS_SQUARE: v = ph < 0x80000000u ? 32767 : -32767; break;
        case LS_RANDOM: v = rnd[x * 8u / UI_WIDTH]; break;
        default: v = sinq(ph); break;
        }
        int32_t y = mid - v * (depth ? depth : 20) * 26 / (32768 * 100);
        if (x) cv_line((int32_t)x - 1, prev, (int32_t)x, y, c);
        prev = y;
    }
    int32_t x = (int32_t)((lfo_ph >> 16) * UI_WIDTH >> 16);
    cv_rect(x, 0, 1, PIC_H, depth ? C_SIG : C_RULE);
    cv_text(0, 0, &UI_SMALL, lfo_target_names[pat.lfo_target % LFO_TARGETS], depth ? C_SIG : C_OFF, C_BG);
    cv_blit(UI_LEFT, PIC_Y);
}

static void draw_lfo_rows(void)
{
    char v[16];
    ui_row(0, "TARGET", lfo_target_names[pat.lfo_target % LFO_TARGETS], C_SIG);
    fmt_hz(v, lfo_mhz());
    ui_row(1, "RATE", v, C_LIGHT);
    fmt(v, pat.lfo_depth, "%");
    ui_row(2, "DEPTH", v, C_LIGHT);
    ui_row(3, "SHAPE", lfo_shape_names[pat.lfo_shape % LFO_SHAPES], C_LIGHT);
}

/* --- ARP: the notes it plays, and its pulses (SELF: the pattern's own, a gap at every 0) */
static void draw_arp_pic(void)
{
    cv_begin(UI_WIDTH, PIC_H, C_BG);
    uint32_t n = arp_n;
    char b[8];
    if (!pat.arp_on) cv_text(0, 2, &UI_SMALL, "ARP: START IT", C_SIG, C_BG);
    else if (!n) cv_text(0, 2, &UI_SMALL, "HOLD KEYS (SEL: HOLD)", C_OFF, C_BG);
    else {
        int32_t w = 34, x = 0;
        for (uint32_t i = 0; i < n && i < 6u; i++) {
            note_name(b, scale_step_note(arp_list[i] + scale_now.octave * (int32_t)scale_now.size));
            cv_rect(x, 0, w, 15, C_GRAPH);
            cv_text(x + 3, 1, &UI_SMALL, b, C_LIGHT, C_GRAPH);
            x += w + 2;
        }
    }
    int32_t y0 = 40, gap = 6 * (int32_t)arp_div[pat.arp_rate % ARP_RATES] / 4 + 3;
    uint32_t len = pat.len >= 2u ? pat.len : 2u, hits = arp_hits;
    for (int32_t x = 2, i = 0; x < (int32_t)UI_WIDTH; x += gap, i++) {
        uint8_t rest = pat.arp_pattern == AP_SELF && !pat.lvl[(uint32_t)i % len];
        uint8_t now = pat.arp_on && n && (uint32_t)i == hits % 24u;
        if (rest) { cv_rect(x - 2, y0, 5, 1, C_FAINT); continue; }
        int32_t r = pat.arp_pattern == AP_SELF ? 1 + (pat.lvl[(uint32_t)i % len] + 8) / 6 : 2;
        for (int32_t dy = -r; dy <= r; dy++) for (int32_t dx = -r; dx <= r; dx++) if (dx * dx + dy * dy <= r * r + 1) cv_pset(x + dx, y0 + dy, now ? C_SIG : C_FAINT);
    }
    cv_blit(UI_LEFT, PIC_Y);
}

static void draw_arp_rows(void)
{
    char v[16];
    ui_row(0, "PATTERN", arp_pattern_names[pat.arp_pattern % ARP_PATTERNS], pat.arp_pattern == AP_SELF ? C_SIG : C_LIGHT);
    ui_row(1, "RATE", arp_rate_names[pat.arp_rate % ARP_RATES], C_LIGHT);
    fmt(v, pat.arp_oct, pat.arp_oct == 1 ? " OCTAVE" : " OCTAVES");
    ui_row(2, "OCTAVES", v, C_LIGHT);
    fmt(v, pat.gate, "%");
    ui_row(3, "GATE", v, C_LIGHT);
}

/* --- FX: the signal path. The voices split into four that run side by side, and meet at the output */
static void draw_fx_pic(void)
{
    static const char *const names[4] = {"DRY", "ECHO", "HALL", "CRUSH"};
    uint8_t amt[4] = {pat.dry, pat.echo, pat.hall, pat.crush};
    cv_begin(UI_WIDTH, PIC_H, C_BG);
    int32_t xs = 46, xe = (int32_t)UI_WIDTH - 32;
    cv_text(0, 24, &UI_SMALL, "OSC", C_SIG, C_BG);
    cv_text(xe + 6, 24, &UI_SMALL, "OUT", C_KEY, C_BG);
    cv_rect(28, 30, 18, 1, C_SIG);
    for (uint32_t i = 0; i < 4u; i++) {
        int32_t y = 6 + (int32_t)i * 16;
        uint16_t c = amt[i] ? (i == 3u ? C_RED : i ? C_SIG : C_LIGHT) : C_RULE;
        cv_rect(xs, y < 30 ? y : 30, 1, y < 30 ? 30 - y : y - 30 + 1, c);
        cv_rect(xe, y < 30 ? y : 30, 1, y < 30 ? 30 - y : y - 30 + 1, c);
        cv_rect(xs, y, 12, 1, c);
        cv_rect(xe - 12, y, 12, 1, c);
        cv_text(xs + 16, y - 6, &UI_SMALL, names[i], c, C_BG);
        int32_t bw = (int32_t)amt[i] * 50 / 100;
        cv_rect(xe - 66, y - 2, 50, 4, C_GRAPH);
        cv_rect(xe - 66, y - 2, bw, 4, c);
    }
    cv_blit(UI_LEFT, PIC_Y);
}

static void draw_fx_rows(void)
{
    char v[16];
    if (fx_page2) {
        fmt(v, pat.feedback, "%");
        ui_row(0, "FEEDBACK", v, C_SIG);
        fmt(v, pat.size, "%");
        ui_row(1, "HALL SIZE", v, C_SIG);
        fmt(v, pat.dry, "%");
        ui_row(2, "DRY", v, C_LIGHT);
        fmt(v, pat.bits, "%");
        ui_row(3, "GRIT", v, C_RED);
        return;
    }
    fmt(v, pat.echo, "%");
    ui_row(0, "ECHO", v, C_SIG);
    ui_row(1, "TIME", echo_names[pat.echo_time % ECHOS], C_SIG);
    fmt(v, pat.hall, "%");
    ui_row(2, "HALL", v, C_SIG);
    fmt(v, pat.crush, "%");
    ui_row(3, "CRUSH", v, C_RED);
}

/* --- GLO: the key, its scale on a keyboard */
static void draw_glo_pic(void)
{
    cv_begin(UI_WIDTH, PIC_H, C_BG);
    int32_t x = cv_text(0, 0, &UI_LARGE, pc_names[set.key % 12u], C_SIG, C_BG);
    cv_text(x + 8, 4, &UI_SMALL, scales[scale_now.scale].name, C_LIGHT, C_BG);
    static const uint8_t white[7] = {0, 2, 4, 5, 7, 9, 11}, black[5] = {1, 3, 6, 8, 10};
    static const uint8_t black_at[5] = {1, 2, 4, 5, 6};
    int32_t ww = 14, y = 26, kh = 34;
    for (uint32_t o = 0; o < 2u; o++)
        for (uint32_t i = 0; i < 7u; i++) {
            int32_t kx = (int32_t)(o * 7u + i) * (ww + 1);
            uint8_t in = scale_contains((uint8_t)white[i]), root = white[i] == set.key % 12u;
            cv_rect(kx, y, ww, kh, root ? C_SIG : in ? C_LIGHT : C_FAINT);
        }
    for (uint32_t o = 0; o < 2u; o++)
        for (uint32_t i = 0; i < 5u; i++) {
            int32_t kx = (int32_t)(o * 7u + black_at[i]) * (ww + 1) - 5;
            uint8_t in = scale_contains((uint8_t)black[i]), root = black[i] == set.key % 12u;
            cv_rect(kx, y, 9, 20, C_BG);
            cv_rect(kx + 1, y, 7, 19, root ? C_SIG : in ? C_GREY : C_GRAPH);
        }
    cv_blit(UI_LEFT, PIC_Y);
}

static void draw_glo_rows(void)
{
    char v[16];
    if (glo_page2) {
        if (set.ch) fmt(v, set.ch, "");
        ui_row(0, "MIDI CH", set.ch ? v : "OMNI", C_KEY);
        ui_row(1, "SYNC", set.sync_int ? "INTERNAL" : "AUTO", C_KEY);
        fmt(v, (int32_t)load_pct, "%");
        ui_row(2, "LOAD", v, load_pct > 75u ? C_RED : C_KEY);
        fmt(v, (int32_t)voice_cap, voice_cap == 1u ? " VOICE" : " VOICES");
        ui_row(3, "ROOM FOR", v, voice_cap < set.voices ? C_RED : C_KEY);
        return;
    }
    ui_row(0, "KEY", pc_names[set.key % 12u], C_SIG);
    ui_row(1, "SCALE", scales[scale_now.scale].name, C_LIGHT);
    fmt(v, set.voices, set.voices == 1 ? " (MONO)" : "");
    ui_row(2, "VOICES", v, C_LIGHT);
    fmt(v, (int32_t)bpm_now(), clk_ext() ? " MIDI" : " BPM");
    ui_row(3, "TEMPO", v, C_KEY);
}

/* ------------------------------------------------------------------------------------- knobs and keys */
static int32_t step_clamp(int32_t v, int32_t d, int32_t lo, int32_t hi)
{
    v += d;
    return v < lo ? lo : v > hi ? hi : v;
}
static uint8_t pct(uint8_t v, int32_t d) { return (uint8_t)step_clamp(v, d * 2, 0, 100); }
static uint8_t knob(uint8_t v, int32_t d, int32_t hi) { return (uint8_t)step_clamp(v, d, 0, hi); }

static void pattern_rotate(int32_t d)           /* SEQ 2's ROTATE: every step one along (under ZOOM: the rhythm turns) */
{
    uint32_t len = pat.len;
    int8_t t[STEPS_MAX];
    int32_t s = ((d % (int32_t)len) + (int32_t)len) % (int32_t)len;
    for (uint32_t i = 0; i < len; i++) t[(i + (uint32_t)s) % len] = pat.lvl[i];
    for (uint32_t i = 0; i < len; i++) pat.lvl[i] = t[i];
}

static void edit_page(uint8_t page, const int32_t s[4])
{
    switch (page) {
    case P_HOME:
        if (s[0]) { pat.zoom = (uint8_t)step_clamp(pat.zoom, s[0], 0, ZOOM_MAX); loupe = 0; }
        pat.smooth = pct(pat.smooth, s[1]);
        pat.bank = (int8_t)step_clamp(pat.bank, s[2], -36, 36);
        pat.glide = pct(pat.glide, s[3]);
        break;
    case P_SEQ:
        if (seq_page2) {
            pat.seq_rate = knob(pat.seq_rate, s[0], 4);
            pat.seq_range = (uint8_t)step_clamp(pat.seq_range, s[1], 1, 16);
            pat.seq_gate = (uint8_t)step_clamp(pat.seq_gate, s[2] * 5, 10, 100);
            if (s[3]) { pattern_rotate(s[3]); pat.shape = SH_DRAWN; }
        } else {
            cursor = (uint8_t)step_clamp(cursor, s[0], 0, pat.len - 1);
            if (s[1]) { pat.lvl[cursor] = lvl_clamp(pat.lvl[cursor] + s[1]); pat.shape = SH_DRAWN; }
            if (s[2]) {                         /* longer: the new steps copy the pattern from the start */
                uint32_t old = pat.len, n = (uint32_t)step_clamp(pat.len, s[2], 2, STEPS_MAX);
                for (uint32_t i = old; i < n; i++) pat.lvl[i] = pat.lvl[i - old];
                pat.len = (uint8_t)n;
                if (cursor >= n) cursor = (uint8_t)(n - 1u);
            }
            pat.mutate = pct(pat.mutate, s[3]);
        }
        break;
    case P_EDIT:
        if (edit_page2) {
            pat.res = pct(pat.res, s[0]);
            pat.mix = pct(pat.mix, s[1]);
            if (s[2]) pat.track = s[2] > 0 ? TRACK_FIXED : TRACK_KEY;
            pat.width = pct(pat.width, s[3]);
        } else
            for (uint32_t b = 0; b < BANDS; b++) {
                if (!s[b]) continue;
                if (pat.track == TRACK_KEY) pat.band_h[b] = knob(pat.band_h[b], s[b], HARMS - 1);
                else pat.band_n[b] = (uint8_t)step_clamp(pat.band_n[b], s[b], 24, 120);
            }
        break;
    case P_ENV:
        if (env_page2) {
            pat.env_bank = (int8_t)step_clamp(pat.env_bank, s[0], -48, 48);
            pat.env_pitch = (int8_t)step_clamp(pat.env_pitch, s[1], -48, 48);
        } else {
            pat.attack = pct(pat.attack, s[0]);
            pat.decay = pct(pat.decay, s[1]);
            pat.sustain = pct(pat.sustain, s[2]);
            pat.release = pct(pat.release, s[3]);
        }
        break;
    case P_LFO:
        pat.lfo_target = knob(pat.lfo_target, s[0], LFO_TARGETS - 1);
        pat.lfo_rate = pct(pat.lfo_rate, s[1]);
        pat.lfo_depth = pct(pat.lfo_depth, s[2]);
        pat.lfo_shape = knob(pat.lfo_shape, s[3], LFO_SHAPES - 1);
        if (s[2] > 0) pat.lfo_on = 1;
        break;
    case P_ARP:
        pat.arp_pattern = knob(pat.arp_pattern, s[0], ARP_PATTERNS - 1);
        pat.arp_rate = knob(pat.arp_rate, s[1], ARP_RATES - 1);
        pat.arp_oct = (uint8_t)step_clamp(pat.arp_oct, s[2], 1, 4);
        pat.gate = (uint8_t)step_clamp(pat.gate, s[3] * 5, 5, 100);
        break;
    case P_FX:
        if (fx_page2) {
            pat.feedback = (uint8_t)step_clamp(pat.feedback, s[0] * 2, 0, 90);
            pat.size = pct(pat.size, s[1]);
            pat.dry = pct(pat.dry, s[2]);
            pat.bits = pct(pat.bits, s[3]);
        } else {
            pat.echo = pct(pat.echo, s[0]);
            pat.echo_time = knob(pat.echo_time, s[1], ECHOS - 1);
            pat.hall = pct(pat.hall, s[2]);
            pat.crush = pct(pat.crush, s[3]);
        }
        break;
    default:
        if (glo_page2) {
            if (s[0]) { set.ch = (uint8_t)step_clamp(set.ch, s[0], 0, 16); midi_ch = set.ch; }
            if (s[1]) { set.sync_int = s[1] > 0; clock_set_sync(set.sync_int); }
        } else {
            if (s[0]) { set.key = (uint8_t)((set.key + 120 + s[0]) % 12); scale_apply(); }
            if (s[1]) {
                int32_t sc = set.scale, d = s[1] > 0 ? 1 : -1;
                for (int32_t n = s[1] > 0 ? s[1] : -s[1]; n > 0; n--) sc = (sc + d + (int32_t)SCALE_COUNT) % (int32_t)SCALE_COUNT;
                set.scale = (uint8_t)sc;
                scale_apply();
            }
            if (s[2]) set.voices = (uint8_t)step_clamp(set.voices, s[2], 1, VOICES_MAX);
            if (s[3]) { set.tempo = (uint8_t)step_clamp(set.tempo, s[3], 40, 240); clk_tempo = set.tempo; }
        }
        break;
    }
}

static uint8_t button_page(uint32_t button)
{
    switch (button) {
    case BTN_HOME: return P_HOME;
    case BTN_ARP: return P_ARP;
    case BTN_SEQ: return P_SEQ;
    case BTN_EDIT: return P_EDIT;
    case BTN_ENV: return P_ENV;
    case BTN_LFO: return P_LFO;
    case BTN_FX: return P_FX;
    case BTN_GLO: return P_GLO;
    default: return 0xFF;
    }
}

static const char *page_title(uint8_t page, char *b)
{
    switch (page) {
    case P_HOME: notes_text(b, 3); return *b ? b : "SEQOSC";
    case P_SEQ:
        if (rec_on) return "SEQ  REC";
        if (seq_page2) return clk_run ? "MELODY  >" : "MELODY";
        put_str(put_str(b, "SEQ  "), shape_names[pat.shape <= SHAPES ? pat.shape : SH_DRAWN]);
        return b;
    case P_EDIT: return edit_page2 ? "BANK  2" : "BANK";
    case P_ENV: return env_page2 ? "ENVELOPE  2" : "ENVELOPE";
    case P_LFO: return pat.lfo_on ? "LFO  ON" : "LFO  OFF";
    case P_ARP: return pat.arp_on ? "ARP  ON" : "ARP  OFF";
    case P_FX: return fx_page2 ? "FX  2" : "FX";
    default: return glo_page2 ? "GLO  2" : "GLO";
    }
}

static uint16_t title_colour(uint8_t page)
{
    switch (page) {
    case P_HOME: return C_KEY;
    case P_SEQ: return rec_on ? C_RED : C_SIG;
    case P_EDIT: return C_SIG;
    default: return C_LIGHT;
    }
}

static const char *message;
static uint32_t message_at;
static void say(const char *text) { message = text; message_at = fm1_ms; }

static void draw_footer(uint8_t page)
{
    switch (page) {
    case P_HOME: ui_footer(hold_on ? "HOLDING   SEL: LET GO" : loupe ? "HOME: BACK TO YOUR ZOOM" : "SELECT: ZOOM   HOME: LOUPE", hold_on ? C_SIG : C_OFF); break;
    case P_SEQ:
        if (rec_on) ui_footer("KEYS: STEPS  SEL: A 0  REC: DONE", C_RED);
        else ui_footer(seq_page2 ? "PLAY: THE WAVE AS A MELODY" : "REC: PLAY A WAVE   HOLD: NEW", C_OFF);
        break;
    case P_EDIT:
        if (zoom_oct() > 4) ui_footer("THE CLICKS STRIKE THE BANDS", C_RED);
        else ui_footer(edit_page2 ? "EDIT: THE FOUR BANDS" : "EDIT: RES MIX TRACK  HOLD: NEW", C_OFF);
        break;
    case P_ENV: ui_footer(env_page2 ? "ENV: ATTACK .. RELEASE" : "ENV: TO BANK, TO PITCH", C_OFF); break;
    case P_LFO: ui_footer("LFO: ON / OFF", C_OFF); break;
    case P_ARP: ui_footer(pat.arp_on ? "ARP: STOP IT" : "ARP: START IT", C_OFF); break;
    case P_FX: ui_footer(fx_page2 ? "FX: ECHO HALL CRUSH" : "FX: FEEDBACK SIZE DRY GRIT", C_OFF); break;
    default: ui_footer(glo_page2 ? "GLO: KEY SCALE VOICES" : "A KEY SETS THE KEY   GLO: MIDI", C_OFF); break;
    }
}

#define MIX(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
static uint32_t pattern_hash(void)
{
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < STEPS_MAX; i++) MIX(pat.lvl[i]);
    MIX(pat.len);
    return h;
}

static uint32_t page_state(uint8_t page, uint32_t now)
{
    uint32_t h = pattern_hash();
    switch (page) {
    case P_HOME:
        MIX(rec_on); MIX(set.voices);
        for (uint32_t k = 0; k < VOICES_MAX; k++) { MIX(vc[k].level_now > 300); MIX(vc[k].idx); }
        MIX(now / 40u);                         /* (the scope: 25 pictures a second at most) */
        break;
    case P_SEQ: MIX(seq_page2); MIX(cursor); MIX(rec_on); MIX(seq_pos); MIX(clk_run); MIX(vc[0].idx); MIX(vc[0].level_now > 300); MIX(pat.seq_range); break;
    case P_EDIT: MIX(pat.track); MIX(pat.res); MIX(pat.bank); MIX(pat.smooth); MIX(pitch_ref() >> 6); MIX(zoom_now >> 8);
        for (uint32_t b = 0; b < BANDS; b++) { MIX(pat.band_h[b]); MIX(pat.band_n[b]); }
        break;
    case P_ENV: MIX(env_page2); MIX(pat.attack); MIX(pat.decay); MIX(pat.sustain); MIX(pat.release); MIX(pat.env_bank); MIX(pat.env_pitch);
        for (uint32_t k = 0; k < VOICES_MAX; k++) MIX(vc[k].level_now >> 10);
        break;
    case P_LFO: MIX(pat.lfo_on); MIX(pat.lfo_depth); MIX(pat.lfo_shape); MIX(pat.lfo_target); MIX(lfo_ph >> 25); break;
    case P_ARP:
        MIX(pat.arp_on); MIX(arp_n); MIX(pat.arp_rate); MIX(pat.arp_pattern); MIX(arp_hits % 24u); MIX(scale_now.octave);
        for (uint32_t i = 0; i < arp_n && i < 8u; i++) MIX(arp_list[i]);
        break;
    case P_FX: MIX(pat.dry); MIX(pat.echo); MIX(pat.hall); MIX(pat.crush); break;
    default: MIX(set.key); MIX(set.scale); MIX(bpm_now()); MIX(clk_ext()); break;
    }
    return h;
}

static uint32_t row_state(uint8_t page)
{
    uint32_t h = 2166136261u;
    MIX(seq_page2); MIX(edit_page2); MIX(env_page2); MIX(fx_page2); MIX(glo_page2); MIX(loupe);
    switch (page) {
    case P_HOME: MIX(pat.zoom); MIX(pat.smooth); MIX(pat.bank); MIX(pat.glide); break;
    case P_SEQ: MIX(cursor); MIX(pat.lvl[cursor % STEPS_MAX]); MIX(pat.len); MIX(pat.mutate); MIX(pat.seq_rate); MIX(pat.seq_range); MIX(pat.seq_gate); break;
    case P_EDIT: MIX(pat.track); MIX(pat.res); MIX(pat.mix); MIX(pat.width); for (uint32_t b = 0; b < BANDS; b++) { MIX(pat.band_h[b]); MIX(pat.band_n[b]); } break;
    case P_ENV: MIX(pat.attack); MIX(pat.decay); MIX(pat.sustain); MIX(pat.release); MIX(pat.env_bank); MIX(pat.env_pitch); break;
    case P_LFO: MIX(pat.lfo_target); MIX(pat.lfo_rate); MIX(pat.lfo_depth); MIX(pat.lfo_shape); break;
    case P_ARP: MIX(pat.arp_pattern); MIX(pat.arp_rate); MIX(pat.arp_oct); MIX(pat.gate); break;
    case P_FX: MIX(pat.echo); MIX(pat.echo_time); MIX(pat.hall); MIX(pat.crush); MIX(pat.feedback); MIX(pat.size); MIX(pat.dry); MIX(pat.bits); break;
    default: MIX(set.key); MIX(set.scale); MIX(set.voices); MIX(set.tempo); MIX(set.ch); MIX(set.sync_int); MIX(bpm_now()); MIX(clk_ext());
        if (glo_page2) { MIX(load_pct / 5u); MIX(voice_cap); }
        break;
    }
    return h;
}
#undef MIX

static void draw_page(uint8_t page, uint8_t whole)
{
    switch (page) {
    case P_HOME: draw_home_pic(); if (whole) draw_home_rows(); break;
    case P_SEQ: draw_seq_pic(); if (whole) draw_seq_rows(); break;
    case P_EDIT: draw_edit_pic(); if (whole) draw_edit_rows(); break;
    case P_ENV: draw_env_pic(); if (whole) draw_env_rows(); break;
    case P_LFO: draw_lfo_pic(); if (whole) draw_lfo_rows(); break;
    case P_ARP: draw_arp_pic(); if (whole) draw_arp_rows(); break;
    case P_FX: draw_fx_pic(); if (whole) draw_fx_rows(); break;
    default: draw_glo_pic(); if (whole) draw_glo_rows(); break;
    }
}

static void randomise_bank(void)                /* hold EDIT: new bands (harmonics, or notes of the scale) */
{
    static uint32_t s = 0x6d2b79f5u;
    s ^= fm1_ms;
    for (uint32_t b = 0; b < BANDS; b++) {
        pat.band_h[b] = (uint8_t)(2u + rnd_next(&s) % (HARMS - 4u));
        pat.band_n[b] = (uint8_t)clampi(scale_step_note((int32_t)(rnd_next(&s) % 22u)) + 12, 24, 120);
    }
    pat.res = (uint8_t)(40u + rnd_next(&s) % 55u);
    pat.width = (uint8_t)(40u + rnd_next(&s) % 61u);
}

static uint32_t idle_ok;
static void app_idle(void) { if (idle_ok) midi_poll(1); }

static int32_t key_step(uint32_t k) { return scale_note_step(lowest_note() + (int32_t)k); }

/* ----------------------------------------------------------------------------------------------- the loop */
static void app_main(void)
{
    uint32_t held_since[14] = {0};
    uint16_t long_done = 0, was_on_page = 0;
    uint8_t page = P_HOME, drawn_page = 0xFF;
    uint32_t prev_keys = 0, drawn_state = 0, drawn_rows = 0, drawn_footer = ~0u, title_state = ~0u, drawn_line = ~0u;
    int32_t key_step_of[27] = {0};
    static char msg[40];
#if !BOARD_SMK37
    uint8_t battery_drawn = UINT8_MAX;
#endif

    if (settings_load(&set, sizeof set) || set.ver != SET_VER) {
        set.ver = SET_VER; set.ch = 0; set.sync_int = 0; set.tempo = 100; set.key = 0; set.scale = 1; set.voices = VOICES_MAX;
    }
    if (set.ch > 16u) set.ch = 0;
    if (set.tempo < 40u || set.tempo > 240u) set.tempo = 100;
    if (set.key > 11u) set.key = 0;
    if (set.scale >= SCALE_COUNT) set.scale = 1;
    if (set.voices < 1u || set.voices > VOICES_MAX) set.voices = VOICES_MAX;
    set.sync_int &= 1u;
    midi_ch = set.ch;
    clk_tempo = set.tempo;
    clock_set_sync(set.sync_int);
    scale_apply();
    presets_init();
    preset_load(0);
    voices_init();
    sound_publish();
    zoom_now = zoom_aim;

    draw_boot_logo();
    uint32_t boot_started = fm1_ms;
    for (;;) {
        if (mirror_poll()) drawn_page = 0xFF;
        if (backup_poll()) { platform_poll(); continue; }
        platform_poll();
        clock_poll();
        uint32_t now = fm1_ms, rel;
        uint32_t b = fm1_input_edges(&rel);
        uint32_t held_b = fm1_in.buttons;

        /* ---- buttons: pages on press; holds; taps on release */
        for (uint32_t i = 0; i < 14; i++) {
            uint32_t bit = 1u << i;
            if (b & bit) {
                held_since[i] = now;
                long_done &= (uint16_t)~bit;
                uint8_t to = button_page(i);
                if (to != 0xFF) {
                    if (page == to) was_on_page |= (uint16_t)bit; else was_on_page &= (uint16_t)~bit;
                    page = to;
                }
            }
            uint32_t hold_ms = i == BTN_EDIT || i == BTN_SEQ ? EDIT_HOLD_MS : LONG_MS;
            if ((held_b & bit) && !(long_done & bit) && now - held_since[i] >= hold_ms && !(b & bit)) {
                if (i == BTN_EDIT && page == P_EDIT && (was_on_page & bit)) {
                    long_done |= (uint16_t)bit;
                    randomise_bank();
                    say("NEW BANDS");
                }
                if (i == BTN_SEQ && page == P_SEQ && (was_on_page & bit)) {
                    long_done |= (uint16_t)bit;
                    pattern_random(&pat);
                    if (cursor >= pat.len) cursor = 0;
                    say("A NEW PATTERN");
                }
                if (i == BTN_SEL) {             /* hold SEL: silence */
                    long_done |= (uint16_t)bit;
                    live_panic();
                    say("SILENCE");
                }
            }
            if ((rel & bit) && !(long_done & bit)) {
                if (i == BTN_HOME && (was_on_page & bit)) {
                    loupe = !loupe && pat.zoom;
                    say(loupe ? "LOUPE: AUDIO RATE" : "YOUR ZOOM AGAIN");
                }
                if (i == BTN_ARP && (was_on_page & bit)) {
                    pat.arp_on = !pat.arp_on;
                    arp_switched();
                    say(pat.arp_on ? "ARP ON" : "ARP OFF");
                }
                if (i == BTN_LFO && (was_on_page & bit)) { pat.lfo_on = !pat.lfo_on; say(pat.lfo_on ? "LFO ON" : "LFO OFF"); }
                if (i == BTN_SEQ && (was_on_page & bit) && !rec_on) seq_page2 = !seq_page2;
                if (i == BTN_EDIT && (was_on_page & bit)) edit_page2 = !edit_page2;
                if (i == BTN_ENV && (was_on_page & bit)) env_page2 = !env_page2;
                if (i == BTN_FX && (was_on_page & bit)) fx_page2 = !fx_page2;
                if (i == BTN_GLO && (was_on_page & bit)) glo_page2 = !glo_page2;
                if (i == BTN_PLAY) { clock_toggle(); say(clk_run ? "THE WAVE AS A MELODY" : "STOP"); }
                if (i == BTN_REC) {
                    rec_on = !rec_on;
                    rec_n = 0;
                    if (rec_on) { page = P_SEQ; seq_page2 = 0; }
                    say(rec_on ? "REC: PLAY THE WAVE, KEY BY KEY" : "RECORDED");
                }
                if (i == BTN_SEL) {
                    if (rec_on) { rec_step(0); say("A 0"); }
                    else {
                        hold_on = !hold_on;
                        if (hold_on) hold_set = keys_set; else hold_set = (stepset_t){{0}};
                        say(hold_on ? "HOLD: THE NOTES STAY" : "LET GO");
                    }
                }
            }
        }
        if (b & (1u << BTN_SAVE)) {             /* SAVE: the sound into a USER slot (and the settings) */
            uint8_t slot = preset >= FACTORY ? preset : last_user;
            store.user[slot - FACTORY] = pat;
            store.magic = PRESET_MAGIC;
            int ok = blob_save(PRESET_BLOB, &store, sizeof store) >= 0;
            settings_save(&set, sizeof set);
            preset = last_user = slot;
            char *p = put_str(msg, ok ? "SAVED TO " : "COULD NOT SAVE ");
            preset_name(slot, p);
            say(msg);
        }

        /* ---- OCT+ / OCT-: the keys an octave up / down */
        if (b & (1u << BTN_OCT_UP)) { if (scale_now.octave < 3) scale_now.octave++; put_num(put_str(msg, "OCTAVE "), scale_now.octave, 1); say(msg); }
        if (b & (1u << BTN_OCT_DOWN)) { if (scale_now.octave > -3) scale_now.octave--; put_num(put_str(msg, "OCTAVE "), scale_now.octave, 1); say(msg); }

        /* ---- encoders: SELECT is ZOOM; ALGORITHM a pattern; PRESETS a sound */
        int32_t e = fm1_enc_take(ENC_SELECT);
        if (e) {
            char zb[12];
            pat.zoom = (uint8_t)step_clamp(pat.zoom, e, 0, ZOOM_MAX);
            loupe = 0;
            put_str(put_str(msg, "ZOOM "), zoom_text(zb, pat.zoom));
            say(msg);
        }
        e = fm1_enc_take(ENC_ALGORITHM);
        if (e) {
            uint8_t sh = pat.shape < SHAPES ? pat.shape : (e > 0 ? (uint8_t)(SHAPES - 1u) : 0u);
            sh = (uint8_t)((sh + SHAPES * 4 + e) % SHAPES);
            shape_make(&pat, sh);
            if (cursor >= pat.len) cursor = 0;
            put_str(put_str(msg, "PATTERN: "), shape_names[sh]);
            say(msg);
        }
        e = fm1_enc_take(ENC_PRESETS);
        if (e) {
            uint8_t arp_was = pat.arp_on;
            preset_load((uint8_t)step_clamp(preset, e, 0, FACTORY + USERS - 1));
            if (pat.arp_on != arp_was) arp_switched();
            arp_restart = 1;
            loupe = 0;
            if (cursor >= pat.len) cursor = 0;
            preset_name(preset, msg);
            say(msg);
        }
        int32_t steps[4];
        for (uint32_t k = 0; k < 4; k++) steps[k] = fm1_enc_take(ENC_KNOB1 + k);
        if (steps[0] || steps[1] || steps[2] || steps[3]) edit_page(page, steps);

        /* ---- the keys: a note a key, snapped to the scale. On GLO a key sets the KEY. REC: each key a step too */
        uint32_t keys = fm1_in.notes, kdown = keys & ~prev_keys;
        prev_keys = keys;
        for (uint32_t k = 0; k < 27u; k++) {
            if (!(kdown >> k & 1u)) continue;
            if (page == P_GLO && !glo_page2) {
                set.key = (uint8_t)((lowest_note() + (int32_t)k) % 12);
                scale_apply();
                put_str(put_str(msg, "KEY: "), pc_names[set.key]);
                say(msg);
            }
            key_step_of[k] = key_step(k);
            if (rec_on) rec_step(key_level(k));
            else if (hold_on) {
                if (ss_has(&hold_set, key_step_of[k])) ss_del(&hold_set, key_step_of[k]);
                else ss_add(&hold_set, key_step_of[k]);
            }
        }
        keys_set = (stepset_t){{0}};
        for (uint32_t k = 0; k < 27u; k++) if (keys >> k & 1u) {
            if (hold_on && !rec_on && !ss_has(&hold_set, key_step_of[k])) continue;   /* (HOLD: a key pressed again lets go) */
            ss_add(&keys_set, key_step_of[k]);
        }

        midi_poll(0);
        mutate_poll(now);
        seq_poll();
        sound_publish();
        notes_update();
        midi_arp_out();
        if (message && now - message_at > 1500u) message = 0;

        /* ---- LEDs: the keys held lit, the scale's notes glow; SEQ flashes on every click (under ZOOM) */
        for (uint32_t k = 0; k < 27u; k++) {
            int32_t n = lowest_note() + (int32_t)k, pc = n % 12;
            uint8_t held = keys >> k & 1u, kept = hold_on && ss_has(&hold_set, key_step(k)) && scale_contains((uint8_t)pc);
            fm1_led_key(KEY_LED(k), held || kept);
            fm1_led_key_glow(KEY_LED(k), scale_contains((uint8_t)pc));
        }
        static uint32_t clicks_seen, click_t, beat_seen, beat_t;
        uint32_t ct = clicks_total();
        if (ct != clicks_seen) { clicks_seen = ct; if (zoom_oct()) click_t = now; }
        click_flash = zoom_oct() && now - click_t < 60u;
        if (clk_ui_beat != beat_seen) { beat_seen = clk_ui_beat; beat_t = now; }
        fm1_led_key(BTN_OCT_UP, scale_now.octave > 0);
        fm1_led_key(BTN_OCT_DOWN, scale_now.octave < 0);
        fm1_led_key(BTN_PLAY, clk_run && now - beat_t > 90u);
        fm1_led_key(BTN_REC, rec_on && (now / 300u) % 2u == 0);
        fm1_led_key(BTN_SEL, hold_on);
        fm1_led_key(BTN_HOME, page == P_HOME);
        fm1_led_key_glow(BTN_HOME, loupe);
        fm1_led_key(BTN_SEQ, page == P_SEQ || click_flash);
        fm1_led_key_glow(BTN_SEQ, pat.mutate != 0);
        fm1_led_key(BTN_EDIT, page == P_EDIT);
        fm1_led_key(BTN_ENV, page == P_ENV);
        fm1_led_key(BTN_LFO, page == P_LFO);
        fm1_led_key_glow(BTN_LFO, pat.lfo_on && pat.lfo_depth);
        fm1_led_key(BTN_ARP, page == P_ARP);
        fm1_led_key_glow(BTN_ARP, pat.arp_on);
        fm1_led_key(BTN_FX, page == P_FX);
        fm1_led_key(BTN_GLO, page == P_GLO);
        fm1_led_key(BTN_SAVE, message && message == msg && now - message_at < 1500u && preset >= FACTORY);

        /* ---- the screen */
        if (drawn_page == 0xFF && now - boot_started < BOOT_LOGO_MS && !b && !keys) continue;
        idle_ok = 1;
        uint8_t whole = page != drawn_page;
        if (whole) {
            lcd_fill(0, 0, 240, 240, C_BG);
            ui_divider(40, C_RULE);
            ui_divider(211, C_RULE);
            drawn_page = page;
            drawn_footer = drawn_line = title_state = ~0u;
#if !BOARD_SMK37
            battery_drawn = UINT8_MAX - 1u;
#endif
        }
        char tb[40];
        const char *title = page_title(page, tb);
        uint32_t ts = 2166136261u;
        for (const char *c = title; *c; c++) ts = (ts ^ (uint8_t)*c) * 16777619u;
        ts ^= (uint32_t)page << 24 ^ (uint32_t)title_colour(page) << 8;
        if (ts != title_state) {
            lcd_fill(UI_LEFT, 10, UI_WIDTH - UI_BATTERY_WIDTH - 4u, 26, C_BG);
            ui_text(UI_LEFT, 13, UI_WIDTH - UI_BATTERY_WIDTH - 8u, &UI_LARGE, title, title_colour(page), 0);
            title_state = ts;
        }
        char nb[40];
        notes_text(nb, 3);
        uint32_t ls = (uint32_t)zoom_oct() ^ (uint32_t)page << 20 ^ (uint32_t)set.key * 7919u ^ (uint32_t)set.scale * 104729u ^
                      (uint32_t)click_flash << 28 ^ (uint32_t)loupe << 29;
        for (const char *c = nb; *c; c++) ls = (ls ^ (uint8_t)*c) * 16777619u;
        if (ls != drawn_line) { draw_note_line(page); drawn_line = ls; }
        uint32_t ps = page_state(page, now), rs = row_state(page);
        if (whole || ps != drawn_state || rs != drawn_rows) {
            draw_page(page, whole || rs != drawn_rows);
            drawn_state = ps;
            drawn_rows = rs;
        }
        uint32_t fs = (uint32_t)(uintptr_t)message ^ message_at * 31u ^ (uint32_t)page << 3 ^ (uint32_t)hold_on << 8 ^
                      (uint32_t)pat.arp_on << 9 ^ (uint32_t)rec_on << 10 ^ (uint32_t)fx_page2 << 11 ^ (uint32_t)glo_page2 << 12 ^
                      (uint32_t)loupe << 13 ^ (uint32_t)seq_page2 << 14 ^ (uint32_t)edit_page2 << 15 ^ (uint32_t)env_page2 << 16 ^
                      (uint32_t)(zoom_oct() > 4) << 17;
        if (fs != drawn_footer) {
            if (message) ui_footer(message, C_KEY); else draw_footer(page);
            drawn_footer = fs;
        }
#if !BOARD_SMK37
        uint8_t battery_level = read_battery_level(now);
        if (battery_drawn != battery_level) { draw_battery(battery_level); battery_drawn = battery_level; }
#endif
        idle_ok = 0;
    }
}
