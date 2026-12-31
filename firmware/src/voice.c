/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Voice allocation, envelopes, LFO and per-track rendering.
 * Runs in the audio ISR.
 *
 * Each synth part has its own NVOICE voices (so MONO / LEGATO / UNISON keep using
 * v[0..]), but only VBUDGET of all the parts' voices sound at once: a part that starts
 * a voice while the budget is full takes one from any part (voice_victim): the oldest
 * released voice, else the oldest extra UNISON voice, else the oldest held voice of a
 * POLY part that is not its lowest note. A voice taken from another part fades out
 * over one block (stage 4: the envelope goes to 0, the block's amplitude ramp
 * declicks it); one of the part's own is restarted in place, as before. Extra UNISON
 * voices only start when there is room. */
static uint32_t vage;                                   /* voice ages: one clock for every part */
/* Phreak: three LFOs per track, one set of rules (params.c LFO_ID: each one's parameters). LFO 1 is Felucca's (its
 * state the lfo_* fields, its S&H drawn after the parts from the shared generator as before; its fixed depths LFO 1 FIX
 * in track_render); LFO 2 and LFO 3 (lx[]) draw their S&H from their own xorshift, so the shared sequence and every
 * render without them stay as they were. Each: RATE or SYNC (a note value of the tempo, up to 16 bars, dotted,
 * triplets), WAVE (SIN TRI SAW SQR S&H, SRND: from the cycle before's S&H to this one's, EXP+ / EXP-: an exponential
 * rise / fall over the cycle), PHS (where a retrigger starts it), FADE (in after a fresh phrase), TRIG (NOTE: a fresh
 * phrase restarts it, FREE never, BAR each bar's first beat while playing), POL (BI, UNI 0..1), MODE (LOOP; ONE: one
 * cycle, then it holds its last value until restarted; ONE with FREE restarts on a fresh phrase too), STEP (the cycle
 * in STEP equal steps: the wave held on each), and DEST / DEPTH (mod.c lfo_slot: where it goes). Defaults (LOOP, STEP
 * OFF, DEST OFF): LFO 1 as before, bit for bit; LFO 2 and 3 do nothing */
enum { LK_RATE, LK_WAVE, LK_PHASE, LK_FADE, LK_SYNC, LK_TRIG, LK_POL, LK_MODE, LK_DEST, LK_DEPTH, LK_STEP };
#define LP(t, n, k) ((t)->p[LFO_ID[n][k]])
enum { LT_NOTE, LT_FREE, LT_BAR };

/* (exp(-4 u) - e^-4) / (1 - e^-4) x 32767, u = 0, 1/32 .. 1: EXP- falls along it, EXP+ rises along it backwards */
static const int16_t LFO_EXP[33] = {32767, 28845, 25384, 22329, 19634, 17255, 15155, 13303, 11668, 10225, 8952, 7828,
                                    6836, 5961, 5189, 4507, 3906, 3375, 2907, 2493, 2129, 1807, 1522, 1272, 1050, 855,
                                    683, 531, 397, 278, 174, 81, 0};
static int32_t lfo_exp(uint32_t ph)
{
    uint32_t i = ph >> 27, f = (ph >> 11) & 0xFFFFu;
    return LFO_EXP[i] + (((LFO_EXP[i + 1] - LFO_EXP[i]) * (int32_t)f) >> 16);
}

/* WAVE w at phase ph (bipolar Q15); rnd: this cycle's S&H draw, prev: the cycle before's value (SRND) */
static int32_t lfo_shape(uint32_t w, uint32_t ph, uint32_t rnd, int32_t prev)
{
    switch (w) {
    case 1:
        return osc_tri(ph);
    case 2:
        return (int32_t)(ph >> 16) - 32768;
    case 3:
        return ph < 0x80000000u ? 32767 : -32767;
    case 4:                                             /* (Phreak: none drawn yet: 0, as SRND) */
        return rnd ? (int32_t)(rnd >> 16) - 32768 : 0;
    case 5: {                                           /* SRND: as the matrix's SLEW */
        int32_t cur = rnd ? (int32_t)(rnd >> 16) - 32768 : 0;
        return prev + (((cur - prev) * (int32_t)(ph >> 17)) >> 15);
    }
    case 6:
        return 2 * lfo_exp(~ph) - 32767;
    case 7:
        return 2 * lfo_exp(ph) - 32767;
    default:
        return osc_sine(ph);
    }
}

/* LFO n's value at phase ph (STEP, WAVE, POL), before its FADE */
static int32_t lfo_value(const track_t *t, uint32_t n, uint32_t ph, uint32_t rnd, int32_t prev)
{
    uint32_t st = (uint32_t)LP(t, n, LK_STEP), w;
    if (st && st < NELEM(LSTEP_N)) {                    /* STEP: the cycle's start of the step it is in */
        uint32_t seg = 0xFFFFFFFFu / LSTEP_N[st] + 1u;
        ph = ph / seg * seg;
    }
    w = lfo_shape((uint32_t)LP(t, n, LK_WAVE), ph, rnd, prev);
    return LP(t, n, LK_POL) ? (w + 32768) >> 1 : w;     /* UNI: 0..+1 (the depths reach as far, one way only) */
}

/* the S&H value of a new LFO cycle. Parts 1..3 draw it from the shared generator (rng); part 4 has its
 * own xorshift, so the shared sequence, which also seeds the engines' noise (PHYS, VOICE, ..), does not
 * depend on part 4's LFO (the golden renders rely on it) */
#define LFO_SHARED_RNG 3u
static uint32_t lfo_rand(track_t *t)
{
    uint32_t s = t->lfo_rnd ? t->lfo_rnd : 0x9E3779B9u;
    if ((uint32_t)(t - trk) < LFO_SHARED_RNG)
        return rng();
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}

/* SYNC (1.2, #154; params.c N_LSYNC): one cycle lasts the note value of the tempo (fx.c div_samples: BPM, or the
 * external clock's measured tempo while it runs), whatever RATE says (the matrix's RATE too): the phase advances
 * 2^32 x CTL / cycle a block (two 32-bit divides; the 1-bit truncation of 0xFFFFFFFF drifts by less than a millionth
 * of a cycle a cycle). Phreak's appended values (8BAR 16BAR 1/4D 1/8D 1/16D 4T): quarters x LSYNC_Q */
