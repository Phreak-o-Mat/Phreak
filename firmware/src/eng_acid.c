/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Phreak-o-Mat */
/* ACID (Phreak 2): a bass line synth of one voice: one oscillator into a four-stage diode ladder low-pass, one decaying
 * envelope on its cutoff, and an accent. Written from the circuit's equations, no samples, no third-party code.
 *
 *   WAVE       SAW or SQR (two saws half a cycle apart), polyBLEP, at twice the sample rate
 *   CUTOFF     100 Hz .. 4 kHz with the envelope at rest
 *   RESO       the ladder's feedback (a high-pass of 120 Hz in it: the bass stays), up to just under its own whistle
 *   ENV        how far the envelope opens the filter (0 .. 4.2 octaves)
 *   DECAY      the envelope's time constant, 40 ms .. 2 s; an accented note's is 120 ms at most
 *   ACC        what an accent does: the filter opens further, more slowly the higher RESO is (accents in a row add up),
 *              and the note is louder. An accent: a step's ACC, or a velocity over 100
 *   DRIVE      the level into the ladder (its input saturates: tanh), 1.2x .. 8x. No distortion of its own: DIST is the FX's
 *   SUB        a square an octave below, into the same filter
 *
 * One voice whatever VOICE says (POLY and UNISON play as LEGATO): a step with SLIDE glides into the next one, which
 * starts no envelope. The amplitude: the track's ENV.
 *
 * The ladder: neighbouring stages load each other. Per stage, with w the cutoff:
 *   y1' = w (u + y2 - y1),  y2' = w/2 (y1 + y3 - 2 y2),  y3' = w/2 (y2 + y4 - 2 y3),  y4' = w/2 (y3 - 2 y4)
 * One trapezoidal step (g, h = g / 2: the prewarped cutoff) is a tridiagonal system: eliminated once a block (the m, b, c
 * below), solved twice a sample. u = tanh(x - k y4), y4 high-passed and one step late.
 * Signals Q24, coefficients Q16 (dsp.c mulq16: two 32-bit multiplies). No 64-bit multiply in here: among 16-bit loads (the
 * tanh table's) this CPU gets them wrong now and then (bsp/docs/CPU.md). The state is the part's (engine memory). */

typedef struct {
    int32_t z[4];                /* the ladder's */
    int32_t hp, fb;              /* the feedback's high-pass, its output (one step late) */
    int32_t hpo;                 /* the output's (28 Hz) */
    int32_t meg, acv;            /* the envelope, the accent's slow one (Q24) */
    int32_t acc;                 /* the note's accent, 0 .. 256 */
    int32_t amp;                 /* the accent's gain at the last block's end, Q12 (0: none yet) */
    uint32_t sub;                /* SUB's phase */
} acid_part_t;
#define ACID_ENV1 (1 << 24)
#define ACID_OCT 4096            /* the cutoff's unit: 1/4096 octave above 30 Hz */

static const int32_t ACID_H[72] = {   /* tan(pi f / 88200) x 0.705 in Q31, f = 30 Hz x 2^(i / 8), 14 kHz at most */
    1617788, 1764211, 1923886, 2098012, 2287899, 2494972, 2720787, 2967039,
    3235580, 3528426, 3847778, 4196033, 4575809, 4989957, 5441591, 5934102,
    6471190, 7056891, 7695605, 8392130, 9151701, 9980023, 10883322, 11868386,
    12942617, 14114089, 15391607, 16784776, 18304070, 19960914, 21767770, 23738231,
    25887125, 28230631, 30786396, 33573679, 36613492, 39928769, 43544541, 47488136,
    51789392, 56480900, 61598264, 67180395, 73269836, 79913122, 87161185, 95069807,
    103700130, 113119235, 123400804, 134625869, 146883693, 160272781, 174902069, 190892337,
    208377885, 227508556, 248452203, 271397715, 296558772, 324178565, 354535782, 387952291,
    424803121, 465529582, 510656754, 560817128, 616783063, 679512137, 750211729, 824467371
};
_Static_assert(FS == 44100, "ACID_H is made for 44.1 kHz");

/* 1 / b, b Q28 (1 .. 4): Q16, 65535 at most */
static uint32_t acid_inv(int32_t b)
{
    uint32_t x = 0xFFFFFFFFu / (uint32_t)(b >> 12);
    return x > 65535u ? 65535u : x;
}
static inline int32_t acid_tau(int32_t ms) { return (ms * 1411 + 512) / 1024; }   /* a time constant in blocks (x 1.378) */

static acid_part_t *acid_part_of(const track_t *t)
{
    return t >= &trk[0] && t < &trk[NPART] ? (acid_part_t *)ENG_MEM(t - trk) : 0;
}

