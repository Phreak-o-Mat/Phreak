/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Phreak-o-Mat */
/* (Phreak 2) RACK's newer machines (included by eng_rack.c): each a small voice of its own in voice_t (no engine memory;
 * STRNG: a delay line from the four in rx_str). A lane's values: 1 TUNE (64: as designed, +-24 semitones), 2 DECAY,
 * 3..7 the machine's own:
 *   KICK3  SWEEP P.DEC DIST HOLD DUCK     a hard kick: a sine feeding its own phase, held at the top for HOLD, into an uneven clipper
 *   SNAR2  TONE SNAP SPACE BEND DRIVE     two tuned skins, a snare of noise, and a wide tail of noise behind them (SPACE)
 *   METAL  RATIO FM RING F.DEC DRIVE      two-operator FM (its index falls in F.DEC), ring modulated by a third sine
 *   STRNG  TONE PICK BEND BUZZ DRIVE      a plucked string (Karplus-Strong): TONE how bright it stays, PICK how hard it is struck
 *   CRUSH  RATE BITS SWEEP TONAL CUT      noise (TONAL: a square) held at RATE, cut to a few BITS; the rate falls by SWEEP
 *   FOLD   FOLD F.DEC SYMM SWEEP DRIVE    a sine folded back on itself; the folding falls in F.DEC
 * Voice: s[0] the level (Q24: rack_amp ends the voice by it), s[1] and s[2] two more envelopes (Q24), s[3] the noise,
 * s[4] .. s[7] the machine's; ph[0], ph[1] its phases (ph[2]: the lane and the machine). */
#define RX_STR_N 4u                                   /* strings that can ring at once, over every lane */
#define RX_STR_LEN 1024u                              /* samples: down to 43 Hz */
static struct {
    int16_t b[RX_STR_LEN];
    uint32_t age;                                     /* the hit that plays it (voice_t.age), 0: none yet */
    uint32_t w, ex;                                   /* the write place; the samples of the pluck still to come */
    const voice_t *v;
} rx_str[RX_STR_N];

static int rm_x(uint32_t m) { return m >= RM_KICK3; }

/* an envelope over this block: returns its level at the start, *e the one at the end (ms: to -40 dB) */
static inline int32_t rx_env(int32_t *e, int32_t ms)
{
    int32_t a = *e;
    *e = a - a / kick_tau(ms);
    return a;
}
static inline int32_t rx_ms(uint32_t v, int32_t lo, int32_t hi)   /* a knob's time: a square curve */
{
    return lo + (int32_t)(v * v) * (hi - lo) / (127 * 127);
}
/* the pitch (1/16 semitones): the machine's root, TUNE, the key, the modulation */
static inline int32_t rx_pitch(const voice_t *v, const uint8_t *l, int32_t st, const vmod_t *m, int32_t root)
{
    return (root + st) * 16 + ((int32_t)l[1] - 64) * 6 + (m->pitch16 - v->pitch_cur);
}
static inline uint32_t rx_inc(int32_t p) { return pitch_inc((uint32_t)clamp(p, 0, 2047)); }
static inline int32_t rx_noise(int32_t *s) { return (int32_t)(noise32(s) >> 17) - 16384; }   /* +-16384 */

static void rx_note_on(voice_t *v, uint32_t m)
{
    uint32_t i, k = 0;
    v->s[0] = v->s[1] = v->s[2] = KICK_E1;
    v->s[3] = (int32_t)(v->age * 0x9E3779B9u) | 1;
    v->s[4] = v->s[5] = v->s[6] = v->s[7] = 0;
    v->ph[0] = v->ph[1] = 0;
    if (m != RM_STRNG)
        return;
    for (i = 0; i < RX_STR_N; i++) {                  /* its string: the one it plays, else a silent one, else the oldest */
        if (rx_str[i].v == v) {
            k = i;
            break;
        }
        if (rx_str[k].v && (!rx_str[i].v || (int32_t)(rx_str[i].age - rx_str[k].age) < 0))
            k = i;
    }
    memset(rx_str[k].b, 0, sizeof rx_str[k].b);
    rx_str[k].v = v;
    rx_str[k].age = v->age;
    rx_str[k].w = 0;
    rx_str[k].ex = 0xFFFFFFFFu;                       /* (as many as the string is long: the first block knows) */
    v->s[7] = (int32_t)k;
}

