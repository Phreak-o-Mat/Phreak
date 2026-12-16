/* SPDX-License-Identifier: GPL-3.0-or-later */
/* (Phreak 2) POLYMETER: a RACK's lanes with a LEN, DIV or CHANCE of their own (eng_rack.c RK_LEN ..; SEQ > LENGTH).
 * Included by seq.c, before seq_tick.
 *
 * The steps stay the track's 64 (step_t: a lane's hit is its bit), so a lane needs no pattern of its own: it reads them at
 * its own place, the steps counted since PLAY modulo its LEN (a lane of 12 over the others' 16: together again every 48
 * steps). A lane with nothing of its own (rk_own_mask: its bit clear) plays with the track's steps in seq_step, exactly as
 * before; one with a value of its own is left out there and plays here (rk_seq_block, right after the tracks' steps):
 *   its DIV the track's    on the track's own step starts (rk_tcnt counts them), so it can never drift, SWING included
 *   a DIV of its own       on its own clock: its position since PLAY (rk_join when DIV is turned while playing: onto the
 *                          grid the transport has)
 * A step's ACC, VEL, RATCH, CHANCE / condition (a:b on the lane's own loops) and, with QUANTIZE OFF, its NUDGE are the
 * step's, as in seq_step; the lane's CHANCE is rolled first. Parameter locks stay on the track's steps. */
#if FELUCCA_STAB
typedef struct {
    uint32_t cnt;                /* the step playing, counted since PLAY (~0: before the first) */
    uint32_t pos, slen;          /* samples into it, its (swung) length */
    uint32_t late, early;        /* NUDGE: this step's play / the next one's, at pos + 1 (ND_NONE: none) */
    uint32_t fired, skip;        /* the step (+ 1) that played early; that live recording sounds already */
    uint32_t off;                /* samples to the note-off of `note` */
    midi_grid_t grid;            /* DIV of its own on an external clock */
    uint8_t note, rat, on, div;  /* .. (0: none); RATCH: hits still to come; RL_*; the DIV it runs on */
} rk_seq_t;
enum { RL_OFF, RL_RUN, RL_START };   /* with the track; on its own; PLAY came: from its first step */
static rk_seq_t rk_seq[NTRK][NLANE];
static uint32_t rk_tcnt[NTRK];   /* the track's steps started since PLAY - 1 */

static void rk_seq_start(void)
{
    uint32_t i, l;
    memset(rk_seq, 0, sizeof rk_seq);
    for (i = 0; i < NTRK; i++) {
        rk_tcnt[i] = ~0u;
        for (l = 0; l < NLANE; l++) {
            rk_seq[i][l].cnt = ~0u;
            rk_seq[i][l].on = RL_START;
        }
    }
}
static void rk_lane_off(track_t *t, rk_seq_t *q)
{
    if (q->note)
        trk_note_off(t, q->note);
    q->note = 0;
}
static void rk_seq_stop(uint32_t i)              /* track i's lanes: notes off, nothing latched */
{
    uint32_t l;
    for (l = 0; l < NLANE; l++) {
        rk_seq_t *q = &rk_seq[i][l];
        rk_lane_off(&trk[i], q);
        q->rat = 0;
        q->late = q->early = ND_NONE;
        q->fired = q->skip = 0;
    }
}

/* a DIV in 1/48 quarters (all whole) */
static uint32_t rk_div48(uint32_t d) { return d < 6u ? 48u / DIV_DEN[d] : d < 10u ? 48u << (d - 5u) : 48u / DIV_DEN[d % 6u]; }
/* the straight length of a lane's step on DIV div. On the internal clock from the track's own step, not from the quarter:
 * div_samples rounds each DIV down by itself, and 1/4 and 1/16 would part by 2 samples a beat (a flam after minutes); what
 * is lost here comes back as *rem / rk_div48(the track's) samples a step (rk_seq_tick). An external clock is exact anyway
 * (midi_grid_advance) */
static uint32_t rk_period(const track_t *t, uint32_t div, uint32_t *rem)
{
    uint32_t td = (uint32_t)t->p[P_SDIV], u = rk_div48(td), x;
    *rem = 0;
    if (div == td || song.g[G_CLOCK])
        return div_samples(div);
    x = div_samples(td) * rk_div48(div);              /* (at most 4 bars at 40 BPM: below 2^30) */
    *rem = x % u;
    return x / u;
}
/* a lane starts to run on its own (or on another DIV) while the transport plays: where it would be had it run so since
 * PLAY; the step it lands in is not played again */