static uint32_t div_samples(uint32_t div);         /* (fx.c) */
static uint32_t beat_samples(void);                /* (fx.c) */
static __attribute__((noinline)) uint32_t lfo_sync_inc(uint32_t sync)   /* (not inlined: its divides stay out of
                                                                         * the audio ISR's loop over the tracks) */
{
    uint32_t cyc, q, r;
    if (sync < NELEM(LSYNC_DIV))
        cyc = div_samples(LSYNC_DIV[sync]);
    else {
        sync = (sync - NELEM(LSYNC_DIV)) % NELEM(LSYNC_Q);
        cyc = beat_samples() * LSYNC_Q[sync][0] / LSYNC_Q[sync][1];
    }
    cyc = cyc ? cyc : 1u;
    q = 0xFFFFFFFFu / cyc;
    r = 0xFFFFFFFFu % cyc;
    return q * CTL + (r * CTL + CTL) / cyc;
}
/* LFO n's phase step this block: SYNC's, else RATE's */
static inline uint32_t lfo_inc(const track_t *t, uint32_t n)
{
    uint32_t sync = (uint32_t)LP(t, n, LK_SYNC);
    return sync ? lfo_sync_inc(sync) : LFO_INC[LP(t, n, LK_RATE) & 127];
}
/* FADE's ramp (in after a fresh phrase) */
static inline int32_t lfo_fade_step(const track_t *t, uint32_t n, int32_t f)
{
    if (f < 32767) {
        int32_t fd = LP(t, n, LK_FADE), step = (int32_t)(ENV_LIN[fd & 127] >> 9);
        f = fd ? clamp(f + (step ? step : 1), 0, 32767) : 32767;
    }
    return f;
}

/* LFO 2 / 3's next S&H draw (their own xorshift), the one before kept for SRND */
static void lfo_x_draw(lfo_t *l, uint32_t n)
{
    uint32_t x = l->rnd ? l->rnd : 0x9E3779B9u * n;
    l->prev = (int16_t)(l->rnd ? (int32_t)(l->rnd >> 16) - 32768 : 0);
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    l->rnd = x;
}
/* (Phreak 2) LFO 2 / 3 in MODE ENV: an envelope, a value per track (as the LFOs). Each note-on of the track (its newest
 * voice's age moves) starts the attack from where the level is; ATK (FADE's value) rises to full, DEC (RATE's) falls
 * towards SUS (PHS's), and when no key of the track is held it falls to 0 at DEC's pace. The level in ph (Q15), the
 * stage in rsv (0 idle, 1 attack, 2 decay / sustain, 3 release), the newest age seen in rnd. val: 0..1 (FADE: none)
 * A block's steps: ENV_LIN's, as FADE's ramp (lfo_fade_step); the falls exponential with that as their time */
static void lfo_env(track_t *t, uint32_t n, lfo_t *l)
{
    uint32_t i, age = 0, held = 0;
    int32_t lv = (int32_t)l->ph, sus = LP(t, n, LK_PHASE) * 258, k;
    for (i = 0; i < NVOICE; i++) {
        const voice_t *v = &t->v[i];
        if (v->active && v->stage != 4u) {
            held |= v->gate;
            age = v->age > age ? v->age : age;
        }
    }
    if (age && age != l->rnd)                           /* a new note: the attack, from here */
        l->rsv = 1;
    l->rnd = age ? age : l->rnd;
    if (!held && l->rsv && l->rsv < 3u)
        l->rsv = 3;
    switch (l->rsv) {
    case 1:
        k = LP(t, n, LK_FADE) & 127;
        lv = k ? lv + (int32_t)(ENV_LIN[k] >> 9) + 1 : 32767;
        if (lv >= 32767)
            lv = 32767, l->rsv = 2;
        break;
    case 2:
    case 3:
        k = (int32_t)(ENV_LIN[LP(t, n, LK_RATE) & 127] >> 9) + 1;
        {
            int32_t to = l->rsv == 2u ? clamp(sus, 0, 32767) : 0, d = ((to - lv) * k) >> 15;
            lv += d ? d : (to > lv ? 1 : to < lv ? -1 : 0);
            if (l->rsv == 3u && lv <= 0)
                lv = 0, l->rsv = 0;
        }
        break;
    default:
        lv = 0;
        break;
    }
    l->ph = (uint32_t)lv;
    l->val = lv;
    l->fade = 32767;
}

/* LFO 2 and LFO 3, a block: the phase, a new S&H on a wrap (their own xorshift), MODE ONE's stop, the value, FADE */
static void lfo_x_tick(track_t *t)
{
    uint32_t n;
    for (n = 1; n < 3u; n++) {
        lfo_t *l = &t->lx[n - 1u];
        if (LP(t, n, LK_MODE) == 2) {                   /* (Phreak 2) ENV */
            lfo_env(t, n, l);
            continue;
        }
        if (l->rsv) {                                   /* (back from ENV: an LFO from its start) */
            l->rsv = 0;
            l->ph = 0;
            l->rnd = 0;
        }
        if (l->done && !LP(t, n, LK_MODE))              /* ONE turned back to LOOP: it runs on from its end */
            l->done = 0;
        if (!l->done) {
            uint32_t old = l->ph;
            l->ph += lfo_inc(t, n);
            if (l->ph < old) {
                if (LP(t, n, LK_MODE)) {                /* ONE: at the end, held */
                    l->ph = 0xFFFFFFFFu;
                    l->done = 1;
                } else
                    lfo_x_draw(l, n);
            }
        }
        l->val = lfo_value(t, n, l->ph, l->rnd, l->prev);
        l->fade = lfo_fade_step(t, n, l->fade);
    }
}

