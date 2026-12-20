/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Projects (Phreak): eight slots, each a storage.c object of up to 12 KB (storage.c's flash map), the autosave in
 * the same format. Only the music playing lives in RAM (trk[], motion, ...); a slot is read from flash when it is
 * loaded, and a small directory (proj_dir: used, name, its patterns' lengths and pictures) keeps what the PROJECT
 * page shows. Without flash (FELUCCA_FLASH 0: the host tests) the slots are RAM.
 *
 * Phreak's own format ("PHR1"), little-endian: a 16-byte header, then blocks.
 *   header   u32 magic PROJ_MAGIC, u16 version (1), u16 blocks, u32 size (header and blocks), u32 reserved (0)
 *   block    u8 type, u8 reserved (0), u16 length, then that many bytes
 * A reader skips a block type it does not know, and gives what a project lacks its default (a track without a
 * TRACK block: its power-on sound; a parameter a TRACK block lacks: its default), so a newer firmware can add blocks
 * and parameters and an older one still loads the rest. A block it knows but cannot read refuses the project.
 *   PB_NAME       the name, up to PROJ_NAME_LEN bytes of ASCII 32..126
 *   PB_SONG       u8 the selected track, u8 reserved, then the globals as (u8 G_* id, i16 value), every one (G_* ids
 *                are frozen by the editor protocol; a load restores all but SLOT LOAD SAVE)
 *   PB_MIDI       MIDI IN TRACK's channel of each track (NTRK bytes, song.mch)
 *   PB_TRACK + k  u8 engine, u8 preset, then (u8 stable id, i16 value) a parameter (param_ids.h: an id never moves,
 *                never returns for another parameter)
 *   PB_STEPS + k  u8 the record's size (PROJ_STEP_REC), u8 steps (NSTEP), then a record a step: notes[6] (Phreak: all 6
 *                used: n <= 4), n, time, flags (accent slide ratchet nudge), vel, hit, acc, probability. A larger
 *                record (more fields at its end) reads its first PROJ_STEP_REC bytes
 *   PB_MOTION     u8 on, u8 reserved, then (u8 place, u8 flags (bit 0: a lock), u8 stable id, i8 value) a record
 *   PB_FM6 + k    the track's FM6 patch, packed (FM6_PACKED bytes)
 *   PB_RACK       (Phreak, 0.9.166) RACK's lanes: u8 lanes, u8 values a lane, then a track: u8 the lane its knobs show,
 *                the lanes' values (eng_rack.c rack_lane; its last four the lane's LEN DIV SHIFT CHANCE, 0 as older
 *                projects hold: the track's; 32 values up to 0.9.208: 28 (CHO) missing, the four after it one lower); a project without it: every track the first kit
 *   PB_LLOCK     (Phreak 2, 0.9.188) RACK's lane locks: u8 a record's size (3), u8 reserved, then (u16 key, u8 value) a
 *                record (core.h LLK_KEY). An older firmware skips the block
 * No checksum of its own: storage.c keeps a CRC over the whole object, the editor's backup its own. */
#define PROJ_MAGIC 0x31524850u                 /* "PHR1" */
#define PROJ_VERSION 1u
#define PROJ_SLOTS NPROJ                       /* 8 (core.h; storage.c reserves ST_PROJ_SLOTS) */
#define PROJ_NAME_LEN 12u
#define PROJ_STORE_MAX 12032u                  /* a storage object of three sectors (storage.c) */
#define PROJ_STEP_REC 13u
enum { PB_NAME = 1, PB_SONG = 2, PB_MIDI = 3, PB_CGEN = 4, PB_RACK = 5, PB_LLOCK = 6, PB_TRACK = 16, PB_STEPS = 32, PB_MOTION = 48,
       PB_FM6 = 64 };
#if !FELUCCA_STAB
#define RK_NV 16u                       /* (Phreak 2: eng_rack.c's, its FILTER and MIX values too) */
#define RK_JN(nv, j) (j)
#define RK_PID(p) 0
#else
#define RK_JN(nv, j) ((nv) <= 32u && (j) >= 28u ? (j) + 1u : (j))   /* (a value's place now) */
#endif
typedef struct {                               /* one track */
    int16_t p[P_COUNT];
    uint8_t engine, preset;
    step_t step[NSTEP];
    int16_t cg[CG_N];                          /* Phreak: its CHORD GEN's settings (params.c cg_set), */
    uint8_t cgloop[CG_MEM];                    /* its dice (cgen.c): TRIG PITCH ACCENT of each slot */
} proj_trk_t;
typedef struct {                               /* a project decoded (the main loop's proj_scratch) */
    uint32_t magic, size;
    int16_t g[G_COUNT];
    uint8_t sel, rsv[3];
    proj_trk_t t[NTRK];
    motion_store_t motion;
    uint8_t fm6[NTRK][FM6_PACKED];             /* each track's FM6 patch, packed (eng_fm6.c) */
    uint8_t mch[NTRK];                         /* MIDI IN TRACK's channels, as song.mch */
    uint8_t rack[NTRK][NLANE][RK_NV];          /* Phreak: RACK's lanes (eng_rack.c rack_lane) */
    uint8_t rack_sel[NTRK];                    /* .. the lane each track's knobs show */
    char name[PROJ_NAME_LEN];                  /* upper-case ASCII 32..126, 0-padded; "" = none */
    uint32_t sum;
} project_t;
typedef union { uint32_t align; uint8_t raw[PROJ_STORE_MAX]; } project_store_t;
#define PROJ_DEF_SOUND 0xFFu                   /* preset byte: the track's power-on sound, no steps (project_new) */

static uint32_t proj_hash(const void *p, uint32_t n)   /* FNV-1a over n bytes */
{
    const uint8_t *b = (const uint8_t *)p;
    uint32_t i, s = 0x811C9DC5u;
    for (i = 0; i < n; i++)
        s = (s ^ b[i]) * 16777619u;
    return s;
}
static uint32_t proj_sum(const project_t *p) { return proj_hash(p, sizeof *p - 4u); }
static int proj_ok(const project_t *q) { return q->magic == PROJ_MAGIC && q->size == sizeof *q &&
    q->sum == proj_sum(q) && motion_valid(&q->motion); }

static void proj_rack_default(project_t *q)    /* (Phreak) RACK: the first kit on every track */
{
#if FELUCCA_STAB
    uint32_t t;
    for (t = 0; t < NTRK; t++) {
        memcpy(q->rack[t], RACK_KITS[0].l, sizeof q->rack[t]);
        q->rack_sel[t] = 0;
    }
#else
    (void)q;
#endif
}
static void proj_fm6_init(project_t *q)        /* the init patch on every track */
{
    uint32_t t;
    for (t = 0; t < NTRK; t++)
        memcpy(q->fm6[t], FM6_INIT, FM6_PACKED);
    q->sum = proj_sum(q);
}
/* every track's engine one this firmware has a number for (a removed one plays ANALOG: ui.c gone_track) */
static int proj_engines_ok(const project_t *q)
{
    uint32_t t;
    for (t = 0; t < NTRK; t++)
        if (q->t[t].engine >= NENGINES)
            return 0;
    return 1;
}

/* 12 stored name bytes -> d (PROJ_NAME_LEN + 1): up to the first 0, upper case; a byte outside 32..126 makes it
 * no name (a damaged name never refuses the project) */
static uint32_t proj_name_get(char *d, const uint8_t *s)   /* its length */
{
    uint32_t i;
    for (i = 0; i < PROJ_NAME_LEN && s[i]; i++) {
        if (s[i] < 32u || s[i] > 126u) { i = 0; break; }
        d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32u : s[i]);
    }
    d[i] = 0;
    return i;
}

