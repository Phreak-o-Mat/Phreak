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
 *   MORPH  SWEEP P.DEC WAVE W.ENV CLICK   a kick whose wave morphs sine > triangle > saw > square (WAVE), W.ENV more of it
 *                                         while the pitch falls: an edgy attack on a round body (0.9.213)
 *   FM BD  SWEEP P.DEC RATIO FM F.DEC     a two-operator FM kick: RATIO 1/2 1 3/2 2 3, its index FM falls in F.DEC
 *   M SNR  BODY METAL COLOR RING SNAP     a metallic snare: two tuned skins, four uneven squares (COLOR their pitch, RING
 *                                         how long they ring) and the wires' noise (SNAP)
 *   INDUS  BODY CLANK N.LEN C.ATK DIRT    an industrial snare: a hard thud, a struck steel beam (CLANK: three modes of a
 *                                         bar, each a beating pair; C.ATK its attack, 0 a hard strike .. 0.8 s; DECAY how
 *                                         long it rings, up to 4 s), noise held open for 2/3 of N.LEN (20 .. 600 ms; 0:
 *                                         none) then cut, all of it clipped hard (DIRT)
 * DECAY at 127: a drone, the hit holds (MORPH, FM BD) till the lane's next hit or its ENV ends it.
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

/* (0.9.213) the kick's pitch envelope and level, shared by MORPH and FM BD: *pe0/pe1 the sweep's envelope (Q24) */
static inline void rx_bd_env(voice_t *v, const uint8_t *l, int32_t *a0, int32_t *a1, int32_t *pe0, int32_t *pe1)
{
    *a0 = l[2] >= 127 ? v->s[0] : rx_env(&v->s[0], rx_ms(l[2], 40, 2000));   /* DECAY 127: the drone */
    *a1 = v->s[0];
    *pe0 = rx_env(&v->s[1], rx_ms(l[4], 4, 220));
    *pe1 = v->s[1];
}
static inline uint32_t rx_bd_inc(int32_t p, int32_t d, int32_t e) { return rx_inc(p + ((d * (e >> 12)) >> 12)); }
static inline int32_t rx_blep(uint32_t ph, uint32_t dt, uint32_t rdt)   /* polyBLEP at a wrap (Q15); dt = inc >> 16,
                                                     * rdt = 2^30 / dt (a block's: no divide a sample) */
{
    uint32_t t = ph >> 16;
    int32_t x;
    if (t < dt) {
        x = (int32_t)((t * rdt) >> 15);               /* 0..1 (Q15) */
        return x + x - ((x * x) >> 15) - 32768;
    }
    if (t > 65535u - dt) {
        x = -(int32_t)(((65536u - t) * rdt) >> 15);   /* -1..0 */
        return ((x * x) >> 15) + x + x + 32768;
    }
    return 0;
}
static __attribute__((noinline)) void rx_morph(voice_t *v, const uint8_t *l, int32_t st, int32_t *out, uint32_t n,
                                               const vmod_t *m)
{
    int32_t a0, a1, e0, e1, i, p = rx_pitch(v, l, st, m, 29), d = (int32_t)l[3] * l[3] * 864 / 16129;   /* SWEEP: up to 4.5 oct */
    int32_t c0 = rx_env(&v->s[2], 6), c1 = v->s[2], ck = l[7] * 180, lp = v->s[5];
    rx_bd_env(v, l, &a0, &a1, &e0, &e1);
    uint32_t inc0 = rx_bd_inc(p, d, e0), inc1 = rx_bd_inc(p, d, e1), ph = v->ph[0], inc = inc0;
    int32_t dinc = ((int32_t)(inc1 >> 1) - (int32_t)(inc0 >> 1)) >> (CTL_LOG2 - 1);
    /* the wave: 0 .. 3 (Q12) sine tri saw square, W.ENV adds while the sweep's envelope is up */
    int32_t w0 = l[5] * 3 * 4096 / 127 + ((l[6] * 3 * 4096 / 127) * (e0 >> 12) >> 12);
    int32_t w1 = l[5] * 3 * 4096 / 127 + ((l[6] * 3 * 4096 / 127) * (e1 >> 12) >> 12), dw;
    int32_t k = (int32_t)(inc0 / 1739u) + 1867, vel = (v->vel ? v->vel : 100) * 258;   /* a soft top over 12 x the pitch */
    w0 = w0 > 12287 ? 12287 : w0, w1 = w1 > 12287 ? 12287 : w1, dw = (w1 - w0) >> CTL_LOG2;
    k = k > 32767 ? 32767 : k;
    uint32_t bdt = (inc0 > inc1 ? inc0 : inc1) >> 16, rdt;   /* (the block's widest step: the BLEP's width) */
    bdt = bdt ? bdt : 1u;
    rdt = (1u << 30) / bdt;
    for (i = 0; i < (int32_t)n; i++) {
        int32_t amp = (a0 + ((a1 - a0) >> CTL_LOG2) * i) >> 9, w = w0 + dw * i, f = w & 4095, a, b, x;
        int32_t sn = sine_i(ph), tr = (int32_t)(ph >> 16) - 32768;   /* tr: a saw, made a triangle below */
        int32_t bl = rx_blep(ph, bdt, rdt), sw = tr - bl, sq;
        tr = (tr < 0 ? -tr : tr) * 2 - 32768;
        sq = (ph < 0x80000000u ? 32767 : -32767) + bl - rx_blep(ph + 0x80000000u, bdt, rdt);
        if (w < 4096) a = sn, b = tr;
        else if (w < 8192) a = tr, b = sw;
        else a = sw, b = sq;
        x = a + (((b - a) * f) >> 12);
        lp += mulq15(x - lp, k);
        x = mulq15(lp, amp) + mulq15(rx_noise(&v->s[3]), mulq15((c0 + ((c1 - c0) >> CTL_LOG2) * i) >> 9, ck));
        x = vf_tanh((x * 400) >> 8);
        out[i] += voice_amp(mulq15(x, vel), m, (uint32_t)i) * 13 >> 3;
        ph += inc;
        inc += (uint32_t)dinc;
    }
    v->ph[0] = ph;
    v->s[5] = lp;
}
static __attribute__((noinline)) void rx_fmbd(voice_t *v, const uint8_t *l, int32_t st, int32_t *out, uint32_t n,
                                              const vmod_t *m)
{
    static const uint8_t R4[5] = {2, 4, 6, 8, 12};   /* RATIO x4: 1/2 1 3/2 2 3 */
    int32_t a0, a1, e0, e1, i, p = rx_pitch(v, l, st, m, 29), d = (int32_t)l[3] * l[3] * 864 / 16129;
    int32_t f0 = rx_env(&v->s[2], rx_ms(l[7], 4, 600)), f1 = v->s[2], fm = l[6] * 1032;   /* FM: up to a turn */
    rx_bd_env(v, l, &a0, &a1, &e0, &e1);
    uint32_t inc0 = rx_bd_inc(p, d, e0), inc1 = rx_bd_inc(p, d, e1), ph = v->ph[0], ph2 = v->ph[1], inc = inc0;
    uint32_t r = R4[l[5] * 5 / 128];
    int32_t dinc = ((int32_t)(inc1 >> 1) - (int32_t)(inc0 >> 1)) >> (CTL_LOG2 - 1), vel = (v->vel ? v->vel : 100) * 258;
    for (i = 0; i < (int32_t)n; i++) {
        int32_t amp = (a0 + ((a1 - a0) >> CTL_LOG2) * i) >> 9, ix = (f0 + ((f1 - f0) >> CTL_LOG2) * i) >> 9;
        int32_t x = sine_i(ph + (uint32_t)mulq15(sine_i(ph2), ix) * (uint32_t)fm);
        x = vf_tanh((mulq15(x, amp) * 400) >> 8);
        out[i] += voice_amp(mulq15(x, vel), m, (uint32_t)i) * 13 >> 3;
        ph += inc;
        ph2 += (inc >> 2) * r;
        inc += (uint32_t)dinc;
    }
    v->ph[0] = ph;
    v->ph[1] = ph2;
}

