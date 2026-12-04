/* SPDX-License-Identifier: GPL-3.0-only */
/* SEQOSC's voices: everything here runs in the audio interrupt (or is set up for it by the main loop).
 *
 *   THE PATTERN      up to 32 steps, each a level from -8 to +8: a step sequencer. Here it is not slow: one time
 *                    round the pattern is one cycle of the wave. Play C4 and the sequencer goes round 262 times a
 *                    second; the steps ARE the waveform. Change a step and the tone changes.
 *   SMOOTH           STEPS (a level held until the next: square corners, bright) .. SLOPES (a straight line from one
 *                    step to the next: soft corners, dark).
 *   ZOOM             slows every voice down by octaves, down to a step a second: then you hear the steps themselves, a
 *                    click each, louder the bigger the jump. A key is then a tempo: an octave up goes twice as fast,
 *                    a chord is a polyrhythm (C E G: 4 against 5 against 6).
 *   THE BANK         four resonant band-passes side by side, after the steps. At audio rate they lift (or leave out)
 *                    the wave's harmonics; under ZOOM every click strikes them and they ring. With TRACK on KEY the
 *                    bands sit on the note's harmonics, so the clicks ring at the pitch of the key you hold (ZOOM or
 *                    not): a slowed chord rings its own chord.
 *
 * Every number is an integer (no FPU): pitches in 1/256 semitone (Q8, MIDI), levels in Q15, envelopes in Q24, the
 * resonators' coefficients in Q30. The control rate is a block of 16 frames. */
#include "seqosc_tables.h"

#ifndef VOICES_MAX
#define VOICES_MAX 6u                           /* (the budget: tests/run_host.sh with DINGHY_PERF=1; README) */
#endif
#define STEPS_MAX 32u
#define LVL_MAX 8
#define LVL_AMP 3600                            /* a level's height: +-8 -> +-28800 */
#define BANDS 4u
#define SUB 16u
#define Q15 32767
#define ENV_ONE (1 << 24)
#define OCT_Q8 3072

enum { TRACK_KEY, TRACK_FIXED, TRACKS };
static const char *const track_names[TRACKS] = {"KEY", "FIXED"};

enum { LT_PITCH, LT_ZOOM, LT_BANK, LT_SMOOTH, LT_LEVEL, LFO_TARGETS };
static const char *const lfo_target_names[LFO_TARGETS] = {"PITCH", "ZOOM", "BANK", "SMOOTH", "LEVEL"};
enum { LS_SINE, LS_TRIANGLE, LS_RISE, LS_FALL, LS_SQUARE, LS_RANDOM, LFO_SHAPES };
static const char *const lfo_shape_names[LFO_SHAPES] = {"SINE", "TRIANGLE", "RISE", "FALL", "SQUARE", "RANDOM"};

enum { AP_UP, AP_DOWN, AP_UPDOWN, AP_RANDOM, AP_SELF, ARP_PATTERNS };
static const char *const arp_pattern_names[ARP_PATTERNS] = {"UP", "DOWN", "UP-DOWN", "RANDOM", "SELF"};
static const uint8_t arp_div[] = {24, 12, 8, 6, 4, 3, 2};   /* ticks of 24 a quarter */
static const char *const arp_rate_names[] = {"1/4", "1/8", "1/8 T", "1/16", "1/16 T", "1/32", "1/48"};
#define ARP_RATES (sizeof arp_div)

/* ------------------------------------------------------------------------------------------- the sound patch */
typedef struct {
    int8_t lvl[STEPS_MAX];                      /* SEQ: the pattern, -8 .. +8 */
    uint8_t len, shape;                         /* SEQ: its length 2 .. 32; ALGORITHM: the shape it came from */
    uint8_t zoom, smooth;                       /* HOME: ZOOM 0 .. ZOOM_MAX octaves down, SMOOTH 0 .. 100 */
    int8_t bank;                                /* HOME: the four bands moved together, -36 .. +36 semitones */
    uint8_t glide;                              /* HOME */
    uint8_t band_h[BANDS], band_n[BANDS];       /* EDIT: the bands, KEY (a harmonic) and FIXED (a MIDI note) */
    uint8_t res, mix, track, width;             /* EDIT 2 */
    uint8_t attack, decay, sustain, release;    /* ENV */
    int8_t env_bank, env_pitch;                 /* ENV 2: -48 .. +48 semitones, falling away in the DECAY time */
    uint8_t lfo_target, lfo_rate, lfo_depth, lfo_shape;   /* LFO */
    uint8_t lfo_on, arp_on, arp_pattern, arp_rate;        /* LFO on; ARP */
    uint8_t arp_oct, gate, mutate, seq_rate;    /* ARP; SEQ's MUTATE; SEQ 2 (PLAY: the pattern as a melody) */
    uint8_t seq_range, seq_gate, echo, echo_time;         /* SEQ 2; FX */
    uint8_t hall, crush, feedback, size;        /* FX; FX 2 */
    uint8_t dry, bits, pad[2];                  /* FX 2 */
} patch_t;
static patch_t pat;
#define ZOOM_MAX 14u