/* LFO 1's phase: MODE ONE stops it at its cycle's end; returns 1 when it wrapped (a new S&H to draw) */
static inline uint32_t lfo1_adv(track_t *t)
{
    uint32_t old = t->lfo_ph;
    if (t->lfo_done && !t->p[P_L1MODE])                 /* ONE turned back to LOOP: it runs on from its end */
        t->lfo_done = 0;
    if (t->lfo_done)
        return 0;
    t->lfo_ph += lfo_inc(t, 0);
    if (t->lfo_ph >= old)
        return 0;
    if (t->p[P_L1MODE]) {
        t->lfo_ph = 0xFFFFFFFFu;
        t->lfo_done = 1;
        return 0;
    }
    return 1;
}
static inline void lfo1_end(track_t *t, uint32_t wrap)
{
    if (wrap) {
        t->lfo_prev = (int16_t)mod_sh(t);               /* mod.c SLEW: it glides on from there */
        t->lfo_rnd = lfo_rand(t);
    }
    t->lfo_val = lfo_value(t, 0, t->lfo_ph, t->lfo_rnd, t->lfo_prev);
    t->lfo_fade = lfo_fade_step(t, 0, t->lfo_fade);
}

/* a retrigger (ev: LT_NOTE a fresh phrase, LT_BAR a bar's first beat, LT_FREE PLAY): each LFO whose TRIG takes it
 * starts again from PHS (a fresh phrase also restarts FADE, every LFO's, as before) */
static void lfo_retrig(track_t *t, uint32_t ev)
{
    uint32_t n;
    for (n = 0; n < 3u; n++) {
        uint32_t tr = (uint32_t)LP(t, n, LK_TRIG), go, sh;
        uint32_t ph = (uint32_t)LP(t, n, LK_PHASE) << 25;
        if (ev == LT_NOTE)
            go = tr == LT_NOTE || (tr == LT_FREE && LP(t, n, LK_MODE));
        else if (ev == LT_BAR)
            go = tr == LT_BAR;
        else                                            /* PLAY: FREE + SYNC in time with the bars, BAR from the top */
            go = (tr == LT_FREE && LP(t, n, LK_SYNC)) || tr == LT_BAR;
        if (!go || (n && LP(t, n, LK_MODE) == 2))      /* (Phreak 2: ENV starts itself, lfo_env) */
            continue;
        sh = LP(t, n, LK_WAVE) == 4 || LP(t, n, LK_WAVE) == 5;   /* (Phreak) S&H, SRND: a restart is a new cycle, a */
        if (n) {                                        /* new draw (a note faster than a cycle: else it never moves) */
            t->lx[n - 1u].ph = ph;
            t->lx[n - 1u].done = 0;
            if (sh)
                lfo_x_draw(&t->lx[n - 1u], n);
        } else {
            t->lfo_ph = ph;
            t->lfo_done = 0;
            if (sh) {                                   /* (its own xorshift: the shared generator's order stays) */
                uint32_t x = t->lfo_rnd ? t->lfo_rnd : 0x9E3779B9u;
                t->lfo_prev = (int16_t)mod_sh(t);
                x ^= x << 13;
                x ^= x >> 17;
                x ^= x << 5;
                t->lfo_rnd = x;
            }
        }
    }
    if (ev == LT_NOTE) {
        t->lfo_fade = 0;
        t->lx[0].fade = LP(t, 1, LK_MODE) == 2 ? 32767 : 0;   /* (ENV: no FADE, its value is ATK) */
        t->lx[1].fade = LP(t, 2, LK_MODE) == 2 ? 32767 : 0;
    }
}

#if FELUCCA_CPU2
/* the LFO's block, in two: its phase on the part's own core, in track_render (at the RATE the matrix may have moved,
 * mod.c), and the rest after the parts (fx.c mix_block, part by part as before: lfo_rand's shared generator is drawn
 * in the same order on one core or two). Nothing reads the LFO between the two. LFO 2 and 3 whole in the first */
static void track_lfo_adv(track_t *t)
{
    t->lfo_wrap = (uint8_t)lfo1_adv(t);
    lfo_x_tick(t);
}
static void track_lfo_end(track_t *t)
{
    lfo1_end(t, t->lfo_wrap);
    t->lfo_wrap = 0;
}
static void track_lfo_tick(track_t *t)                  /* (both at once: the tests) */
{
    track_lfo_adv(t);
    track_lfo_end(t);
}
#else
static void track_lfo_tick(track_t *t)                  /* (one core: the whole block in track_render, as up to 1.6) */
{
    lfo1_end(t, lfo1_adv(t));
    lfo_x_tick(t);
}
#endif


/* voices the engine may use (POLY and UNISON): its cap, else all of them */
static uint32_t trk_nvoice(const track_t *t)
{
    uint32_t c = ENGINES[t->engine]->poly;
    return c && c < NVOICE ? c : NVOICE;
}

/* the part's voice mode: P_VOICE, POLY for an engine of hits (engine_t.oneshot: DRUM) */
static uint32_t trk_vmode(const track_t *t)
{
#if FELUCCA_STAB
    if (t->engine == ENGI_ACID || t->engine == ENGI_PH20 || (t->engine == ENGI_PH3 && ph3_stacked(t->p)))
        return t->p[P_VOICE] == V_MONO ? V_MONO : V_LEGATO;   /* (Phreak 2) one voice: LEGATO (a SLIDE ties), MONO if set */
#endif
    return ENGINES[t->engine]->oneshot ? V_POLY : (uint32_t)t->p[P_VOICE];
}

/* ------------------------------------------------- the shared voice budget --- */
static uint32_t voices_busy(void)                       /* sounding voices of all parts (not the fading ones) */
{
    uint32_t p, i, n = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            n += trk[p].v[i].active && trk[p].v[i].stage != 4u;
    return n;
}

static uint32_t lowest_held(const track_t *t)           /* index of the lowest held note (the bass), NVOICE = none */
{
    uint32_t i, low = NVOICE;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].gate && (low == NVOICE || t->v[i].note < t->v[low].note))
            low = i;
    return low;
}

/* the voice to give up for a new one (see the top); soft: only released voices and
 * extra voices of other non-POLY parts (also ones left after a mode change); a drum part's newest hit after the other
 * released voices (drum_newest).
 * Returns its index, *pp its part; NVOICE = none */
/* (Phreak) a drum part's (DRUM, TDRUM, KICK) newest voice: its hit rings out after a step's short gate (released,
 * the first a budget took): now after every other released voice (category 3), before a held note, so another
 * track's chord takes its own and others' release tails first and leaves the kick's tail. NVOICE = none */
