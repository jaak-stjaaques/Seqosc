/* SPDX-License-Identifier: GPL-3.0-only */
/* SEQOSC's engine on the computer: the pattern plays at the key's pitch, ZOOM slows it by octaves, the bank rings in
 * tune, the time guard lets voices go and gives them back, every pattern and every sound is valid, REC's keys map
 * onto -8 .. +8. Built from tests/run_tests.sh:
 *   cc -DDINGHY_HOST -Ifirmware/hal -Ifirmware/src -Ifirmware/gen tests/engine_test.c -lm */
#define main host_main
#include "dinghy.c"
#undef main
#include <math.h>

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

static double buf[44100 * 4];
static int render(double secs)                  /* the left channel into buf */
{
    static int32_t out[512];
    int n = 0;
    for (long b = 0; b < (long)(secs * 44100 / 256); b++) {
        memset(out, 0, sizeof out);
        voices_block(out, 256);
        for (int i = 0; i < 512; i += 2) if (n < 44100 * 4) buf[n++] = out[i];
    }
    return n;
}

static void play(uint8_t shape, int zoom, int mix, int res, int note)
{
    factory_make(0, &pat);
    shape_make(&pat, shape);
    pat.zoom = (uint8_t)zoom; pat.mix = (uint8_t)mix; pat.res = (uint8_t)res; pat.smooth = 0;
    pat.attack = 0; pat.sustain = 100; pat.lfo_on = 0;
    set.voices = 1; set.scale = 0; set.key = 0;
    scale_apply(); scale_now.octave = 0;
    sound_publish();
    zoom_now = zoom_aim;
    memset(vc, 0, sizeof vc);
    voice_cap = VOICES_MAX;
    ev_r = ev_w = 0;
    ev_push(EV_ON, 1, scale_note_step(note), 32767);
}

static double crossing_hz(int from, int to)      /* rising zero crossings, interpolated */
{
    int z = 0;
    double first = -1, last = 0;
    for (int i = from + 1; i < to; i++)
        if (buf[i - 1] < 0 && buf[i] >= 0) {
            double at = i - 1 + (-buf[i - 1]) / (buf[i] - buf[i - 1]);
            if (first < 0) first = at;
            last = at;
            z++;
        }
    return z > 1 ? (z - 1) * 44100.0 / (last - first) : 0;
}

int main(void)
{
    /* the pattern is the wave: a SQUARE (2 steps) on C4 is a 261.6 Hz square */
    play(SH_SQUARE, 0, 0, 50, 60);
    render(1.0);
    double f = crossing_hz(4410, 44100);
    CHECK(fabs(1200 * log2(f / 261.626)) < 3, "SQUARE on C4 at AUDIO: %.2f Hz (261.63)", f);

    /* ZOOM: each octave halves how fast the steps go (the voice counts its steps) */
    for (int z = 3; z <= 9; z += 3) {
        play(SH_SAW, z, 0, 50, 60);
        uint32_t c0 = vc[0].clicks;
        render(2.0);
        double rate = (vc[0].clicks - c0) / 2.0, want = 261.626 * 16 / (1 << z);
        CHECK(fabs(rate - want) <= want * 0.02 + 1, "ZOOM 1/%d: %.1f steps a second (%.1f)", 1 << z, rate, want);
    }

    /* the bank rings in tune: a click (SPIKE, ZOOM 1/16384) on four bands at x1, RES 100 */
    int notes[] = {36, 48, 60, 72, 84, 96, 108}, tuned = 1;
    double worst = 0;
    for (int i = 0; i < 7; i++) {
        play(SH_SPIKE, 14, 100, 100, notes[i]);
        for (int b = 0; b < 4; b++) pat.band_h[b] = 3;   /* (x1) */
        render(0.5);
        double ring = crossing_hz(100, 20000), want = 440 * pow(2, (notes[i] - 69) / 12.0), c = 1200 * log2(ring / want);
        if (fabs(c) > fabs(worst)) worst = c;
        if (fabs(c) > 5) tuned = 0;
    }
    CHECK(tuned, "the bank rings in tune from C2 to C8 (worst %+.1f cents)", worst);

    /* ... and as loud as the click, at a low and a high RES */
    for (int r = 70; r <= 100; r += 30) {
        play(SH_SPIKE, 14, 100, r, 60);
        int n = render(0.3);
        double pk = 0;
        for (int i = 0; i < n; i++) if (fabs(buf[i]) > pk) pk = fabs(buf[i]);
        CHECK(pk > 15000 && pk < 120000, "RES %d: a click rings at %.0f (the click: %d)", r, pk, 8 * LVL_AMP);
    }

    /* the time guard: too long, a voice fewer; room again, the voices come back */
    play(SH_SAW, 0, 50, 50, 60);
    set.voices = VOICES_MAX; sound_publish();
    for (int k = 0; k < (int)VOICES_MAX; k++) ev_push(EV_ON, (uint8_t)(10 + k), scale_note_step(60 + 2 * k), 32767);
    render(0.1);
    for (int i = 0; i < 4; i++) { load_guard(5000u, 256u); render(0.05); }
    CHECK(voice_cap < VOICES_MAX, "a block at 5 ms of 5.8: room for %u voices of %u", voice_cap, VOICES_MAX);
    for (int i = 0; i < 2000; i++) load_guard(1000u, 256u);
    CHECK(voice_cap == VOICES_MAX, "room again: %u voices", voice_cap);

    /* every pattern and every sound is valid */
    int ok = 1;
    for (uint8_t sh = 0; sh < SHAPES; sh++) {
        patch_t p;
        factory_make(0, &p);
        shape_make(&p, sh);
        if (!patch_ok(&p)) { ok = 0; printf("     pattern %s is not valid\n", shape_names[sh]); }
    }
    for (int i = 0; i < 20; i++) { patch_t p; factory_make(0, &p); pattern_random(&p); if (!patch_ok(&p)) ok = 0; }
    for (uint8_t i = 0; i < FACTORY; i++) { patch_t p; factory_make(i, &p); if (!patch_ok(&p)) { ok = 0; printf("     sound %s is not valid\n", factory_names[i]); } }
    CHECK(ok, "the %u patterns, 20 random ones and the %u sounds are valid", (unsigned)SHAPES, (unsigned)FACTORY);

    /* REC: the lowest key -8, the middle one 0, the highest +8 */
    CHECK(key_level(0) == -8 && key_level(13) == 0 && key_level(26) == 8, "REC: F3 %d, F#4 %d, G5 %d", key_level(0),
          key_level(13), key_level(26));

    printf(fails ? "ENGINE: %d FAILED\n" : "ENGINE: all passed\n", fails);
    return fails != 0;
}