/* ---- the PHR1 writer: q -> out (at most max bytes); its length, 0 = it does not fit or q holds a value it cannot
 * store (never: every field below is written whole) ---- */
typedef struct { uint8_t *b; uint32_t n, max, blocks, at; int bad; } proj_w_t;
static void pw_u8(proj_w_t *w, uint32_t v) { if (w->n < w->max) w->b[w->n] = (uint8_t)v; else w->bad = 1; w->n++; }
static void pw_u16(proj_w_t *w, uint32_t v) { pw_u8(w, v & 255u); pw_u8(w, (v >> 8) & 255u); }
static void pw_u32(proj_w_t *w, uint32_t v) { pw_u16(w, v & 0xFFFFu); pw_u16(w, v >> 16); }
static void pw_begin(proj_w_t *w, uint32_t type) { pw_u8(w, type); pw_u8(w, 0); w->at = w->n; pw_u16(w, 0); }
static void pw_end(proj_w_t *w)
{
    uint32_t len = w->n - w->at - 2u;
    if (!w->bad && len <= 0xFFFFu) { w->b[w->at] = (uint8_t)len; w->b[w->at + 1u] = (uint8_t)(len >> 8); }
    else w->bad = 1;
    w->blocks++;
}
static uint32_t proj_pack(uint8_t *out, uint32_t max, const project_t *q)
{
    proj_w_t w = {out, 0, max, 0, 0, 0};
    uint32_t t, i, j;
    char n[PROJ_NAME_LEN + 1u];
    if (!motion_valid(&q->motion))
        return 0;
    pw_u32(&w, PROJ_MAGIC); pw_u16(&w, PROJ_VERSION); pw_u16(&w, 0); pw_u32(&w, 0); pw_u32(&w, 0);
    pw_begin(&w, PB_NAME);
    for (i = 0; i < proj_name_get(n, (const uint8_t *)q->name); i++)
        pw_u8(&w, (uint8_t)n[i]);
    pw_end(&w);
    pw_begin(&w, PB_SONG);
    pw_u8(&w, q->sel); pw_u8(&w, 0);
    for (i = 0; i < G_COUNT; i++) {
        pw_u8(&w, i); pw_u16(&w, (uint16_t)q->g[i]);
    }
    pw_end(&w);
    pw_begin(&w, PB_MIDI);
    for (t = 0; t < NTRK; t++)
        pw_u8(&w, q->mch[t] < MCH_N ? q->mch[t] : 0u);
    pw_end(&w);
    for (t = 0; t < NTRK; t++) {
        const proj_trk_t *d = &q->t[t];
        pw_begin(&w, PB_TRACK + t);
        pw_u8(&w, d->engine); pw_u8(&w, d->preset);
        for (i = 0; i < P_COUNT; i++) {
            pw_u8(&w, param_id(i)); pw_u16(&w, (uint16_t)d->p[i]);
        }
        pw_end(&w);
        pw_begin(&w, PB_STEPS + t);
        pw_u8(&w, PROJ_STEP_REC); pw_u8(&w, NSTEP);
        for (i = 0; i < NSTEP; i++) {
            const step_t *s = &d->step[i];
            for (j = 0; j < 6u; j++)
                pw_u8(&w, j < SNOTES ? s->note[j] : 0u);
            pw_u8(&w, s->n); pw_u8(&w, s->time); pw_u8(&w, s->flags); pw_u8(&w, s->vel);
            pw_u8(&w, s->hit); pw_u8(&w, s->acc); pw_u8(&w, s->probability);
        }
        pw_end(&w);
        pw_begin(&w, PB_FM6 + t);
        for (i = 0; i < FM6_PACKED; i++)
            pw_u8(&w, q->fm6[t][i]);
        pw_end(&w);
    }
    pw_begin(&w, PB_CGEN);                     /* Phreak: CHORD GEN: u8 CG_N, u8 CG_MEM, then a track: CG_N x u16, the dice */
    pw_u8(&w, CG_N); pw_u8(&w, CG_MEM);
    for (t = 0; t < NTRK; t++) {
        for (i = 0; i < CG_N; i++)
            pw_u16(&w, (uint16_t)q->t[t].cg[i]);
        for (i = 0; i < CG_MEM; i++)
            pw_u8(&w, q->t[t].cgloop[i]);
    }
    pw_end(&w);
    pw_begin(&w, PB_RACK);                     /* Phreak: RACK's lanes */
    pw_u8(&w, NLANE); pw_u8(&w, RK_NV);
    for (t = 0; t < NTRK; t++) {
        pw_u8(&w, q->rack_sel[t] % NLANE);
        for (i = 0; i < NLANE; i++)
            for (j = 0; j < RK_NV; j++)
                pw_u8(&w, q->rack[t][i][j]);
    }
    pw_end(&w);
    pw_begin(&w, PB_MOTION);
    pw_u8(&w, q->motion.on); pw_u8(&w, 0);
    for (i = 0; i < q->motion.count && i < MOTION_MAX; i++) {
        const motion_event_t *e = &q->motion.event[i];
        pw_u8(&w, e->place); pw_u8(&w, (e->param & MOTION_LOCK) ? 1u : 0u); pw_u8(&w, param_id(MOTION_ID(e)));
        pw_u8(&w, (uint8_t)e->value);
    }
    pw_end(&w);
    if (q->motion.lkn) {                       /* Phreak 2: RACK's lane locks */
        pw_begin(&w, PB_LLOCK);
        pw_u8(&w, 3); pw_u8(&w, 0);
        for (i = 0; i < q->motion.lkn && i < LLK_MAX; i++) { pw_u16(&w, q->motion.lk[i]); pw_u8(&w, q->motion.lv[i]); }
        pw_end(&w);
    }
    if (w.bad)
        return 0;
    out[6] = (uint8_t)w.blocks; out[7] = (uint8_t)(w.blocks >> 8);
    out[8] = (uint8_t)w.n; out[9] = (uint8_t)(w.n >> 8); out[10] = (uint8_t)(w.n >> 16); out[11] = (uint8_t)(w.n >> 24);
    return w.n;
}

/* the power-on sound of track k as a stored track (its engine's defaults; project_restore_runtime loads the preset) */
static void proj_trk_default(proj_trk_t *d, uint32_t k)
{
    uint32_t i;
    memset(d, 0, sizeof *d);
    d->engine = (uint8_t)trk_def_engine(k);
    d->preset = PROJ_DEF_SOUND;
    for (i = 0; i < P_COUNT; i++)
        d->p[i] = param_desc_of(d->engine, i)->def;
    for (i = 0; i < NSTEP; i++)
        d->step[i].time = ST_REST;
    for (i = 0; i < CG_N; i++)
        d->cg[i] = CGP[i].def;
    for (i = 0; i < CG_MEM; i++)                   /* (a sequence thrown, the same each time: a project without one) */
        d->cgloop[i] = (uint8_t)((i * 0x9Du + 0x3Bu) * 0x5Fu >> 3);
}