static uint32_t drum_newest(const track_t *t)
{
    uint32_t i, k = NVOICE, e = t->engine;
    if (e != ENGI_DRUM && !(FELUCCA_STAB && (e == ENGI_TDRUM || e == ENGI_KICK || e == ENGI_RACK)))
        return NVOICE;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].stage != 4u && (k == NVOICE || t->v[i].age > t->v[k].age))
            k = i;
    return k;
}
static uint32_t voice_victim(const track_t *self, int soft, track_t **pp)
{
    uint32_t p, i, best = NVOICE, cat = 5;
    for (p = 0; p < NPART; p++) {
        track_t *t = &trk[p];
        uint32_t mode = trk_vmode(t);
        uint32_t low = mode == V_POLY ? lowest_held(t) : NVOICE, dn = drum_newest(t);
        if (soft && t == self)
            continue;
        for (i = 0; i < NVOICE; i++) {
            const voice_t *v = &t->v[i];
            uint32_t c;
            if (!v->active || v->stage == 4u)
                continue;
            if (i == dn) {
                if (soft || t == self)
                    continue;                           /* (its own part: the new hit restarts it anyway) */
                c = 3;                                  /* a drum part's newest hit: after the released, before held notes */
            } else if (!v->gate)
                c = 1;                                  /* released */
            else if (mode != V_POLY && i > 0)
                c = 2;                                  /* extra UNISON, or a voice left by a mode / cap change */
            else if (!soft && mode == V_POLY && i != low)
                c = 4;                                  /* held, not the bass */
            else
                continue;
            if (c < cat || (c == cat && v->age < (*pp)->v[best].age)) {
                cat = c;
                best = i;
                *pp = t;
            }
        }
    }
    return best;
}

static uint32_t voice_kills;                            /* voices given up (budget, overload): console, hostsim */
static void voice_kill(voice_t *v)                      /* fade out over the next block (env_tick stage 4) */
{
    v->gate = 0;
    v->stage = 4;
    voice_kills++;
}

/* the budget is full: free a voice for part t. 0 = nothing to take (soft) */
static int voice_room(track_t *t, int soft)
{
    track_t *vp = 0;
    uint32_t k;
    if (voices_busy() < VBUDGET)
        return 1;
    k = voice_victim(t, soft, &vp);
    if (k == NVOICE)
        return !soft;                                   /* hard: over the budget (cannot happen: each of the
                                                         * NPART < NVOICE parts protects one voice at most) */
    voice_kill(&vp->v[k]);
    return 1;
}

static voice_t *voice_reuse(track_t *t, voice_t *v)
{
    if (v->stage == 4u)
        voice_room(t, 0);                               /* its budget was taken before this block */
    return v;
}

/* POLY allocation (within the engine's voice cap). DRUM: reuse its lane; other engines: the same note.
 * Else a free voice: ROTATE takes
 * the next one round-robin (release tails ring out), REUSE (or any GLIDE) takes
 * the free voice whose last pitch is closest, so poly portamento moves each
 * voice the shortest way. Steal: the oldest released voice, else the oldest
 * held one, never the lowest held note (the bass). A free voice needs room in the
 * shared budget: when the voice to give up is one of this part's, it is restarted
 * in place instead. */
static voice_t *voice_alloc(track_t *t, uint32_t note)
{
    uint32_t i, np = trk_nvoice(t), best = np, low = np, nfree = 0;
    int32_t bd = 0x7FFFFFFF;
    if (t->engine == ENGI_DRUM || (FELUCCA_STAB && t->engine == ENGI_TDRUM)) {
        voice_t *v = drum_reuse(t, note);
        if (v)
            return voice_reuse(t, v);
    }
#if FELUCCA_STAB
    if (t->engine == ENGI_RACK) {                       /* (Phreak) RACK: a lane plays one voice at a time */
        voice_t *v = rack_reuse(t, note);
        if (v)
            return voice_reuse(t, v);
    }
#endif
    for (i = 0; i < np; i++) {
        if (t->v[i].active && t->v[i].note == note)
            return voice_reuse(t, &t->v[i]);
        nfree += !t->v[i].active;
    }
    if (nfree && voices_busy() >= VBUDGET) {
        track_t *vp = 0;
        uint32_t k = voice_victim(t, 0, &vp);
        if (k < np && vp == t)
            return &t->v[k];                            /* our own: restart it in place (no click) */
        if (k < NVOICE)
            voice_kill(&vp->v[k]);
    }
    if (t->p[P_ALLOC] || t->p[P_GLIDE]) {
        for (i = 0; i < np; i++) {
            int32_t d = t->v[i].pitch_cur - (int32_t)note * 16;
            if (t->v[i].active)
                continue;
            d = d < 0 ? -d : d;
            if (!t->v[i].pitch_cur)
                d = 0x7FFFFFF0;                          /* never played: last choice */
            if (d < bd) {
                bd = d;
                best = i;
            }
        }
    } else {
        for (i = 0; i < np && best == np; i++) {
            uint32_t k = (t->rr + i) % np;
            if (!t->v[k].active)
                best = k;
        }
        t->rr = (uint8_t)((best == np ? t->rr : best) + 1u) % np;
    }
    if (best < np)
        return &t->v[best];
    for (i = 0; i < np; i++)                             /* the lowest held note is protected */
        if (t->v[i].gate && (low == np || t->v[i].note < t->v[low].note))
            low = i;
    for (i = 0; i < np; i++)                             /* oldest released (not one fading out for another part) */
        if (!t->v[i].gate && t->v[i].stage != 4u && (best == np || t->v[i].age < t->v[best].age))
            best = i;
    if (best == np)
        for (i = 0; i < np; i++)                         /* oldest held, not the bass */
            if (i != low && (best == np || t->v[i].age < t->v[best].age))
                best = i;
    return voice_reuse(t, &t->v[best == np ? 0 : best]);
}

/* glide: RATE = a fixed speed, TIME = the same time for any interval */
static void glide_set(track_t *t, voice_t *v, int glide)
{
    if (!glide || !v->pitch_cur) {
        v->pitch_cur = v->pitch16;
        v->gstep = 0;
        return;
    }
    if (t->p[P_GLMODE]) {
        int32_t d = v->pitch16 - v->pitch_cur, ticks = 1 + t->p[P_GLIDE] * t->p[P_GLIDE] / 8;
        d = d < 0 ? -d : d;
        v->gstep = d / ticks > 0 ? d / ticks : 1;
    } else {
        v->gstep = 0;
    }
}

