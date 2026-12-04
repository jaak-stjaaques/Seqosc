/* SPDX-License-Identifier: GPL-3.0-only */
/* SEQOSC's effects, in PARALLEL: each hears the voices on its own, none feeds another.
 *   out = dry x DRY + echo x ECHO + hall x HALL + crush x CRUSH
 * The echo and the hall are LOOPHEADS' (12-bit, as the old samplers: fx12.h, delay.h, hall.h). The CRUSH is SEQOSC's
 * own: a copy of the voices held for a few frames and cut to a few bits (GRIT: how few), a broken digital twin. */
#include "delay.h"
#include "hall.h"

static volatile int32_t dry_q15 = 32767, crush_q15, crush_hold = 4, crush_shift = 8;

static void effects_process(int32_t *out, uint32_t frames)
{
    static int32_t held, count;
    uint8_t delay_active = delay_begin_block();
    uint8_t hall_active = hall_begin_block();
    int32_t dry = dry_q15, cr = crush_q15, hold = crush_hold, sh = crush_shift;
    for (uint32_t frame = 0; frame < frames; frame++) {
        int32_t *pair = &out[2u * frame];
        int32_t mono = (pair[0] + pair[1]) / 2;
        int32_t l = mul15(pair[0], dry), r = mul15(pair[1], dry);
        if (delay_active) {
            int32_t e = delay_render(mono) * delay_state.mix / FX12_GAIN_ONE;
            l += e; r += e;
        }
        if (hall_active) {
            int32_t hl = 0, hr = 0;
            hall_render(mono, &hl, &hr);
            l += hl * hall.mix / FX12_GAIN_ONE;
            r += hr * hall.mix / FX12_GAIN_ONE;
        }
        if (cr) {
            if (++count >= hold) { count = 0; held = clampi(mono, -32767, 32767) >> sh << sh; }
            int32_t c = mul15(held, cr);
            l += c; r += c;
        }
        pair[0] = l;
        pair[1] = r;
    }
}
