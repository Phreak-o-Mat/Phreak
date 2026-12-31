/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Phreak-o-Mat */
/* PH-3 (Phreak 2): three oscillators after the small three-voice keys synths: they play three notes (POLY), or stack on
 * one (UNISON, OCTAVE, FIFTH, UNI RING, SWARM); one envelope (the track's ENV) bends the pitch and opens the filter.
 * Its own code, no samples.
 *
 *   VOICE   MODE (POLY, UNISON, OCTAVE, FIFTH, UNI RING, POLY RING, SWARM), DETUNE (the stack's spread: up to 30 cents,
 *           SWARM 40), PORTA (glide, 0 .. 1 s), DRIFT (each oscillator wanders a little, slowly)
 *   OSC     WAVE (SAW, SQR, TRI), PW (SQR: 50 % .. 10 %), SUB (a square an octave down), EG INT (the envelope on the
 *           pitch: -64 .. +63 = -2 .. +2 octaves at its top)
 *   FILTER  CUTOFF, PEAK, EG INT (the envelope on the cutoff, either way), DRIVE (into the filter: tanh, 1x .. 6x)
 *
 *   POLY: up to three voices, one oscillator each, each its own filter. POLY RING: each voice's oscillator times a
 *   square a fifth (+ DETUNE) above. The stacks: one voice (LEGATO, MONO if set), three oscillators into one filter;
 *   UNI RING: the first, plus the other two multiplied; SWARM: a hoover, three saws wide apart (DETUNE up to 40 cents
 *   either way), the second an octave down; with CHO and PORTA.
 *
 * The filter: dsp.c's tsvf (A. Simper), low-pass 12 dB. The LFOs, ENV DEST and the matrix move it (vmod_t.cutoff) and
 * the pitch (vmod_t.pitch16) as for any engine. Fixed point; no 64-bit multiply, no divide in the sample loop.
 * State: s[0], s[1] the filter; s[2] the drift's noise; s[4] the glide (1/16 semitone << 8, 0 none yet); s[5..7] the
 * three drifts (1/4096 of inc). */

#define PH3_NMODE 7u
enum { PH3_POLY, PH3_UNI, PH3_OCT, PH3_FIFTH, PH3_URING, PH3_PRING, PH3_SWARM };

static int ph3_stacked(const int16_t *p)                /* (voice.c: one voice then) */
{
    uint32_t m = (uint32_t)p[P_E0] % PH3_NMODE;
    return m != PH3_POLY && m != PH3_PRING;
}

static void ph3_note_on(track_t *t, voice_t *v)
{
    (void)t;
    if (!v->s[2])
        v->s[2] = 0x3C6EF372 + (int32_t)v->age * 2654435;   /* the drift's noise, each voice its own */
}

static inline int32_t ph3_osc(uint32_t w, uint32_t ph, uint32_t inc, uint32_t pw)
{
    switch (w) {
    case 0:  return osc_saw(ph, inc);
    case 1:  return osc_pulse(ph, inc, pw);
    default: return osc_tri(ph);
    }
}