/* ------------------------------------------------------------------------------------------------ helpers */
static inline int32_t sinq(uint32_t ph)         /* 2^32 a cycle -> -32767..32767 */
{
    uint32_t i = ph >> 22, f = (ph >> 6) & 0xFFFFu;
    int32_t a = sine1k[i], b = sine1k[i + 1u];
    return a + (((b - a) * (int32_t)f) >> 16);
}
static inline int32_t mul15(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 15); }
static inline int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static uint32_t rnd_next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 16; }

static uint32_t exp2_q16(uint32_t q8)           /* 2^(q8 / 3072) in Q16, q8 >= 0 (whole octaves shift) */
{
    uint32_t oct = q8 / 3072u, r = q8 - oct * 3072u, i = r >> 2, f = r & 3u;
    uint32_t a = exp2_q30[i], ratio = a + (((exp2_q30[i + 1u] - a) * f) >> 2);
    return oct < 15u ? (ratio >> 14) << oct : 0xFFFFFFFFu;
}

/* a pitch (Q8, MIDI; far below 0 too: ZOOM) -> the phase step a frame of one cycle */
static uint32_t cycle_inc(int32_t p)
{
    p = clampi(p, -190 * 256, 135 * 256);
    uint32_t q = (uint32_t)(p + 16 * OCT_Q8), oct = q / 3072u, r = q - oct * 3072u, i = r >> 2, f = r & 3u;
    uint32_t a = exp2_q30[i], ratio = a + (((exp2_q30[i + 1u] - a) * f) >> 2);
    uint32_t base = (uint32_t)(((uint64_t)INC_NOTE0 * ratio) >> 30);   /* 796254 .. 1592508: MIDI 0 .. 12 */
    return oct >= 16u ? base << (oct - 16u) : base >> (16u - oct);
}

static uint32_t svf_g(int32_t p)                /* the resonators' tan(pi f / fs), Q30, at a pitch Q8 */
{
    p = clampi(p, 0, 134 * 256);
    uint32_t i = (uint32_t)p >> 6, f = (uint32_t)p & 63u;
    uint32_t a = svf_g_q30[i];
    return a + (uint32_t)(((uint64_t)(svf_g_q30[i + 1u] - a) * f) >> 6);
}

/* ------------------------------------------------------------------------------------------------ a voice */
enum { ST_OFF, ST_ATTACK, ST_DECAY, ST_RELEASE };
typedef struct {
    uint32_t ph;                                /* the pattern's phase: 2^32 = once round */
    int32_t pitch, target;                      /* Q8 MIDI: where it is (GLIDE), where it goes */
    int32_t step;                               /* its note: a step of the scale */
    int32_t env, env_prev, tr;                  /* Q24: the envelope; tr: the DECAY's fall alone (ENV 2) */
    int32_t vel;                                /* Q15 */
    int32_t gate;                               /* frames until an ARP note lets go (0: held) */
    int32_t hp_x, hp_y, ck_x, ck_y;             /* the DC blocker; the clicks' high-pass */
    int32_t ic1[BANDS], ic2[BANDS];             /* the resonators */
    uint32_t age, clicks;                       /* clicks: steps passed (the screen, the LED) */
    uint8_t stage, id, idx, fast;               /* fast: let go in ~20 ms (the time guard) */
    int32_t level_now;                          /* (for the screen) Q15 */
} voice_t;
static voice_t vc[VOICES_MAX];