static void voice_start(track_t *t, voice_t *v, uint32_t note, uint32_t vel, int glide)
{
    const engine_t *e = ENGINES[t->engine];
    int sounding = v->active && v->stage != 0;
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2];
    int32_t s0 = v->s[0], s1 = v->s[1], s4 = v->s[4], s5 = v->s[5], s6 = v->s[6], s7 = v->s[7];
    uint32_t keep = e->keep;
    v->note = (uint8_t)note;
    v->vel = (uint8_t)vel;
    v->gate = 1;
    v->active = 1;
    v->stage = 1;
    v->age = ++vage;
    v->pitch16 = (int32_t)note * 16;
    v->mvel = t->m_vel;                                 /* mod.c: the note's VEL and RAND */
    v->mrnd = t->m_rnd;
    t->m_vi = (uint8_t)(v - t->v);
    glide_set(t, v, glide);
    if (!sounding) {
        v->env = 0;
        v->env_out = 0;
        v->side = t->sp_alt;                            /* SPREAD: left, right, left .. (UNISON: mono_play); a */
        t->sp_alt ^= 1u;                                /* sounding voice keeps its side (no jump) */
    }
    if (trk_vmode(t) == V_POLY && cg_set[(t - trk) % NTRK][CG_CDET]) {   /* (Phreak) SCL > CHORD 2 DTUNE: each voice */
        static const int8_t CDP[NVOICE] = {0, 7, -7, 4, -4, 10, -10, 2};   /* its own offset (tenths of the most: */
        v->fine = CDP[(v - t->v) % NVOICE] * cg_set[(t - trk) % NTRK][CG_CDET] * 47 / 1270;   /* +-20 cents) */
    }                                                   /* sounding: the attack starts from the current level */
    e->note_on(t, v);
    if (sounding && !e->sampled && !(e == ENGINES[ENGI_RACK] && v->ph[2] != ph2)) {   /* retrigger / steal: keep phases and filter */
                                                        /* (Phreak 2: not a RACK voice that now plays another lane or machine: */
                                                        /* ph[2] names them, and nothing of the old sound is the new one's) */
        v->ph[0] = ph0;                                 /* states (resetting them clicks) */
        v->ph[1] = ph1;
        v->ph[2] = ph2;
        if (keep & 0x01u)                               /* engine_t.keep: the slots the engines use */
            v->s[0] = s0;
        if (keep & 0x02u)
            v->s[1] = s1;
        if (keep & 0x10u)
            v->s[4] = s4;
        if (keep & 0x20u)
            v->s[5] = s5;
        if (keep & 0x40u)
            v->s[6] = s6;
        if (keep & 0x80u)
            v->s[7] = s7;
    }
}

/* MONO / LEGATO / UNISON: one note on one voice (eight for UNISON, or the
 * engine's voice cap, spread by DETUNE over the same width) */
static void mono_play(track_t *t, uint32_t note, uint32_t vel, int retrig, int glide)
{
    uint32_t mode = trk_vmode(t), nv = mode == V_UNISON ? trk_nvoice(t) : 1u, i;   /* (trk_vmode: PH-3's stacks one voice) */
    for (i = 0; i < nv; i++) {
        voice_t *v = &t->v[i];
        int32_t k = 2 * (int32_t)i - (int32_t)(nv - 1u);   /* -7 .. 7 */
        if (nv > 1u && nv < NVOICE)
            k = k * (NVOICE - 1) / (int32_t)(nv - 1u);      /* fewer voices: the outer ones as wide */
        v->fine = nv > 1u ? k * t->p[P_DETUNE] * 56 / 889 : 0;   /* up to ~±40 cents */
        if (retrig || !v->active || !v->gate) {
            if ((!v->active || v->stage == 4u) && !voice_room(t, i > 0))
                continue;                                   /* no room for this extra UNISON voice */
            /* level: about the same sum for 8 or 4 voices at random phases */
            voice_start(t, v, note, nv >= NVOICE ? vel * 36u / 100u : nv > 1u ? vel / 2u : vel, glide);
            v->side = (uint8_t)(i & 1u);                    /* SPREAD: the detuned voices alternate */
            if (nv > 1u && i && !ENGINES[t->engine]->sampled) {   /* random start phases: */
                static uint32_t seed = 0x1234567u;          /* in phase they stack, evenly spread they cancel */
                seed = seed * 1664525u + 1013904223u;
                v->ph[0] += seed;
            }
        } else {                                            /* legato: new pitch, same envelope */
            v->note = (uint8_t)note;
            v->pitch16 = (int32_t)note * 16;
            v->mvel = t->m_vel;
            v->mrnd = t->m_rnd;
            if (vel > v->vel && nv == 1u)
                v->vel = (uint8_t)vel;
            glide_set(t, v, glide);
        }
    }
    t->mono_note = (uint8_t)note;
}

/* the note the mono stack asks for (PRIO: LAST / LOW / HIGH), 0 = none */
static uint32_t mono_pick(const track_t *t)
{
    uint32_t i, n;
    if (!t->nmono)
        return 0;
    n = t->mono_stack[t->nmono - 1u];
    for (i = 0; i < t->nmono; i++) {
        if (t->p[P_PRIO] == 1 && t->mono_stack[i] < n)
            n = t->mono_stack[i];
        if (t->p[P_PRIO] == 2 && t->mono_stack[i] > n)
            n = t->mono_stack[i];
    }
    return n;
}

static void mono_remove(track_t *t, uint32_t note)
{
    uint32_t j, k = 0;
    for (j = 0; j < t->nmono; j++)
        if (t->mono_stack[j] != note)
            t->mono_stack[k++] = t->mono_stack[j];
    t->nmono = (uint8_t)k;
}

