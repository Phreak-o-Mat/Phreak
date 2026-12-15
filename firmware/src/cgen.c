/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Phreak-o-Mat */
/* CHORD GEN (Phreak): each track's chord generator, after its sequencer (SEQ > CHORD GEN, params.c cg_set: not track
 * parameters), as the browser prototype (Stab Machine). Included by seq.c after chord.c; runs in the audio ISR with the
 * sequencer (events_block: cgen_block).
 * A loop of 16 slots, each three dice: TRIG, PITCH, ACCENT (0..255). On every tick of RATE (1/16 .. 4 bars of the
 * sequencer's tempo) the next slot of LEN plays:
 *   DENS      the slot sounds when its TRIG die is under DENS (x 0.9): more density, more of the same slots sound;
 *   SPRD      how far its PITCH die moves it from BIAS; BIAS the middle (0: the tonic .. 100 %: the octave): the degree
 *             of the track's scale (0..7, 7 the octave) = BIAS + (PITCH - 1/2) x SPRD x 1.6;
 *   ACCENT    its die above 0.7: velocity 127, else 89;
 *   DJVU      DEJA VU: free (SEQ FREE) each slot is thrown again with the chance 1 - DJVU x 0.98 as it comes
 *             (100 %: the loop nearly stays); SEQ LOCK: never;
 *   ROLL      OCT+ on a CHORD GEN page: all 16 slots thrown again and the sequence locked; OCT-: LOCK / FREE;
 *   ROTATE    OCT- held, OCT+ pressed: the loop's LEN slots a step later (the last comes first); OCT+ held, OCT-
 *             pressed: a step earlier (the first goes last). The dice move, the playhead stays;
 *   ROOT OCT  the tonic (the track's ROOT, C3 + 12 x OCT);
 *   VLEAD     ON: of the chord's inversions the one closest to the chord before (smooth changes);
 *   JIT       a chord up to half a tick late, at random.
 * DENS, SPRD and BIAS shape the dice without throwing them: a locked sequence changes with them and comes back. The
 * chord on the degree: the track's CHRD (OFF: DIA3, the scale's triad) and VOIC (chord.c chord_make_m; MONO / LEGATO /
 * UNISON play its root). It sounds for one tick (the next lets it go; the sound's release follows), PLAY's stop or GEN
 * OFF let it go too. The dice are the project's (project.c PB_CGEN). */
#define CG_LOOP 16u
#define CG_MEM (3u * CG_LOOP)    /* the project's bytes: TRIG PITCH ACCENT of each slot */

typedef struct {
    uint8_t mem[CG_LOOP][3];     /* each slot's dice: TRIG, PITCH, ACCENT */
    uint8_t at;                  /* the slot played last (the next: at + 1 of LEN) */
    uint8_t on;                  /* it sounds on its track (GEN ON, not a kit) */
    uint8_t n, note[CHORD_MAX];  /* the chord sounding */
    uint8_t vel;                 /* (JIT: the waiting chord's) */
    uint32_t ph;                 /* the tick's phase (2^32: a tick; 0xFFFFFFFF: PLAY, the first at once) */
    uint32_t wait;               /* JIT, SWING: samples until the chord comes (0: none waiting) */
    uint32_t tk;                 /* (Phreak) ticks since PLAY: SWING's place on the track's step grid */
    uint32_t rnd;                /* its xorshift */
    int32_t mean;                /* the last chord's mean pitch x 16 (VLEAD; 0: none) */
    int8_t deg;                  /* (JIT: the waiting chord's degree; -1: none) */
} cgen_t;
static cgen_t cgs[NTRK];

static uint32_t cg_r16(cgen_t *c)                       /* 0..65535 */
{
    uint32_t x = c->rnd ? c->rnd : 0x2545F491u + 0x9E3779B9u * (uint32_t)(c - cgs);
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    c->rnd = x;
    return x >> 16;
}
static void cg_throw(cgen_t *c, uint32_t i)            /* slot i's three dice */
{
    c->mem[i][0] = (uint8_t)(cg_r16(c) >> 8);
    c->mem[i][1] = (uint8_t)(cg_r16(c) >> 8);
    c->mem[i][2] = (uint8_t)(cg_r16(c) >> 8);
}

/* the settings' defaults and a sequence thrown (power-on, a project without them) */
static void cgen_defaults(uint32_t k)
{
    uint32_t i;
    k %= NTRK;
    for (i = 0; i < CG_N; i++)
        if (i != CG_ROOT)                               /* (ROOT: the track's) */
            cg_set[k][i] = CGP[i].def;
    for (i = 0; i < CG_LOOP; i++)
        cg_throw(&cgs[k], i);
}

/* track k's chord off (a new tick, GEN OFF, PLAY's stop) */
static void cgen_release(uint32_t k)
{
    cgen_t *c = &cgs[k];
    uint32_t i;
    for (i = 0; i < c->n; i++)
        trk_note_off(&trk[k], c->note[i]);
    c->n = 0;
}

