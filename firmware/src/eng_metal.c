/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Phreak-o-Mat */
/* METAL (Phreak 2): RACK's machine of that name (eng_rack_x.c) as a synth voice: two-operator FM at a ratio that
 * is never whole, ring modulated by a third sine: long ringing bells, gongs, rails, cold dub chords.
 *
 *   modulator  sine at the note x RATIO, 0.7 .. 7.3 on a square curve (seldom a whole one: that is the metal)
 *   carrier    sine at the note, its phase pushed by the modulator; index = BASE + FM x envelope x velocity, the envelope
 *              falls from 1 to 0 in F.DEC (5 ms .. 8 s, to -40 dB): the strike rings dark after a bright start
 *   RING       crossfade to carrier x a third sine at 1.47 x RATIO: the partials leave the note's own
 *   BODY       the note's plain sine under it: how clearly a chord is heard as one
 *   STRIKE     a burst of noise of ~12 ms at the note's start
 *   DRIVE      tanh, gain 1 .. 8
 *   FILTER     the part's, STAB's (eng_stab.c stab_post: CUTOFF RESO ENV DRIVE, its AD-R envelope, TYPE)
 *
 * High notes: the index falls with the modulator's pitch past ~5 kHz, so the sidebands do not fold back as noise.
 * Voice state: ph[0] carrier, ph[1] modulator, s[4] the ring's phase; s[0] the index's envelope, s[1] STRIKE's (Q24);
 * s[2], s[3] the DC blocker; s[6] STRIKE's noise. The part's (its engine memory): stab_part_t. */

static int32_t metal_tau(int32_t d)                      /* F.DEC -> the time constant in blocks (stab_tau's way) */
{
    int32_t ms = 5 + d * d * 7995 / (127 * 127);
    int32_t tau = FE_T((ms * 300 + 500) / 1000);
    return tau < 1 ? 1 : tau;
}

static void metal_note_on(track_t *t, voice_t *v)
{
    stab_part_t *sp = stab_part_of(t);
    if (sp)                                              /* the part's filter envelope: from the start */
        sp->env = t->p[VF_ATK] ? 0 : VF_ENV1 | VF_DONE;
    v->ph[1] = 0;
    v->s[0] = v->s[1] = STAB_ENV1;
    v->s[2] = v->s[3] = v->s[4] = 0;
    v->s[6] = (int32_t)(v->age * 0x9E3779B9u) | 1;
}

static void metal_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t inc = m->inc, ph0 = v->ph[0], ph1 = v->ph[1], ph2 = (uint32_t)v->s[4], i;
    uint32_t r = 181u + (uint32_t)(p[P_E0] * p[P_E0]) * 1700u / 16129u;                  /* Q8 */
    uint32_t i1 = inc >> 8, i2, r2 = r * 377u >> 8, nz = (uint32_t)v->s[6];
    int32_t vel = v->vel ? v->vel : 100;
    int32_t e0 = v->s[0], e1 = e0 - e0 / metal_tau(p[P_E3]), c0 = v->s[1], c1 = c0 - (c0 >> 2);
    int32_t base = p[P_E4] * p[P_E4] * 1024 / (127 * 127), amt = p[P_E1] * p[P_E1] / 127 * 2048 / 127 * vel / 127, k0, k1;
    int32_t ring = p[P_E2] * 258, body = p[P_E5] * 258, dg = 16 + p[P_E6] * p[P_E6] * 112 / (127 * 127);
    int32_t stk = p[P_E7] * p[P_E7] * 2, fx1 = v->s[2], fhp = v->s[3], mix = 32767 - (body >> 2);
    stab_part_t *sp = stab_part_of(t);

    i1 = i1 > 0x70000000u / r ? 0x70000000u : i1 * r;    /* (below half the sample rate) */
    i2 = (inc >> 8) > 0x78000000u / r2 ? 0x78000000u : (inc >> 8) * r2;
    v->s[0] = e1;
    v->s[1] = c1;
    /* the index at the block's start and end (Q8 radians: BASE 0 .. 4, FM 0 .. 8), as a phase step per modulator sample */
    k0 = base + ((amt * (e0 >> 12)) >> 12);
    k1 = base + ((amt * (e1 >> 12)) >> 12);
    if (i1 > 0x1D000000u) {                              /* (5 kHz) */
        int32_t q = (int32_t)(0x1D000000u / (i1 >> 8));   /* Q8 */
        k0 = (k0 * q) >> 8;
        k1 = (k1 * q) >> 8;
    }
    k0 = (k0 * STAB_PM_K) >> 8;
    k1 = (k1 * STAB_PM_K) >> 8;
    for (i = 0; i < n; i++) {
        int32_t k = k0 + (((k1 - k0) * (int32_t)i) >> CTL_LOG2);
        int32_t s = sine_i(ph0 + (uint32_t)mul_wrap(sine_i(ph1), k));
        if (ring)
            s += mulq15(mulq15(s, sine_i(ph2)) - s, ring);
        if (body)
            s = mulq15(s, mix) + (mulq15(sine_i(ph0), body) >> 1);
        if (stk) {
            nz ^= nz << 13;
            nz ^= nz >> 17;
            nz ^= nz << 5;
            s += mulq15((int32_t)nz >> 16, mulq15((c0 + ((c1 - c0) >> CTL_LOG2) * (int32_t)i) >> 9, stk));
        }
        fhp += s - fx1 - (fhp >> 9);                     /* DC blocker (~14 Hz): RING near a whole ratio has some */
        fx1 = s;
        out[i] += voice_amp(vf_tanh((clamp(fhp, -32767, 32767) * dg) >> 4), m, i);
        ph0 += inc;
        ph1 += i1;
        ph2 += i2;
    }
    if (sp && m->cutoff > sp->cut)                       /* the host's cutoff modulation, for the part's filter */
        sp->cut = m->cutoff;
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->s[2] = fx1;
    v->s[3] = fhp;
    v->s[4] = (int32_t)ph2;
    v->s[6] = (int32_t)nz;
}