static void ph3_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    /* the stacks' offsets, semitones: the second and third oscillator against the first */
    static const int8_t OFS[PH3_NMODE][2] = {{0, 0}, {0, 0}, {-12, 12}, {7, -12}, {0, 0}, {0, 0}, {-12, 0}};
    const int16_t *p = t->p;
    uint32_t mode = (uint32_t)p[P_E0] % PH3_NMODE, w = (uint32_t)p[P_E4] % 3u, j, k, no;
    uint32_t ph[3], inc[3], phs = v->ph[2], incs, pw;
    int32_t target, base, frac, egp, cut, ic1 = v->s[0], ic2 = v->s[1], g[3], lsub, dg, det;
    int32_t env = m->envq15;
    tsvf_t flt;

    /* the drifts: a slow random walk each, kept within +-12 cents (1/4096 steps: 28 = 12 cents) */
    {
        int32_t ns = v->s[2] ? v->s[2] : 0x3C6EF372, amt = p[P_E3];
        for (k = 0; k < 3u; k++) {
            int32_t d = v->s[5 + k];
            d += ((int32_t)noise32(&ns) >> 28) - (d >> 6);
            v->s[5 + k] = clamp(d, -512, 512);
        }
        v->s[2] = ns;
        for (k = 0; k < 3u; k++)
            g[k] = v->s[5 + k] * amt / 2322;              /* +-28 (12 cents) at DRIFT 127 */
    }

    /* the pitch: PORTA glides; the envelope bends (EG INT: +-24 semitones at env 1) */
    target = m->pitch16 << 8;
    if (!p[P_E2] || !v->s[4])
        v->s[4] = target;
    else {
        int32_t tau = 1 + p[P_E2] * p[P_E2] * 1378 / (127 * 127);   /* blocks: up to 1 s */
        v->s[4] += (target - v->s[4]) / tau;
    }
    egp = (p[P_E7] * (env >> 3)) >> 9;                    /* 1/16 semitones: 63 x 4095 / 512 = 504 ~ 31 semis */
    egp = clamp(egp * 384 / 504, -384, 384);              /* +-24 semitones */
    base = (v->s[4] >> 8) + egp;
    frac = ((v->s[4] & 255) * 15) >> 8;
    det = p[P_E1];                                        /* DETUNE */
    no = mode == PH3_POLY || mode == PH3_PRING ? 1u : 3u;
    for (k = 0; k < no; k++) {
        int32_t pk = base, ct = 0;
        if (k) {
            pk += OFS[mode][k - 1] * 16;
            ct = (k == 1 ? 1 : -1) * det * (mode == PH3_SWARM ? 40 : 30) / 127;   /* up to +-30 cents, SWARM 40 */
        }
        inc[k] = cents_inc(clamp(pk, 0, 2047), ct, frac + m->fine + g[k]);
        ph[k] = v->ph[k];
    }
    if (mode == PH3_PRING)                                /* the ring partner: a fifth (+ DETUNE cents) above */
        incs = cents_inc(clamp(base + 7 * 16, 0, 2047), det * 30 / 127, frac + m->fine);
    else
        incs = cents_inc(clamp(base - 12 * 16, 0, 2047), 0, frac + m->fine);   /* SUB: an octave down */
    pw = 0x80000000u - (uint32_t)p[P_E5] * 13527440u;     /* 50 % .. 10 % */
    lsub = p[P_E6] * 200 >> 7;

    /* the filter: CUTOFF + EG INT x env + the host's modulation */
    cut = (p[P_E8] << 8) + ((p[P_E10] * (env >> 3)) >> 4) + clamp(m->cutoff, -(127 << 8), 127 << 8);
    tsvf_coef(&flt, clamp(cut, 0, 127 << 8), p[P_E9]);
    dg = 16 + p[P_E11] * 80 / 127;                        /* Q4: 1x .. 6x */

    for (j = 0; j < n; j++) {
        int32_t x, y;
        if (no == 1u) {
            x = ph3_osc(w, ph[0], inc[0], pw);
            ph[0] += inc[0];
            if (mode == PH3_PRING)
                x = phs < 0x80000000u ? x : -x;
        } else {
            int32_t a = ph3_osc(w, ph[0], inc[0], pw), b = ph3_osc(w, ph[1], inc[1], pw), c = ph3_osc(w, ph[2], inc[2], pw);
            ph[0] += inc[0], ph[1] += inc[1], ph[2] += inc[2];
            if (mode == PH3_URING)
                x = (a + ((b * (c >> 1)) >> 14)) >> 1;
            else
                x = (a + b + c) * 11 >> 5;                /* (about 1/3, a little hotter) */
        }
        if (mode != PH3_PRING)
            x += ((phs < 0x80000000u ? 20000 : -20000) * lsub) >> 7;
        phs += incs;
        y = vf_tanh((x * dg) >> 4);
        y = tsvf_lp(&flt, y, &ic1, &ic2);
        out[j] += voice_amp(soft_knee(clamp(y * 5 >> 2, -80000, 80000), 49000), m, j);
    }
    for (k = 0; k < no; k++)
        v->ph[k] = ph[k];
    v->ph[2] = no == 3u ? ph[2] : phs;
    v->s[0] = ic1;
    v->s[1] = ic2;
}