static void trk_note_on(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t any = 0, i, mode = trk_vmode(t);
    if (t->p[P_MUTE])
        return;
    if (t->xf_on || t->eng_req != t->engine) {          /* engine switch under way: after the fade */
        for (i = 0; i < t->xp_n && t->xp_note[i] != note; i++)
            ;
        if (i == t->xp_n && t->xp_n < SNOTES)
            t->xp_n++;
        i = i < t->xp_n ? i : t->xp_n - 1u;             /* (full: the last one is replaced) */
        t->xp_note[i] = (uint8_t)note;
        t->xp_vel[i] = (uint8_t)vel;
        return;
    }
    vel = mod_note(t, note, vel);                       /* the matrix's VEL / KEY / RAND (1.5.6: VEL as a destination) */
    for (i = 0; i < NVOICE; i++)
        any |= t->v[i].gate;
    if (!any)                                          /* fresh phrase: LFO retrigger (TRIG NOTE) and fade */
        lfo_retrig(t, LT_NOTE);
    if (mode == V_POLY) {
        voice_t *v = voice_alloc(t, note);
        t->nmono = 0;                                   /* no stale mono stack after a mode change */
        t->mono_note = 0;
        v->fine = 0;
        voice_start(t, v, note, vel, t->p[P_GLIDE] != 0 && !ENGINES[t->engine]->oneshot);
        return;
    }
    {
        uint32_t sounding = t->mono_note && t->v[0].active && t->v[0].gate, want;
        mono_remove(t, note);
        if (t->nmono >= 8u)
            mono_remove(t, t->mono_stack[0]);
        t->mono_stack[t->nmono++] = (uint8_t)note;
        want = mono_pick(t);
        if (sounding && want == t->mono_note)
            return;                                     /* LOW / HIGH priority: this key does not win */
        if (mode == V_MONO)                             /* MONO: always retrigger, glide when GLIDE is set */
            mono_play(t, want, vel, 1, t->p[P_GLIDE] != 0 || t->slide_glide);
        else                                            /* LEGATO / UNISON: glide only between held notes */
            mono_play(t, want, vel, !sounding, sounding && (t->p[P_GLIDE] != 0 || t->slide_glide));
    }
}

static void trk_note_off(track_t *t, uint32_t note)
{
    uint32_t i, k = 0, mode = trk_vmode(t);
    for (i = 0; i < t->xp_n; i++)                       /* not sounding yet (engine switch): forget it */
        if (t->xp_note[i] != note) {
            t->xp_note[k] = t->xp_note[i];
            t->xp_vel[k++] = t->xp_vel[i];
        }
    t->xp_n = (uint8_t)k;
    mono_remove(t, note);                              /* a mode change must not retain a released key */
    if (mode != V_POLY) {
        uint32_t nv = mode == V_UNISON ? trk_nvoice(t) : 1u;
        if (t->mono_note == note) {
            uint32_t next = mono_pick(t);
            if (next) {                                 /* fall back to a held note, legato */
                mono_play(t, next, t->v[0].vel, 0, t->p[P_GLIDE] != 0);
            } else {
                for (i = 0; i < nv; i++)
                    if (t->v[i].gate) {
                        t->v[i].gate = 0;
                        t->v[i].stage = 3;
                    }
                t->mono_note = 0;
            }
        }
    }
    for (i = 0; i < NVOICE; i++)                        /* a fallback above already has its new pitch */
        if (t->v[i].note == note && t->v[i].gate) {
            t->v[i].gate = 0;
            t->v[i].stage = 3;
        }
}

static void trk_all_off(track_t *t)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++) {
        t->v[i].gate = 0;
        t->v[i].stage = t->v[i].active ? 3 : 0;
    }
    t->nmono = 0;
    t->mono_note = 0;
    t->xp_n = 0;
}

/* engine switch, at each block start (events_block), before any note of the block. The UI writes
 * eng_req and the new engine's P_E0..P_E7 together (IRQ off). The part's sounding voices (released by
 * the preset change) then fade out over XF_BLOCKS blocks on the old engine, rendered with its own
 * parameters (pe_old: an engine never reads another engine's values, which index its tables); only
 * then the engine switches and the notes that came during the fade start on it. A part with nothing
 * sounding switches at once. */
#define XF_BLOCKS 4u                                    /* 4 x 32 samples: 2.9 ms */
static void engine_block(track_t *t)
{
    uint32_t i, any = 0;
    if (t->xf_on || t->eng_req != t->engine) {
        if (!t->xf_on) {
            for (i = 0; i < NVOICE; i++)
                any |= t->v[i].active;
            if (any) {
                t->xf_on = 1;
                t->xf = XF_BLOCKS;
                return;
            }
        } else if (t->xf) {
            return;                                     /* still fading (track_render counts down) */
        }
        for (i = 0; i < NVOICE; i++) {                  /* faded to 0: gone */
            voice_t *v = &t->v[i];
            v->active = v->gate = 0;
            v->stage = 0;
            v->env = v->env_out = 0;
        }
        t->engine = eng_idx(t->eng_req);
        eng_mem_claim(t);                               /* its state region, before the waiting notes */
        t->xf_on = 0;
        t->nmono = 0;
        t->mono_note = 0;
        {
            uint32_t n = t->xp_n;
            t->xp_n = 0;
            for (i = 0; i < n; i++)
                trk_note_on(t, t->xp_note[i], t->xp_vel[i]);
        }
    }
    eng_mem_claim(t);                                   /* (an engine set directly: power-on, a test) */
    if (t->engine != ENGI_FM6)                          /* the audio-owned effective patch expires outside FM6 */
        fm6_eff_drop(t);
    for (i = 0; i < 16u; i++)                           /* the engine's own values, for a later fade */
        t->pe_old[i] = t->p[P_E0 + i];
}

/* ENV SYNC (1.5, #175; P_ESYNC, params.c ESYNC_NAMES): ATK DEC REL as note values of the tempo (BPM, or the external
 * clock's measured tempo: fx.c beat_samples, as LFO 2 SYNC). The part's three steps (t->esync_k), made once a block
 * before its voices (track_render), as gen_tables.py makes ENV_LIN / ENV_EXP for a time in ms:
 * the attack's linear step 2^24 CTL / T (rounded), the decay's and release's 1 - e^-x (x = 4.6 CTL / T: ~99 % of the way
 * after T), here as x - x^2/2 + x^3/6 - x^4/24 (x <= 0.33 at the shortest, 1/64T at 240 BPM: under 0.04 % off). The
 * coefficient is Q16 as ENV_EXP's: past ~2 s it is a few units, the time within half of one (4BAR at 90 BPM: 2.5 %).
 * Value 0 (and a time below a block) takes the tables' 0, as with SYNC OFF. OFF: the tables' values, as before (looked
 * up once a block here instead of once a voice in env_tick: the same numbers) */
