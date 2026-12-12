/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Phreak-o-Mat */
/* REVERB 2 (Phreak; firmware/src/fx.c rev_pre, rev_hall; GLO > REVERB's LEVEL, REVERB 2): the reverb bus alone
 * (fx_buses), HALL, a burst of noise into its send:
 *   level    LEVEL 127: about twice the tail of 64 (the default: as before, regress.c's goldens)
 *   pre      PRE 127: the tail starts ~90 ms later than PRE 0
 *   mod      MOD changes the tail (0, 64, 127 differ), its level about the same
 *   freeze   FREEZE ON after the burst: 10 s later the tail still holds (OFF: long gone); a new burst while frozen
 *            does not get in
 * Run by tests/run_tests.sh. */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static int bad_r;
static void ck(const char *what, int ok)
{
    printf("reverb2: %-92s %s\n", what, ok ? "ok" : "FAIL");
    bad_r += !ok;
}
#define RN (FS * 12)
static int32_t L_[RN + CTL];
static int32_t zin[CTL];
static uint32_t pos;
/* ns samples of the reverb bus: a noise burst from `at` for `len` samples into the send */
static void bus(uint32_t ns, uint32_t at, uint32_t len)
{
    int32_t in[CTL], wet[CTL];
    uint32_t b, i;
    static uint32_t s = 1;
    for (b = 0; b < ns; b += CTL) {
        for (i = 0; i < CTL; i++) {
            uint32_t t = pos + b + i;
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            in[i] = t >= at && t < at + len ? (int32_t)(s >> 16) - 32768 : 0;
            in[i] *= 8;
        }
        fx_buses(zin, zin, in, wet, CTL);
        for (i = 0; i < CTL; i++)
            if (pos + b + i < RN) L_[pos + b + i] = wet[i] + (hl.side ? rev_side[i] : 0);
    }
    pos += ns;
}
static double rms(uint32_t a, uint32_t e)
{
    double x = 0;
    uint32_t i;
    for (i = a; i < e; i++) x += (double)L_[i] * L_[i];
    return sqrt(x / (e - a));
}
static void fresh(void)
{
    uint32_t i;
    for (i = 0; i < G_COUNT; i++) song.g[i] = GP[i].def;
    song.g[G_RTYPE] = 2; song.g[G_DMIX] = 0; song.g[G_BPM] = 120;
    rev_clear(); fx.rtype = 2;
    memset(rpre_buf, 0, sizeof rpre_buf);
    memset(L_, 0, sizeof L_);
    pos = 0;
    bus(FS / 10, 1u << 30, 0);                          /* (settle) */
    pos = 0;
}
#define MS(x) ((uint32_t)((x) * FS / 1000))