static __attribute__((noinline)) void rx_kick3(voice_t *v, const uint8_t *l, int32_t st, int32_t *out, uint32_t n,
                                               const vmod_t *m)
{
    int32_t p = rx_pitch(v, l, st, m, 31), hold = rx_ms(l[6], 0, 400) * 44 / CTL, i;
    int32_t a0 = v->s[4] < hold ? (v->s[4]++, v->s[0]) : rx_env(&v->s[0], rx_ms(l[2], 40, 1200)), a1 = v->s[0];
    int32_t e0 = rx_env(&v->s[1], rx_ms(l[4], 8, 300)), e1 = v->s[1], c0 = rx_env(&v->s[2], 14), c1 = v->s[2];
    int32_t d = (int32_t)l[3] * 576 / 127;            /* SWEEP: up to 3 octaves, and a chirp of 2 more at the very start */
    uint32_t inc0 = rx_inc(p + ((d * (e0 >> 12)) >> 12) + ((d * (c0 >> 12)) >> 13));
    uint32_t inc1 = rx_inc(p + ((d * (e1 >> 12)) >> 12) + ((d * (c1 >> 12)) >> 13)), ph = v->ph[0], inc = inc0;
    int32_t dinc = ((int32_t)(inc1 >> 1) - (int32_t)(inc0 >> 1)) >> (CTL_LOG2 - 1);
    int32_t ds = l[5], g = 384 + ds * ds * 3456 / (127 * 127), dc = ds * 70, dc0 = vf_tanh(dc), fb = ds * ds * 2, y = v->s[5], ck = 5000 + ds * 120;
    int32_t vel = (v->vel ? v->vel : 100) * 258;
    for (i = 0; i < (int32_t)n; i++) {
        int32_t amp = (a0 + ((a1 - a0) >> CTL_LOG2) * i) >> 9;
        int32_t x = sine_i(ph + (uint32_t)(y * fb));
        y = (x + y) >> 1;                             /* (averaged: the feedback stays a tone) */
        x = mulq15(x, amp) + mulq15(rx_noise(&v->s[3]), mulq15((c0 + ((c1 - c0) >> CTL_LOG2) * i) >> 9, ck));   /* the beater */
        x = vf_tanh(((x * g) >> 8) + mulq15(dc, amp)) - mulq15(dc0, amp);
        out[i] += voice_amp(mulq15(x, vel), m, (uint32_t)i) * 13 >> 3;
        ph += inc;
        inc += (uint32_t)dinc;
    }
    v->ph[0] = ph;
    v->s[5] = y;
}