static void proj_steps(step_t *s)            /* a loaded sequence stays inside its fixed fields */
{
    uint32_t i, j;
    for (i = 0; i < NSTEP; i++) {
        if (s[i].n > SNOTES) s[i].n = SNOTES;
        if (s[i].time > ST_REST) s[i].time = ST_REST;
        for (j = 0; j < SNOTES; j++) s[i].note[j] &= 127u;
        s[i].acc &= s[i].hit;
    }
}
/* every value inside its range (a value stored by another firmware: the nearest it allows) */
static void proj_bound(project_t *q)
{
    uint32_t t, i;
    for (t = 0; t < NTRK; t++) {
        proj_steps(q->t[t].step);
        for (i = 0; i < NSTEP; i++) {
            step_t *s = &q->t[t].step[i];
            s->vel &= 127u;
            if (s->probability >= COND_FIRST + NCOND) s->probability = 0;
        }
        for (i = 0; i < P_COUNT; i++) {
            const param_desc_t *d = param_desc_of(q->t[t].engine % NENGINES, i);
            q->t[t].p[i] = (int16_t)param_fit(d, q->t[t].p[i]);
        }
    }
    q->sum = proj_sum(q);
}

/* ---- the PHR1 reader: n bytes at b -> q; 1 = a project (what it lacks: defaults), 0 = not one ---- */
static uint32_t pr_u16(const uint8_t *b) { return b[0] | (uint32_t)b[1] << 8; }
static uint32_t pr_u32(const uint8_t *b) { return pr_u16(b) | pr_u16(b + 2) << 16; }
static int proj_import(project_t *q, const void *buf, int n)
{
#if FELUCCA_STAB
    uint32_t rk_old = 0;                                /* RACK lanes of 32 values */
#endif
    const uint8_t *b = buf;
    uint32_t size, nb, pos = 16u, k, i, j, t;
    if (n < 16 || pr_u32(b) != PROJ_MAGIC || pr_u16(b + 4) != PROJ_VERSION)
        return 0;
    size = pr_u32(b + 8);
    nb = pr_u16(b + 6);
    if (size < 16u || size > (uint32_t)n)
        return 0;
    memset(q, 0, sizeof *q);
    q->magic = PROJ_MAGIC; q->size = sizeof *q;
    for (i = 0; i < G_COUNT; i++)
        q->g[i] = GP[i].def;
    for (t = 0; t < NTRK; t++)
        proj_trk_default(&q->t[t], t);
    for (t = 0; t < NTRK; t++)
        memcpy(q->fm6[t], FM6_INIT, FM6_PACKED);
    proj_rack_default(q);
    for (k = 0; k < nb; k++) {
        uint32_t type, len;
        const uint8_t *d;
        if (pos + 4u > size) return 0;
        type = b[pos]; len = pr_u16(b + pos + 2u); d = b + pos + 4u;
        if (pos + 4u + len > size) return 0;
        pos += 4u + len;
        if (type == PB_NAME) {
            char nm[PROJ_NAME_LEN] = {0};
            memcpy(nm, d, len < PROJ_NAME_LEN ? len : PROJ_NAME_LEN);
            memcpy(q->name, nm, PROJ_NAME_LEN);
        } else if (type == PB_SONG) {
            if (len < 2u || (len - 2u) % 3u) return 0;
            q->sel = d[0] < NTRK ? d[0] : 0u;
            for (i = 2u; i < len; i += 3u)
                if (d[i] < G_COUNT)
                    q->g[d[i]] = (int16_t)clamp((int16_t)pr_u16(d + i + 1u), GP[d[i]].min, GP[d[i]].max);
        } else if (type == PB_CGEN) {           /* (a later firmware's longer records: their first CG_N, CG_MEM) */
            uint32_t nc, nl, rec;
            if (len < 2u) return 0;
            nc = d[0]; nl = d[1]; rec = 2u * nc + nl;
            if (2u + rec * NTRK != len) return 0;
            if (nc < 12u || nl < CG_MEM) nc = nl = 0;    /* (the first test layout, 10 settings and 16 degrees: skipped;
                                                          * 12, before CHORD 2's DTUNE: read, DTUNE 0) */
            for (t = 0; t < NTRK; t++) {
                const uint8_t *r = d + 2u + rec * t;
                for (i = 0; i < nc && i < CG_N; i++)
                    q->t[t].cg[i] = (int16_t)clamp((int16_t)pr_u16(r + 2u * i), CGP[i].min, CGP[i].max);
                for (i = 0; i < nl && i < CG_MEM; i++)
                    q->t[t].cgloop[i] = r[2u * nc + i];
            }
        } else if (type == PB_RACK) {           /* (a later firmware's more lanes / values: their first) */
            uint32_t nl, nv;
            if (len < 2u) return 0;
            nl = d[0]; nv = d[1];
            if (2u + (1u + nl * nv) * NTRK != len) return 0;
            for (t = 0; t < NTRK; t++) {
                const uint8_t *r = d + 2u + (1u + nl * nv) * t;
                q->rack_sel[t] = r[0] % NLANE;
                for (i = 0; i < nl && i < NLANE; i++)
                    for (j = 0; j < nv && j < RK_NV; j++)
                        q->rack[t][i][RK_JN(nv, j)] = r[1u + i * nv + j] & 127u;
#if FELUCCA_STAB
                for (i = 0; i < NLANE && nv <= 32u; i++)
                    q->rack[t][i][RK_CHO] = 0;
                rk_old = nv > 16u && nv <= 32u;
#endif
            }
        } else if (type == PB_MIDI) {
            for (t = 0; t < NTRK && t < len; t++)
                q->mch[t] = d[t] < MCH_N ? d[t] : 0u;
        } else if (type >= PB_TRACK && type < PB_TRACK + NTRK) {
            proj_trk_t *tr = &q->t[type - PB_TRACK];
            if (len < 2u || (len - 2u) % 3u || d[0] >= NENGINES) return 0;
            tr->engine = d[0]; tr->preset = d[1];
            for (i = 0; i < P_COUNT; i++)                /* (the engine's defaults, then what the block holds) */
                tr->p[i] = param_desc_of(tr->engine, i)->def;
            for (i = 2u; i < len; i += 3u) {
                uint32_t p = param_of_id(d[i]);          /* (an id this firmware does not know: skipped) */
                if (p < P_COUNT)
                    tr->p[p] = (int16_t)pr_u16(d + i + 1u);
            }
            if (ENGINES[tr->engine] == &ENG_GONE) {      /* a removed engine (SAMPLE .. PHYS): ANALOG, its defaults; */
                tr->engine = 0; tr->preset = 0;          /* the mix, the sequencer's settings and the steps kept */
                for (i = P_E0; i < P_COUNT; i++)
                    tr->p[i] = param_desc_of(0, i)->def;
            }
        } else if (type >= PB_STEPS && type < PB_STEPS + NTRK) {
            proj_trk_t *tr = &q->t[type - PB_STEPS];
            uint32_t rec, ns;
            if (len < 2u) return 0;
            rec = d[0]; ns = d[1];
            if (rec < PROJ_STEP_REC || ns > NSTEP || 2u + rec * ns != len) return 0;
            for (i = 0; i < ns; i++) {
                const uint8_t *r = d + 2u + rec * i;
                step_t *s = &tr->step[i];
                for (j = 0; j < 6u; j++)
                    s->note[j] = r[j] & 127u;
                s->n = r[6] <= SNOTES ? r[6] : SNOTES;   /* (Phreak: 6-note chords) */
                s->time = r[7] <= ST_REST ? r[7] : ST_REST;
                s->flags = r[8]; s->vel = r[9] & 127u; s->hit = r[10]; s->acc = r[11] & r[10];
                s->probability = r[12] < COND_FIRST + NCOND ? r[12] : 0u;
            }
        } else if (type >= PB_FM6 && type < PB_FM6 + NTRK) {
            if (len != FM6_PACKED) return 0;
            for (i = 0; i < FM6_PACKED; i++)
                if (d[i] > 127u) return 0;
            memcpy(q->fm6[type - PB_FM6], d, FM6_PACKED);
        } else if (type == PB_MOTION) {
            if (len < 2u || (len - 2u) % 4u) return 0;
            q->motion.on = d[0];
            for (i = 2u; i < len && q->motion.count < MOTION_MAX; i += 4u) {
                uint32_t p = param_of_id(d[i + 2u]);
                motion_event_t *e = &q->motion.event[q->motion.count];
                uint32_t m;
                if (p >= 128u || !motion_param(p) || (int8_t)d[i + 3u] < -64)   /* (one this firmware cannot play: */
                    continue;                                                  /* dropped, the rest kept) */
                for (m = 0; m < q->motion.count; m++)
                    if (q->motion.event[m].place == d[i] && MOTION_ID(&q->motion.event[m]) == p)
                        break;
                if (m < q->motion.count)
                    continue;
                e->place = d[i];
                e->param = (uint8_t)(p | ((d[i + 1u] & 1u) ? MOTION_LOCK : 0u));
                e->value = (int8_t)d[i + 3u];
                q->motion.count++;
            }
        } else if (type == PB_LLOCK) {
            uint32_t rec = len < 2u ? 0u : d[0];
            if (rec < 3u || (len - 2u) % rec) return 0;
            for (i = 2u; i < len && q->motion.lkn < LLK_MAX; i += rec) {
                uint32_t key = pr_u16(d + i), m;
                for (m = 0; m < q->motion.lkn && q->motion.lk[m] != key; m++)
                    ;
                if ((key & 31u) >= RK_LEN || d[i + 2u] > 127u || m < q->motion.lkn)
                    continue;                           /* (one this firmware cannot play: dropped, the rest kept) */
                q->motion.lk[q->motion.lkn] = (uint16_t)key;
                q->motion.lv[q->motion.lkn++] = d[i + 2u];
            }
        }                                               /* (another type: a newer firmware's, skipped) */
    }
#if FELUCCA_STAB
    for (t = 0; t < NTRK && rk_old; t++)                /* (up to 0.9.208 FX's DST and CHO were the whole kit's) */
        if (q->t[t].engine == ENGI_RACK)
            rk_fx_spread(q->t[t].p, q->rack[t]);
#endif
    for (i = j = 0; i < q->motion.count; i++) {         /* (Phreak 2: up to 0.9.187 a RACK's E1..E16 (0.9.208: FX) moved whichever */
        uint32_t p = MOTION_ID(&q->motion.event[i]);    /* lane was shown, and its sound with it: dropped) */
        if (q->t[(q->motion.event[i].place >> 6) % NTRK].engine != ENGI_RACK || !RK_PID(p))
            q->motion.event[j++] = q->motion.event[i];
    }
    for (q->motion.count = (uint8_t)j; j < MOTION_MAX; j++)
        memset(&q->motion.event[j], 0, sizeof q->motion.event[j]);
    for (i = j = 0; i < q->motion.lkn; i++)             /* (no lanes on another engine) */
        if (q->t[(q->motion.lk[i] >> 14) % NTRK].engine == ENGI_RACK) {
            q->motion.lk[j] = q->motion.lk[i];
            q->motion.lv[j++] = q->motion.lv[i];
        }
    for (q->motion.lkn = (uint16_t)j; j < LLK_MAX; j++)
        q->motion.lk[j] = 0, q->motion.lv[j] = 0;
    if (!motion_valid(&q->motion))
        return 0;
    proj_bound(q);                                      /* (every value inside its range; and the sum) */
    return 1;
}