int main(void)
{
    double a, b, c;
    uint32_t i, on0 = 0, on1 = 0;
    ui_power_on();

    fresh(); bus(MS(1500), MS(10), MS(50)); a = rms(MS(300), MS(800));
    fresh(); song.g[G_RLVL] = 127; bus(MS(1500), MS(10), MS(50)); b = rms(MS(300), MS(800));
    printf("    the tail 0.3-0.8 s: LEVEL 64 %.0f, LEVEL 127 %.0f (x%.2f)\n", a, b, b / a);
    ck("LEVEL 127: about twice the tail of 64", b / a > 1.8 && b / a < 2.2);
    fresh(); song.g[G_RLVL] = 0; bus(MS(500), MS(10), MS(50));
    ck("LEVEL 0: no reverb", rms(0, MS(500)) < 1.0);

    fresh(); bus(MS(400), MS(10), MS(20));
    for (i = 0; i < MS(400); i++) if (abs(L_[i]) > 200) { on0 = i; break; }
    fresh(); song.g[G_RPRE] = 127; bus(MS(400), MS(10), MS(20));
    for (i = 0; i < MS(400); i++) if (abs(L_[i]) > 200) { on1 = i; break; }
    printf("    the tail starts: PRE 0 at %.1f ms, PRE 127 at %.1f ms\n", on0 * 1000.0 / FS, on1 * 1000.0 / FS);
    ck("PRE 127: the tail ~90 ms later", on1 > on0 + MS(80) && on1 < on0 + MS(100));

    {
        static int32_t m0[RN + CTL];
        double d = 0, e0, e2;
        fresh(); song.g[G_RMOD] = 0; bus(MS(1500), MS(10), MS(50)); memcpy(m0, L_, sizeof m0); e0 = rms(MS(300), MS(1200));
        fresh(); song.g[G_RMOD] = 127; bus(MS(1500), MS(10), MS(50)); e2 = rms(MS(300), MS(1200));
        for (i = MS(300); i < MS(1200); i++) d += (double)(L_[i] - m0[i]) * (L_[i] - m0[i]);
        printf("    MOD 0 against 127: the tails differ by %.2f of their level; levels %.0f %.0f\n", sqrt(d / MS(900)) / e0, e0, e2);
        ck("MOD: a different drift, about the same level", sqrt(d / MS(900)) / e0 > 0.2 && e2 / e0 > 0.7 && e2 / e0 < 1.4);
    }

    fresh(); bus(MS(300), MS(10), MS(100)); bus(MS(9700), 1u << 30, 0); a = rms(MS(9500), MS(10000));
    fresh(); bus(MS(300), MS(10), MS(100)); song.g[G_RFRZ] = 1; bus(MS(9700), 1u << 30, 0); b = rms(MS(9500), MS(10000));
    c = rms(MS(250), MS(300));
    printf("    10 s on: FREEZE OFF %.1f, FREEZE ON %.0f (at the freeze %.0f)\n", a, b, c);
    ck("FREEZE: the tail holds (OFF: gone)", a < 5.0 && b > c * 0.3);
    bus(MS(500), pos + MS(10), MS(200));
    ck("  a burst while frozen does not get in", rms(pos - MS(400), pos) < b * 2.0);

    {   /* (Phreak) SHIMMER: a 330 Hz tone's tail has its octave (660 Hz) far stronger than PLATE's; FREEZE holds PLATE */
        double e[2][2];
        uint32_t m, t;
        for (m = 0; m < 2u; m++) {
            static int32_t in[CTL], o[CTL];
            double c1 = 0, s1 = 0, c2 = 0, s2 = 0;
            fresh(); song.g[G_RTYPE] = (int16_t)(m ? 3 : 1); fx.rtype = (uint8_t)song.g[G_RTYPE]; song.g[G_RMOD] = 127;
            for (t = 0; t < FS * 2u; t += CTL) {
                for (i = 0; i < CTL; i++)
                    in[i] = t + i < FS / 4u ? (int32_t)(sin(2 * M_PI * 330.0 * (t + i) / FS) * 60000) : 0, o[i] = 0;
                fx_buses(zin, zin, in, o, CTL);
                for (i = 0; i < CTL; i++)
                    if (t + i > FS / 2u && t + i < FS * 3u / 2u) {
                        double ph = 2 * M_PI * (t + i) / FS;
                        c1 += o[i] * cos(330 * ph), s1 += o[i] * sin(330 * ph);
                        c2 += o[i] * cos(660 * ph), s2 += o[i] * sin(660 * ph);
                    }
            }
            e[m][0] = sqrt(c1 * c1 + s1 * s1), e[m][1] = sqrt(c2 * c2 + s2 * s2);
        }
        printf("    the tail 0.5-1.5 s, 660 Hz / 330 Hz: PLATE %.2f, SHIMMER %.2f\n", e[0][1] / e[0][0], e[1][1] / e[1][0]);
        ck("SHIMMER: an octave up in the tail (PLATE: barely)", e[1][1] / e[1][0] > 4.0 * (e[0][1] / e[0][0] + 0.01));
    }
    fresh(); song.g[G_RTYPE] = 1; fx.rtype = 1; bus(MS(300), MS(10), MS(100)); song.g[G_RFRZ] = 1; bus(MS(9700), 1u << 30, 0);
    ck("PLATE FREEZE: the tail holds 10 s on", rms(MS(9500), MS(10000)) > rms(MS(250), MS(300)) * 0.3);
    song.g[G_RFRZ] = 0;
    printf(bad_r ? "reverb2 tests FAILED\n" : "reverb2 tests passed\n");
    return bad_r != 0;
}
