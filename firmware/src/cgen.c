/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Phreak-o-Mat */
/* CHORD GEN (Phreak): each track's chord generator, after its sequencer (SEQ > CHORD GEN, params.c cg_set: not track
 * parameters). Included by seq.c after chord.c; runs in the audio ISR with the sequencer (events_block: cgen_block).
 *   GEN       OFF / ON (a kit, DRUM or TDRUM: never; its pages hidden);
 *   RATE      every 1/16 .. 4 bars of the tempo (the sequencer's own time: BPM, or the external clock's) a tick;
 *   DENS      at a tick a new chord comes with this chance (100 %: always; otherwise the one sounding goes on);
 *   JIT       .. that late, at random, up to half a tick (0: on the tick);
 *   SPRD      the scale degrees it picks from, above the track's ROOT: 1 (0: the tonic alone) .. 15 (two octaves);
 *   BIAS      - towards the low degrees (the tonic), + towards the high ones;
 *   DJVU      DEJA VU, the loop of LEN (1..16) degrees it remembers: 0 every one new; up to 64 fewer and fewer new
 *             (64: the loop as it is, locked); above, the locked loop played in a more and more random order;
 *   OCT       the octave of the tonic (-2..+2 around C4 + ROOT);
 *   VLEAD     ON: of the chord's inversions the one closest to the chord before (its mean pitch): smooth changes.
 * The chord on a degree: the track's CHRD (OFF: DIA3, the scale's triad) and VOIC, in its SCALE and ROOT (chord.c
 * chord_make_m: MONO / LEGATO / UNISON play the root). A chord sounds until the next one, PLAY's stop or GEN OFF; the
 * track's own steps and keys play as well. The loops are the project's (project.c PB_CGEN). */
#define CG_LOOP 16u

typedef struct {
    uint8_t loop[CG_LOOP];       /* the remembered degrees + 1 (0: none yet); the project keeps them */
    uint8_t at;                  /* the loop's place now */
    uint8_t on;                  /* it sounds on its track (GEN ON, not a kit) */
    uint8_t n, note[CHORD_MAX];  /* the chord sounding */
    uint32_t ph;                 /* the tick's phase (2^32: a tick; 0xFFFFFFFF: PLAY, the first at once) */
    uint32_t wait;               /* JIT: samples until the chord comes (0: none waiting) */
    uint32_t rnd;                /* its xorshift */
    int32_t mean;                /* the last chord's mean pitch x 16 (VLEAD; 0: none) */
} cgen_t;
static cgen_t cgs[NTRK];

/* the settings' defaults (power-on, a project without them) */
static void cgen_defaults(uint32_t k)
{
    uint32_t i;
    for (i = 0; i < CG_N; i++)
        cg_set[k % NTRK][i] = CGP[i].def;
    memset(cgs[k % NTRK].loop, 0, CG_LOOP);
}

static uint32_t cg_r16(cgen_t *c)                       /* 0..65535 */
{
    uint32_t x = c->rnd ? c->rnd : 0x2545F491u + 0x9E3779B9u * (uint32_t)(c - cgs);
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    c->rnd = x;
    return x >> 16;
}

/* track k's chord off (GEN OFF, PLAY's stop) */
static void cgen_release(uint32_t k)
{
    cgen_t *c = &cgs[k];
    uint32_t i;
    for (i = 0; i < c->n; i++)
        trk_note_off(&trk[k], c->note[i]);
    c->n = 0;
    c->wait = 0;
}

/* a degree from SPRD and BIAS: 0..span-1 */
static uint32_t cg_degree(cgen_t *c, const int16_t *s)
{
    uint32_t span = 1u + (uint32_t)clamp(s[CG_SPRD], 0, 127) * 14u / 127u, r = cg_r16(c), k, i;
    int32_t b = s[CG_BIAS];
    k = 1u + (uint32_t)(b < 0 ? -b : b) / 16u;           /* 1..5: how strong the pull */
    if (b < 0)                                          /* r^k: towards 0 (the tonic) */
        for (i = 1; i < k; i++)
            r = r * r >> 16;
    else if (b > 0) {                                   /* 1 - (1 - r)^k: towards the top */
        uint32_t q = 65535u - r;
        for (i = 1; i < k; i++)
            q = q * q >> 16;
        r = 65535u - q;
    }
    return r * span >> 16;
}