static void acid_note_on(track_t *t, voice_t *v)
{
    acid_part_t *a = acid_part_of(t);
    if (!a)
        return;
    a->meg = ACID_ENV1;
    a->acc = clamp(((int32_t)v->vel - 100) * 256 / 27, 0, 256);
}

static void acid_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    acid_part_t *a = acid_part_of(t);
    int32_t res = p[P_E2], ac, tau, cut, i, f, h, h2, dg, g0, g1, wave = p[P_E0];
    uint32_t hq, b0, b1, b2, b3, m1, m2, m3, k;
    int32_t z0, z1, z2, z3, hp, fb, hpo, at, sub = p[P_E7] * p[P_E7] * 2, e0, rg;
    uint32_t ph = v->ph[0], inc = m->inc >> 1, si = m->inc >> 2, j;
    if (!a)
        return;

    /* the envelopes, a step a block */
    ac = a->acc * p[P_E5] / 127;                             /* the accent x ACC, 0 .. 256 */
    e0 = a->meg;
    tau = 40 + p[P_E4] * p[P_E4] * 1960 / (127 * 127);
    if (a->acc > 128 && tau > 120)
        tau = 120;
    a->meg -= a->meg / acid_tau(tau);
    at = (e0 >> 8) * ac;
    a->acv += (at - a->acv) / acid_tau(4 + res * 50 / 127);

    /* the cutoff: octaves above 30 Hz; the host's modulation (LFO, ENV, the matrix) over CUTOFF's own range */
    cut = 7117 + p[P_E1] * 21799 / 127;                      /* (5.32 octaves) */
    i = clamp(m->cutoff, -65000, 65000);
    if (v->vel > 110)                                        /* (the host's own accent: ACC is this engine's) */
        i -= (m->envq15 * 24) >> 7;
    cut += i * 85 / 127;
    cut += ((e0 >> 12) * (p[P_E3] * 17203 / 127)) >> 12;     /* ENV: 4.2 octaves .. */
    cut -= p[P_E3] * 2458 / 127;                             /* .. and 0.6 below at rest */
    cut += ((a->acv >> 12) * 6554) >> 12;                    /* the accent: 1.6 octaves */
    cut = clamp(cut, 0, 71 * (ACID_OCT / 8) - 1);
    i = cut >> 9;
    f = cut & 511;
    h = ACID_H[i] + ((ACID_H[i + 1] - ACID_H[i]) >> 9) * f;

    /* the ladder's step, eliminated: rows (1 + 2h, -2h), (-h, 1 + 2h, -h) x 2, (-h, 1 + 2h) */
    h2 = h >> 3;                                             /* Q28 */
    hq = (uint32_t)h >> 15;                                  /* Q16 */
    b0 = acid_inv((1 << 28) + 2 * h2);
    m1 = (uint32_t)mulq16((int32_t)hq, b0);
    b1 = acid_inv((1 << 28) + 2 * h2 - 2 * mulq16(h2, m1));
    m2 = (uint32_t)mulq16((int32_t)hq, b1);
    b2 = acid_inv((1 << 28) + 2 * h2 - mulq16(h2, m2));
    m3 = (uint32_t)mulq16((int32_t)hq, b2);
    b3 = acid_inv((1 << 28) + 2 * h2 - mulq16(h2, m3));
    /* u = tanh(0.45 (x dg - k fb)) / 0.45: the tanh's input Q15 */
    k = (uint32_t)(res * 59720 / 127);                       /* 0.45 x 16.2 x RESO, Q13 */
    dg = 135 + p[P_E6] * p[P_E6] * 790 / (127 * 127);        /* 0.45 x 1.17 .. 8, Q8 */
    /* the output: RESO's loss made up, the accent louder */
    rg = 10240 + res * 12288 / 127;                          /* Q12, 2.5 x: as loud as the other engines */
    g1 = (rg * (4096 + ((ac * ((int32_t)(a->meg >> 12) - 600)) >> 8) * 1720 / 4096)) >> 12;
    g0 = a->amp ? a->amp : g1;
    a->amp = g1;

    z0 = a->z[0], z1 = a->z[1], z2 = a->z[2], z3 = a->z[3];
    hp = a->hp, fb = a->fb, hpo = a->hpo;
    for (j = 0; j < n; j++) {
        int32_t y = 0, s, o;
        for (o = 0; o < 2; o++) {
            int32_t x, u, r0, r1, r2, r3;
            ph += inc;
            x = osc_saw(ph, inc);
            if (wave)
                x = ((osc_saw(ph + 0x80000000u, inc) - x) * 3) >> 2;
            if (sub) {
                a->sub += si;
                x += mulq15(osc_saw(a->sub + 0x80000000u, si) - osc_saw(a->sub, si), sub) >> 1;
            }
            u = vf_tanh(((x * dg) >> 8) - (mulq16(fb, k) >> 6));
            u *= 1138;                                      /* Q24: / 0.45 (x 512 x 2.222) */
            r0 = z0 + 2 * mulq16(u, hq);
            r1 = z1 + mulq16(r0, m1);
            r2 = z2 + mulq16(r1, m2);
            r3 = mulq16(z3 + mulq16(r2, m3), b3);
            r2 = mulq16(r2, b2) + mulq16(r3, m3);
            r1 = mulq16(r1, b1) + mulq16(r2, m2);
            r0 = mulq16(r0, b0) + 2 * mulq16(r1, m1);
            z0 = 2 * r0 - z0;
            z1 = 2 * r1 - z1;
            z2 = 2 * r2 - z2;
            z3 = 2 * r3 - z3;
            hp += (r3 - hp) >> 7;                           /* (110 Hz) */
            fb = r3 - hp;
            y += r3 >> 1;
        }
        hpo += (y - hpo) >> 8;                              /* (27 Hz) */
        s = clamp((y - hpo) >> 9, -50000, 50000);
        s = (s * ((g0 + (((g1 - g0) * (int32_t)j) >> CTL_LOG2)) >> 4)) >> 8;
        out[j] += voice_amp(soft_knee(clamp(s, -80000, 80000), 49000), m, j);
    }
    a->z[0] = z0, a->z[1] = z1, a->z[2] = z2, a->z[3] = z3;
    a->hp = hp, a->fb = fb, a->hpo = hpo;
    v->ph[0] = ph;
}