/* ---- what the main loop publishes (one writer: the main loop) */
enum { EV_ON, EV_OFF, EV_ALL_OFF };
typedef struct { uint8_t type, id; int16_t step; int16_t vel; } note_ev_t;
#define EV_N 32u
static note_ev_t ev_q[EV_N];
static volatile uint32_t ev_w, ev_r;            /* written by the main loop / by the ISR */

#define ARP_MAX 16u
static int16_t arp_list[ARP_MAX];               /* the steps the arp plays, low to high */
static volatile uint32_t arp_n, arp_restart, arp_on_now;
static volatile uint32_t arp_tick_frames = 5512;
static volatile uint32_t voices_now = VOICES_MAX, retune_seq;
/* the time guard (the ISR's own): how many voices the audio interrupt's time allows now, and how much of it the last
 * blocks took (the screen: GLO 2). If a block takes more than 85 % of its time (or 3/4 three blocks running), the
 * oldest voice is let go, fast; the voices come back one by one once there is room again. */
static volatile uint32_t voice_cap = VOICES_MAX, load_pct;
static uint32_t voices_allowed(void) { uint32_t n = voices_now < voice_cap ? voices_now : voice_cap; return n ? n : 1u; }
static volatile int32_t zoom_aim;               /* Q8 semitones down (ZOOM x 3072) */
static volatile int32_t atk_step = ENV_ONE / 8, dec_fall = 16000000, rel_fall = 16000000, sus_lvl = ENV_ONE / 2;
static volatile int32_t dry_q15_v = 23170, bank_q15_v = 32767;
static volatile int32_t smooth_q15, glide_k = 32767, k_q16 = 4096, mix_q15 = 16384, pan_a = 23170, pan_b = 23170;
static volatile int32_t bank_q8, env_bank_q8, env_pitch_q8, bend_now;
static volatile uint32_t lfo_inc, lfo_on_now;

/* the ISR's, for the screen and the main loop */
static volatile int32_t zoom_now;               /* Q8 */
static volatile uint32_t arp_hits;
#define MIDI_OUT_N 16u
static volatile uint8_t mo_note[MIDI_OUT_N];
static volatile uint32_t mo_w;
static volatile uint32_t lfo_ph;
#define SCOPE_N 256u
static int16_t scope[SCOPE_N];                  /* the last block out (mono), for HOME */
static volatile uint32_t scope_seq;

/* ------------------------------------------------------------------------------------------- the voices */
static uint32_t age_now;
static int32_t last_pitch = 60 * 256;

static void voice_start(voice_t *v, uint8_t id, int32_t step, int32_t vel)
{
    v->id = id;
    v->step = step;
    v->target = scale_step_pitch(step + scale_now.octave * (int32_t)scale_now.size);
    v->pitch = glide_k < 32767 ? last_pitch : v->target;
    last_pitch = v->target;
    v->vel = vel;
    v->gate = 0;
    v->age = ++age_now;
    v->ph = 0;                                  /* from the first step: under ZOOM a note starts on its downbeat */
    v->tr = ENV_ONE;
    v->fast = 0;
    v->stage = ST_ATTACK;                       /* from where it is: a voice still sounding is never cut */
}

static voice_t *voice_pick(void)                /* a free one; or the oldest let go; or the oldest */
{
    uint32_t n = voices_allowed();
    voice_t *best = &vc[0];
    for (uint32_t i = 0; i < n; i++) if (vc[i].stage == ST_OFF) return &vc[i];
    uint32_t oldest = ~0u;
    for (uint32_t i = 0; i < n; i++) if (vc[i].stage == ST_RELEASE && vc[i].age < oldest) { oldest = vc[i].age; best = &vc[i]; }
    if (oldest != ~0u) return best;
    for (uint32_t i = 0; i < n; i++) if (vc[i].age < oldest) { oldest = vc[i].age; best = &vc[i]; }
    return best;
}