static __attribute__((noinline)) void rx_msnr(voice_t *v, const uint8_t *l, int32_t st, int32_t *out, uint32_t n,
                                              const vmod_t *m)
{
    static const uint16_t MR[4] = {256, 376, 468, 607};   /* the squares' ratios (x256): never a whole one */
    int32_t a0, a1, p0, p1, nz0, nz1, r0, r1, i, j, p = rx_pitch(v, l, st, m, 54);
    int32_t body = l[3] * 258, metal = l[4] * 200, snap = l[7] * 230, hpm = v->s[5], hpn = v->s[6];
    uint32_t ph = v->ph[0], ph2 = v->ph[1], inc, minc, fmo;
    if (!v->s[7])                                       /* the first block: the metal's envelope starts */
        v->s[4] = KICK_E1, v->s[7] = 1;
    a0 = rx_env(&v->s[0], rx_ms(l[2], 60, 900)), a1 = v->s[0];
    p0 = rx_env(&v->s[1], 22), p1 = v->s[1];
    nz0 = rx_env(&v->s[2], rx_ms(l[2], 60, 800)), nz1 = v->s[2];
    r0 = rx_env(&v->s[4], rx_ms(l[6], 20, 1200)), r1 = v->s[4];
    inc = rx_inc(p + ((176 * (p0 >> 12)) >> 12));      /* the skin: 11 semitones down in its first ms: the crack */
    minc = rx_inc(p + 192 + (int32_t)l[5] * 384 / 127 + ((96 * (p0 >> 12)) >> 12));   /* COLOR: the metal 1 .. 3 octaves
                                                     * over the skin, struck higher still */
    for (i = 0; i < (int32_t)n; i++) {
        int32_t amp = (a0 + ((a1 - a0) >> CTL_LOG2) * i) >> 9, ra = (r0 + ((r1 - r0) >> CTL_LOG2) * i) >> 9;
        int32_t na = (nz0 + ((nz1 - nz0) >> CTL_LOG2) * i) >> 9, x, mt = 0, nz;
        for (j = 0; j < 4; j++)
            mt += ((ph2 >> 8) * MR[j]) < 0x80000000u ? 8192 : -8192;   /* (the phases of the four from one: they stay uneven) */
        fmo = (uint32_t)mulq15(mt, metal) << 3;         /* the metal shakes the skins' pitch: uneven overtones */
        x = mulq15(sine_i(ph + fmo) + (sine_i(ph * 2u + 0x40000000u + fmo) >> 2), body);   /* the skins, the second an octave up */
        hpm += (mt - hpm) >> 3;                         /* high pass: the metal without its low thud */
        mt = mt - hpm;
        mt += mulq15(mt, sine_i(ph));                   /* rung by the skin: it clangs, not hums */
        mt = mulq15(mulq15(mt, ra + ((p0 + ((p1 - p0) >> CTL_LOG2) * i) >> 8)), metal);   /* the strike: three times as loud */
        nz = rx_noise(&v->s[3]);
        hpn += (nz - hpn) >> 2;
        nz -= hpn;
        nz += mulq15(nz, mt) * 2;                       /* the wires rattle with the metal */
        nz = mulq15(mulq15(nz, na), snap) * 3;         /* the wires: loud, and long with DECAY */
        nz += mulq15(rx_noise(&v->s[3]), (p0 + ((p1 - p0) >> CTL_LOG2) * i) >> 9);   /* the stick's bite */
        x = mulq15(x, amp) + mt + nz;
        x = clamp((x * 5 >> 1) + 3000, -73000, 73000);   /* folded once, a little lopsided: overtones, even and odd */
        x = x > 24576 ? 49152 - x : x < -24576 ? -49152 - x : x;
        x = vf_tanh(((x - 3000) * 700) >> 8);           /* then driven hard: it bites */
        out[i] += voice_amp(mulq15(x, (v->vel ? v->vel : 100) * 258), m, (uint32_t)i) * 11 >> 3;
        ph += inc;
        ph2 += minc;
    }
    v->ph[0] = ph;
    v->ph[1] = ph2;
    v->s[5] = hpm;
    v->s[6] = hpn;
}