static const char *const N_PH3_MODE[] = {"POLY", "UNISON", "OCTAVE", "FIFTH", "UNI RNG", "POLY RNG", "SWARM"};
static const char *const N_PH3_WAVE[] = {"SAW", "SQR", "TRI"};
static const preset_t PH3_PRESETS[] = {
    /* name, {MODE DETUNE PORTA DRIFT, WAVE PW SUB EG.INT, CUTOFF PEAK EG.INT DRIVE}, {A D S R}, fenv, mono */
    {"KEYS POLY", {0, 0, 0, 30, 0, 0, 0, 0, 70, 30, 20, 20}, {0, 70, 80, 50}, 0, 0, FX(0, 30, 20, 0), PAT(0)},
    {"UNISON LEAD", {1, 60, 20, 40, 0, 0, 0, 0, 80, 40, 10, 40}, {0, 80, 100, 40}, 0, 1, FX(0, 30, 30, 0), PAT(0)},
    {"OCTAVE BASS", {2, 20, 0, 20, 1, 0, 60, 0, 50, 50, 30, 50}, {0, 60, 60, 20}, 0, 1, FX(0, 0, 0, 0), PAT(1)},
    {"FIFTH STAB", {3, 20, 0, 20, 0, 0, 0, 0, 64, 40, 34, 30}, {0, 50, 20, 30}, 0, 1, FX(0, 0, 40, 20), PAT(0)},
    {"RING BELL", {4, 40, 0, 10, 2, 0, 0, 0, 90, 20, 10, 10}, {0, 80, 30, 60}, 0, 1, FX(0, 0, 40, 30), PAT(0)},
    {"POLY RING", {5, 30, 0, 10, 1, 40, 0, 0, 84, 30, 10, 20}, {0, 70, 40, 50}, 0, 0, FX(0, 30, 30, 20), PAT(0)},
    {"HOOVER", {6, 90, 40, 40, 0, 0, 0, 0, 96, 20, 0, 24}, {0, 90, 110, 40}, 0, 1, FX(0, 80, 0, 30), PAT(0)},
    {"ZAP", {1, 30, 0, 20, 1, 30, 0, 50, 70, 60, 40, 60}, {0, 62, 0, 24}, 0, 1, FX(0, 0, 0, 0), PAT(1)},
};

static const engine_t ENG_PH3 = {
    .name = "PH-3",
    .page_title = {"VOICE", "OSC", "FILTER", 0},
    .edit = {
        {"MODE", F_ENUM, 0, PH3_NMODE - 1, 0, N_PH3_MODE, 0},
        {"DETUNE", F_PCT, 0, 127, 20, 0, 0},
        {"PORTA", F_PCT, 0, 127, 0, 0, 0},
        {"DRIFT", F_PCT, 0, 127, 30, 0, 0},
        {"WAVE", F_ENUM, 0, 2, 0, N_PH3_WAVE, 0},
        {"PW", F_PCT, 0, 127, 0, 0, 0},
        {"SUB", F_PCT, 0, 127, 0, 0, 0},
        {"EG INT", F_BIPCT, -64, 63, 0, 0, 0},
        {"CUTOFF", F_CUTOFF, 0, 127, 80, 0, 0},
        {"PEAK", F_PCT, 0, 127, 30, 0, 0},
        {"EG INT", F_BIPCT, -64, 63, 0, 0, 0},
        {"DRIVE", F_PCT, 0, 127, 20, 0, 0},
    },
    .presets = PH3_PRESETS,
    .npresets = NELEM(PH3_PRESETS),
    .note_on = ph3_note_on,
    .render = ph3_render,
    .poly = 3,
    .keep = 0xF3u,
    .knob = {P_E8, P_E9, P_E10, P_E1},
};