static uint32_t retune_seen;
static void events_take(void)
{
    while (ev_r != ev_w) {
        note_ev_t e = ev_q[ev_r % EV_N];
        ev_r++;
        if (e.type == EV_ALL_OFF) {
            for (uint32_t i = 0; i < VOICES_MAX; i++) if (vc[i].stage != ST_OFF) vc[i].stage = ST_RELEASE;
        } else if (e.type == EV_OFF) {
            for (uint32_t i = 0; i < VOICES_MAX; i++)
                if (vc[i].id == e.id && (vc[i].stage == ST_ATTACK || vc[i].stage == ST_DECAY)) vc[i].stage = ST_RELEASE;
        } else {
            voice_t *v = voices_allowed() <= 1u ? &vc[0] : voice_pick();
            uint8_t legato = voices_now <= 1u && v->stage != ST_OFF && v->stage != ST_RELEASE;
            if (legato) {                       /* mono, a key still down: slide there, no new attack */
                v->id = e.id; v->step = e.step;
                v->target = scale_step_pitch(e.step + scale_now.octave * (int32_t)scale_now.size);
                last_pitch = v->target;
            } else voice_start(v, e.id, e.step, e.vel);
        }
    }
    for (uint32_t i = voices_allowed(); i < VOICES_MAX; i++) if (vc[i].stage != ST_OFF) { vc[i].stage = ST_RELEASE; vc[i].fast = 1; }
    if (retune_seq != retune_seen) {            /* the key or the scale changed: every voice to its note again */
        retune_seen = retune_seq;
        for (uint32_t i = 0; i < VOICES_MAX; i++)
            if (vc[i].stage != ST_OFF) vc[i].target = scale_step_pitch(vc[i].step + scale_now.octave * (int32_t)scale_now.size);
    }
}

/* ------------------------------------------------------------------------------------------------- the arp */
static uint32_t arp_acc, arp_pos, arp_rnd = 0x2545F491u, arp_rr;
static uint8_t arp_first;

static int arp_choose(int32_t *step)            /* the next note of the pattern (0: a rest) */
{
    uint32_t n = arp_n, oc = pat.arp_oct ? pat.arp_oct : 1u;
    if (!n) return 0;
    if (n > ARP_MAX) n = ARP_MAX;
    uint32_t m = n * oc, k;
    switch (pat.arp_pattern) {
    case AP_DOWN: k = m - 1u - arp_pos % m; break;
    case AP_UPDOWN: { uint32_t len = m > 1u ? 2u * m - 2u : 1u, j = arp_pos % len; k = j < m ? j : len - j; break; }
    case AP_RANDOM: k = rnd_next(&arp_rnd) % m; break;
    case AP_SELF: {                             /* the pattern itself picks: its level the note, a 0 a rest */
        uint32_t len = pat.len >= 2u && pat.len <= STEPS_MAX ? pat.len : 2u;
        int32_t l = pat.lvl[arp_pos % len];
        if (!l) return 0;
        k = (uint32_t)(l + LVL_MAX) * m / (2u * LVL_MAX + 1u);
        break;
    }
    default: k = arp_pos % m; break;
    }
    *step = arp_list[k % n] + (int32_t)(k / n) * (scale_now.size ? scale_now.size : 7);
    return 1;
}

static void arp_hit(uint32_t gate_frames)
{
    int32_t step;
    int ok = arp_choose(&step);
    arp_pos++;
    if (!ok) return;
    voice_t *v = &vc[arp_rr++ % voices_allowed()];
    voice_start(v, 0xFF, step, Q15);
    v->gate = (int32_t)gate_frames;
    arp_hits++;
    uint32_t w = mo_w;                          /* (MIDI out: the main loop sends it) */
    mo_note[w % MIDI_OUT_N] = (uint8_t)((v->target + 128) >> 8);
    mo_w = w + 1u;
}

static void arp_block(uint32_t n)
{
    if (arp_restart) { arp_restart = 0; arp_acc = 0; arp_pos = 0; arp_first = 1; }
    if (!arp_on_now || !arp_n) return;
    uint32_t base = arp_tick_frames;
    if (arp_first) { arp_first = 0; arp_hit(base * pat.gate / 100u + 64u); return; }
    arp_acc += n;
    if (arp_acc < base) return;
    arp_acc -= base;
    arp_hit(base * pat.gate / 100u + 64u);
}

/* ------------------------------------------------------------------------------------------------- the LFO */
static uint32_t lfo_held_rnd = 0x51A3u;
static int32_t lfo_held;
static int32_t lfo_value(void)                  /* -32767 .. 32767, by SHAPE */
{
    uint32_t ph = lfo_ph;
    switch (pat.lfo_shape) {
    case LS_TRIANGLE: { int32_t t = (int32_t)(ph >> 16); return t < 32768 ? t * 2 - 32767 : (65535 - t) * 2 - 32767; }
    case LS_RISE: return (int32_t)(ph >> 16) - 32768;
    case LS_FALL: return 32767 - (int32_t)(ph >> 16);
    case LS_SQUARE: return ph < 0x80000000u ? 32767 : -32767;
    case LS_RANDOM: return lfo_held;
    default: return sinq(ph);
    }
}