static __attribute__((noinline)) void rx_indus(voice_t *v, const uint8_t *l, int32_t st, int32_t *out, uint32_t n,
                                               const vmod_t *m)
{
    /* the beam: three modes of a free bar (1, 2.756, 5.404), each a pair a hair apart that beat; DECAY how long it rings */
    static const uint16_t BR[6] = {256, 257, 706, 708, 1383, 1387};   /* x256 */
    int32_t a0, a1, p0, b0, b1, e20, e21, e30, e31, n0, n1, i, j, p = rx_pitch(v, l, st, m, 50);
    int32_t nlen = rx_ms(l[5], 20, 600), body = l[3] * 258, clank = l[4] * 200, dirt = 1 + l[7] / 16;
    uint32_t atk = (uint32_t)rx_ms(l[6], 0, 800) * 44u;   /* C.ATK: 0 a hard strike, up to 0.8 s to swell */
    uint32_t ratk = atk ? (1u << 30) / atk : 0u;          /* (its 1/x: a block's divide, not a sample's) */
    int32_t y = v->s[5];
    uint32_t t = (uint32_t)v->s[7], ph = v->ph[0], inc, binc, bi[6];
    if (!t)
        v->s[4] = KICK_E1;
    a0 = rx_env(&v->s[0], rx_ms(l[2], 300, 4000)), a1 = v->s[0];   /* the beam's ring: the voice's life */
    e20 = rx_env(&v->s[4], rx_ms(l[2], 150, 2000)), e21 = v->s[4];
    e30 = mulq15(e20 >> 9, e20 >> 9) << 9, e31 = mulq15(e21 >> 9, e21 >> 9) << 9;   /* the top mode: the middle one squared */
    if (t < (uint32_t)nlen * 29u)                     /* N.LEN: the noise stays open for 2/3 of it, then is cut fast */
        n0 = n1 = v->s[6] = KICK_E1;
    else
        n0 = rx_env(&v->s[6], nlen / 6 + 10), n1 = v->s[6];
    p0 = rx_env(&v->s[1], 30);
    b0 = rx_env(&v->s[2], 140), b1 = v->s[2];          /* the thud and the noise */
    inc = rx_inc(p + ((288 * (p0 >> 12)) >> 12));     /* the thud: 18 semitones down */
    binc = rx_inc(p + 352);                            /* the beam: 22 semitones over the thud */
    for (j = 0; j < 6; j++)
        bi[j] = (binc >> 8) * BR[j];
    for (i = 0; i < (int32_t)n; i++, t++) {
        int32_t ra = (a0 + ((a1 - a0) >> CTL_LOG2) * i) >> 9, r2 = (e20 + ((e21 - e20) >> CTL_LOG2) * i) >> 9;
        int32_t r3 = (e30 + ((e31 - e30) >> CTL_LOG2) * i) >> 9, ba = (b0 + ((b1 - b0) >> CTL_LOG2) * i) >> 9, x, c, na;
        x = mulq15(mulq15(sine_i(ph), ba), body);
        c = mulq15(sine_i(t * bi[0]) + sine_i(t * bi[1]), ra);   /* (t x inc: each mode's phase, no state to keep) */
        c += mulq15(sine_i(t * bi[2]) + sine_i(t * bi[3]), r2) * 3 >> 2;
        c += mulq15(sine_i(t * bi[4]) + sine_i(t * bi[5]), r3) >> 1;
        if (t < atk) {                                 /* (a square curve: it swells, then rings) */
            int32_t r = (int32_t)((t * ratk) >> 15);
            c = mulq15(c, r * r >> 15);
        }
        x += mulq15(c, clank);
        y = rx_noise(&v->s[3]) * 2;
        na = l[5] ? (n0 + ((n1 - n0) >> CTL_LOG2) * i) >> 9 : 0;   /* N.LEN 0: no noise */
        x += mulq15(y, na);
        x = clamp(x * dirt, -60000, 60000);             /* DIRT: clipped, the top folded back */
        x = x > 32767 ? 65534 - x : x < -32767 ? -65534 - x : x;
        x = clamp(x, -26000, 26000);
        out[i] += voice_amp(mulq15(x, (v->vel ? v->vel : 100) * 258), m, (uint32_t)i) * 3 >> 1;
        ph += inc;
    }
    v->ph[0] = ph;
    v->s[5] = y;
    v->s[7] = (int32_t)t;
}

/* (0.9.217) not inlined: its switch inside rack_voice's lane loop counted as ten calls in a loop there (target budget,
 * rack_voice 631 for 417 with four more machines); one call it is, the switch runs once a lane and block */
static __attribute__((noinline)) void rx_render(uint32_t mc, voice_t *v, const uint8_t *l, int32_t st, int32_t *out,
                                                uint32_t n, const vmod_t *m)
{
    switch (mc) {
    case RM_KICK3: rx_kick3(v, l, st, out, n, m); break;
    case RM_SNAR2: rx_snar2(v, l, st, out, n, m); break;
    case RM_METAL: rx_metal(v, l, st, out, n, m); break;
    case RM_STRNG: rx_strng(v, l, st, out, n, m); break;
    case RM_CRUSH: rx_crush(v, l, st, out, n, m); break;
    case RM_MORPH: rx_morph(v, l, st, out, n, m); break;
    case RM_FMBD: rx_fmbd(v, l, st, out, n, m); break;
    case RM_MSNR: rx_msnr(v, l, st, out, n, m); break;
    case RM_INDUS: rx_indus(v, l, st, out, n, m); break;
    default: rx_fold(v, l, st, out, n, m); break;
    }
}