/* ROLL (OCT+): all slots thrown again, the sequence locked, the loop from its start at the next tick */
static void cgen_roll(uint32_t k)
{
    uint32_t i;
    k %= NTRK;
    for (i = 0; i < CG_LOOP; i++)
        cg_throw(&cgs[k], i);
    cgs[k].at = (uint8_t)(clamp(cg_set[k][CG_LEN], 1, (int32_t)CG_LOOP) - 1);
    cg_set[k][CG_LOCK] = 1;
}

/* ROTATE: the first LEN slots of track k a step later (dir > 0: slot i's dice to i + 1, the last's to 0) or earlier */
static void cgen_rotate(uint32_t k, int dir)
{
    cgen_t *c = &cgs[k % NTRK];
    uint32_t len = (uint32_t)clamp(cg_set[k % NTRK][CG_LEN], 1, (int32_t)CG_LOOP), i, j;
    uint8_t t[3];
    if (len < 2u)
        return;
    i = dir > 0 ? len - 1u : 0u;
    for (j = 0; j < 3u; j++)
        t[j] = c->mem[i][j];
    if (dir > 0)
        for (i = len - 1u; i > 0u; i--)
            for (j = 0; j < 3u; j++)
                c->mem[i][j] = c->mem[i - 1u][j];
    else
        for (i = 0; i + 1u < len; i++)
            for (j = 0; j < 3u; j++)
                c->mem[i][j] = c->mem[i + 1u][j];
    i = dir > 0 ? 0u : len - 1u;
    for (j = 0; j < 3u; j++)
        c->mem[i][j] = t[j];
}

/* does slot m sound (DENS), its degree 0..7 (SPRD, BIAS) */
static int cg_sounds(const int16_t *s, const uint8_t *m)
{
    return (uint32_t)m[0] * 127u * 10u < (uint32_t)clamp(s[CG_DENS], 0, 127) * 255u * 9u;
}
static uint32_t cg_degree(const int16_t *s, const uint8_t *m)
{
    int32_t v = clamp(s[CG_BIAS], 0, 127) * 65536 / 127 +
                ((int32_t)m[1] * 65536 / 255 - 32768) * clamp(s[CG_SPRD], 0, 127) / 127 * 16 / 10;
    v = clamp(v, 0, 65536);
    return (uint32_t)(v * 7 + 32768) >> 16;
}

/* degree d of track t's scale above its tonic (ROOT, OCT, C3): its note */
static uint32_t cg_note(const track_t *t, const int16_t *s, uint32_t d)
{
    uint32_t mask = scale_mask(t), deg[12], c = 0, i;
    int32_t n;
    if (mask == 0xFFFu)
        mask = SCALE_MASK[2];                           /* CHR: the minor scale of ROOT (the prototype's) */
    for (i = 0; i < 12u; i++)
        if ((mask >> i) & 1u)
            deg[c++] = i;
    n = 48 + t->p[P_ROOT] + 12 * clamp(s[CG_OCT], -2, 2) + (int32_t)deg[d % c] + 12 * (int32_t)(d / c);
    while (n > 108)
        n -= 12;
    return (uint32_t)clamp(n, 12, 127);
}

/* VLEAD: of out's inversions (its lowest notes an octave up, or its highest down) the one whose mean is closest to
 * the chord before; out ascending, n notes */
static void cg_lead(const cgen_t *c, uint8_t *out, uint32_t n)
{
    int32_t best = 0x7FFFFFFF, bk = 0, k, i, j, sum, v[CHORD_MAX];
    if (n < 2u || !c->mean)
        return;
    for (k = -(int32_t)n + 1; k < (int32_t)n; k++) {
        for (i = 0, sum = 0; i < (int32_t)n; i++) {
            v[i] = out[i] + (k > 0 && i < k ? 12 : k < 0 && i >= (int32_t)n + k ? -12 : 0);
            sum += v[i];
        }
        for (i = 0; i < (int32_t)n && v[i] >= 12 && v[i] <= 120; i++)
            ;
        if (i < (int32_t)n)
            continue;
        sum = sum * 16 / (int32_t)n - c->mean;
        sum = sum < 0 ? -sum : sum;
        if (sum < best) {
            best = sum;
            bk = k;
        }
    }
    for (i = 0; i < (int32_t)n; i++)
        v[i] = out[i] + (bk > 0 && i < bk ? 12 : bk < 0 && i >= (int32_t)n + bk ? -12 : 0);
    for (i = 1; i < (int32_t)n; i++)                    /* ascending again */
        for (j = i; j > 0 && v[j - 1] > v[j]; j--) {
            int32_t x = v[j];
            v[j] = v[j - 1];
            v[j - 1] = x;
        }
    for (i = 0; i < (int32_t)n; i++)
        out[i] = (uint8_t)v[i];
}