/* -------------------------------------------------------------------------------------------- the render */
static inline int32_t blep_after(uint32_t frac, uint32_t inv)   /* just after a jump: -(1 - x)^2 / 2, Q15 */
{
    int32_t x = (int32_t)(((uint64_t)frac * inv) >> 16), y = 32768 - x;
    return -((y * y) >> 16);
}

static int32_t lvs[STEPS_MAX + 1u];             /* the pattern as heights, the first step again at the end */

static void voice_render(voice_t *v, int32_t *outl, int32_t *outr, uint32_t n, int32_t lfo_v, int32_t depth)
{
    /* ---- the envelope, a block at a time (drawn as a line across it) */
    v->env_prev = v->env;
    if (v->gate) {
        v->gate -= (int32_t)n;
        if (v->gate <= 0) { v->gate = 0; if (v->stage == ST_ATTACK || v->stage == ST_DECAY) v->stage = ST_RELEASE; }
    }
    switch (v->stage) {
    case ST_ATTACK:
        v->env += atk_step;
        if (v->env >= ENV_ONE) { v->env = ENV_ONE; v->stage = ST_DECAY; }
        break;
    case ST_DECAY: { int32_t s = sus_lvl; v->env = s + (int32_t)(((int64_t)(v->env - s) * dec_fall) >> 24); break; }
    case ST_RELEASE:
        v->env = (int32_t)(((uint64_t)(uint32_t)v->env * (uint32_t)(v->fast ? 11744051 : rel_fall)) >> 24);
        if (v->env < 400) { v->env = 0; v->stage = ST_OFF; }
        break;
    default: v->env = 0; break;
    }
    v->tr = (int32_t)(((int64_t)v->tr * dec_fall) >> 24);
    if (!v->env && !v->env_prev) { v->level_now = 0; return; }
    v->level_now = v->env >> 9;

    /* ---- the pitch: GLIDE, the bend, ENV 2, the LFO; then ZOOM makes it the pattern's speed */
    v->pitch += mul15(v->target - v->pitch, glide_k);
    if (v->pitch != v->target && (v->target - v->pitch < 3 && v->pitch - v->target < 3)) v->pitch = v->target;
    int32_t tr = v->tr >> 9;                    /* Q15 */
    int32_t pitch = v->pitch + bend_now + mul15(env_pitch_q8, tr);
    int32_t lfo_amt = mul15(lfo_v, depth);      /* Q15, +-depth */
    if (pat.lfo_target == LT_PITCH) pitch += mul15(lfo_amt, 12 * 256);
    int32_t cyc = pitch - zoom_now;
    if (pat.lfo_target == LT_ZOOM) cyc += mul15(lfo_amt, 8 * OCT_Q8);   /* (+-8 octaves: from a tone to clicks) */
    uint32_t inc = cycle_inc(cyc);

    uint32_t len = pat.len >= 2u && pat.len <= STEPS_MAX ? pat.len : 2u;
    uint32_t dt = (inc >> 8) * len;             /* steps a frame, Q24 */
    /* the clicks: a second high-pass on the steps (the first takes the DC away). At audio rate it does nothing; the
     * slower the steps go, the higher it sits (up to ~800 Hz), so a held step is heard as a short click, not a thump */
    int32_t w = dt ? (int32_t)(17050000u / dt) : 7470;
    w = clampi(w, 140, 7470);
    int32_t ck_a = 65536 - w;
    /* how slow it is: 0 a tone (a cycle 30 times a second or more) .. 1 clicks (4 or fewer): the bank's gain follows */
    int32_t slow = inc >= 2921700u ? 0 : inc <= 389600u ? 32767 : (int32_t)((2921700u - inc) / 78u * 32767u / 32467u);

    int32_t sm = smooth_q15;
    if (pat.lfo_target == LT_SMOOTH) sm = clampi(sm + lfo_amt, 0, 32767);
    int32_t hold = 32767 - sm;
    uint32_t inv = dt >= 64u ? (1u << 31) / dt : 0u, blep = dt < (1u << 23) && hold > 300;

    /* ---- the bank: four resonant band-passes (a TPT state-variable filter each, Andrew Simper's), set once a block */
    int32_t mx = mix_q15, k = k_q16;
    /* the bank's gain (Q16). A tone: the band-pass at unity (k v1), each harmonic as loud as it was. Clicks: v1 itself,
     * whose ring after a step is about as high as the step, at any pitch and any RES (a higher RES only rings longer) */
    int32_t gb = k + (int32_t)(((int64_t)(40000 - k) * slow) >> 15);   /* (clicks: 0.6 v1) */
    /* the dry steps; their clicks, short as they are, a little louder the slower they come */
    int32_t dry_w = mul15(dry_q15_v, 32767 + slow + (slow >> 1));

    /* ---- the level: the envelope, a straight line across the block; the LFO's LEVEL */
    int32_t amp = v->vel;
    if (pat.lfo_target == LT_LEVEL) amp = mul15(amp, 32767 - ((lfo_amt + depth) >> 1));
    int32_t e0 = v->env_prev >> 9, de0 = ((v->env >> 9) - e0) / (int32_t)n;
    int32_t e = mul15(amp, e0), de = mul15(amp, de0);

    /* ---- 1: the steps (and their clicks) */
    static int32_t xin[SUB], ckb[SUB], acc[2][SUB];
    uint32_t ph = v->ph;
    const int32_t *lv = lvs;
    int32_t hx = v->hp_x, hy = v->hp_y, cx = v->ck_x, cy = v->ck_y;
    for (uint32_t f = 0; f < n; f++) {
        ph += inc;
        uint32_t pos = (ph >> 8) * len, idx = pos >> 24, frac = pos & 0xFFFFFFu;
        int32_t cur = lv[idx], nxt = lv[idx + 1u], s = cur;
        if (sm) s += (int32_t)(((int64_t)(nxt - cur) * (int32_t)(frac >> 9)) * sm >> 30);
        if (idx != v->idx) { v->idx = (uint8_t)idx; v->clicks++; }
        if (blep) {                             /* polyBLEP: the steps' corners without the aliases they would fold back */
            if (frac < dt) {
                int32_t prv = lv[idx ? idx - 1u : len - 1u];
                s += mul15(mul15(cur - prv, blep_after(frac, inv)), hold);
            } else if (frac > (1u << 24) - dt) {
                int32_t r = -blep_after((1u << 24) - frac, inv);
                s += mul15(mul15(nxt - cur, r), hold);
            }
        }
        hy = (int32_t)(((int64_t)(hy + s - hx) * 65396) >> 16);   /* (15 Hz: no DC) */
        hx = s;
        cy = (int32_t)(((int64_t)(cy + hy - cx) * ck_a) >> 16);
        cx = hy;
        xin[f] = hy;
        ckb[f] = cy;
    }
    v->hp_x = hx; v->hp_y = hy; v->ck_x = cx; v->ck_y = cy;
    v->ph = ph;

    /* ---- 2: the bank, four resonant band-passes (a TPT state-variable filter each, Andrew Simper's), band by band */
    int32_t ga = 0, gc = 0;
    if (mx) {
        int32_t shift = bank_q8 + mul15(env_bank_q8, tr);
        if (pat.lfo_target == LT_BANK) shift += mul15(lfo_amt, 36 * 256);
        for (uint32_t f = 0; f < n; f++) acc[0][f] = acc[1][f] = 0;
        for (uint32_t b = 0; b < BANDS; b++) {
            int32_t bp = pat.track == TRACK_KEY ? pitch + harm_q8[pat.band_h[b] % HARMS] : pat.band_n[b] * 256;
            uint32_t g = svf_g(bp + shift), g16 = g >> 14;
            uint32_t x = 65536u + (uint32_t)(((uint64_t)g16 * g16) >> 16) + (uint32_t)(((uint64_t)g16 * (uint32_t)k) >> 16);
            uint32_t r = 0xFFFFFFFFu / x;       /* 1 / (1 + g (g + k)), Q16 */
            int32_t a1 = (int32_t)(r << 14), a2 = (int32_t)(((uint64_t)g * r) >> 16), g29 = (int32_t)(g >> 1);
            int32_t i1 = v->ic1[b], i2 = v->ic2[b], *ac = acc[b & 1u];
            for (uint32_t f = 0; f < n; f++) {
                int32_t v3 = xin[f] - i2;
                int32_t v1 = (int32_t)(((int64_t)a1 * i1 + (int64_t)a2 * v3) >> 30);
                int32_t v2 = i2 + (int32_t)(((int64_t)g29 * v1) >> 29);
                i1 = 2 * v1 - i1;
                i2 = 2 * v2 - i2;
                ac[f] += v1;
            }
            v->ic1[b] = i1;
            v->ic2[b] = i2;
        }
        /* bands 1, 3 one side, 2, 4 the other (WIDTH); the gain and the MIX in the same factor, Q16 */
        int32_t bw = bank_q15_v;
        ga = (int32_t)(((int64_t)mul15(pan_a, bw) * gb) >> 15);
        gc = (int32_t)(((int64_t)mul15(pan_b, bw) * gb) >> 15);
    }

    /* ---- 3: the mix, the level */
    for (uint32_t f = 0; f < n; f++) {
        int32_t d = mul15(ckb[f], dry_w), l = d, r = d;
        if (mx) {
            int32_t A = acc[0][f], B = acc[1][f];
            l += (int32_t)(((int64_t)A * ga + (int64_t)B * gc) >> 16);   /* (no clamp needed: the ceiling at the end */
            r += (int32_t)(((int64_t)A * gc + (int64_t)B * ga) >> 16);   /*  takes whatever a resonance builds up) */
        }
        outl[f] += mul15(l, e);
        outr[f] += mul15(r, e);
        e += de;
    }
}

