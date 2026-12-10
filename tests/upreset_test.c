/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* User presets, Phreak's record (firmware/src/upreset.c, PHU1), on the real sources (editor_test.c's base):
 *   the layout     640-byte records, 24 to a bank that fits its storage object; every parameter has a place by its
 *                  stable id
 *   values         by stable id; one not stored (UP_NONE) loads as its engine's default; out of range: clamped
 *   UP_PUT         the editor's frame (values in P_* order, P_COUNT of them; a pattern; a drum grid with its high
 *                  bits; a category): parsed, short or malformed frames refused, the record untouched
 *   patterns       steps -> pattern with the chord's notes, rests and ties normalized; back into steps (SAVE >
 *                  PHRASES) with the chord
 *   slots          48: store, load, erase; the FM6 patch with an FM6 sound
 * Run by tests/run_tests.sh (needs build/gen from one firmware build). */
#define EDITOR_TEST_NO_MAIN 1
#include "editor_test.c"

static int ck(const char *what, int ok)
{
    printf("upreset: %-92s %s\n", what, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}

/* an UP_PUT frame: slot, engine, name, P_COUNT values (base + i), a pattern [, kind, 16 hi [, category]] */
static uint32_t up_frame(uint8_t *a, uint32_t slot, uint32_t eng, const char *name, int32_t base)
{
    uint32_t n = 0, i;
    a[n++] = (uint8_t)slot;
    a[n++] = (uint8_t)eng;
    for (i = 0; name[i]; i++)
        a[n++] = (uint8_t)name[i];
    a[n++] = 0;
    for (i = 0; i < P_COUNT; i++) {
        uint32_t u = (uint32_t)(base + (int32_t)i + 8192);
        a[n++] = u & 127u;
        a[n++] = (u >> 7) & 127u;
    }
    for (i = 0; i < 16u; i++) {
        a[n++] = (uint8_t)(i % 3u ? 40u + i : 0u);  /* rests on 0, 3, 6 .. */
        a[n++] = (uint8_t)(i == 3u ? 4u : i % 3u ? 1u : 2u);   /* step 3: tie; slide on a rest drops */
    }
    return n;
}

int main(void)
{
    static uint8_t a[1024];
    static up_rec_t r, got;
    int16_t v[P_COUNT];
    uint32_t n, slot = 99, i, k;
    int bad = 0, ok;

    /* ------------------------------------------------------------------------------- layout --- */
    ok = sizeof(up_rec_t) == 640u && sizeof(up_bank_t) <= 4u * 4096u - 256u && UP_SLOTS == 48u && UP_NBANK == 2u;
    for (i = 0; i < P_COUNT; i++)
        ok &= up_vslot(param_id(i)) < UP_NALL;          /* (Phreak: ids 128..151 in vx[]) */
    for (i = 0; i < P_COUNT; i++)
        for (k = i + 1u; k < P_COUNT; k++)
            ok &= up_vslot(param_id(i)) != up_vslot(param_id(k));
    bad += ck("640-byte records, 24 a bank inside four sectors, 48 slots; every parameter its own place", ok);

    /* ------------------------------------------------------------------------------- values --- */
    reset();
    memset(&r, 0, sizeof r);
    r.used = UP_USED; r.ver = UP_VER; r.engine = ENGI_STAB; memcpy(r.name, "V", 1);
    for (i = 0; i < P_COUNT; i++)
        v[i] = param_desc_of(ENGI_STAB, i)->def;
    v[P_LEVEL] = 77; v[P_E0 + 3u] = 5; v[P_E0 + 12u] = 9;
    up_set_values(&r, v);
    up_values(&r, v);
    ok = up_valid(&r) && v[P_LEVEL] == 77 && v[P_E0 + 3u] == param_fit(param_desc_of(ENGI_STAB, P_E0 + 3u), 5) &&
         up_value(&r, P_LEVEL) == 77 && r.v[up_vslot(PID_E0 + 3u)] == 5;
    r.v[up_vslot(param_id(P_LEVEL))] = UP_NONE;
    r.v[up_vslot(param_id(P_PAN))] = 30000;
    up_values(&r, v);
    ok &= v[P_LEVEL] == param_desc_of(ENGI_STAB, P_LEVEL)->def && v[P_PAN] == TP[P_PAN].max;
    bad += ck("values by stable id; one not stored: its default; out of range: clamped", ok);

    /* ------------------------------------------------------------------------------- UP_PUT --- */
    n = up_frame(a, 5, ENGI_FM6, "Bass One", -40);
    ok = up_parse(a, n, &r, &slot) == 0 && slot == 5u && r.engine == ENGI_FM6 && !memcmp(r.name, "Bass One", 8) &&
         up_valid(&r) && r.kind == 0u;
    for (i = 0; i < P_COUNT; i++)
        ok &= up_value(&r, i) == (int16_t)(-40 + (int32_t)i);
    for (i = P_COUNT; i < P_COUNT; i++)
        ok &= up_value(&r, i) == UP_NONE;             /* (the editor's frame: P_E8.. not sent) */
    bad += ck("UP_PUT: slot, engine, name, P_COUNT values (negative too); the rest not stored", ok);
    bad += ck("  its pattern: a rest drops its flags, a tie has no note",
              !r.note[0][0] && !r.flags[0] && r.note[1][0] == 41u && r.flags[1] == 1u && !r.note[3][0] && r.flags[3] == 4u);
    got = r;
    ok = 1;
    for (i = 0; i < n; i++)
        ok &= up_parse(a, i, &r, &slot) == 1;
    bad += ck("  every shorter frame refused, the record unchanged", ok && !memcmp(&r, &got, sizeof r));
    a[0] = UP_SLOTS;
    bad += ck("  slot 48 refused", up_parse(a, n, &r, &slot) == 1);
    a[0] = 5; a[1] = NENGINES;
    bad += ck("  an engine past the last refused", up_parse(a, n, &r, &slot) == 1);
    a[1] = ENGI_FM6;
    bad += ck("  a byte too many refused", up_parse(a, n + 1u, &r, &slot) == 1);
    n = up_frame(a, 1, 0, "", 0);
    bad += ck("  an empty name refused", up_parse(a, n, &r, &slot) == 1);
    n = up_frame(a, 1, 0, "THIRTEEN CHRS", 0);
    bad += ck("  13 characters refused, 12 taken", up_parse(a, n, &r, &slot) == 1 &&
              up_parse(a, up_frame(a, 1, 0, "TWELVE CHARS", 0), &r, &slot) == 0 && !memcmp(r.name, "TWELVE CHARS", 12));
    {   /* a drum grid (kind 1): hits and accents, lane 8 in the high bits; a category */
        uint32_t m = up_frame(a, 7, ENGI_DRUM, "GRID", 0), o = m - 32u;
        for (i = 0; i < 16u; i++) {
            a[o + 2u * i] = (uint8_t)(i == 2u ? 0x05u : 0u);
            a[o + 2u * i + 1u] = (uint8_t)(i == 2u ? 0x7Fu : 0u);
        }
        a[m] = 1;
        for (i = 0; i < 16u; i++)
            a[m + 1u + i] = (uint8_t)(i == 2u ? 3u : 0u);
        a[m + 17u] = CAT_DRUM;
        ok = up_parse(a, m + 18u, &r, &slot) == 0 && r.kind == 1u && r.note[2][0] == 0x85u && r.flags[2] == 0x85u &&
             up_cat_of(&r) == CAT_DRUM;
        a[m] = 2;
        ok &= up_parse(a, m + 18u, &got, &slot) == 1;
        bad += ck("UP_PUT kind 1: a drum grid (lane 8 in the high bits), accents only on hits, its category; kind 2 refused", ok);
    }

    /* ----------------------------------------------------------------------------- patterns --- */
    reset();
    {
        track_t *t = &trk[0];
        memset(&r, 0, sizeof r);
        t->step[0] = (step_t){{60, 64, 67, 71}, 4, ST_NOTE, SF_ACCENT, 100, 0, 0, 0};
        t->step[1] = (step_t){{0}, 0, ST_TIE, 0, 0, 0, 0, 0};
        t->step[2] = (step_t){{62}, 1, ST_NOTE, SF_SLIDE | SF_NUDGE, 90, 0, 0, 0};
        up_pat_from(&r, t->step);
        ok = r.note[0][0] == 60u && r.note[0][3] == 71u && !r.note[0][4] && r.flags[0] == SF_ACCENT &&
             !r.note[1][0] && r.flags[1] == 4u && r.note[2][0] == 62u && r.flags[2] == SF_SLIDE && !up_pat_empty(&r);
        bad += ck("steps -> pattern: a chord's four notes, the tie, no nudge", ok);
        r.used = UP_USED; r.ver = UP_VER; r.engine = 0; memcpy(r.name, "CHORD", 5);
        for (i = 0; i < P_COUNT; i++)
            v[i] = param_desc_of(0, i)->def;
        up_set_values(&r, v);
        up_put(9, &r);
        memset(t->step, 0, sizeof t->step);
        up_pat_load(t, 9);
        ok = t->step[0].n == 4u && t->step[0].note[0] == 60u && t->step[0].note[3] == 71u && t->step[1].time == ST_TIE &&
             t->step[2].n == 1u && t->step[2].note[0] == 62u && t->p[P_SLEN] <= 16;
        bad += ck("  and back into steps (SAVE > PHRASES): the chord whole", ok);
        memset(&r.note, 0, sizeof r.note);
        memset(&r.flags, 0, sizeof r.flags);
        bad += ck("  an empty pattern", up_pat_empty(&r));
    }

    /* -------------------------------------------------------------------------------- slots --- */
    reset();
    trk[song.sel].eng_req = ENGI_FM6;
    fm6_load_slot(song.sel, 3);
    ok = up_store(UP_SLOTS - 1u, "LAST") != 2 && up_used(UP_SLOTS - 1u) && up_rec(UP_SLOTS - 1u)->fm6_has &&
         up_engine(UP_SLOTS - 1u) == ENGI_FM6 && up_count() == 1u && up_nth(0) == UP_SLOTS - 1u;
    {
        uint8_t pk[FM6_PACKED];
        ok &= !upf_get(UP_SLOTS - 1u, pk) && !memcmp(pk, up_rec(UP_SLOTS - 1u)->fm6, FM6_PACKED);
    }
    ok &= up_put(UP_SLOTS - 1u, 0) != 2 && !up_used(UP_SLOTS - 1u) && up_put(UP_SLOTS, 0) == 1;
    bad += ck("slot 48: an FM6 sound stored with its patch, listed, erased; slot 49 refused", ok);

    printf(bad ? "user preset test FAILED\n" : "user preset tests passed\n");
    return bad != 0;
}