static void rk_join(const track_t *t, rk_seq_t *q, uint32_t div)
{
    uint32_t td = (uint32_t)t->p[P_SDIV], tc = rk_tcnt[trk_index(t)], u = rk_div48(td), v = rk_div48(div), per = div_samples(td), x;
    uint32_t sp = t->seq_pos < per ? t->seq_pos : per - 1u;   /* (a swung step may run past its straight length) */
    q->late = q->early = ND_NONE;
    q->fired = q->skip = 0;
    q->rat = 0;
    q->grid.remainder = 0;
    q->div = (uint8_t)div;
    q->on = RL_RUN;
    if (div == td) {
        q->cnt = tc;
        q->pos = t->seq_pos;
        q->slen = step_samples(t, per, t->seq_idx);
        return;
    }
    x = (tc == ~0u ? 0u : tc) * u + sp * u / per;
    q->cnt = x / v;
    q->pos = x % v * per / u + sp * u % per / u;      /* (1/48 quarters -> samples, by the track's step) */
    q->slen = swing_step_len(t, rk_period(t, div, &x), q->cnt);
}

/* the step of the pattern lane l's step cnt is, and the loop it is in (a:b conditions). A lane of the track's LEN and DIV
 * (its CHANCE alone its own) stays on the track's step, also after LEN was turned while playing */
static uint32_t rk_place(const track_t *t, uint32_t l, const rk_seq_t *q, uint32_t cnt, uint32_t *loop)
{
    uint32_t len = rk_lane_len(t, l), i = trk_index(t);
    if (!rack_lane[rack_ti(t)][l][RK_LEN] && q->div == (uint32_t)t->p[P_SDIV]) {
        uint32_t x = t->seq_idx + (cnt - rk_tcnt[i]) + len;   /* (cnt: the track's step, the one before or after) */
        *loop = t->cond_loop + COND_LOOPS - 1u + x / len;
        return x % len;
    }
    *loop = cnt / len;
    return cnt % len;
}
/* lane l's step cnt plays (rep: a RATCH repeat of it) */
static void rk_lane_play(track_t *t, uint32_t l, rk_seq_t *q, uint32_t cnt, int rep)
{
    uint32_t loop, vel, hits, k, part, idx = rk_place(t, l, q, cnt, &loop);
    const step_t *s = &seq_steps(t)[idx];
    if (!rep) {
        uint32_t c = step_cond(s), skip = q->skip == cnt + 1u;
        q->rat = 0;
        q->skip = 0;
        if (skip || !((step_lanes(s) >> l) & 1u))
            return;
        k = rk_lane_chance(t, l);
        if (k < 100u && rng() % 100u >= k)
            return;
        if (c >= COND_FILL ? (c == COND_FILL) != (seq_fill != 0u)
                           : c ? loop % COND_B[c - 1u] != COND_A[c - 1u] - 1u
                               : step_chance(s) < 100u && rng() % 100u >= step_chance(s))
            return;
    }
    hits = step_ratchet(s);
    part = q->slen / hits;
    if (!rep)
        q->rat = (uint8_t)(hits - 1u);
    vel = (s->flags & SF_ACCENT) ? 127u : (s->vel ? s->vel : 96u);
    rk_lane_off(t, q);
    rk_armed[trk_index(t)] = (uint8_t)(idx + 1u);    /* (its locks on the step of its own loop) */
    for (k = 0; k < s->n && k < SNOTES; k++)         /* (another drum of the lane, a low tom: a note) */
        if (drum_lane(s->note[k]) == l)
            trk_note_on(t, q->note = s->note[k], vel);
    if ((s->hit >> l) & 1u)
        trk_note_on(t, q->note = DRUM_LANE_NOTE[l], (s->acc >> l) & 1u ? 127u : vel);
    rk_armed[trk_index(t)] = 0;
    q->off = part * (uint32_t)t->p[P_SGATE] / 128u;
}
/* the latched plays and RATCH repeats due by now; end: the step is over (whatever is left) */
static void rk_lane_due(track_t *t, uint32_t l, rk_seq_t *q, int end)
{
    if (q->late != ND_NONE && (end || q->pos >= q->late - 1u)) {
        q->late = ND_NONE;
        rk_lane_play(t, l, q, q->cnt, 0);
    }
    if (q->early != ND_NONE && (end || q->pos >= q->early - 1u)) {
        q->early = ND_NONE;
        q->fired = q->cnt + 2u;
        rk_lane_play(t, l, q, q->cnt + 1u, 0);
    }
    if (q->rat) {
        uint32_t loop, hits = step_ratchet(&seq_steps(t)[rk_place(t, l, q, q->cnt, &loop)]);
        if (q->rat >= hits)                           /* (edited to fewer meanwhile) */
            q->rat = 0;
        else if (!end && q->pos >= (hits - q->rat) * (q->slen / hits)) {
            q->rat--;
            rk_lane_play(t, l, q, q->cnt, 1);
        }
    }
}
/* the lane's next step starts; per: its DIV's straight length, slen: the step's swung one */
static void rk_lane_start(track_t *t, uint32_t l, rk_seq_t *q, uint32_t per, uint32_t slen)
{
    const step_t *st = seq_steps(t);
    uint32_t idx, loop, h;
    int32_t d;
    q->cnt++;
    idx = rk_place(t, l, q, q->cnt, &loop);
    q->slen = slen;
    q->rat = 0;
    q->early = q->late = ND_NONE;
    if (q->fired != q->cnt + 1u) {
        d = seq_nudge(t, &st[idx]);
        h = ((step_lanes(&st[idx]) >> l) & 1u) ? seq_time(t, idx, per) : 0u;
        if (d > 0 || h)
            q->late = (uint32_t)(d > 0 ? d : 0) * per / NUDGE_DIV + h + 1u;
        else
            rk_lane_play(t, l, q, q->cnt, 0);
    }
    q->fired = 0;
    if ((d = seq_nudge(t, &st[rk_place(t, l, q, q->cnt + 1u, &loop)])) < 0) {
        uint32_t back = (uint32_t)-d * per / NUDGE_DIV, at = (slen > back ? slen - back : 0u) + 1u;
        q->early = at < q->late ? q->late : at;
    }
}