static const char *const N_ACID_W[] = {"SAW", "SQR"};
static const preset_t ACID_PRESETS[] = {
    /* name, {WAVE, CUTOFF, RESO, ENV, DECAY, ACC, DRIVE, SUB}, {A D S R} */
    {"ACID LINE", {0, 50, 100, 62, 50, 114, 0, 0}, {0, 112, 64, 14}, 0, 1, FX(0, 0, 0, 0), PAT(1)},
    {"ACID DUB", {1, 45, 84, 64, 74, 114, 0, 0}, {0, 112, 64, 14}, 0, 1, FX(0, 0, 66, 14), PAT(1)},
    {"SQUELCH", {0, 60, 117, 72, 44, 127, 12, 0}, {0, 112, 64, 14}, 0, 1, FX(0, 0, 30, 0), PAT(1)},
    {"RUBBER", {1, 36, 70, 84, 30, 96, 0, 30}, {0, 104, 40, 14}, 0, 1, FX(0, 0, 0, 0), PAT(1)},
    {"DEEP SUB", {1, 22, 40, 40, 60, 70, 0, 80}, {0, 112, 80, 20}, 0, 1, FX(0, 0, 0, 0), PAT(1)},
    {"DIRTY ACID", {0, 56, 108, 60, 54, 120, 60, 0}, {0, 112, 64, 14}, 0, 1, FX(40, 0, 24, 0), PAT(1)},
    {"SCREAM", {0, 78, 124, 60, 80, 127, 30, 0}, {0, 112, 64, 14}, 0, 1, FX(20, 0, 44, 10), PAT(1)},
    {"HOLLOW", {1, 70, 96, 30, 100, 90, 0, 0}, {0, 112, 64, 14}, 0, 1, FX(0, 20, 50, 24), PAT(1)},
};

static const engine_t ENG_ACID = {
    .name = "ACID",
    .page_title = {"ACID", "ACCENT", 0, 0},
    .edit = {
        {"WAVE", F_ENUM, 0, 1, 0, N_ACID_W, 0},
        {"CUTOFF", F_PCT, 0, 127, 50, 0, 0},
        {"RESO", F_PCT, 0, 127, 100, 0, 0},
        {"ENV", F_PCT, 0, 127, 62, 0, 0},
        {"DECAY", F_PCT, 0, 127, 50, 0, 0},
        {"ACC", F_PCT, 0, 127, 114, 0, 0},
        {"DRIVE", F_PCT, 0, 127, 0, 0, 0},
        {"SUB", F_PCT, 0, 127, 0, 0, 0},
    },
    .presets = ACID_PRESETS,
    .npresets = NELEM(ACID_PRESETS),
    .note_on = acid_note_on,
    .render = acid_render,
    .mem = sizeof(acid_part_t),
    .poly = 1,
    .knob = {P_E1, P_E2, P_E3, P_E4},
};