static __attribute__((noinline)) void rx_snar2(voice_t *v, const uint8_t *l, int32_t st, int32_t *out, uint32_t n,
                                               const vmod_t *m)
{
    int32_t body = rx_ms(l[2], 30, 500), space = rx_ms(l[5], 0, 1800), i;
    int32_t t0 = rx_env(&v->s[0], body > space ? body : space), t1 = v->s[0];   /* the whole: the longer of the two */
    int32_t b0 = rx_env(&v->s[1], body), b1 = v->s[1], s0 = rx_env(&v->s[2], 40 + body), s1 = v->s[2];
    int32_t p = rx_pitch(v, l, st, m, 53), bd = (int32_t)l[6] * 288 / 127;
    int32_t bend = mulq15(bd, mulq15(s0 >> 9, s0 >> 9));
    uint32_t inc = rx_inc(p + bend), inc2 = rx_inc(p + bend + 157), ph = v->ph[0], ph2 = v->ph[1];
    int32_t snap = l[4] * 258, sp = l[5] * 170, g = 256 + l[7] * l[7] * 1792 / (127 * 127);
    int32_t vel = (v->vel ? v->vel : 100) * 258, ic1 = v->s[4], ic2 = v->s[5], lo = v->s[6];
    tsvf_t c;
    tsvf_coef_k(&c, (50 + l[3] * 60 / 127) << 8, 5000);
    for (i = 0; i < (int32_t)n; i++) {
        int32_t at = (t0 + ((t1 - t0) >> CTL_LOG2) * i) >> 9, ab = (b0 + ((b1 - b0) >> CTL_LOG2) * i) >> 9;
        int32_t as = (s0 + ((s1 - s0) >> CTL_LOG2) * i) >> 9, w = rx_noise(&v->s[3]), x, h;
        h = w - tsvf_lp(&c, w, &ic1, &ic2);           /* the snare: what is above TONE */
        lo += (w - lo) >> 2;                          /* the tail: the noise, darker */
        x = mulq15((sine_i(ph) * 5 + sine_i(ph2) * 3) >> 3, ab);
        x += mulq15(h + (h >> 1), mulq15(as, snap)) + mulq15((h >> 1) + lo, mulq15(at, sp));
        x = vf_tanh((x * g) >> 8);
        out[i] += voice_amp(mulq15(x, vel), m, (uint32_t)i) * 7 >> 2;
        ph += inc;
        ph2 += inc2;
    }
    v->ph[0] = ph;
    v->ph[1] = ph2;
    v->s[4] = ic1;
    v->s[5] = ic2;
    v->s[6] = lo;
}

static __attribute__((noinline)) void rx_metal(voice_t *v, const uint8_t *l, int32_t st, int32_t *out, uint32_t n,
                                               const vmod_t *m)
{
    int32_t a0 = rx_env(&v->s[0], rx_ms(l[2], 20, 3000)), a1 = v->s[0], f0 = rx_env(&v->s[1], rx_ms(l[6], 8, 1500)), f1 = v->s[1], i;
    uint32_t inc = rx_inc(rx_pitch(v, l, st, m, 62)), ph = v->ph[0], ph2 = v->ph[1], ph3 = (uint32_t)v->s[4];
    uint32_t r = 181u + (uint32_t)(l[3] * l[3]) * 1700u / 16129u;   /* RATIO: x0.7 .. x7.3, never a whole one for long */
    uint32_t inc2 = (inc >> 8) * r, inc3 = (inc >> 8) * (r * 377u >> 8);
    int32_t fm = l[4] * l[4] * 4, ring = l[5] * 258, g = 256 + l[7] * l[7] * 1792 / (127 * 127);   /* FM: up to ~2 turns */
    int32_t vel = (v->vel ? v->vel : 100) * 258;
    inc2 = inc2 > 0x70000000u ? 0x70000000u : inc2;
    inc3 = inc3 > 0x78000000u ? 0x78000000u : inc3;
    for (i = 0; i < (int32_t)n; i++) {
        int32_t amp = (a0 + ((a1 - a0) >> CTL_LOG2) * i) >> 9, ix = (f0 + ((f1 - f0) >> CTL_LOG2) * i) >> 9;
        int32_t x = sine_i(ph + (uint32_t)mulq15(sine_i(ph2), ix) * (uint32_t)fm);
        x += mulq15(mulq15(x, sine_i(ph3)) - x, ring);
        x = vf_tanh((mulq15(x, amp) * g) >> 8);
        out[i] += voice_amp(mulq15(x, vel), m, (uint32_t)i) * 2;
        ph += inc;
        ph2 += inc2;
        ph3 += inc3;
    }
    v->ph[0] = ph;
    v->ph[1] = ph2;
    v->s[4] = (int32_t)ph3;
}