static project_t proj_scratch               /* decoded main-loop work, never audio ISR */
    __attribute__((section(".pool")));
static char proj_name[PROJ_NAME_LEN + 1u]    /* the name of the music as it is now (loaded, saved, the editor's */
    __attribute__((section(".pool")));       /* runtime restore); "" = none. A save takes it unless one is given */
#define PROJ_NO_SLOT 0xFFu
static uint8_t proj_cur = PROJ_NO_SLOT;      /* the slot the music was loaded from or last saved to (a rename of it
                                              * renames the music too); PROJ_NO_SLOT none (the editor's restore) */
static union {                               /* serialized main-loop work: a slot as stored (save, load, a backup) */
    project_store_t s;
    uint8_t raw[PROJ_STORE_MAX];               /* (the staging of a backup object too: editor_backup.c) */
    up_bank_t ub;                              /* (.. a user preset bank, the largest: 15.4 KB) */
} proj_wire_u __attribute__((section(".pool")));
#define proj_wire (proj_wire_u.s)
static uint32_t proj_wire_len;               /* the bytes of a project in proj_wire (proj_pack, slot_read) */
static uint8_t proj_wire_gen;                /* +1 whenever proj_wire is rewritten (a backup's runtime copy lives there) */

/* the PROJECT page's directory of the slots: kept on power-on and after every write of a slot (no flash read to draw) */
typedef struct {
    uint8_t used;
    char name[PROJ_NAME_LEN + 1u];
    uint16_t len48[NTRK];                      /* each track's pattern length, 1/48 quarters (project_info) */
    uint32_t den[NTRK];                        /* and its picture (proj_density) */
    uint8_t cells[NTRK];
} proj_dir_t;
static proj_dir_t proj_dir[PROJ_SLOTS] __attribute__((section(".pool")));

