/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Phreak-o-Mat */
/* DUB DELAY (firmware/src/fx.c dly_dub; GLO > DLY 2): the delay bus alone (fx_buses), an impulse or noise in:
 *   ping       MODE PING: the first echo left only at TIME, the second right only at 2 x TIME, the third left at
 *              3 x TIME, each FDBK of the one before; MONO: both sides at TIME, 2 x TIME, ..
 *   long       2 x TIME past the line (1/2 at 120 BPM): PING plays MONO
 *   locut      LOCUT: a held level's repeats die out (the low cut), without it they keep it
 *   sat        FDBK 120 (past 100) and SAT: the loop runs away and stays (5 s after the input stopped), never past
 *              full scale; FDBK 120 alone: held by the soft limit too
 *   wow        WOW: the echo smeared in time (its peak lower, the energy about the same)
 *   throw      ECHO THROW raises the feedback as before
 * The delay with every one of them at 0 is regress.c's goldens (bit for bit as before). Run by tests/run_tests.sh. */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static int bad_dd;
static void ck(const char *what, int ok)
{
    printf("dubdelay: %-92s %s\n", what, ok ? "ok" : "FAIL");
    bad_dd += !ok;
}

#define NS (FS * 6)
static int32_t L_[NS + CTL], R_[NS + CTL];   /* (a last block past NS) */
static int32_t zin[CTL];

/* the delay bus for ns samples: dly_in from src (0: silence), the wet left / right into L_ R_ */
static void bus(const int32_t *src, uint32_t ns)
{
    int32_t in[CTL], wet[CTL], l[CTL], r[CTL];
    uint32_t b, i;
    for (b = 0; b < ns; b += CTL) {
        for (i = 0; i < CTL; i++) {
            in[i] = src ? src[b + i] : 0;
            l[i] = r[i] = 0;
        }
        fx_buses(zin, in, zin, wet, CTL);
        if (fx.dside)
            dly_side_mix(l, r, CTL);
        for (i = 0; i < CTL; i++) {
            L_[b + i] = wet[i] + l[i];
            R_[b + i] = wet[i] + r[i];
        }
    }
}
static void reset_fx(void)
{
    uint32_t i;
    memset(dly_buf, 0, sizeof dly_buf);
    fx.dly_lp = fx.dly_hp = 0; fx.dly_w = 0; fx.dly_ph = 0;
    for (i = 0; i < G_COUNT; i++) song.g[i] = GP[i].def;
    song.g[G_BPM] = 120; song.g[G_DTIME] = 0;         /* 1/4: 22050 samples */
    song.g[G_DCOLOR] = 127; song.g[G_DMIX] = 127; song.g[G_DFDBK] = 64;
    song.g[G_RTYPE] = 0;
}
static int32_t peak(const int32_t *x, uint32_t a, uint32_t b, uint32_t *at)
{
    int32_t m = 0;
    for (; a < b && a < NS; a++) {
        int32_t v = x[a] < 0 ? -x[a] : x[a];
        if (v > m) { m = v; if (at) *at = a; }
    }
    return m;
}
static double energy(const int32_t *x, uint32_t a, uint32_t b)
{
    double e = 0;
    for (; a < b; a++) e += (double)x[a] * x[a];
    return e;
}