/* the next degree, DEJA VU and LEN: the loop's place on (or a random place), a new degree there by chance */
static uint32_t cg_next(cgen_t *c, const int16_t *s)
{
    uint32_t len = (uint32_t)clamp(s[CG_LEN], 1, (int32_t)CG_LOOP), dj = (uint32_t)clamp(s[CG_DJVU], 0, 127);
    if (dj > 64u && cg_r16(c) < (dj - 64u) * 65535u / 63u)
        c->at = (uint8_t)(cg_r16(c) * len >> 16);       /* above 64: somewhere in the loop */
    else
        c->at = (uint8_t)((c->at + 1u) % len);
    if (!c->loop[c->at] || (dj < 64u && cg_r16(c) < (64u - dj) * 65535u / 64u))
        c->loop[c->at] = (uint8_t)(cg_degree(c, s) + 1u);
    return c->loop[c->at] - 1u;
}

/* degree d of track t's scale above its tonic (OCT, ROOT): its note */
static uint32_t cg_note(const track_t *t, const int16_t *s, uint32_t d)
{
    uint32_t mask = scale_mask(t), deg[12], c = 0, i;
    int32_t n;
    if (mask == 0xFFFu)
        mask = SCALE_MASK[1];                           /* CHR: the major scale of ROOT (as chord.c's DIA) */
    for (i = 0; i < 12u; i++)
        if ((mask >> i) & 1u)
            deg[c++] = i;
    n = 60 + t->p[P_ROOT] + 12 * clamp(s[CG_OCT], -2, 2) + (int32_t)deg[d % c] + 12 * (int32_t)(d / c);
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

/* a new chord on track k: the next degree, its chord, VLEAD; the one before off, this one on */
static void cg_play(uint32_t k)
{
    track_t *t = &trk[k];
    cgen_t *c = &cgs[k];
    const int16_t *s = cg_set[k];
    uint8_t out[CHORD_MAX];
    int32_t r, sum = 0;
    uint16_t mask;
    uint32_t mode = (uint32_t)t->p[P_CHRD], n, i;
    n = chord_make_m(t, cg_note(t, s, cg_next(c, s)), mode ? mode : CH_DIA3, out, &r, &mask);
    if (s[CG_VLEAD])
        cg_lead(c, out, n);
    cgen_release(k);
    for (i = 0; i < n; i++) {
        c->note[i] = out[i];
        sum += out[i];
        trk_note_on(t, out[i], 100);
    }
    c->n = (uint8_t)n;
    c->mean = sum * 16 / (int32_t)(n ? n : 1u);
    chord_keep(t, r, mask, out, n);
}

/* PLAY: each from its loop's start, the first tick at once */
static void cgen_start(void)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++) {
        cgs[k].ph = 0xFFFFFFFFu;
        cgs[k].at = (uint8_t)(clamp(cg_set[k][CG_LEN], 1, (int32_t)CG_LOOP) - 1);
        cgs[k].wait = 0;
        cgs[k].mean = 0;
    }
}
static void cgen_stop(void)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++)
        cgen_release(k);
}

/* a block of n samples of the sequencer's time (events_block: seq_n) */
static void cgen_block(uint32_t n)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++) {
        cgen_t *c = &cgs[k];
        const int16_t *s = cg_set[k];
        uint32_t on = s[CG_ON] && !chord_kit(&trk[k]) && !drum_track(&trk[k]);
        if (on != c->on) {                              /* GEN switched (or the engine a kit now): its chord off */
            cgen_release(k);
            c->on = (uint8_t)on;
            c->mean = 0;
        }
        if (!on || !song.playing || !n)
            continue;
        if (c->wait) {                                  /* JIT: a chord on its way (the grid runs on) */
            if (c->wait > n)
                c->wait -= n;
            else {
                c->wait = 0;
                cg_play(k);
            }
        }
        {
            uint32_t ri = (uint32_t)clamp(s[CG_RATE], 0, (int32_t)NELEM(CGRATE_Q) - 1);
            uint32_t cyc = beat_samples() * CGRATE_Q[ri][0] / CGRATE_Q[ri][1], old = c->ph;
            cyc = cyc ? cyc : 1u;
            if (old == 0xFFFFFFFFu)
                c->ph = 0;                              /* (PLAY: the first tick at once) */
            else {
                c->ph += (0xFFFFFFFFu / cyc) * n;
                if (c->ph >= old)
                    continue;                           /* no tick in this block */
            }
            if (cg_r16(c) * 127u > (uint32_t)clamp(s[CG_DENS], 0, 127) * 65535u)
                continue;                               /* DENS: none this time */
            if (c->wait) {                              /* (a late one still due: it comes now) */
                c->wait = 0;
                cg_play(k);
            }
            if (s[CG_JIT] > 0) {
                c->wait = (uint32_t)((uint64_t)(cyc / 2u) * (uint32_t)s[CG_JIT] / 127u * cg_r16(c) >> 16);
                if (c->wait)
                    continue;
            }
            cg_play(k);
        }
    }
}