#if FELUCCA_FLASH
#define PROJ_DONE(m) m
#else
#define PROJ_DONE(m) m " (RAM)"                /* (no flash: what is kept goes with the power) */
static uint8_t proj_ram[PROJ_SLOTS][PROJ_STORE_MAX];   /* (no flash: the slots in RAM, the host tests) */
static uint32_t proj_ram_len[PROJ_SLOTS];
#endif
/* slot k's stored bytes -> dst (PROJ_STORE_MAX bytes); its length, 0 = an empty slot */
static uint32_t slot_read_to(uint32_t k, void *dst)
{
    int n = -1;
    k %= PROJ_SLOTS;
#if FELUCCA_FLASH
    if (flash_ok)
        n = st_load(OBJ_PROJECT0 + k, dst, PROJ_STORE_MAX);
#else
    n = (int)proj_ram_len[k];
    memcpy(dst, proj_ram[k], (uint32_t)n);
#endif
    return n > 0 ? (uint32_t)n : 0u;
}
/* slot k without a copy in RAM (the editor's backup): where its stored bytes are, their length (0: an empty slot) and
 * CRC-32, checked now; then any n of them from off (inside len) -> dst; 0 read */
typedef struct { uint32_t at, len, crc; } slot_at_t;
#if !FELUCCA_FLASH
static uint32_t st_crc32(const void *p, uint32_t n);   /* storage.c */
#endif
static __attribute__((unused)) void slot_find(uint32_t k, slot_at_t *s)
{
    s->at = s->len = s->crc = 0;
    k %= PROJ_SLOTS;
#if FELUCCA_FLASH
    if (flash_ok) {
        st_hdr_t h;
        int cur = st_current(OBJ_PROJECT0 + k, &h);
        if (cur < 0 || !h.len || h.len > PROJ_STORE_MAX)
            return;
        s->at = st_sector(OBJ_PROJECT0 + k, (uint32_t)cur) + ST_PAYLOAD_OFF;
        s->len = h.len;
        s->crc = h.crc;
    }
#else
    s->at = k;
    s->len = proj_ram_len[k];
    s->crc = st_crc32(proj_ram[k], s->len);
#endif
}
static __attribute__((unused)) int slot_part(const slot_at_t *s, uint32_t off, void *dst, uint32_t n)
{
#if FELUCCA_FLASH
    return st_read(s->at + off, dst, n);
#else
    memcpy(dst, proj_ram[s->at] + off, n);
    return 0;
#endif
}
static uint32_t slot_read(uint32_t k)        /* .. -> proj_wire */
{
    proj_wire_gen++;
    return proj_wire_len = slot_read_to(k, proj_wire.raw);
}
/* n bytes at b -> slot k (0: the slot empty); 0 written, else an error */
static int slot_write(uint32_t k, const void *b, uint32_t n)
{
    k %= PROJ_SLOTS;
#if FELUCCA_FLASH
    if (!flash_ok)
        return 3;
    return st_save(OBJ_PROJECT0 + k, b, n) ? 2 : 0;
#else
    memcpy(proj_ram[k], b, n);
    proj_ram_len[k] = n;
    return 0;
#endif
}
/* a track's pattern length: LEN steps of its DIV in 1/48 quarter notes (a 4/4 bar: 192) */
static uint32_t len48_of(int32_t len, int32_t div)
{
    uint32_t n = (uint32_t)clamp(len, TP[P_SLEN].min, TP[P_SLEN].max), d = (uint32_t)clamp(div, TP[P_SDIV].min, TP[P_SDIV].max);
    return n * (d < 6u ? 48u / DIV_DEN[d] : d < 10u ? 48u << (d - 5u) : 48u / DIV_DEN[d % 6u]);   /* (fx.c div_samples) */
}
/* SONG's picture of a pattern (ui_graph.c graph_song): its LEN steps in n = min(LEN, 16) cells (a cell: steps
 * c * LEN / n .. (c + 1) * LEN / n - 1), 2 bits a cell, cell c at bits 2c: a step weighs 0 (rest, empty, CHANCE 0),
 * 1 (a tie), 2 (a note or hit), 3 (accented); a cell's level is its steps' mean, rounded up (0..3) */
static uint32_t proj_density(const proj_trk_t *t, uint8_t *n)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), nc = len < 16u ? len : 16u, c, i, d = 0;
    for (c = 0; c < nc; c++) {
        uint32_t i0 = c * len / nc, i1 = (c + 1u) * len / nc, w = 0;
        for (i = i0; i < i1; i++) {
            const step_t *s = &t->step[i];
            if (s->time == ST_TIE)
                w += 1u;
            else if (s->time == ST_NOTE && (s->n || s->hit) && step_chance(s))
                w += (s->flags & SF_ACCENT) || s->acc ? 3u : 2u;
        }
        w = (w + (i1 - i0) - 1u) / (i1 - i0);
        d |= (w < 3u ? w : 3u) << (2u * c);
    }
    *n = (uint8_t)nc;
    return d;
}

/* the directory entry of slot k from its stored bytes (in proj_wire, n of them; 0: empty). Uses proj_scratch */
static void proj_dir_set(uint32_t k, uint32_t n)
{
    proj_dir_t *e = &proj_dir[k % PROJ_SLOTS];
    uint32_t t;
    memset(e, 0, sizeof *e);
    if (!n || !proj_import(&proj_scratch, &proj_wire, (int)n) || !proj_engines_ok(&proj_scratch))
        return;
    e->used = 1;
    proj_name_get(e->name, (const uint8_t *)proj_scratch.name);
    for (t = 0; t < NTRK; t++) {
        e->len48[t] = (uint16_t)len48_of(proj_scratch.t[t].p[P_SLEN], proj_scratch.t[t].p[P_SDIV]);
        e->den[t] = proj_density(&proj_scratch.t[t], &e->cells[t]);
    }
}
static void proj_dir_load(uint32_t k) { proj_dir_set(k, slot_read(k)); }
static int project_used(uint32_t slot) { return proj_dir[slot % PROJ_SLOTS].used; }

/* slot's name -> b (PROJ_NAME_LEN + 1 bytes), and (when not 0) its patterns' lengths and pictures; 0 = an empty slot */
static int project_info(uint32_t slot, char *b, uint16_t *len48, uint32_t *den, uint8_t *n)
{
    const proj_dir_t *e = &proj_dir[slot % PROJ_SLOTS];
    str_cpy(b, e->name, PROJ_NAME_LEN + 1u);
    if (len48) memcpy(len48, e->len48, sizeof e->len48);
    if (den) { memcpy(den, e->den, sizeof e->den); memcpy(n, e->cells, sizeof e->cells); }
    return e->used;
}
static int project_name(uint32_t slot, char *b) { return project_info(slot, b, 0, 0, 0); }


static void project_capture(project_t *p)
{
    uint32_t i;
    uint32_t f = motion_guard();
    memset(p, 0, sizeof *p);
    p->magic = PROJ_MAGIC;
    p->size = sizeof *p;
    for (i = 0; i < G_COUNT; i++)
        p->g[i] = song.g[i];
    p->sel = song.sel;
    for (i = 0; i < NTRK; i++) {
        for (uint32_t j = 0; j < P_COUNT; j++) p->t[i].p[j] = motion_base_value(&trk[i], j);
        p->t[i].engine = trk[i].eng_req;
        p->t[i].preset = trk[i].preset;
        memcpy(p->t[i].step, trk[i].step, sizeof trk[i].step);
        memcpy(p->t[i].cg, cg_set[i], sizeof p->t[i].cg);
        memcpy(p->t[i].cgloop, cgs[i].mem, CG_MEM);
        fm6_pack(fm6_patch[i], p->fm6[i]);
#if FELUCCA_STAB
        memcpy(p->rack[i], rack_lane[i], sizeof p->rack[i]);   /* (Phreak: RACK's lanes) */
        p->rack_sel[i] = rack_sel[i];
#endif
    }
    p->motion = motion;
    for (i = p->motion.count; i < MOTION_MAX; i++)      /* (no stale events past the count: a round trip is exact) */
        memset(&p->motion.event[i], 0, sizeof p->motion.event[i]);
    memcpy(p->mch, song.mch, sizeof p->mch);
    motion_unguard(f);
    memcpy(p->name, proj_name, str_len(proj_name));
    p->sum = proj_sum(p);
}