static const preset_t METAL_PRESETS[] = {
    /* name, {RATIO, FM, RING, F.DEC, BASE, BODY, DRIVE, STRIKE, CUTOFF, RESO, ENV, F.DRIVE, F.ATK, F.DEC, F.REL, TYPE}, {A D S R} */
    {"COLD DUB", {58, 84, 40, 44, 38, 62, 40, 20, 84, 40, 14, 0, 0, 66, 60, VF_LP12}, {0, 98, 20, 94}, 0, 0, FX(0, 0, 72, 34), PAT(6)},
    {"ANVIL", {70, 96, 64, 46, 30, 48, 60, 50, 112, 20, 0, 0, 0, 60, 50, VF_LP12}, {0, 106, 0, 104}, 0, 0, FX(0, 0, 40, 26), PAT(6)},
    {"RAIL STAB", {92, 100, 50, 36, 40, 60, 90, 40, 86, 60, 24, 30, 0, 52, 50, VF_LP24}, {0, 94, 0, 90}, 0, 0, FX(0, 0, 56, 18), PAT(6)},
    {"GLASS", {84, 76, 20, 60, 26, 76, 10, 14, 127, 0, 0, 0, 0, 60, 50, VF_OFF}, {0, 110, 0, 108}, 0, 0, FX(0, 20, 48, 46), PAT(6)},
    {"GONG PAD", {44, 92, 50, 100, 52, 52, 24, 0, 84, 24, 20, 0, 60, 96, 80, VF_LP12}, {40, 120, 60, 112}, 0, 0, FX(0, 30, 40, 70), PAT(6)},
    {"PIPE PLUCK", {52, 84, 70, 34, 30, 72, 50, 60, 100, 30, 0, 0, 0, 60, 50, VF_LP12}, {0, 98, 0, 96}, 0, 0, FX(0, 0, 60, 24), PAT(6)},
    {"TUBE BASS", {30, 84, 10, 34, 40, 100, 50, 12, 62, 50, 26, 20, 0, 56, 40, VF_LP24}, {0, 92, 40, 60}, 0, 1, FX(0, 0, 0, 0), PAT(6)},
    {"SCRAP", {110, 120, 90, 50, 60, 30, 90, 80, 90, 40, 0, 30, 0, 60, 50, VF_BP}, {0, 100, 0, 98}, 0, 0, FX(16, 0, 50, 20), PAT(6)},
};

/* the chord and the spread each preset plays with (core.h preset_x_t, + 1): single notes, but COLD DUB (MIN7, OPEN) */
static const preset_x_t METAL_PRESET_X[] = {
    {7 + 1, 1 + 1, 60 + 1}, {0 + 1, 0 + 1, 30 + 1}, {0 + 1, 0 + 1, 30 + 1}, {0 + 1, 0 + 1, 40 + 1},
    {0 + 1, 0 + 1, 80 + 1}, {0 + 1, 0 + 1, 30 + 1}, {0 + 1, 0 + 1, 0 + 1}, {0 + 1, 0 + 1, 40 + 1},
};

static const engine_t ENG_METAL = {
    .name = "METAL",
    .page_title = {"METAL", "TONE", "FILTER", "F.ENV"},
    .edit = {
        {"RATIO", F_PCT, 0, 127, 58, 0, 0},
        {"FM", F_PCT, 0, 127, 84, 0, 0},
        {"RING", F_PCT, 0, 127, 40, 0, 0},
        {"F.DEC", F_PCT, 0, 127, 44, 0, 0},
        {"BASE", F_PCT, 0, 127, 38, 0, 0},
        {"BODY", F_PCT, 0, 127, 62, 0, 0},
        {"DRIVE", F_PCT, 0, 127, 40, 0, 0},
        {"STRIKE", F_PCT, 0, 127, 20, 0, 0},
        VF_EDITS(VF_LP12, 84, 40),
    },
    .presets = METAL_PRESETS,
    .npresets = NELEM(METAL_PRESETS),
    .note_on = metal_note_on,
    .render = metal_render,
    .block = stab_block,
    .post = stab_post,
    .mem = sizeof(stab_part_t),
    .knob = {P_E0, P_E1, P_E2, P_E8},
};
