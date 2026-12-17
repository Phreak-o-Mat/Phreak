/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* User presets (editor protocol v2, cmds 16-21; the SAVE > USER page), Phreak's format: UP_SLOTS (48) slots in two
 * storage.c objects (OBJ_UPRESET0/1, 24 records each, A/B over four sectors: storage.c's flash map), mirrored in RAM so
 * browsing never reads flash. A record ("PHU1" banks, record version 1):
 *   engine, category (category.c CAT_*, 0: the engine's), a name;
 *   the sound's values by stable parameter id (param_ids.h): *up_vp(r, up_vslot(id)), ids 0..127 and the engine's
 *     192..223 in v[], ids 128..151 in vx[] (Phreak's LFOs: carved from the reserved bytes, the record's size and
 *     version the same; a record from before them holds 0 there: LFO 3's MODE DEST DEPTH STEP, 0 = their default);
 *     UP_NONE where a value was not stored (a parameter of a later firmware's here, or one this record's firmware
 *     did not have): it loads as its engine's default. Ids never move, so a record keeps every value across firmware;
 *   a 16-step pattern: kind 0 notes (note[i][0] the step's note, 0 rest; note[i][1..] the chord's other notes, 0
 *     none; flags[i] accent slide tie ratchet as the factory PATTERNS[]), kind 1 a DRUM grid (note[i][0] the lanes
 *     struck, flags[i] their accents);
 *   an FM6 sound's own patch (eng_fm6.c fm6_pack, 128 bytes; none (fm6_has 0): SLOT F n loads that factory patch,
 *     OWN the init voice); a RACK kit: its eight lanes there (Phreak 2, up_lanes).
 * Loading one loads the sound only; its pattern is offered by SAVE > PHRASES ("U07", up_pat_load).
 * A bank whose magic, record size or slot count differ reads as empty; so does a record of another version (a later
 * firmware's: its bytes kept until its bank is written again). Felucca's user presets (UPB1, elsewhere in flash) are
 * not read. */
#define UP_PER_BANK 24u
#define UP_NBANK (UP_SLOTS / UP_PER_BANK)
#define UP_USED 0xA5u
#define UP_VER 1u
#define UP_NV 160u                               /* values: stable ids 0..127, then 192..223 */
#define UP_NVX 24u                               /* .. then 128..151 (vx[]) */
#define UP_NALL (UP_NV + UP_NVX)
#define UP_NONE (-32768)                         /* a value not stored: the engine's default */
#define UP_NOTES 6u                              /* a step's notes (Phreak's chords: up to 6) */
#define UP_BANK_MAGIC 0x31555048u                /* "PHU1" */
typedef struct {
    uint8_t used, ver, engine, cat;              /* UP_USED, UP_VER, engine, CAT_* (0: listed by its engine) */
    char name[12];                               /* ASCII 32..126, 0-padded (no 0 when 12 long) */
    int16_t v[UP_NV];
    uint8_t kind, fm6_has, rsv0[2];              /* the pattern's kind (0 notes, 1 a DRUM grid); 1 = fm6[] holds a patch */
    uint8_t note[16][UP_NOTES], flags[16];
    uint8_t fm6[FM6_PACKED];
    int16_t vx[UP_NVX];                          /* stable ids 128..151 (Phreak: was reserved, 0) */
    uint8_t rsv[12];                             /* room for later fields (0) */
} up_rec_t;
typedef struct {
    uint32_t magic;
    uint16_t rsize, nslot;
    uint32_t rsv[2];
    up_rec_t r[UP_PER_BANK];
} up_bank_t;
_Static_assert(sizeof(up_rec_t) == 640, "user preset record layout");
_Static_assert(UP_SLOTS % UP_PER_BANK == 0 && UP_SLOTS <= 64u, "user preset banks (favourites: 64 bits)");
static up_bank_t up_bank[UP_NBANK] __attribute__((section(".pool")));   /* (main loop only) */

static up_rec_t *up_rec(uint32_t k) { return &up_bank[(k % UP_SLOTS) / UP_PER_BANK].r[k % UP_PER_BANK]; }

/* a stable id's place in v[], UP_NV: none */
static uint32_t up_vslot(uint32_t id)
{
    return id < 128u ? id : id >= PID_E0 && id < PID_E0 + 32u ? 128u + id - PID_E0 : id < 128u + UP_NVX ? UP_NV + id - 128u
                                                                                                         : UP_NALL;
}
/* a slot's value (s < UP_NALL) */
static int16_t *up_vp(up_rec_t *r, uint32_t s) { return s < UP_NV ? &r->v[s] : &r->vx[s - UP_NV]; }
static int16_t up_vget(const up_rec_t *r, uint32_t s) { return s < UP_NV ? r->v[s] : r->vx[s - UP_NV]; }

#include "category.c"
static uint32_t up_cat_of(const up_rec_t *r) { return r->cat && r->cat < CAT_N ? r->cat : cat_of_engine(r->engine); }
static void up_set_cat(up_rec_t *r, uint32_t c) { if (c && c < CAT_N) r->cat = (uint8_t)c; }   /* c 0: kept */

static int up_name_ok(const uint8_t *s, uint32_t n)   /* 1..12 printable ASCII */
{
    uint32_t i;
    if (!n || n > 12u)
        return 0;
    for (i = 0; i < n; i++)
        if (s[i] < 32u || s[i] > 126u)
            return 0;
    return 1;
}
static int up_valid(const up_rec_t *r)
{
    uint32_t n;
    for (n = 0; n < 12u && r->name[n]; n++)
        ;
    return r->used == UP_USED && r->ver == UP_VER && r->engine < NENGINES && r->kind <= 1u &&
           up_name_ok((const uint8_t *)r->name, n);
}
static int up_used(uint32_t k) { return k < UP_SLOTS && up_valid(up_rec(k)); }
static int up_grid(const up_rec_t *r) { return r->kind == 1u; }

static void up_name(uint32_t k, char *b)       /* upper case, 0-terminated: b holds 13 */
{
    const up_rec_t *r = up_rec(k);
    uint32_t i;
    for (i = 0; i < 12u && r->name[i]; i++)
        b[i] = r->name[i] >= 'a' && r->name[i] <= 'z' ? (char)(r->name[i] - 32) : r->name[i];
    b[i] = 0;
}

static void up_pat_norm(uint8_t *note, uint8_t *flags)   /* note[UP_NOTES]: tie: no note; rest: no flags */
{
    uint32_t j;
    for (j = 0; j < UP_NOTES; j++)
        note[j] &= 127u;
    if (*flags & 4u) {
        memset(note, 0, UP_NOTES);
        *flags = 4;
    } else if (!note[0]) {
        memset(note, 0, UP_NOTES);
        *flags = 0;
    } else {
        *flags = (uint8_t)(*flags & (SF_ACCENT | SF_SLIDE | SF_RATCH));
    }
}
/* a record's pattern inside its fields (UP_PUT and SAVE store it so; flash or a restored backup may hold anything) */
static void up_rec_norm(up_rec_t *r)
{
    uint32_t k;
    for (k = 0; k < 16u; k++)
        if (up_grid(r)) {
            memset(r->note[k] + 1, 0, UP_NOTES - 1u);
            r->flags[k] &= r->note[k][0];          /* a drum grid: accents only on its hits */
        } else
            up_pat_norm(r->note[k], &r->flags[k]);
    if (r->fm6_has > 1u)
        r->fm6_has = 0;
    for (k = 0; r->fm6_has && k < FM6_PACKED; k++)
        if (r->fm6[k] > 127u)
            r->fm6_has = 0;
}
/* after loading bank b (len bytes, -1 = none): wrong shape -> empty; each record's pattern inside its fields */
static void up_bank_check(uint32_t b, int len)
{
    up_bank_t *bk = &up_bank[b];
    uint32_t i;
    if (len != (int)sizeof *bk || bk->magic != UP_BANK_MAGIC || bk->rsize != sizeof(up_rec_t) ||
        bk->nslot != UP_PER_BANK)
        memset(bk, 0, sizeof *bk);
    for (i = 0; i < UP_PER_BANK; i++)
        if (up_valid(&bk->r[i]))
            up_rec_norm(&bk->r[i]);
}

static void up_pat_from(up_rec_t *r, const step_t *st)   /* the first 16 steps -> the pattern (notes) */
{
    uint32_t i, j;
    r->kind = 0;
    for (i = 0; i < 16u; i++) {
        memset(r->note[i], 0, UP_NOTES);
        if (st[i].time == ST_NOTE)
            for (j = 0; j < st[i].n && j < SNOTES && j < UP_NOTES; j++)
                r->note[i][j] = st[i].note[j];
        r->flags[i] = st[i].time == ST_TIE ? 4u : (uint8_t)(st[i].flags & ~SF_NUDGE);   /* (no nudge: 4 is the tie here) */
        up_pat_norm(r->note[i], &r->flags[i]);
    }
}
static int up_pat_empty(const up_rec_t *r)
{
    uint32_t i;
    for (i = 0; i < 16u; i++)
        if (r->note[i][0])
            return 0;
    return 1;
}

/* the sound's values (P_* order, P_COUNT) -> the record (by stable id); every other place UP_NONE */
static void up_set_values(up_rec_t *r, const int16_t *v)
{
    uint32_t i, s;
    for (i = 0; i < UP_NALL; i++)
        *up_vp(r, i) = UP_NONE;
    for (i = 0; i < P_COUNT; i++)
        if ((s = up_vslot(param_id(i))) < UP_NALL)
            *up_vp(r, s) = v[i];                      /* (UP_NONE: not stored) */
}
/* parameter p's value as stored (UP_NONE: none) */
static int16_t up_value(const up_rec_t *r, uint32_t p)
{
    uint32_t s = up_vslot(param_id(p));
    return p < P_COUNT && s < UP_NALL ? up_vget(r, s) : (int16_t)UP_NONE;
}
/* the record's values in today's P_* order, each inside its range for the record's engine; one not stored: the
 * engine's default */
static void up_values(const up_rec_t *r, int16_t *v)
{
    uint32_t i, s;
    for (i = 0; i < P_COUNT; i++) {
        const param_desc_t *d = param_desc_of(r->engine % NENGINES, i);
        s = up_vslot(param_id(i));
        v[i] = s < UP_NALL && up_vget(r, s) != UP_NONE ? (int16_t)param_fit(d, up_vget(r, s)) : d->def;
    }
}

/* UP_PUT arguments: slot, engine, name, P_COUNT x v14, 16 x (note, flags) [, kind, 16 x hi [, category]] -> *r
 * (values not yet clamped); 0 ok, 1 bad arguments. *slot gets the slot byte when there is one. kind 1 (and its 16
 * bytes): a drum grid, the pairs the low 7 bits of each step's hits and accents, hi bit 0 / 1 their bit 7 (lane 8).
 * category (category.c CAT_*, 0 none): after the kind's 16 bytes (kind 0 sends them too, ignored). The values are
 * this firmware's P_* order, all P_COUNT of them (INFO's count; PARAM_IDS gives each one's stable id) */
static int up_parse(const uint8_t *a, uint32_t na, up_rec_t *r, uint32_t *slot)
{
    static up_rec_t staged;
    int16_t v[P_COUNT];
    uint32_t i, n, k, end;
    if (na < 3u)
        return 1;
    *slot = a[0];
    for (n = 0; 2u + n < na && a[2 + n]; n++)
        ;
    k = 3u + n;                                  /* after the name's 0 */
    end = k + 2u * P_COUNT + 32u;
    if (a[0] >= UP_SLOTS || a[1] >= NENGINES || 2u + n >= na || !up_name_ok(a + 2, n) ||
        (na != end && ((na != end + 17u && na != end + 18u) || a[end] > 1u)) || (na == end + 18u && a[end + 17u] >= CAT_N))
        return 1;
    memset(&staged, 0, sizeof staged);
    staged.used = UP_USED;
    staged.ver = UP_VER;
    staged.engine = a[1];
    for (i = 0; i < n; i++)
        staged.name[i] = (char)a[2 + i];
    for (i = 0; i < P_COUNT; i++)
        v[i] = UP_NONE;
    for (i = 0; i < P_COUNT; i++, k += 2u)
        v[i] = (int16_t)((int32_t)((a[k] & 127u) | (a[k + 1] & 127u) << 7) - 8192);
    up_set_values(&staged, v);
    if (na >= k + 33u + 16u && a[k + 32u] == 1u) {    /* a drum grid */
        staged.kind = 1;
        for (i = 0; i < 16u; i++) {
            uint32_t hi = a[k + 33u + i];
            staged.note[i][0] = (uint8_t)((a[k + 2u * i] & 127u) | (hi & 1u) << 7);
            staged.flags[i] = (uint8_t)(((a[k + 2u * i + 1u] & 127u) | (hi & 2u) << 6) & staged.note[i][0]);
        }
    } else
        for (i = 0; i < 16u; i++, k += 2u) {
            staged.note[i][0] = a[k];
            staged.flags[i] = a[k + 1];
            up_pat_norm(staged.note[i], &staged.flags[i]);
        }
    if (na == end + 18u)
        up_set_cat(&staged, a[end + 17u]);
    *r = staged;
    return 0;
}

#if FELUCCA_STAB && !defined UP_HOST
/* (Phreak 2) a RACK sound's lanes (eng_rack_snd.c rk_lanes_pack, RK_PACK bytes), rsv0[0] 2 (1 up to 0.9.208: without
 * the lanes' DST and CHO, the last 10 bytes none): the first 128 bytes in fm6[],
 * which no kit needs, the rest over the engine's values v[128..] (they only mirror the lane that was selected) */
_Static_assert(RK_PACK <= FM6_PACKED + 64u && RK_PACK > FM6_PACKED, "a kit's lanes fit a user preset");
static int up_lanes(const up_rec_t *r, uint8_t *b)       /* -> b; 0: none, else the format */
{
    if (r->engine != ENGI_RACK || (r->rsv0[0] != 1u && r->rsv0[0] != 2u))
        return 0;
    memcpy(b, r->fm6, FM6_PACKED);
    memcpy(b + FM6_PACKED, &r->v[128], RK_PACK - FM6_PACKED);
    if (r->rsv0[0] == 1u)
        memset(b + RK_PACK0, 0, RK_PACK - RK_PACK0);
    return r->rsv0[0];
}
static void up_lanes_put(up_rec_t *r, const uint8_t *b)
{
    memcpy(r->fm6, b, FM6_PACKED);
    memcpy(&r->v[128], b + FM6_PACKED, RK_PACK - FM6_PACKED);
    r->fm6_has = 0;
    r->rsv0[0] = 2;
}
#endif

#ifndef UP_HOST
#include "fm6_vbank.c"                         /* FM6's voice bank (SLOT B1..B32, 1.4.1) */

static void up_boot(void)                      /* persist_boot: the banks from flash */
{
#if FELUCCA_FLASH
    uint32_t b;
    for (b = 0; b < UP_NBANK; b++)
        up_bank_check(b, flash_ok ? st_load(OBJ_UPRESET0 + b, &up_bank[b], sizeof up_bank[b]) : -1);
#endif
    fvb_boot();                                  /* FM6's voice bank: a staged one finished, its voices */
#ifdef FELUCCA_FAVORITES
    for (uint32_t k = 0; k < UP_SLOTS; k++)
        if (!up_used(k)) favorite_set(NENGINES, k, 0);
#endif
}

/* record k = *r (0: erase), then its bank to flash: 0 ok, 1 bad slot, 2 flash error or the transport runs (nothing
 * written), 3 no flash (kept in RAM) */
static int up_put(uint32_t k, const up_rec_t *r)
{
    up_bank_t *bk;
#if FELUCCA_FLASH
    static up_rec_t old;
    uint32_t magic;
    uint16_t rsize, nslot;
#endif
    if (k >= UP_SLOTS)
        return 1;
    if (transport_busy()) {                            /* no flash erase while playing (project_save) */
        ui_message("STOP TO SAVE");
        return 2;
    }
    bk = &up_bank[k / UP_PER_BANK];
#if FELUCCA_FLASH
    old = *up_rec(k);
    magic = bk->magic;
    rsize = bk->rsize;
    nslot = bk->nslot;
#endif
    bk->magic = UP_BANK_MAGIC;
    bk->rsize = sizeof(up_rec_t);
    bk->nslot = UP_PER_BANK;
    if (r)
        *up_rec(k) = *r;
    else
        memset(up_rec(k), 0, sizeof(up_rec_t));
#if FELUCCA_FLASH
    if (flash_ok && st_save(OBJ_UPRESET0 + k / UP_PER_BANK, bk, sizeof *bk)) {
        *up_rec(k) = old;
        bk->magic = magic;
        bk->rsize = rsize;
        bk->nslot = nslot;
        return 2;
    }
#endif
    if (!r) {
#ifdef FELUCCA_FAVORITES
        if (favorite_set(NENGINES, k, 0)) settings_save();
#endif
        uint32_t i;
        for (i = 0; i < NTRK; i++)
            if (trk[i].user == k + 1u)
                trk[i].user = 0;
    }
    up_gen++;
#if FELUCCA_FLASH
    if (flash_ok)
        return 0;
#endif
    return 3;
}

/* the FM6 patch of user preset k (the editor's FM6 target 3, editor_fm6.c): an FM6 sound's own one */
static int upf_fm6(uint32_t k) { return up_used(k) && up_rec(k)->engine == ENGI_FM6; }
static int upf_get(uint32_t k, uint8_t *pk)      /* -> pk (128 bytes), 0 = it has one */
{
    if (!upf_fm6(k) || !up_rec(k)->fm6_has)
        return 1;
    memcpy(pk, up_rec(k)->fm6, FM6_PACKED);
    return 0;
}
/* slot k's patch = pk (every value into its range), saved: up_put's result */
static int upf_put(uint32_t k, const uint8_t *pk)
{
    static up_rec_t r;
    uint8_t v[FP_SIZE + 1u];
    if (!upf_fm6(k))
        return 1;
    r = *up_rec(k);
    fm6_unpack(pk, v);
    fm6_pack(v, r.fm6);
    r.fm6_has = 1;
    return up_put(k, &r);
}
/* up_load: track t (its values just loaded from slot k) gets the record's patch; without one: SLOT F n that factory
 * patch, OWN the init voice. SLOT then shows F n or OWN (fm6_adopt) */
static void upf_track_load(track_t *t, uint32_t k)
{
    uint8_t pk[FM6_PACKED], v[FP_SIZE + 1u];
    uint32_t tr = (uint32_t)(t - trk);
    if (tr >= NTRK || t->eng_req != ENGI_FM6)
        return;
    if (upf_get(k, pk)) {
        int32_t s = t->p[P_E7];
        memcpy(pk, s >= 0 && s < (int32_t)FM6_NFACTORY ? FM6_FACTORY[s] : FM6_INIT, FM6_PACKED);
    }
    fm6_unpack(pk, v);
    fm6_set_patch(tr, v);
    fm6_adopt(tr);
}

static void up_slot_label(char *b, uint32_t k)  /* "U07" */
{
    b[0] = 'U';
    b[1] = (char)('0' + (k + 1u) / 10u);
    b[2] = (char)('0' + (k + 1u) % 10u);
    b[3] = 0;
}

/* the automatic name of engine e's sound in slot k: engine name + slot number ("ANALOG 07"); b holds 13 */
static void up_auto_name(char *b, uint32_t e, uint32_t k)
{
    char l[4];
    e %= NENGINES;
    str_cpy(b, ENGINES[eng_ok(e) ? e : 0u]->name, 9);   /* (a removed engine's: ANALOG, as up_load) */
    up_slot_label(l, k);
    str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), l + 1, 3);
}

/* the record's name = name (at most 12), 0 or "": the automatic one */
static void up_set_name(up_rec_t *r, uint32_t k, const char *name)
{
    char b[16];
    uint32_t i;
    if (!name || !name[0]) {
        up_auto_name(b, r->engine, k);
        name = b;
    }
    memset(r->name, 0, sizeof r->name);
    for (i = 0; i < 12u && name[i]; i++)
        r->name[i] = name[i];
}

static uint32_t up_cat(uint32_t k) { return up_cat_of(up_rec(k % UP_SLOTS)); }   /* a used slot's category */
static uint32_t track_cat(const track_t *t);     /* (ui.c: the category of the sound a track plays) */

/* the selected part's sound -> slot k; name 0 or "": the automatic name (up_auto_name); cat its category (CAT_*), 0:
 * the one of the sound it came from (track_cat); up_put's result */
static int up_store_cat(uint32_t k, const char *name, uint32_t cat)
{
    static up_rec_t r;
    int16_t v[P_COUNT];
    uint32_t i;
    memset(&r, 0, sizeof r);
    r.used = UP_USED;
    r.ver = UP_VER;
    r.engine = TSEL->eng_req;
    up_set_name(&r, k, name);
    for (i = 0; i < P_COUNT; i++)
        v[i] = motion_base_value(TSEL, i);
    up_set_values(&r, v);
    up_pat_from(&r, TSEL->step);
    up_set_cat(&r, cat ? cat : track_cat(TSEL));
    if (drum_track(TSEL)) {                             /* a DRUM track that strikes a lane: its grid */
        uint32_t any = 0;
        for (i = 0; i < 16u; i++)
            any |= step_lanes(&TSEL->step[i]);
        if (any) {
            r.kind = 1;
            for (i = 0; i < 16u; i++) {
                memset(r.note[i], 0, UP_NOTES);
                r.note[i][0] = (uint8_t)step_lanes(&TSEL->step[i]);
                r.flags[i] = (uint8_t)step_accents(&TSEL->step[i]);
            }
        }
    }
    if (r.engine == ENGI_FM6) {                         /* an FM6 sound: its track's patch with it */
        fm6_pack(fm6_patch[(uint32_t)(TSEL - trk) % NTRK], r.fm6);
        r.fm6_has = 1;
    }
#if FELUCCA_STAB
    if (r.engine == ENGI_RACK) {                        /* (Phreak 2) a kit: its lanes with it */
        uint8_t b[RK_PACK];
        rk_lanes_pack(rack_ti(TSEL), b);
        up_lanes_put(&r, b);
    }
#endif
    return up_put(k, &r);
}

static int up_store(uint32_t k, const char *name) { return up_store_cat(k, name, 0); }

/* slot k renamed (name 0 or "": the automatic one) and given category cat (0: kept), the sound and its pattern as
 * they are; up_put's result, 1 for an empty slot */
static int up_rename_cat(uint32_t k, const char *name, uint32_t cat)
{
    static up_rec_t r;
    if (!up_used(k))
        return 1;
    r = *up_rec(k);
    up_set_name(&r, k, name);
    up_set_cat(&r, cat);
    return up_put(k, &r);
}
static int up_rename(uint32_t k, const char *name) { return up_rename_cat(k, name, 0); }

/* slot k -> the selected part's sound: engine and every parameter except the track's own (param_kept:
 * the mix, ARP, SCL, the pattern parameters, the SLICER). The steps stay: the record's pattern is
 * loaded only from SAVE > PHRASES (up_pat_load). 0 ok, 1 empty */
static int up_load_to(track_t *t, uint32_t k)
{
    const up_rec_t *r;
    int16_t v[P_COUNT];
    uint32_t i;
    if (!up_used(k))
        return 1;
    r = up_rec(k);
    up_values(r, v);
    load_begin(t, UNDO_SOUND);                          /* (ui.c: the copy for SAVE held = undo) */
    panic_req |= (uint8_t)(1u << (t - trk));
    fm1_irq_off();                                      /* the audio ISR must not see half a sound */
    t->eng_req = eng_ok(r->engine) ? r->engine : 0u;    /* (a removed engine's sound: ANALOG) */
    for (i = 0; i < P_COUNT; i++)
        if (!param_kept(i))
            t->p[i] = v[i];
    t->preset = 0;
#if FELUCCA_STAB
    if (t->eng_req == ENGI_RACK) {                      /* (Phreak 2) a kit: its lanes; one saved without (up to 0.9.189): */
        uint8_t b[RK_PACK];                             /* they stay */
        uint32_t f = (uint32_t)up_lanes(r, b);
        if (f)
            rk_lanes_unpack(rack_ti(t), b);
        if (f == 1u)
            rk_fx_spread(t->p, rack_lane[rack_ti(t)]);
        rk_ro.mask = 0;
        rack_mirror(t);
    }
#endif
    fm1_irq_on();
    upf_track_load(t, k);                               /* FM6: the preset's own patch */
    t->user = (uint8_t)(k + 1u);
    load_end(t);
    sync_reload = 1;
    ui.force = 1;
    return 0;
}
static int up_load(uint32_t k) { return up_load_to(TSEL, k); }

/* the patterns of the user presets (SAVE > PHRASES lists them after the factory ones, ui.c pat_count) */
static int up_has_pat(uint32_t k) { return up_used(k) && !up_pat_empty(up_rec(k)); }

static uint32_t up_pat_count(void)
{
    uint32_t k, n = 0;
    for (k = 0; k < UP_SLOTS; k++)
        n += (uint32_t)up_has_pat(k);
    return n;
}

static uint32_t up_pat_nth(uint32_t n)         /* slot of the n-th one that holds a pattern (n < up_pat_count()) */
{
    uint32_t k;
    for (k = 0; k < UP_SLOTS; k++)
        if (up_has_pat(k) && !n--)
            return k;
    return 0;
}

static uint32_t up_pat_rank(uint32_t slot)     /* ones that hold a pattern before it */
{
    uint32_t k, n = 0;
    for (k = 0; k < slot && k < UP_SLOTS; k++)
        n += (uint32_t)up_has_pat(k);
    return n;
}

/* slot k's pattern -> track t's steps 1..16 (the rest cleared), with the record's LEN (at most 16), DIV,
 * SWING and GATE; the sound stays (ui.c pat_load: the undo copy) */
static void up_pat_load(track_t *t, uint32_t k)
{
    const up_rec_t *r;
    int16_t v[P_COUNT];
    uint32_t i;
    if (!up_has_pat(k))
        return;
    r = up_rec(k);
    up_values(r, v);
    {
        uint8_t n0[16];
        for (i = 0; i < 16u; i++)
            n0[i] = r->note[i][0];
        if (up_grid(r))
            load_grid16(t, n0, r->flags);
        else {
            load_pat16(t, n0, r->flags);
            for (i = 0; i < 16u; i++) {                 /* the chord's other notes (up to 6 a step) */
                step_t *s = &t->step[i];
                uint32_t j;
                if (s->time != ST_NOTE || drum_track(t))
                    continue;
                for (j = 1; j < SNOTES && j < UP_NOTES && r->note[i][j]; j++)
                    s->note[j] = r->note[i][j];
                s->n = (uint8_t)j;
            }
        }
    }
    for (i = P_SDIV; i <= P_SGATE; i++)
        t->p[i] = v[i];
    t->p[P_SLEN] = (int16_t)clamp(v[P_SLEN], 1, 16);   /* (the pattern has 16 steps) */
}

/* the engine a used slot's sound plays on (a removed engine's: ANALOG, as up_load) */
static uint32_t up_engine(uint32_t k) { return eng_ok(up_rec(k)->engine) ? up_rec(k)->engine : 0u; }

static int up_listed(uint32_t k);               /* ui.c: used, and one the selected track may load */
static uint32_t up_count(void)                 /* listed slots */
{
    uint32_t k, n = 0;
    for (k = 0; k < UP_SLOTS; k++)
        n += (uint32_t)up_listed(k);
    return n;
}

static uint32_t up_nth(uint32_t n)             /* slot of the n-th used one (n < up_count()) */
{
    uint32_t k;
    for (k = 0; k < UP_SLOTS; k++)
        if (up_listed(k) && !n--)
            return k;
    return 0;
}

static uint32_t up_rank(uint32_t slot)         /* listed slots before it */
{
    uint32_t k, n = 0;
    for (k = 0; k < slot && k < UP_SLOTS; k++)
        n += (uint32_t)up_listed(k);
    return n;
}

/* SAVE > USER page actions, with the message in the top bar. name: the save's or the rename's (0 or "": automatic);
 * cat: its category (0: the sound's, a rename keeps it) */
static void up_ui_named(uint32_t op, uint32_t k, const char *name, uint32_t cat)   /* 0 load, 1 erase, 2 save, 3 rename */
{
    char l[4];
    int rc;
    up_slot_label(l, k);
    if ((op < 2u || op == 3u) && !up_used(k)) {
        ui_message("EMPTY SLOT");
        return;
    }
    if (op && (song.playing || transport_req == 1u)) {    /* (up_put refuses too) */
        ui_message("STOP TO SAVE");
        return;
    }
    if (op == 0u) {
        if (!up_listed(k)) {                             /* (Phreak 2) a kit on an S track, a synth sound on a D track */
            ui_message(song.sel ? "A KIT: D1-D8 ONLY" : "A SYNTH: S1-S3 ONLY");
            return;
        }
        up_load(k);
        if (up_has_pat(k))                              /* SAVE > PHRASES starts at its pattern */
            ui.ppick = (uint8_t)(NPATTERNS + up_pat_rank(k));
        ui_say("LOADED ", l);
        return;
    }
    rc = op == 1u ? up_put(k, 0) : op == 3u ? up_rename_cat(k, name, cat) : up_store_cat(k, name, cat);
    if (rc == 3)
        ui_message(op == 1u ? "ERASED (RAM)" : op == 3u ? "RENAMED (RAM)" : "SAVED (RAM)");
    else if (rc)
        ui_message(op == 1u ? "ERASE ERROR" : "SAVE ERROR");
    else
        ui_say(op == 1u ? "ERASED " : op == 3u ? "RENAMED " : "SAVED ", l);
    ui.force = 1;
}
static void up_ui(uint32_t op, uint32_t k) { up_ui_named(op, k, 0, 0); }
#endif