/* the music as it is now -> slot, named `name` (0: the current name; "" none); 0 saved, nonzero refused or failed.
 * The current name becomes the saved one */
static void proj_kept_now(void);
static int project_save_as(uint32_t slot, const char *name)
{
    project_t *p = &proj_scratch;
    uint32_t n;
    int rc;
    slot %= PROJ_SLOTS;
    if (transport_busy()) {                            /* a flash erase silences the audio and stalls the */
        ui_message("STOP TO SAVE");                     /* sequencer (storage_hw.c): only while stopped */
        return 1;
    }
    project_capture(p);
    if (name) {
        memset(p->name, 0, sizeof p->name);
        memcpy(p->name, name, str_len(name) < PROJ_NAME_LEN ? str_len(name) : PROJ_NAME_LEN);
    }
    proj_wire_gen++;
    if (!(n = proj_pack(proj_wire.raw, sizeof proj_wire, p))) { ui_message("SAVE FORMAT ERROR"); return 2; }
    proj_wire_len = n;
    if ((rc = slot_write(slot, &proj_wire, n)) != 0) {
        ui_message(rc == 3 ? "NO FLASH" : "SAVE ERROR");
        return 2;
    }
    proj_name_get(proj_name, (const uint8_t *)p->name);
    proj_dir_set(slot, n);
    proj_cur = (uint8_t)slot;
    pat_from_set(slot + 1u);
    proj_kept_now();
    ui_message(PROJ_DONE("SAVED"));
    return 0;
}
static int project_save(uint32_t slot) { return project_save_as(slot, 0); }
static void project_cur_name(char *b) { str_cpy(b, proj_name, PROJ_NAME_LEN + 1u); }   /* b: 13 bytes */

/* a stored project renamed in place (nothing else of it changes; the music playing is not touched, but the slot
 * it was loaded from / saved to: its name is the new one, the next SAVE's prefill): 0 done, 1 refused (playing,
 * an empty slot), 2 failed (the slot as it was) */
static int project_rename(uint32_t slot, const char *name)
{
    project_t *p = &proj_scratch;
    uint32_t n;
    slot %= PROJ_SLOTS;
    if (transport_busy()) {
        ui_message("STOP TO SAVE");
        return 1;
    }
    if (!(n = slot_read(slot)) || !proj_import(p, &proj_wire, (int)n)) {
        ui_message("EMPTY SLOT");
        return 1;
    }
    memset(p->name, 0, sizeof p->name);
    memcpy(p->name, name, str_len(name) < PROJ_NAME_LEN ? str_len(name) : PROJ_NAME_LEN);
    p->sum = proj_sum(p);
    proj_wire_gen++;
    if (!(n = proj_pack(proj_wire.raw, sizeof proj_wire, p))) { ui_message("SAVE FORMAT ERROR"); return 2; }
    proj_wire_len = n;
    if (slot_write(slot, &proj_wire, n)) {
        ui_message("SAVE ERROR");
        return 2;
    }
    proj_dir_set(slot, n);
    if (proj_cur == slot)
        proj_name_get(proj_name, (const uint8_t *)p->name);
    ui_message(PROJ_DONE("RENAMED"));
    return 0;
}

/* a stored project erased (SAVE > PROJECT, KNOB 2 ERASE, the dialog): the slot empty. Written as a save is (st_save:
 * the other copy erased and an empty record committed last), so a power cut leaves the project there or the slot
 * empty, never half of either. The music playing is not touched: it keeps its name; were it loaded from or last
 * saved to this slot it now has none. 0 erased, 1 refused (playing, an empty slot), 2 failed (the slot as it was) */
static int project_erase(uint32_t slot)
{
    uint32_t k;
    slot %= PROJ_SLOTS;
    if (transport_busy()) {                            /* (a flash erase silences the audio: project_save_as) */
        ui_message("STOP TO ERASE");
        return 1;
    }
    if (!project_used(slot)) {
        ui_message("EMPTY SLOT");
        return 1;
    }
    if (slot_write(slot, &proj_wire, 0)) {
        ui_message("ERASE ERROR");
        return 2;
    }
    memset(&proj_dir[slot], 0, sizeof proj_dir[slot]);
    if (proj_cur == slot)
        proj_cur = PROJ_NO_SLOT;
    for (k = 0; k < NTRK; k++)
        if (pat_from[k] == slot + 1u)
            pat_from[k] = 0;
#if FELUCCA_FLASH
    {
        char b[20] = "PROJECT A ERASED";
        b[8] = (char)('A' + slot);
        ui_message(b);
    }
#else
    ui_message("ERASED (RAM)");
#endif
    return 0;
}

