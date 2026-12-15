/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Phreak's project format PHR1 (firmware/src/project.c), on the real sources (editor_test.c's base: hostsim, the
 * stubs, RAM slots):
 *   the header       magic, version, block count, size (= what proj_pack returns); another version, a size past the
 *                    bytes given, a block past the end: not a project
 *   round trip       capture -> pack -> import is exact (every parameter by its stable id, steps, motion with locks,
 *                    the FM6 patches, MIDI IN TRACK, the name); the largest project fits a slot
 *   newer / older    a block type this firmware does not know is skipped; a project lacking blocks gets defaults (the
 *                    tracks' power-on sounds, the init patches, the globals' defaults); a parameter id it does not know
 *                    is skipped, a parameter the block lacks gets its engine's default; a larger step record reads
 *                    its first bytes; a motion event on an id it cannot play is dropped, the rest kept
 *   bounded          values past their ranges come back inside them; an engine past the last refuses the project;
 *                    a removed engine (SAMPLE .. PHYS) loads as ANALOG with its steps
 *   slots            eight (A..H): save, load, used, erase, the directory, SLOT's range
 * Run by tests/run_tests.sh (needs build/gen from one firmware build). */
#define EDITOR_TEST_NO_MAIN 1
#include "editor_test.c"


static int check_p(const char *what, int ok)
{
    printf("project: %-90s %s\n", what, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}

/* a hand-built PHR1 */
static uint8_t hb[PROJ_STORE_MAX];
static uint32_t hn, hblocks, hat;
static void h_u8(uint32_t v) { hb[hn++] = (uint8_t)v; }
static void h_u16(uint32_t v) { h_u8(v & 255u); h_u8(v >> 8); }
static void h_begin_all(uint32_t version)
{
    memset(hb, 0, sizeof hb);
    hn = 0; hblocks = 0;
    h_u16(PROJ_MAGIC & 0xFFFFu); h_u16(PROJ_MAGIC >> 16); h_u16(version); h_u16(0); h_u16(0); h_u16(0); h_u16(0); h_u16(0);
}
static void h_block(uint32_t type) { h_u8(type); h_u8(0); hat = hn; h_u16(0); hblocks++; }
static void h_end(void) { uint32_t l = hn - hat - 2u; hb[hat] = (uint8_t)l; hb[hat + 1u] = (uint8_t)(l >> 8); }
static uint32_t h_finish(void)
{
    hb[6] = (uint8_t)hblocks; hb[7] = (uint8_t)(hblocks >> 8);
    hb[8] = (uint8_t)hn; hb[9] = (uint8_t)(hn >> 8); hb[10] = 0; hb[11] = 0;
    return hn;
}
static uint32_t blk_at(const uint8_t *b, uint32_t type)   /* a block's header offset in b, 0 none */
{
    uint32_t pos = 16u, k, nb = b[6] | (uint32_t)b[7] << 8;
    for (k = 0; k < nb; k++) {
        if (b[pos] == type)
            return pos;
        pos += 4u + (b[pos + 2u] | (uint32_t)b[pos + 3u] << 8);
    }
    return 0;
}

static void busy_project(void)                   /* every part of a project used */
{
    uint32_t k, i;
    reset();
    for (k = 0; k < NTRK; k++) {
        trk[k].p[P_LEVEL] = (int16_t)(60 + k);
        trk[k].p[P_E0 + 2u] = (int16_t)(trk[k].p[P_E0 + 2u] == TP[P_E0 + 2u].min ? TP[P_E0 + 2u].min + 1 : TP[P_E0 + 2u].min);
        for (i = 0; i < NSTEP; i++) {
            step_t *s = &trk[k].step[i];
            *s = (step_t){{(uint8_t)(36 + i), (uint8_t)(40 + i), (uint8_t)(43 + i), (uint8_t)(47 + i)}, (uint8_t)(1u + i % 4u),
                          ST_NOTE, (uint8_t)(i & 0x1Fu), (uint8_t)(1u + i), (uint8_t)i, (uint8_t)(i & 0x0Fu), (uint8_t)(i % 113u)};
            s->acc &= s->hit;
        }
        fm6_patch[k][3u * FP_OP + FP_OL] = (uint8_t)(50 + k);
    }
    for (i = 0; i < MOTION_MAX; i++)
        motion_set_event(&trk[i % NTRK], (i / NTRK) % NSTEP, i / NTRK < NSTEP ? P_REV : P_PAN,
                         (int16_t)(i / NTRK < NSTEP ? (int32_t)(i / NTRK) : -(int32_t)(i % 60u)));
    motion_set_lock(&trk[2], 9, P_E0 + 3, 7);
    song.g[G_BPM] = 133;
    song.g[G_ROUTE] = ROUTE_TRACK;
    mch_set(0, 9); mch_set(2, MCH_OMNI); mch_set(3, MCH_OFF);
    song.sel = 2;
    str_cpy(proj_name, "DUB CHORD", sizeof proj_name);
}

int main(void)
{
    static project_t a, b;
    static uint8_t st[PROJ_STORE_MAX];
    int bad = 0, ok;
    uint32_t n, i, k, pos;
#undef check
#define check(w, o) check_p(w, o)

    /* ------------------------------------------------------------------ the header, a round trip --- */
    busy_project();
    project_capture(&a);
    n = proj_pack(st, sizeof st, &a);
    bad += check("pack: PHR1, version 1, its size and block count in the header",
                 n > 16u && st[0] == 'P' && st[1] == 'H' && st[2] == 'R' && st[3] == '1' && st[4] == 1 && st[5] == 0 &&
                 (st[8] | (uint32_t)st[9] << 8 | (uint32_t)st[10] << 16) == n &&
                 (st[6] | (uint32_t)st[7] << 8) == 4u + 3u * NTRK + 1u + FELUCCA_STAB);   /* (Phreak: + PB_CGEN, PB_RACK) */
    printf("    the largest project (every step, 128 motion records): %u bytes of %u\n", n, (unsigned)PROJ_STORE_MAX);
    bad += check("  it fits a slot (a storage object of three sectors)", n <= PROJ_STORE_MAX);
    bad += check("  too small a buffer: nothing packed", !proj_pack(st, n - 1u, &a) && (n = proj_pack(st, sizeof st, &a)) != 0);
    ok = proj_import(&b, st, (int)n) && !memcmp(&a, &b, sizeof a);
    bad += check("round trip exact: parameters, steps, motion (a lock), FM6 patches, MIDI channels, globals, name", ok &&
                 b.t[1].p[P_LEVEL] == 61 && b.motion.count == MOTION_MAX && b.mch[0] == 9u && b.g[G_BPM] == 133 &&
                 !memcmp(b.name, "DUB CHORD", 9) && b.sel == 2u && memcmp(b.fm6[3], b.fm6[2], FM6_PACKED));
    st[4] = 2;
    bad += check("another version: not a project", !proj_import(&b, st, (int)n));
    st[4] = 1;
    bad += check("its size past the bytes given: not a project", !proj_import(&b, st, (int)n - 1));
    st[0] ^= 1u;
    bad += check("another magic: not a project", !proj_import(&b, st, (int)n));
    st[0] ^= 1u;
    pos = blk_at(st, PB_MIDI);
    st[pos + 2u] = 0xF0; st[pos + 3u] = 0x7F;
    bad += check("a block past the end: not a project", !proj_import(&b, st, (int)n));
    st[pos + 2u] = NTRK; st[pos + 3u] = 0;
    pos = blk_at(st, PB_FM6 + 1u);
    st[pos + 4u + 7u] = 200;
    bad += check("an FM6 patch byte above 127: not a project", !proj_import(&b, st, (int)n));
    st[pos + 4u + 7u] = a.fm6[1][7];
    pos = blk_at(st, PB_TRACK + 3u);
    st[pos + 4u] = NENGINES;
    bad += check("an engine past the last: not a project", !proj_import(&b, st, (int)n));
    st[pos + 4u] = a.t[3].engine;
    bad += check("  (put back: a project again)", proj_import(&b, st, (int)n) && !memcmp(&a, &b, sizeof a));

    /* ---------------------------------------------------------------------- newer and older --- */
    memcpy(hb, st, n);                               /* a block of a newer firmware (type 200) in the middle */
    hn = n;
    pos = blk_at(st, PB_MOTION);
    memmove(hb + pos + 10u, hb + pos, n - pos);
    hb[pos] = 200; hb[pos + 1u] = 0; hb[pos + 2u] = 6; hb[pos + 3u] = 0;
    for (i = 0; i < 6u; i++) hb[pos + 4u + i] = (uint8_t)(0xA0 + i);
    hn += 10u;
    k = (hb[6] | (uint32_t)hb[7] << 8) + 1u;
    hb[6] = (uint8_t)k; hb[7] = (uint8_t)(k >> 8);
    hb[8] = (uint8_t)hn; hb[9] = (uint8_t)(hn >> 8);
    bad += check("a block type this firmware does not know: skipped, the rest as it was",
                 proj_import(&b, hb, (int)hn) && !memcmp(&a, &b, sizeof a));

    h_begin_all(1);                                  /* a name, nothing else */
    h_block(PB_NAME); h_u8('a'); h_u8('b'); h_u8('c'); h_end();
    n = h_finish();
    ok = proj_import(&b, hb, (int)n) && !memcmp(b.name, "abc\0", 4) && b.g[G_BPM] == GP[G_BPM].def && !b.motion.count;
    for (k = 0; ok && k < NTRK; k++) {
        ok &= b.t[k].engine == trk_def_engine(k) && b.t[k].preset == PROJ_DEF_SOUND && !memcmp(b.fm6[k], FM6_INIT, FM6_PACKED);
        for (i = 0; i < NSTEP; i++) ok &= b.t[k].step[i].time == ST_REST && !b.t[k].step[i].n;
        for (i = 0; i < P_COUNT; i++) ok &= b.t[k].p[i] == param_desc_of(b.t[k].engine, i)->def;
    }
    bad += check("a project of a name alone: the tracks' power-on sounds, no steps, init patches, default globals", ok);
    reset();
    trk[1].p[P_LEVEL] = 3;
    project_load(0);                                 /* (an empty slot: nothing changes) */
    proj_ram_len[0] = n;
    memcpy(proj_ram[0], hb, n);
    proj_dir_load(0);
    project_load(0);
    {
        char nm[PROJ_NAME_LEN + 1u];
        bad += check("  loaded: the power-on sounds, its name (upper case)", project_used(0) &&
                     trk[1].p[P_LEVEL] == param_desc_of(trk[1].eng_req, P_LEVEL)->def && project_name(0, nm) &&
                     !strcmp(nm, "ABC") && !strcmp(proj_name, "ABC"));
    }

    h_begin_all(1);                                  /* a track block with two known ids and one from the future */
    h_block(PB_TRACK + 1u); h_u8(ENGI_FM6); h_u8(3);
    h_u8(param_id(P_LEVEL)); h_u16(90);
    h_u8(250); h_u16(1234);                          /* (no parameter has this id here) */
    h_u8(param_id(P_E0 + 1u)); h_u16(2);
    h_end();
    n = h_finish();
    ok = proj_import(&b, hb, (int)n) && b.t[1].engine == ENGI_FM6 && b.t[1].preset == 3u && b.t[1].p[P_LEVEL] == 90 &&
         b.t[1].p[P_E0 + 1u] == 2 && b.t[1].p[P_REV] == param_desc_of(ENGI_FM6, P_REV)->def &&
         b.t[1].p[P_E0] == param_desc_of(ENGI_FM6, P_E0)->def;
    bad += check("a parameter id this firmware does not know: skipped; one the block lacks: its engine's default", ok);
    hb[blk_at(hb, PB_TRACK + 1u) + 2u] -= 1u;        /* (a block of 3n + 1 bytes) */
    bad += check("  a track block not of whole parameters: not a project", !proj_import(&b, hb, (int)n - 1));

    h_begin_all(1);                                  /* a step record of 16 bytes (a newer firmware's, 3 more fields) */
    h_block(PB_STEPS + 0u); h_u8(16); h_u8(2);
    for (i = 0; i < 2u; i++) {
        h_u8(60 + i); h_u8(64); h_u8(67); h_u8(71); h_u8(74); h_u8(77);
        h_u8(4); h_u8(ST_NOTE); h_u8(SF_ACCENT); h_u8(100); h_u8(0x03); h_u8(0x01); h_u8(0);
        h_u8(0xEE); h_u8(0xEE); h_u8(0xEE);
    }
    h_end();
    n = h_finish();
    ok = proj_import(&b, hb, (int)n) && b.t[0].step[1].note[0] == 61u && b.t[0].step[1].note[3] == 71u &&
         b.t[0].step[1].n == 4u && b.t[0].step[0].flags == SF_ACCENT && b.t[0].step[1].vel == 100u &&
         b.t[0].step[1].hit == 3u && b.t[0].step[1].acc == 1u && b.t[0].step[2].time == ST_REST;
    bad += check("a larger step record: its first 13 bytes read; steps it lacks are rests", ok);
    hb[blk_at(hb, PB_STEPS) + 4u] = 12;              /* a record smaller than this firmware's */
    bad += check("  a smaller one: not a project", !proj_import(&b, hb, (int)n));

    h_begin_all(1);                                  /* motion: an id it cannot play, an unknown one, a duplicate */
    h_block(PB_MOTION); h_u8(1); h_u8(0);
    h_u8(3); h_u8(0); h_u8(param_id(P_REV)); h_u8(50);
    h_u8(4); h_u8(1); h_u8(param_id(P_E0 + 2u)); h_u8(9);
    h_u8(5); h_u8(0); h_u8(251); h_u8(1);
    h_u8(3); h_u8(0); h_u8(param_id(P_REV)); h_u8(70);
    h_u8(6); h_u8(0); h_u8(param_id(P_LEVEL)); h_u8(-100);
    h_end();
    n = h_finish();
    ok = proj_import(&b, hb, (int)n) && b.motion.count == 2u && b.motion.on == 1u &&
         b.motion.event[0].param == P_REV && b.motion.event[0].value == 50 &&
         b.motion.event[1].param == ((P_E0 + 2u) | MOTION_LOCK) && b.motion.event[1].value == 9;
    bad += check("motion: an id it does not know, a second event at one place, a value below -64: dropped; a lock kept",
                 ok);

    /* -------------------------------------------------------------------------------- bounded --- */
    busy_project();
    project_capture(&a);
    a.t[0].p[P_LEVEL] = 900;
    a.t[0].step[0] = (step_t){{60}, 1, ST_NOTE, 0, 96, 0x0F, 0x30, 0};
    a.t[2].engine = 4;                               /* (a removed engine's number: ENG_GONE) */
    n = proj_pack(st, sizeof st, &a);
    pos = blk_at(st, PB_STEPS) + 4u + 2u;
    st[pos + 6u] = 9; st[pos + 7u] = 9; st[pos + 9u] = 200; st[pos + 12u] = 120;
    ok = proj_import(&b, st, (int)n) && b.t[0].p[P_LEVEL] == TP[P_LEVEL].max && b.t[0].step[0].n == SNOTES &&
         b.t[0].step[0].time == ST_REST && b.t[0].step[0].vel <= 127u && !b.t[0].step[0].acc && !b.t[0].step[0].probability;
    bad += check("values past their ranges come back inside them (LEVEL, notes 9 (6 at most), time 9, velocity 200, chance 120)", ok);
    bad += check("a removed engine (SAMPLE .. PHYS): ANALOG, its defaults, its steps and mix kept",
                 b.t[2].engine == 0u && b.t[2].preset == 0u && b.t[2].p[P_E0] == param_desc_of(0, P_E0)->def &&
                 b.t[2].p[P_LEVEL] == a.t[2].p[P_LEVEL] && !memcmp(b.t[2].step, a.t[2].step, sizeof a.t[2].step));

    /* ---------------------------------------------------------------------------------- slots --- */
    reset();
    bad += check("SLOT: 1..8, A..H", GP[G_SLOT].min == 1 && GP[G_SLOT].max == 8 && NPROJ == 8u &&
                 !strcmp(N_SLOT[7], "H") && !N_SLOT[8]);
    ok = 1;
    for (k = 0; k < NPROJ; k++) {
        trk[0].step[0] = (step_t){{(uint8_t)(50 + k)}, 1, ST_NOTE, 0, 100, 0, 0, 0};
        ok &= project_save(k) == 0 && project_used(k) && proj_cur == k;
    }
    for (k = NPROJ; k-- > 0;) {
        project_load(k);
        ok &= trk[0].step[0].note[0] == 50u + k && proj_cur == k && pat_from[0] == k + 1u;
    }
    bad += check("eight slots: each saved, each loaded back (its own steps), the header's letter", ok);
    ok = project_erase(7) == 0 && !project_used(7) && project_used(6) && !strcmp(ui.msg, "ERASED (RAM)");
    project_load(7);
    bad += check("  H erased: empty, G kept; loading H says EMPTY SLOT", ok && !strcmp(ui.msg, "EMPTY SLOT"));
    {
        uint16_t len48[NTRK];
        uint32_t den[NTRK];
        uint8_t cells[NTRK];
        char nm[PROJ_NAME_LEN + 1u];
        trk[0].p[P_SLEN] = 16; trk[0].p[P_SDIV] = 3;
        project_save_as(5, "dir test");
        memset(proj_dir, 0, sizeof proj_dir);
        for (k = 0; k < NPROJ; k++) proj_dir_load(k);
        bad += check("the directory (as at power-on): names, lengths, pictures without reading a slot",
                     project_info(5, nm, len48, den, cells) && !strcmp(nm, "DIR TEST") && len48[0] ==
                     len48_of(16, 3) && cells[0] == 16u && (den[0] & 3u) && !project_info(7, nm, 0, 0, 0) && !nm[0]);
    }
    printf(bad ? "project test FAILED\n" : "project tests passed\n");
    return bad != 0;
}