int main(void)
{
    static int32_t src[NS + CTL];
    uint32_t dl = 22050u, i, at = 0;
    int32_t l1, r1, l2, r2, l3, r3;

    ui_power_on();
    printf("    DLY 2: MODE %s, LOCUT %d, SAT %d, WOW %d by default\n", N_DMODE[GP[G_DMODE].def], GP[G_DLOCUT].def,
           GP[G_DSAT].def, GP[G_DWOW].def);
    ck("the defaults: MONO, LOCUT SAT WOW 0 (old projects and the power-on sound as before)",
       GP[G_DMODE].def == 0 && !GP[G_DLOCUT].def && !GP[G_DSAT].def && !GP[G_DWOW].def);

    /* PING: an impulse */
    reset_fx(); song.g[G_DMODE] = 1;
    memset(src, 0, sizeof src); src[0] = 20000;
    bus(src, 4u * dl + 2000u);
    l1 = peak(L_, dl - 50, dl + 50, 0); r1 = peak(R_, dl - 50, dl + 50, 0);
    l2 = peak(L_, 2 * dl - 50, 2 * dl + 50, 0); r2 = peak(R_, 2 * dl - 50, 2 * dl + 50, 0);
    l3 = peak(L_, 3 * dl - 50, 3 * dl + 50, 0); r3 = peak(R_, 3 * dl - 50, 3 * dl + 50, 0);
    printf("    PING: echo 1 L %d R %d, echo 2 L %d R %d, echo 3 L %d R %d\n", l1, r1, l2, r2, l3, r3);
    ck("PING: echo 1 left only, echo 2 right only, echo 3 left only", l1 > 5000 && r1 < l1 / 50 && r2 > 1000 &&
       l2 < r2 / 50 && l3 > 300 && r3 < l3 / 50);
    {
        double q1 = (double)r2 / l1, q2 = (double)l3 / r2, f = 64 * 230 / 32768.0;
        printf("    each echo / the one before: %.3f %.3f (FDBK %.3f; COLR's low-pass dulls a little)\n", q1, q2, f);
        ck("  each echo FDBK of the one before (as MONO)", q1 > f * 0.8 && q1 < f * 1.1 && q2 > f * 0.8 && q2 < f * 1.1);
    }
    {   /* (Phreak) WIDE / RAND: MONO's echoes (the mid as MONO's), each echo panned: WIDE left / right by turns at 40 ..
         * 100 %, RAND each somewhere new; the pan settles between the echoes (the counter half way: as the song's grid) */
        int32_t pk[2][4][2];
        uint32_t md, e;
        int ok = 1, alt = 1, differ = 0;
        for (md = 2; md <= 3u; md++) {
            reset_fx(); song.g[G_DMODE] = (int16_t)md; fx.dly_pc = dl / 2u; fx.dly_k = 0; fx.dly_pan = fx.dly_pz = 0;
            bus(src, 5u * dl + 2000u);
            for (e = 0; e < 4u; e++) {
                pk[md - 2u][e][0] = peak(L_, (e + 1u) * dl - 50, (e + 1u) * dl + 50, 0);
                pk[md - 2u][e][1] = peak(R_, (e + 1u) * dl - 50, (e + 1u) * dl + 50, 0);
            }
            printf("    %s: echoes L/R %d/%d %d/%d %d/%d %d/%d\n", N_DMODE[md], pk[md - 2u][0][0], pk[md - 2u][0][1],
                   pk[md - 2u][1][0], pk[md - 2u][1][1], pk[md - 2u][2][0], pk[md - 2u][2][1], pk[md - 2u][3][0], pk[md - 2u][3][1]);
            ok &= fx.dside == 1u;
        }
        for (e = 0; e < 4u; e++) {
            int s0 = pk[0][e][0] > pk[0][e][1], s1 = e ? pk[0][e - 1u][0] > pk[0][e - 1u][1] : !s0;
            alt &= s0 != s1 && (pk[0][e][0] > 2 * pk[0][e][1] || pk[0][e][1] > 2 * pk[0][e][0]);
            differ += abs(pk[1][e][0] - pk[1][e][1]) > (pk[1][e][0] + pk[1][e][1]) / 10;
        }
        ck("WIDE: each echo to the other side (2 x louder there); RAND: the echoes placed off centre", ok && alt && differ >= 3);
    }
    reset_fx();
    bus(src, 2u * dl + 2000u);
    l1 = peak(L_, dl - 50, dl + 50, 0); r1 = peak(R_, dl - 50, dl + 50, 0);
    ck("MONO: echo 1 both sides alike", l1 > 5000 && l1 == r1 && !fx.dside);
    reset_fx(); song.g[G_DMODE] = 1; song.g[G_DTIME] = 6;   /* 1/2: 2 x 44100 past the line */
    bus(src, 2000u);
    ck("a TIME whose double is past the line (1/2 at 120 BPM): PING plays MONO", !fx.dside);

    /* LOCUT: a held level */
    for (i = 0; i < NS; i++) src[i] = 12000;
    reset_fx(); song.g[G_DFDBK] = 100;
    bus(src, 5u * dl);
    l1 = L_[5u * dl - 10];
    reset_fx(); song.g[G_DFDBK] = 100; song.g[G_DLOCUT] = 60;
    bus(src, 5u * dl);
    l2 = L_[5u * dl - 10] < 0 ? -L_[5u * dl - 10] : L_[5u * dl - 10];
    printf("    a held level after 5 echoes: LOCUT 0 %d, LOCUT 47 %% %d\n", l1, l2);
    ck("LOCUT: a held level's repeats die out (the first echo stays; without it they pile up)", l1 > 20000 && l2 < l1 / 2);

    /* SAT and FDBK past 100: noise 1 s, then 5 s of silence */
    {
        uint32_t s = 1;
        int32_t pk, tail;
        for (i = 0; i < NS; i++) {
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            src[i] = i < (uint32_t)FS ? (int32_t)(s >> 18) - 8192 : 0;
        }
        reset_fx(); song.g[G_DFDBK] = 120; song.g[G_DSAT] = 80; song.g[G_DMODE] = 1;
        bus(src, NS);
        pk = peak(L_, 0, NS, 0);
        tail = peak(L_, NS - FS, NS, 0);
        printf("    FDBK 120 SAT 63 %% PING: peak %d, in the last second %d (full scale %d)\n", pk, tail, 2 * 32767);
        ck("FDBK past 100 with SAT: runs away and stays, never past full scale", tail > 8000 && pk <= 2 * 32767 + 2);
        reset_fx(); song.g[G_DFDBK] = 120;
        bus(src, NS);
        pk = peak(L_, 0, NS, 0);
        tail = peak(L_, NS - FS, NS, 0);
        {
            double m = 0;
            for (i = NS - FS; i < NS; i++) m += L_[i];
            m /= FS;
            printf("    FDBK 120 alone: peak %d, last second %d, its mean %.0f\n", pk, tail, m);
            ck("  a runaway is a sound, no DC (the loop's DC blocker)", fabs(m) < tail / 20.0);
        }
        ck("FDBK 120 alone: held by the soft limit (no hard clip past full scale)", pk <= 2 * 32767 + 2 && tail > 1000);
        reset_fx(); song.g[G_DFDBK] = 100; song.g[G_DSAT] = 127;
        bus(src, NS);
        tail = peak(L_, NS - FS, NS, 0);
        ck("FDBK 100 with SAT: still dies away (below x1 for small signals)", tail < 3000);
    }

    /* WOW */
    {
        int32_t p0, pw;
        double e0, ew;
        memset(src, 0, sizeof src);
        for (i = 0; i < 2000u; i++) src[i] = (int32_t)(12000 * sin(i * 0.05));
        reset_fx(); song.g[G_DFDBK] = 90;
        bus(src, 4u * dl);
        p0 = peak(L_, 3 * dl - 3000, 3 * dl + 3000, &at); e0 = energy(L_, 3 * dl - 3000, 3 * dl + 5000);
        reset_fx(); song.g[G_DFDBK] = 90; song.g[G_DWOW] = 127; fx.dly_ph = 0x40000000u;
        bus(src, 4u * dl);
        pw = peak(L_, 3 * dl - 3000, 3 * dl + 3000, &at); ew = energy(L_, 3 * dl - 3000, 3 * dl + 5000);
        printf("    echo 3: WOW 0 peak %d, WOW 100 %% peak %d at %u (TIME x 3 = %u), energy %.2f of it\n", p0, pw, at,
               3 * dl, ew / e0);
        ck("WOW: the echo moves in time, its energy about the same", (at > 3 * dl + 40 || at + 40 < 3 * dl) &&
           ew / e0 > 0.6 && ew / e0 < 1.4);
    }

    /* ECHO THROW */
    {
        int32_t a, b;
        memset(src, 0, sizeof src); src[0] = 20000;
        reset_fx(); song.g[G_DFDBK] = 20; song.g[G_DMODE] = 1;
        bus(src, 3u * dl + 2000u); a = peak(L_, 3 * dl - 50, 3 * dl + 50, 0);
        reset_fx(); song.g[G_DFDBK] = 20; song.g[G_DMODE] = 1; pf.ew1 = 32767;
        bus(src, 3u * dl + 2000u); b = peak(L_, 3 * dl - 50, 3 * dl + 50, 0);
        pf.ew1 = 0;
        ck("ECHO THROW: more feedback while held (PING too)", b > a * 4);
    }

    printf(bad_dd ? "dubdelay tests FAILED\n" : "dubdelay tests passed\n");
    return bad_dd != 0;
}