static int project_restore_runtime(const project_t *input)
{
    project_t *p = &proj_scratch;
    uint32_t i, k;
    if (!proj_ok(input) || !proj_engines_ok(input)) return 1;
    mom_back(0);                                  /* (ui_input.c MOMENTARY: the values as they were, then the load) */
    memset(drum_mute, 0, sizeof drum_mute);       /* (1.4.1: the DRUM lanes' mutes, performance state) */
    if (p != input) memcpy(p, input, sizeof *p);
    transport_req = 2;
    panic_req = (1u << NTRK) - 1u;
    fm1_irq_off();                                      /* the audio ISR must not see half a project */
    seq_stop();
    transport_req = 0;
    motion = p->motion;
    memset(motion_active, 0, sizeof motion_active);
    motion_base_valid = 0;
    for (i = 0; i < G_COUNT; i++)
        if (i != G_SLOT && i != G_LOAD && i != G_SAVE)
            song.g[i] = (int16_t)clamp(p->g[i], GP[i].min, GP[i].max);
    for (k = 0; k < NTRK; k++)                          /* MIDI IN TRACK's channels (1.5.5; 0, channels 1..4, before) */
        song.mch[k] = (uint8_t)(p->mch[k] < MCH_N ? p->mch[k] : 0u);
    midi_route = MIDI_ROUTE_AGAIN;                      /* (events_block: what the channels no longer hear let go) */
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        const proj_trk_t *s = &p->t[k];
        uint32_t e = s->engine;                         /* (< NENGINES: proj_engines_ok) */
        t->eng_req = (uint8_t)e;
        t->user = 0;                                    /* (no user preset slot is saved) */
        for (i = 0; i < P_COUNT; i++) {                 /* every value back inside its range (param_fit) */
            const param_desc_t *d = param_desc_of(e, i);
            t->p[i] = (int16_t)param_fit(d, s->p[i]);
        }
        t->preset = (uint8_t)(ENGINES[e]->npresets ? (s->preset == PROJ_DEF_SOUND ? 0u : s->preset) % ENGINES[e]->npresets : 0u);
        memcpy(t->step, s->step, sizeof t->step);
        memcpy(cg_set[k], s->cg, sizeof cg_set[k]);    /* Phreak: CHORD GEN */
        memcpy(cgs[k].mem, s->cgloop, CG_MEM);
#if FELUCCA_STAB
        memcpy(rack_lane[k], p->rack[k], sizeof rack_lane[k]);   /* (Phreak: RACK's lanes; its knobs P_E0..P_E7 as saved) */
        rack_sel[k] = p->rack_sel[k] % NLANE;
        rk_snd_clear(k);
        if (e == ENGI_RACK && p->sel == k)
            ui.lane = rack_sel[k];
#endif
        proj_steps(t->step);
        {   /* the project's own FM6 patch, never reloaded from SLOT: F n if it is that factory patch, else OWN */
            uint8_t v[FP_SIZE + 1u];
            fm6_unpack(p->fm6[k], v);
            fm6_set_patch(k, v);
            fm6_adopt(k);
        }
    }
    song.sel = (uint8_t)(p->sel < NTRK ? p->sel : 0u);
    fm1_irq_on();
    proj_name_get(proj_name, (const uint8_t *)p->name);
    proj_cur = PROJ_NO_SLOT;                            /* (project_load: its slot) */
    pat_from_set(0);                                    /* (project_load: its slot; the header's letter) */
    undo.trk = 0;                                       /* (ui.c) the undo copy belongs to the old project */
    undo_depth++;                                       /* and these loads take none */
    for (k = 0; k < NTRK; k++) {                        /* the power-on sounds (project_new) */
        track_t *t = &trk[k];
        if (p->t[k].preset == PROJ_DEF_SOUND) {
            apply_preset_to(t, TRK_DEF_AT(k, 1));
            track_defaults_steps(t);
        }
        pat_sig[k] = ~steps_sig(t);                     /* a project's steps are the user's */
    }
    undo_depth--;
    sync_reload = 1;
    ui.force = 1;
    proj_kept_now();
    ui_message("LOADED");
    return 0;
}
/* MENU > SYSTEM > CLEAR ALL (1.8, #266): the music as a new project, loaded as one is: every track its power-on
 * engine and sound with no steps or automation, the song order, BPM and the rest of the project's values their
 * defaults, the FM6 init patch, no name and no slot. The stored projects, user presets, samples, settings and MIDI
 * LEARN stay (an autosave follows as after any change). 0 done, 1 refused (as project_restore_runtime) */
static int project_new(void)
{
    project_t *q = &proj_scratch;
    uint32_t i;
    memset(q, 0, sizeof *q);
    q->magic = PROJ_MAGIC;
    q->size = sizeof *q;
    for (i = 0; i < G_COUNT; i++)
        q->g[i] = GP[i].def;
    for (i = 0; i < NTRK; i++)
        proj_trk_default(&q->t[i], i);                  /* (project_restore_runtime: the power-on sound, no steps) */
    proj_rack_default(q);
    proj_fm6_init(q);                                   /* (and the sum) */
    if (project_restore_runtime(q))
        return 1;
    ui_message("ALL CLEARED");
    return 0;
}
static void project_load(uint32_t slot)
{
    uint32_t n;
    slot %= PROJ_SLOTS;
    if (!(n = slot_read(slot)) || !proj_import(&proj_scratch, &proj_wire, (int)n) || !proj_engines_ok(&proj_scratch)) {
        ui_message("EMPTY SLOT");
        return;
    }
    proj_bound(&proj_scratch);
    if (!project_restore_runtime(&proj_scratch)) {
        proj_cur = (uint8_t)slot;
        pat_from_set(slot + 1u);
    }
}

/* settings + learned panel table: one flash object. The flash copy wins at
 * boot (the .noinit copies are garbage after a power-off). */
#include "settings_persist.c"
#if FELUCCA_FLASH
static persist_t persist_saved __attribute__((section(".pool")));
static persist_t persist_tmp __attribute__((section(".pool")));   /* (main loop: settings_poll, persist_boot) */
static uint8_t persist_pending;                 /* 1 requested, 2 waiting after a flash error */
static uint32_t persist_retry_ms;
#endif

static uint32_t flash_id;                         /* (ui_menu.c shows it; declared again for builds without the menu) */
static void persist_boot(void)                    /* before settings_init / panel_init */
{
#if FELUCCA_FLASH
    persist_t *p = &persist_tmp;
    uint32_t f = irq_save();
    flash_id = FL_FAR(fl_jedec_ram)();
    flash_ok = flash_id == 0x856014u || flash_id == 0xB36014u; /* known 1 MiB parts, else RAM-only */
    irq_restore(f);
    if (!flash_ok)
        return;
    fl_plain_window_init();                        /* flash above 0x93000 reads as plaintext through XIP
                                                    * (Phreak: no user samples any more) */
    {
        int n = st_load(OBJ_SETTINGS, &proj_wire, sizeof proj_wire);   /* (a later firmware's may be longer) */
        memcpy(p, &proj_wire, sizeof *p);
        if (settings_import(p, n > (int)sizeof *p ? (int)sizeof *p : n))
            persist_saved = *p;
    }
    {   /* the projects' directory, so the slot list is right after power-on */
        uint32_t i;
        for (i = 0; i < PROJ_SLOTS; i++)
            proj_dir_load(i);
    }
    up_boot();                                     /* user presets */
#endif
}


static void settings_poll(void)
{
#if FELUCCA_FLASH
    persist_t *p = &persist_tmp;
    if (!persist_pending || !flash_ok || transport_busy() ||
        (persist_pending == 2u && (uint32_t)(fm1_ms - persist_retry_ms) < 1000u))
        return;
    *p = persist_saved;
    settings_export(p);
    if (!memcmp(p, &persist_saved, sizeof *p)) {
        persist_pending = 0;
        return;                                    /* unchanged: no erase cycle */
    }
    if (st_save(OBJ_SETTINGS, p, sizeof *p) == 0) {
        persist_saved = *p;
        persist_pending = 0;
    } else {
        persist_pending = 2;
        persist_retry_ms = fm1_ms;
    }
#endif
}

static void settings_save(void)
{
#if FELUCCA_FLASH
    persist_pending = 1;
#endif
    settings_poll();
}