static uint32_t beat_samples(void);                /* (fx.c) */
_Static_assert(CTL == 32, "esync_one: 4.6 CTL in Q16 is 9646899");
#if FELUCCA_CPU2
#define T_ESYNC(t) ((t)->esync_k)                       /* the part's own (two cores render parts at once) */
#else
static uint32_t esync_k[3];      /* ATK's step, DEC's and REL's coefficient (Q16): the part's, this block (env_tick) */
#define T_ESYNC(t) esync_k                              /* (one core: one for the part rendering, as up to 1.6) */
#endif
static uint32_t esync_one(uint32_t quarter, int32_t v, uint32_t i)
{
    uint32_t u = ESYNC_UNITS[esync_idx(v)], T = quarter * u / 96u, x, x2, x3, x4;   /* T: samples */
    if (T < CTL)
        return i ? ENV_EXP[0] : ENV_LIN[0];
    if (!i)
        return ((1u << 24) * CTL + T / 2u) / T;
    x = (9646899u + T / 2u) / T;                        /* 4.6 CTL (CTL 32), Q16, rounded */
    if (x > 49152u)                                     /* (below ~200 samples: 0.75, the series 0.3 % low) */
        x = 49152u;
    x2 = x * x >> 16;
    x3 = x2 * x >> 16;
    x4 = x3 * x >> 16;
    x = x - x2 / 2u + x3 / 6u - x4 / 24u;
    return x < 1u ? 1u : x > 65535u ? 65535u : x;
}
static __attribute__((noinline)) void esync_coef(track_t *t)   /* (not inlined: its divides stay out of the
                                                                    * audio ISR's loop over the voices) */
{
    const int16_t *p = t->p;
    if (p[P_ESYNC]) {
        uint32_t q = beat_samples();
        T_ESYNC(t)[0] = esync_one(q, p[P_ATK], 0);
        T_ESYNC(t)[1] = esync_one(q, p[P_DEC], 1);
        T_ESYNC(t)[2] = esync_one(q, p[P_REL], 2);
    } else {                                            /* OFF: the tables, as always */
        T_ESYNC(t)[0] = ENV_LIN[p[P_ATK] & 127];
        T_ESYNC(t)[1] = ENV_EXP[p[P_DEC] & 127];
        T_ESYNC(t)[2] = ENV_EXP[p[P_REL] & 127];
    }
}

/* one control tick (CTL samples) of the amplitude envelope; returns Q15 */
static int32_t env_tick(track_t *t, voice_t *v)
{
    const int16_t *p = t->p;
    int32_t sus = (int32_t)p[P_SUS] << 17;              /* Q24 */
    switch (v->stage) {
    case 1:
        v->env += (int32_t)T_ESYNC(t)[0];                  /* ATK's step (esync_coef: the table's, or ENV SYNC's) */
        if (v->env >= (1 << 24)) {
            v->env = 1 << 24;
            v->stage = 2;
        }
        break;
    case 2:
        v->env += mulq16(sus - v->env, T_ESYNC(t)[1]);
        break;
    case 3:
        v->env -= mulq16(v->env, T_ESYNC(t)[2]);
        if (v->env < (1 << 12)) {
            v->env = 0;
            v->stage = 0;
            v->active = 0;
        }
        break;
    case 4:                                             /* given up for another part: this block fades it */
        v->env = 0;
        v->stage = 0;
        v->active = 0;
        break;
    default:
        v->env = 0;
        break;
    }
    return v->env >> 9;
}

/* SPREAD (#148, fx.c mix_spread): while T_SPREAD(t) (mix_part sets it for the part it renders), track_render renders
 * the voices of side 0 into the part's spread_buf and the others into out, then adds spread_buf to out: out is every
 * voice, as always (the engines add into either the same way), spread_buf the left ones. A cost per block, none per
 * voice. A buffer per part (the two cores render parts at once, fx.c mix_block) */
#if FELUCCA_CPU2
#define T_SPREAD(t) ((t)->spread_on)
static int32_t spread_buf[NTRK][CTL];
#define SPREAD_BUF(t) spread_buf[C1_PI(t)]
#define SPREAD_CLEAR(t) spread_clear(SPREAD_BUF(t))
#define SPREAD_SUM(out, t) spread_sum(out, SPREAD_BUF(t))
static __attribute__((noinline)) void spread_clear(int32_t *sb)
{
    uint32_t i;
    for (i = 0; i < CTL; i++)
        sb[i] = 0;
}
static __attribute__((noinline)) void spread_sum(int32_t *out, const int32_t *sb)
{
    uint32_t i;
    for (i = 0; i < CTL; i++)
        out[i] += sb[i];
}
#else                                                   /* one core: one flag and one buffer, as up to 1.6 */
static uint8_t spread_on;
#define T_SPREAD(t) spread_on
static int32_t spread_buf[CTL];
#define SPREAD_BUF(t) spread_buf
#define SPREAD_CLEAR(t) spread_clear()
#define SPREAD_SUM(out, t) spread_sum(out)
static __attribute__((noinline)) void spread_clear(void)
{
    uint32_t i;
    for (i = 0; i < CTL; i++)
        spread_buf[i] = 0;
}
static __attribute__((noinline)) void spread_sum(int32_t *out)
{
    uint32_t i;
    for (i = 0; i < CTL; i++)
        out[i] += spread_buf[i];
}
#endif