/* -------------------------------------------------------------------------------------------- the block */
static void voices_block(int32_t *out, uint32_t frames)
{
    static int32_t ol[SUB], orr[SUB];
    events_take();
    for (uint32_t b = 0; b < frames; b += SUB) {
        uint32_t n = frames - b < SUB ? frames - b : SUB;
        arp_block(n);
        /* ZOOM glides: an octave in ~90 ms, so a turn of the knob is a swoop, never a jump */
        int32_t za = zoom_aim, zn = zoom_now, dz = za - zn;
        zoom_now = zn + clampi(dz, -560, 560);
        uint32_t prev = lfo_ph;
        lfo_ph += lfo_inc * n;
        if (lfo_ph < prev) lfo_held = (int32_t)(rnd_next(&lfo_held_rnd) & 0xFFFFu) - 32768;
        int32_t depth = lfo_on_now ? pat.lfo_depth * 327 : 0, lv = lfo_value();
        uint32_t len = pat.len >= 2u && pat.len <= STEPS_MAX ? pat.len : 2u;
        for (uint32_t i = 0; i < len; i++) lvs[i] = pat.lvl[i] * LVL_AMP;
        lvs[len] = lvs[0];
        for (uint32_t i = 0; i < n; i++) ol[i] = orr[i] = 0;
        for (uint32_t k = 0; k < VOICES_MAX; k++) voice_render(&vc[k], ol, orr, n, lv, depth);
        for (uint32_t i = 0; i < n; i++) { out[2u * (b + i)] += ol[i]; out[2u * (b + i) + 1u] += orr[i]; }
    }
}

static void load_guard(uint32_t us, uint32_t frames)
{
    static uint32_t cool, shown, over;
    uint32_t budget = frames * 22676u / 1000u, pct = us * 100u / (budget ? budget : 1u);
    shown = pct > shown ? pct : shown - (shown - pct) / 16u;
    load_pct = shown;
    uint32_t sounding = 0;
    for (uint32_t i = 0; i < VOICES_MAX; i++) if (vc[i].stage != ST_OFF && !vc[i].fast) sounding++;
    over = pct > 75u ? over + 1u : 0u;
    if (pct > 85u || over >= 3u) {              /* over (once near the end, or 3 blocks running): a voice fewer */
        voice_cap = sounding > 2u ? sounding - 1u : 2u;
        cool = over = 0;
    } else if (pct < 55u && voice_cap < VOICES_MAX) {
        cool += frames;
        if (cool > 2u * 44100u) { voice_cap++; cool = 0; }
    } else cool = 0;
}

static void voices_init(void)
{
    for (uint32_t k = 0; k < VOICES_MAX; k++) vc[k].ph = 0;
}