/* the chord on degree d, velocity vel, on track k */
static __attribute__((noinline)) void cg_play(uint32_t k, uint32_t d, uint32_t vel)   /* (a tick's, not the ISR's every block) */
{
    track_t *t = &trk[k];
    cgen_t *c = &cgs[k];
    const int16_t *s = cg_set[k];
    uint8_t out[CHORD_MAX];
    int32_t r, sum = 0;
    uint16_t mask;
    uint32_t mode = (uint32_t)t->p[P_CHRD], n, i;
    n = chord_make_m(t, cg_note(t, s, d), mode ? mode : CH_DIA3, out, &r, &mask);
    if (s[CG_VLEAD])
        cg_lead(c, out, n);
    cgen_release(k);
    for (i = 0; i < n; i++) {
        c->note[i] = out[i];
        sum += out[i];
        trk_note_on(t, out[i], (uint8_t)vel);
    }
    c->n = (uint8_t)n;
    c->mean = sum * 16 / (int32_t)(n ? n : 1u);
    chord_keep(t, r, mask, out, n);
}

/* a tick: the chord before off, the next slot (DEJA VU may throw it again), its chord if it sounds */
static void cg_tick(uint32_t k, uint32_t cyc)
{
    cgen_t *c = &cgs[k];
    const int16_t *s = cg_set[k];
    uint32_t len = (uint32_t)clamp(s[CG_LEN], 1, (int32_t)CG_LOOP);
    const uint8_t *m;
    if (c->deg >= 0) {                                  /* (a late one still due: it comes now) */
        cg_play(k, (uint32_t)c->deg, c->vel);
        c->deg = -1;
    }
    c->wait = 0;
    c->tk++;
    cgen_release(k);
    c->at = (uint8_t)((c->at + 1u) % len);
    if (!s[CG_LOCK] && cg_r16(c) >= (uint32_t)clamp(s[CG_DJVU], 0, 127) * 65535u / 127u * 98u / 100u)
        cg_throw(c, c->at);
    m = c->mem[c->at];
    if (!cg_sounds(s, m))
        return;
    c->deg = (int8_t)cg_degree(s, m);
    c->vel = m[2] * 10u > 255u * 7u ? 127u : 89u;
    if (s[CG_JIT] > 0)
        c->wait = (uint32_t)((uint64_t)(cyc / 2u) * (uint32_t)s[CG_JIT] / 127u * cg_r16(c) >> 16);
    {   /* (Phreak) SWING: a tick on an odd step of the grid comes as late as the sequencer's odd steps (core.h
         * swing_step_len); up to 0.9.164 straight: off the swung drums by up to ~14 ms. The grid: 1/16, or the track's
         * own DIV when finer */
        uint32_t per = div_samples((uint32_t)trk[k].p[P_SDIV]), q16 = div_samples(2u);
        per = per < q16 ? per : q16;
        uint64_t pos = (uint64_t)(c->tk - 1u) * cyc;
        if (per && track_swing(&trk[k]) && pos % per == 0u && (pos / per) & 1u)
            c->wait += (uint32_t)(track_swing(&trk[k]) * (int32_t)per / 250);
    }
    if (!c->wait) {
        cg_play(k, (uint32_t)c->deg, c->vel);
        c->deg = -1;
    }
}

/* PLAY: each from its loop's start, the first tick at once */
static void cgen_start(void)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++) {
        cgs[k].ph = 0xFFFFFFFFu;
        cgs[k].at = (uint8_t)(clamp(cg_set[k][CG_LEN], 1, (int32_t)CG_LOOP) - 1);
        cgs[k].wait = 0;
        cgs[k].tk = 0;
        cgs[k].deg = -1;
        cgs[k].mean = 0;
    }
}
static void cgen_stop(void)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++) {
        cgen_release(k);
        cgs[k].wait = 0;
        cgs[k].deg = -1;
    }
}

/* a block of n samples of the sequencer's time (events_block: seq_n) */
static void cgen_block(uint32_t n)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++) {
        cgen_t *c = &cgs[k];
        const int16_t *s = cg_set[k];
        uint32_t on = s[CG_ON] && !chord_kit(&trk[k]) && !drum_track(&trk[k]);
        uint32_t ri, cyc, old;
        if (on != c->on) {                              /* GEN switched (or the engine a kit now): its chord off */
            cgen_release(k);
            c->on = (uint8_t)on;
            c->mean = 0;
            c->wait = 0;
            c->deg = -1;
        }
        if (!on || !song.playing || !n)
            continue;
        ri = (uint32_t)clamp(s[CG_RATE], 0, (int32_t)NELEM(CGRATE_Q) - 1);
        cyc = beat_samples() * CGRATE_Q[ri][0] / CGRATE_Q[ri][1];
        cyc = cyc ? cyc : 1u;
        if (c->wait) {                                  /* JIT: a chord on its way (the grid runs on) */
            if (c->wait > n)
                c->wait -= n;
            else {
                c->wait = 0;
                if (c->deg >= 0)
                    cg_play(k, (uint32_t)c->deg, c->vel);
                c->deg = -1;
            }
        }
        old = c->ph;
        if (old == 0xFFFFFFFFu)
            c->ph = 0;                                  /* (PLAY: the first tick at once) */
        else {
            c->ph += (0xFFFFFFFFu / cyc) * n;
            if (c->ph >= old)
                continue;                               /* no tick in this block */
        }
        cg_tick(k, cyc);
    }
}