static __attribute__((noinline)) void rx_strng(voice_t *v, const uint8_t *l, int32_t st, int32_t *out, uint32_t n,
                                               const vmod_t *m)
{
    uint32_t k = (uint32_t)v->s[7] % RX_STR_N, w = rx_str[k].w, inc, len, i, fr;
    int32_t ms = rx_ms(l[2], 40, 3500), a0, a1, e0, d, loss, g, vel = (v->vel ? v->vel : 100) * 258, pk, y = v->s[4], ex = v->s[5];
    int32_t bz = l[6] * 200;
    int16_t *b = rx_str[k].b;
    if (rx_str[k].v != v || rx_str[k].age != v->age) {   /* (its string was taken by a fifth one) */
        v->s[0] = 0;
        return;
    }
    a0 = rx_env(&v->s[0], ms), a1 = v->s[0];
    e0 = rx_env(&v->s[1], 60);
    d = 200 + (127 - l[3]) * 127;                     /* the loop's low-pass: the share of the sample before */
    inc = rx_inc(rx_pitch(v, l, st, m, 50) + (((int32_t)l[5] * 384 / 127 * (e0 >> 12)) >> 12));
    len = (uint32_t)(0xFFFFFFFFu / (inc >> 12 ? inc >> 12 : 1u));   /* the period in samples, Q12 */
    len = len > ((RX_STR_LEN - 4u) << 12) ? (RX_STR_LEN - 4u) << 12 : len < 16u << 12 ? 16u << 12 : len;
    len -= (uint32_t)d >> 3;                          /* (the low-pass is a part of the loop: its delay) */
    if (rx_str[k].ex == 0xFFFFFFFFu)
        rx_str[k].ex = len >> 12;
    loss = (int32_t)(len >> 12) * 2400 / ms;          /* a period's loss: the loop rings twice as long as DECAY says, */
    loss = 32767 - clamp(loss, 8, 16000);             /* .. the level's own fall does the rest */
    pk = 2600 + l[4] * 235;
    g = 640 + l[7] * l[7] * 1408 / (127 * 127);
    fr = len & 4095u;
    for (i = 0; i < n; i++) {
        uint32_t r = w - (len >> 12);
        int32_t s0 = b[r & (RX_STR_LEN - 1u)], s1 = b[(r - 1u) & (RX_STR_LEN - 1u)], x = s0 + (((s1 - s0) * (int32_t)fr) >> 12), o;
        y = x + mulq15(y - x, d);
        o = mulq15(y, loss), x = o;                   /* (heard: the string, the pluck itself softer) */
        if (bz && o > 0)                              /* BUZZ: one side of the swing meets a bridge */
            o -= mulq15(mulq15(o, o), bz);
        if (rx_str[k].ex) {                           /* the pluck: as long as the string */
            rx_str[k].ex--;
            ex += mulq15(rx_noise(&v->s[3]) - ex, pk);
            o += ex + (ex >> 1);
            x += ex >> 1;
        }
        b[w & (RX_STR_LEN - 1u)] = (int16_t)clamp(o, -32767, 32767);
        w++;
        x = vf_tanh((mulq15(x, (a0 + ((a1 - a0) >> CTL_LOG2) * (int32_t)i) >> 9) * g) >> 8);
        out[i] += voice_amp(mulq15(x, vel), m, i) * 15 >> 3;
    }
    rx_str[k].w = w & (RX_STR_LEN - 1u);
    v->s[4] = y;
    v->s[5] = ex;
}