/* render one block of a part into out (cleared here); returns the voices rendered */
/* Channel bend is live performance state, outside projects/presets. Q8 semitones. */
static int32_t midi_bend_q8[NTRK], midi_bend_target[NTRK];
static uint32_t track_render(track_t *t, int32_t *out, uint32_t n)
{
    const engine_t *e = ENGINES[t->engine];
    const int16_t *p = t->p;
    uint32_t i;
    int32_t lfo = mulq15(t->lfo_val, t->lfo_fade);
    /* TUNE in cents: whole 1/16 semitones in the pitch, the rest as a fine factor (no dead zone) */
    int32_t tune = song.g[G_TUNE] >= 0 ? song.g[G_TUNE] * 16 / 100 : -((-song.g[G_TUNE] * 16 + 99) / 100);
    int32_t tune_fine = (song.g[G_TUNE] * 16 - tune * 100) * 2367 / 16000;   /* rest, in 1/4096 (1 ct = 2.367) */
    int32_t bend, bend16, bend_fine;
    uint32_t ti = (uint32_t)(t - trk);
    if (ENGINES[eng_idx(t->eng_req)] == &ENG_DRUM) {
        midi_bend_q8[ti] = midi_bend_target[ti] = 0;
    } else {
        int32_t d = midi_bend_target[ti] - midi_bend_q8[ti];
        /* ~6 ms smoothing, with an exact landing (no permanent small offset). */
        midi_bend_q8[ti] += d > 0 ? (d < 4 ? d : (d + 3) / 4) : (d > -4 ? d : (d - 3) / 4);
    }
    bend = midi_bend_q8[ti];
    bend16 = bend >= 0 ? bend / 16 : -((-bend + 15) / 16);
    bend_fine = (bend - bend16 * 16) * 2367 / 2560;
    uint32_t nr = 0, fade = t->xf_on && t->xf;
    int16_t pe_new[16];
    for (i = 0; i < n; i++)
        out[i] = 0;
    if (MOD(t).on && MOD(t).ldep < 32767)                     /* the matrix's DEPTH (mod.c) */
        lfo = mulq15(lfo, MOD(t).ldep);
    if (T_SPREAD(t))
        SPREAD_CLEAR(t);
    if (fade)                                           /* engine switch: the old engine, its own values */
        for (i = 0; i < 16u; i++) {
            pe_new[i] = t->p[P_E0 + i];
            t->p[P_E0 + i] = t->pe_old[i];
        }
#if FELUCCA_CPU2
    track_lfo_adv(t);                                   /* (the rest of its block after the parts: fx.c mix_block) */
#else
    track_lfo_tick(t);
#endif
    esync_coef(t);                                      /* this block's envelope steps for env_tick (ENV SYNC) */
    if (e->block)                                       /* the engine's per-part work (WHEEL: bars, rotor) */
        e->block(t);
    for (i = 0; i < NVOICE; i++) {
        voice_t *v = &t->v[i];
        vmod_t m;
        int32_t env, pitch;
        if (!v->active)
            continue;
        {
            env = env_tick(t, v);
            if (e->ownenv && v->active) {               /* the engine's envelopes (FM6): they end the voice */
                if (e->done(t, v)) {
                    v->active = v->gate = 0;
                    v->stage = 0;
                    v->env = v->env_out = 0;
                    continue;
                }
                v->env = 1 << 24;                       /* (the ADSR's release never ends it) */
                env = 32767;
            }
            if (e->amp)                                 /* the engine's own amplitude curve */
                env = e->amp(t, v, env);
            m.envq15 = e->ownenv ? 0 : env;
            m.amp1 = e->ownenv ? env : mulq15(env, v->vel * 258);
            if (p[P_LD_AMP])
                m.amp1 = mulq15(m.amp1, 32767 - mulq15(p[P_LPOL] ? lfo : (lfo + 32768) >> 1, p[P_LD_AMP] * 258));
            if (fade)                                   /* linear to 0 over the fade */
                m.amp1 = m.amp1 * (int32_t)(t->xf - 1u) / (int32_t)XF_BLOCKS;
            m.amp0 = v->env_out;
            v->env_out = m.amp1;
        }
        if (v->pitch_cur != v->pitch16) {               /* glide */
            int32_t d = v->pitch16 - v->pitch_cur;
            int32_t st = v->gstep ? v->gstep : (int32_t)(ENV_LIN[(p[P_GLIDE] ? p[P_GLIDE] : 40) & 127] >> 14);   /* slide: ~45 ms */
            if (st < 1)
                st = 1;
            v->pitch_cur += d > 0 ? (d < st ? d : st) : (-d < st ? d : -st);
        }
        if (!env && !m.amp0 && v->stage == 2 && !e->sampled)
            continue;                                   /* held at a silent sustain (SUS 0): nothing to render */
        pitch = v->pitch_cur + tune + bend16 + ((lfo * p[P_LD_PIT] * 3) >> 15) + ((m.envq15 * p[P_ED_PIT] * 3) >> 15);
        m.pitch16 = clamp(pitch, 0, 2047);
        m.inc = pitch_inc(m.pitch16);
        m.fine = v->fine + tune_fine + bend_fine;
        if (v->fine + tune_fine + bend_fine)             /* residual below 1/16 semitone */
            m.inc += (uint32_t)((int32_t)(m.inc >> 12) * (v->fine + tune_fine + bend_fine));
        m.cutoff = ((lfo * p[P_LD_FLT]) >> 7) + ((m.envq15 * p[P_ED_FLT]) >> 7);
        if (v->vel > 110)                               /* accent opens the filter with the env */
            m.cutoff += (m.envq15 * 24) >> 7;
        m.shape = (64 << 8) + ((lfo * p[P_LD_SHP]) >> 7) + ((m.envq15 * p[P_ED_SHP]) >> 7);
        if (MOD(t).on)                                  /* the modulation matrix (mod.c) */
            mod_voice(t, v, &m, v->fine + tune_fine + bend_fine);
        if (t >= &trk[0] && t < &trk[NPART]) {          /* (0.9.216: for the screen, mod.c mod_show_cut) */
            mod_show_cut[t - trk] = m.cutoff;
            mod_show_cut_on[t - trk] = (uint8_t)(p[P_LD_FLT] || p[P_ED_FLT] || (MOD(t).on && (MOD(t).cut || MOD(t).nv)));
        }
        e->render(t, v, T_SPREAD(t) > v->side ? SPREAD_BUF(t) : out, n, &m);   /* (SPREAD: the left ones) */
        nr++;
    }
    if (T_SPREAD(t))
        SPREAD_SUM(out, t);                /* out: every voice; spread_buf: the left ones */
    if (e->post)                                        /* the engine's own effect over the part (ADPCM: its echo) */
        nr += e->post(t, out, T_SPREAD(t) ? SPREAD_BUF(t) : 0, n);
    if (fade) {
        for (i = 0; i < 16u; i++)
            t->p[P_E0 + i] = pe_new[i];
        t->xf--;
    }
    return nr;
}