/* The autosave (1.2, Discussion #130): the music as it is (what a project holds: every track's sound, steps, LEN DIV
 * SWING GATE, mix, the song, the automation and locks, the FM6 patches, the name) kept in its own storage object
 * (OBJ_AUTOSAVE, A/B in storage.c's flash map, never one of the project slots), and put back at power-on
 * (autosave_boot) with MENU > SYSTEM > RESTORE LAST ON (the default). Flash wear: a 4 KiB erase per write, the two
 * sectors taking turns, so a write only when
 *   - something a project holds changed since the last one (autosave_sig: a hash of those values, no copy; not the
 *     selected track, nor the PROJECT page's own controls),
 *   - and it has stayed the same for AS_IDLE_MS (10 s) with the transport stopped, no key or button down, no voice
 *     sounding and no editor transfer (a backup or a sample: autosave_hold); an erase stops the audio for its
 *     ~40 ms, as every save does, so it never happens while anything plays,
 *   - and at least AS_GAP_MS (60 s) after the one before (AS_RETRY_MS after a failed write).
 * So at most one write a minute while editing, none while playing or idle: about 100,000 erase cycles per sector
 * give over 200,000 writes, a write a minute for 8 hours a day for over a year, far more with real pauses.
 * RESTORE LAST OFF writes none (and restores none). Never after a crash, a hang or a failed boot (main.c): the music
 * that was playing then could be what crashed. Checked every AS_POLL_MS; the main loop only (never the audio ISR) */
#define AS_POLL_MS 250u
#define AS_IDLE_MS 10000u
#define AS_GAP_MS 60000u
#define AS_RETRY_MS 30000u
static struct {
    uint32_t saved, seen;                        /* the signature written last (or loaded at power-on), seen last */
    uint32_t t, last, poll;                      /* fm1_ms: seen changed / busy, the last write, the last check */
    uint32_t writes;                             /* (written since power-on: the host tests count them) */
    uint8_t wrote, err;                          /* a write since power-on (last is valid); the last one failed */
} as __attribute__((section(".pool")));

static uint32_t as_mix(uint32_t h, const void *p, uint32_t n)   /* FNV-1a, continued */
{
    const uint8_t *b = p;
    while (n--) {
        h ^= *b++;
        h *= 16777619u;
    }
    return h;
}

/* what an autosave would hold, hashed (no copy, no RAM): project_capture's values */
static uint32_t autosave_sig(void)
{
    uint32_t h = 2166136261u, i, j;
    for (i = 0; i < NTRK; i++) {
        const track_t *t = &trk[i];
        for (j = 0; j < P_COUNT; j++) {
            int16_t v = motion_base_value(t, j);
            h = as_mix(h, &v, sizeof v);
        }
        h = as_mix(h, &t->eng_req, 1);
        h = as_mix(h, &t->preset, 1);
        h = as_mix(h, t->step, sizeof t->step);
        h = as_mix(h, fm6_patch[i], sizeof fm6_patch[i]);
#if FELUCCA_STAB
        if (rack_track(t))                              /* (Phreak 2: RACK's lanes, those no knob shows too) */
            h = as_mix(h, rack_lane[i], sizeof rack_lane[i]);
#endif
    }
    for (i = 0; i < G_COUNT; i++)
        if (i != G_SLOT && i != G_NAME && i != G_LOAD && i != G_SAVE)
            h = as_mix(h, &song.g[i], sizeof song.g[i]);
    h = as_mix(h, song.mch, sizeof song.mch);           /* (1.5.5: MIDI IN TRACK's channels, the project's) */
    h = as_mix(h, &motion, sizeof motion);
    return as_mix(h, proj_name, sizeof proj_name);
}

/* 1.8: the music as a stored project holds it, when it last was one (a PROJECT load or save, CLEAR ALL, power-on):
 * PROJECT LOAD asks first when it has changed since (ui_input.c CF_LOAD_PROJ) */
static uint32_t proj_kept;
static void proj_kept_now(void) { proj_kept = autosave_sig(); }
static int proj_changed(void) { return autosave_sig() != proj_kept; }

/* nothing going on that an erase (the audio stopped ~40 ms) would be heard in, or would race */
static int autosave_quiet(void)
{
    uint32_t k, i;
    if (transport_busy() || fm1_in.notes || fm1_in.buttons)
        return 0;
    for (k = 0; k < NTRK; k++)
        for (i = 0; i < NVOICE; i++)
            if (trk[k].v[i].active)
                return 0;
    return 1;
}

static void autosave_hold(void) { as.t = fm1_ms; }   /* the editor's transfers: their staging RAM is proj_wire */

/* main loop, every pass (after settings_poll) */
static void autosave_poll(void)
{
#if FELUCCA_FLASH
    uint32_t sig;
    if (!flash_ok || fm1_ms - as.poll < AS_POLL_MS)
        return;
    as.poll = fm1_ms;
    sig = autosave_sig();
    if (sig != as.seen || !autosave_quiet()) {
        as.seen = sig;
        as.t = fm1_ms;
        return;
    }
    if (sig == as.saved || (ui_prefs & PREF_RESTORE_OFF) || fm1_ms - as.t < AS_IDLE_MS ||
        (as.wrote && fm1_ms - as.last < (as.err ? AS_RETRY_MS : AS_GAP_MS)))
        return;
    as.last = fm1_ms;
    as.wrote = 1;
    project_capture(&proj_scratch);
    proj_wire_gen++;
    proj_wire_len = proj_pack(proj_wire.raw, sizeof proj_wire, &proj_scratch);
    as.err = !proj_wire_len || st_save(OBJ_AUTOSAVE, &proj_wire, proj_wire_len) != 0;
    if (!as.err) {
        as.saved = sig;
        as.writes++;
    }
#endif
}

/* power-on, after the defaults (main.c): the autosave becomes the music when `allowed` (no crash, hang or failed boot
 * before) and RESTORE LAST is ON; an autosave that does not load (none, torn, damaged, another format) is ignored.
 * The music now (restored or not) is what is saved: nothing is written until it changes. 1 = restored */
#include "demo.c"                               /* (Phreak 2) the power-on song */
static int autosave_boot(int allowed)
{
    int rc = 0;
#if FELUCCA_FLASH
    if (flash_ok && allowed && !(ui_prefs & PREF_RESTORE_OFF)) {
        int n;
        proj_wire_gen++;
        n = st_load(OBJ_AUTOSAVE, &proj_wire, sizeof proj_wire);
        if (n > 0 && proj_import(&proj_scratch, &proj_wire, n) && proj_engines_ok(&proj_scratch)) {
            proj_bound(&proj_scratch);
            if (!project_restore_runtime(&proj_scratch)) {
                ui_message("RESTORED");
                rc = 1;
            }
        }
#if FELUCCA_STAB
        else if (n <= 0 && TRK_DEF_NEW && !demo_load())   /* (Phreak 2) no autosave yet: the power-on song (demo.c) */
            ui_message("PRESS PLAY");
#endif
    }
#else
    (void)allowed;
#endif
    as.saved = as.seen = autosave_sig();
    as.t = fm1_ms;
    proj_kept_now();
    return rc;
}

#if FELUCCA_FLASH
_Static_assert(PROJ_SLOTS <= ST_PROJ_SLOTS, "every project slot has its storage object");
_Static_assert(PROJ_STORE_MAX == ST_PROJ_NSEC * ST_SECTOR - ST_PAYLOAD_OFF, "a project is a storage object");
_Static_assert(sizeof(project_store_t) <= ST_PROJ_NSEC * ST_SECTOR - ST_PAYLOAD_OFF, "a project fits its storage object");
_Static_assert(sizeof(persist_t) <= ST_PAYLOAD_MAX, "settings do not fit one flash sector");
#endif