static __attribute__((noinline)) void rx_crush(voice_t *v, const uint8_t *l, int32_t st, int32_t *out, uint32_t n,
                                               const vmod_t *m)
{
    int32_t a0 = rx_env(&v->s[0], rx_ms(l[2], 12, 2000)), a1 = v->s[0], e0 = rx_env(&v->s[1], rx_ms(l[2], 20, 900)), i;
    int32_t p = rx_pitch(v, l, st, m, 0), sw = (int32_t)l[5] * 960 / 127;
    uint32_t inc = rx_inc(p + 958 + l[3] * 8 + ((sw * (e0 >> 12)) >> 12)) << 1, tone = rx_inc(p + 57 * 16 + ((sw * (e0 >> 12)) >> 13));
    uint32_t sh = 15u - (uint32_t)l[4] * 14u / 127u, ph = v->ph[0], ph2 = v->ph[1];   /* RATE: the hold's, ~0.5 .. 18 kHz */
    int32_t mix = l[6] * 258, cut = 900 + l[7] * l[7] * 2, vel = (v->vel ? v->vel : 100) * 258, h = v->s[4], lo = v->s[5];
    for (i = 0; i < (int32_t)n; i++) {
        uint32_t o = ph;
        ph += inc;
        ph2 += tone;
        if (ph < o) {                                 /* a new sample: noise or the square, to a few bits */
            int32_t x = rx_noise(&v->s[3]);
            x += mulq15((ph2 >> 31 ? 12000 : -12000) - x, mix);
            h = shl(x >> sh, sh) + (1 << (sh - 1u));
        }
        lo += mulq15(h - lo, cut);
        out[i] += voice_amp(mulq15(mulq15(lo, (a0 + ((a1 - a0) >> CTL_LOG2) * i) >> 9), vel), m, (uint32_t)i) * 7 >> 1;
    }
    v->ph[0] = ph;
    v->ph[1] = ph2;
    v->s[4] = h;
    v->s[5] = lo;
}

static __attribute__((noinline)) void rx_fold(voice_t *v, const uint8_t *l, int32_t st, int32_t *out, uint32_t n,
                                              const vmod_t *m)
{
    int32_t a0 = rx_env(&v->s[0], rx_ms(l[2], 20, 2000)), a1 = v->s[0], f0 = rx_env(&v->s[1], rx_ms(l[4], 8, 900)), f1 = v->s[1], i;
    int32_t p0 = rx_env(&v->s[2], 45), p = rx_pitch(v, l, st, m, 45), sw = (int32_t)l[6] * 576 / 127;
    uint32_t inc = rx_inc(p + ((sw * (p0 >> 12)) >> 12)), ph = v->ph[0], off = (uint32_t)l[5] << 23;
    int32_t k0 = l[3] * 225, dc = sine_i(off), g = 256 + l[7] * l[7] * 1792 / (127 * 127), vel = (v->vel ? v->vel : 100) * 258;
    for (i = 0; i < (int32_t)n; i++) {                /* the sine of a sine: past a quarter turn it folds back */
        uint32_t k = 32768u + ((uint32_t)mulq15(k0, (f0 + ((f1 - f0) >> CTL_LOG2) * i) >> 9) << 3);
        int32_t x = (sine_i((uint32_t)sine_i(ph) * k + off) - dc) >> 1;
        x = vf_tanh((mulq15(x, (a0 + ((a1 - a0) >> CTL_LOG2) * i) >> 9) * g) >> 7);
        out[i] += voice_amp(mulq15(x, vel), m, (uint32_t)i) * 15 >> 3;
        ph += inc;
    }
    v->ph[0] = ph;
}

static void rx_render(uint32_t mc, voice_t *v, const uint8_t *l, int32_t st, int32_t *out, uint32_t n, const vmod_t *m)
{
    switch (mc) {
    case RM_KICK3: rx_kick3(v, l, st, out, n, m); break;
    case RM_SNAR2: rx_snar2(v, l, st, out, n, m); break;
    case RM_METAL: rx_metal(v, l, st, out, n, m); break;
    case RM_STRNG: rx_strng(v, l, st, out, n, m); break;
    case RM_CRUSH: rx_crush(v, l, st, out, n, m); break;
    default: rx_fold(v, l, st, out, n, m); break;
    }
}