/* n: what the sequencers advanced by (seq_tick's), rn: real samples (the note-offs) */
static __attribute__((noinline)) void rk_seq_tick(track_t *t, uint32_t n, uint32_t rn)
{
    uint32_t i = trk_index(t), l, own = song.playing ? rk_own_mask(t) : 0u, td = (uint32_t)t->p[P_SDIV];
    for (l = 0; l < NLANE; l++) {
        rk_seq_t *q = &rk_seq[i][l];
        uint32_t div, per, adv, rem, u = rk_div48(td);
        if (q->note) {
            if (q->off <= rn)
                rk_lane_off(t, q);
            else
                q->off -= rn;
        }
        if (!song.playing)                            /* (stopped: as it stands, MIDI Continue goes on from there) */
            continue;
        if (!((own >> l) & 1u)) {
            q->on = RL_OFF;
            continue;
        }
        div = rk_lane_div(t, l);
        per = rk_period(t, div, &rem);
        if (q->on == RL_OFF || (q->on == RL_RUN && q->div != div))
            rk_join(t, q, div);
        if (div == td) {                              /* on the track's steps */
            q->on = RL_RUN;
            q->div = (uint8_t)div;
            if (rk_tcnt[i] - q->cnt > 8u)             /* (never in a running transport) */
                rk_join(t, q, div);
            while (q->cnt != rk_tcnt[i]) {
                rk_lane_due(t, l, q, 1);
                rk_lane_start(t, l, q, per, step_samples(t, per, t->seq_idx));
            }
            q->pos = t->seq_pos;
            rk_lane_due(t, l, q, 0);
            continue;
        }
        adv = song.g[G_CLOCK] ? midi_grid_advance(&q->grid, n, div) : n;
        if (q->on == RL_START) {
            q->on = RL_RUN;
            q->div = (uint8_t)div;
            q->pos = adv = 0;
            q->grid.remainder = 0;
            rk_lane_start(t, l, q, per, swing_step_len(t, per, 0));
        }
        q->pos += adv;
        for (;;) {
            uint32_t cur = swing_step_len(t, per, q->cnt);
            rk_lane_due(t, l, q, q->pos >= cur);
            if (q->pos < cur)
                break;
            q->pos -= cur;
            if (rem && (q->grid.remainder += rem) >= u) {   /* (the samples the rounding lost: this step one longer) */
                q->grid.remainder = (q->grid.remainder - u) % u;
                q->pos -= q->pos ? 1u : 0u;
            }
            rk_lane_start(t, l, q, per, swing_step_len(t, per, q->cnt + 1u));
        }
    }
}
static void rk_seq_block(uint32_t n, uint32_t rn)
{
    uint32_t i;
    for (i = 0; i < NTRK; i++)
        if (rack_track(&trk[i]))
            rk_seq_tick(&trk[i], n, rn);
}

/* the step lane l is on, 0xFF with the transport stopped (the UI's playheads) */
static uint32_t rk_lane_at(const track_t *t, uint32_t l)
{
    const rk_seq_t *q = &rk_seq[trk_index(t)][l % NLANE];
    uint32_t loop;
    if (!song.playing)
        return 0xFFu;
    if (!((rk_own_mask(t) >> (l % NLANE)) & 1u))
        return t->seq_idx;
    return q->cnt == ~0u ? 0xFFu : rk_place(t, l % NLANE, q, q->cnt, &loop);
}

/* live recording: where a hit on lane l goes (an own lane), as rec_note finds it for the track: the step and its nudge
 * offset; a step still to play does not sound it a second time */
static uint32_t rk_rec_place(track_t *t, uint32_t l, int32_t *off)
{
    rk_seq_t *q = &rk_seq[trk_index(t)][l];
    uint32_t cur = q->slen ? q->slen : 1u, next = q->pos > cur / 2u, at = (q->cnt == ~0u ? 0u : q->cnt) + next, loop;
    *off = rec_nudge(q->pos >= cur ? 0 : next ? -(int32_t)(cur - q->pos) : (int32_t)q->pos, div_samples(rk_lane_div(t, l)));
    if (next ? q->fired != at + 1u : q->late != ND_NONE)
        q->skip = at + 1u;
    return rk_place(t, l, q, at, &loop);
}

/* live recording, a knob of the selected D track turned (motion_capture; i: the lane's value, v: as its knob shows it):
 * the lane's next hit gets it as a lock, so a turn over several hits leaves each the value it was struck with. The
 * sound's own value comes back when the knob rests (eng_rack.c rk_ro_back). Not recording: nothing, the sound's own moves */
static void rk_lock_rec(track_t *t, uint32_t i, int32_t v)
{
    uint32_t k = trk_index(t), l = rack_sel[k] % NLANE, len = rk_lane_len(t, l), at, j, f;
    if (i >= RK_LEN || !rec_on(t) || t != TSEL || !song.playing)
        return;
    f = motion_guard();
    if (rk_ro.mask && (rk_ro.trk != k || rk_ro.lane != l))
        rk_ro_back();
    if (!((rk_ro.mask >> i) & 1u))
        rk_ro.v[i] = rk_base(t, l, i);                /* (the lane has the old value yet: rack_ui_sync) */
    rk_ro.mask |= 1u << i;
    rk_ro.trk = (uint8_t)k;
    rk_ro.lane = (uint8_t)l;
    rk_ro.ms = fm1_ms;
    motion_unguard(f);
    at = rk_lane_at(t, l);
    at = at < len ? at : len - 1u;
    for (j = 1; j <= len; j++)
        if ((step_lanes(&t->step[(at + j) % len]) >> l) & 1u) {
            (void)llk_put(t, l, (at + j) % len, i, rk_lstored(i, v));
            return;
        }
}

/* an external clock's tempo moved (midi_clock.c): what is counted in samples keeps its place in the step */
static uint32_t midi_clock_scale(uint32_t value, uint32_t new_period, uint32_t old_period);
static uint32_t midi_clock_period(uint32_t quarter, uint32_t div);
static uint32_t midi_clock_scale_phase(uint32_t value, uint32_t new_period, uint32_t old_period, midi_grid_t *grid);
static void rk_seq_rescale(uint32_t i, uint32_t old_beat, uint32_t new_beat)
{
    uint32_t l;
    for (l = 0; l < NLANE; l++) {
        rk_seq_t *q = &rk_seq[i][l];
        uint32_t op = midi_clock_period(old_beat, q->div), np = midi_clock_period(new_beat, q->div);
        if (q->on != RL_RUN)
            continue;
        q->pos = midi_clock_scale_phase(q->pos, np, op, &q->grid);
        q->slen = midi_clock_scale(q->slen, np, op);
        if (q->late)
            q->late = midi_clock_scale(q->late - 1u, np, op) + 1u;
        if (q->early)
            q->early = midi_clock_scale(q->early - 1u, np, op) + 1u;
    }
}
#else
#define rk_seq_block(n, rn) ((void)0)
static void rk_seq_start(void) {}
static uint32_t rk_lane_len(const track_t *t, uint32_t l) { (void)l; return (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP); }
static void rk_seq_stop(uint32_t i) { (void)i; }
#define rk_seq_rescale(i, o, n) ((void)0)
static uint32_t rk_lane_at(const track_t *t, uint32_t l) { (void)l; return song.playing ? t->seq_idx : 0xFFu; }
#endif
