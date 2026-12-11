/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Robustness against damaged or crafted stored data and editor requests (the 1.0.4 audit's items 5-10): the real
 * C paths of the editor build (editor_test.c is the base: hostsim, stubs, RAM flash).
 *   projects            an engine number past the last refused (PHR1, and a RAM restore); a block past the end;
 *                       a stored slot's steps bounded
 *   user presets        a bank from flash or a backup: each record's pattern inside its fields
 *   editor              SMP_END (ignored) / a malformed BACKUP_PUT do not stop the transport */
#define EDITOR_TEST_NO_MAIN 1
#include "editor_test.c"

static uint32_t blk_at(const uint8_t *b, uint32_t type)   /* the offset of a PHR1 block's header, 0 none */
{
    uint32_t pos = 16u, k, nb = b[6] | (uint32_t)b[7] << 8;
    for (k = 0; k < nb; k++) {
        if (b[pos] == type)
            return pos;
        pos += 4u + (b[pos + 2u] | (uint32_t)b[pos + 3u] << 8);
    }
    return 0;
}
static int projects(void)
{
    static project_t p, q;
    static project_store_t st;
    int bad = 0, ok = 1;
    uint32_t n, pos, e0;
    reset();
    project_capture(&p);
    n = proj_pack(st.raw, sizeof st, &p);
    bad += check("a captured project packs and imports", n && proj_import(&q, &st, (int)n));
    pos = blk_at(st.raw, PB_TRACK + 1u) + 4u;               /* track 2's engine byte */
    for (e0 = NENGINES; e0 < 256u; e0 += 37u) {
        st.raw[pos] = (uint8_t)e0;
        ok &= !proj_import(&q, &st, (int)n);
    }
    st.raw[pos] = p.t[1].engine;
    bad += check("PHR1 with an engine past the last is not a project", ok && proj_import(&q, &st, (int)n));
    pos = blk_at(st.raw, PB_MIDI);
    st.raw[pos + 2u] = 0xFF; st.raw[pos + 3u] = 0x7F;       /* a block running past the end */
    bad += check("  nor one with a block past its end", !proj_import(&q, &st, (int)n));
    st.raw[pos + 2u] = NTRK; st.raw[pos + 3u] = 0;
    bad += check("  nor one cut short (its size past the bytes given)", !proj_import(&q, &st, (int)n - 1));
    p.t[1].engine = 200; p.sum = proj_sum(&p);              /* a RAM project_t (valid magic, size and sum) */
    e0 = trk[1].eng_req;
    bad += check("restoring a project with an engine past the last is refused, nothing changes",
                 project_restore_runtime(&p) == 1 && trk[1].eng_req == e0);
    /* a stored slot with a velocity past 127 and a step count of 6 notes: loads bounded */
    reset();
    trk[0].step[0] = (step_t){{60}, 1, ST_NOTE, 0, 100, 0, 0, 0};
    project_capture(&p);
    n = proj_pack(proj_ram[2], PROJ_STORE_MAX, &p);
    pos = blk_at(proj_ram[2], PB_STEPS) + 4u + 2u;          /* track 1's step 1 */
    proj_ram[2][pos + 9u] = 200;                            /* its velocity */
    proj_ram[2][pos + 6u] = 9;                              /* its notes in use (Phreak: 6 at most) */
    proj_ram_len[2] = n;
    project_load(2);
    bad += check("a stored slot loads bounded (velocity 200 -> inside 0..127, notes 9 -> 6)",
                 trk[0].step[0].n == SNOTES && trk[0].step[0].note[0] == 60u && trk[0].step[0].vel <= 127u);
    return bad;
}

static int user_presets(void)
{
    int bad = 0;
    up_bank_t *bk = &up_bank[0];
    up_rec_t *r;
    reset();
    memset(bk, 0, sizeof *bk);
    bk->magic = UP_BANK_MAGIC; bk->rsize = sizeof(up_rec_t); bk->nslot = UP_PER_BANK;
    r = &bk->r[0];                                          /* a note pattern with a note > 127 and stray flags */
    r->used = UP_USED; r->ver = UP_VER; r->engine = 0; r->name[0] = 'A';
    r->note[3][0] = 200; r->note[3][2] = 140; r->flags[3] = 0x43;
    r->note[4][0] = 0; r->note[4][1] = 60; r->flags[4] = 0x03;   /* a rest with flags and a chord note */
    r->fm6_has = 1; r->fm6[5] = 200;                        /* a patch byte above 127: no patch */
    r = &bk->r[1];                                          /* a drum grid: accents where there is no hit */
    r->used = UP_USED; r->ver = UP_VER; r->kind = 1; r->engine = ENGI_DRUM; r->name[0] = 'G';
    r->note[0][0] = 0x05; r->note[0][1] = 9; r->flags[0] = 0xFF;
    r = &bk->r[2];                                          /* another version (a later firmware's): empty */
    r->used = UP_USED; r->ver = 2; r->engine = 0; r->name[0] = 'X';
    r = &bk->r[3];                                          /* an engine past the last: empty */
    r->used = UP_USED; r->ver = UP_VER; r->engine = NENGINES; r->name[0] = 'E';
    up_bank_check(0, sizeof *bk);
    bad += check("a bank from flash: a note pattern's notes inside 0..127, its flags inside their fields, rests empty",
                 up_used(0) && bk->r[0].note[3][0] == (200u & 127u) && bk->r[0].note[3][2] == (140u & 127u) &&
                 bk->r[0].flags[3] == 3u && !bk->r[0].flags[4] && !bk->r[0].note[4][1]);
    bad += check("  an FM6 patch with a byte above 127: none", !bk->r[0].fm6_has);
    bad += check("a bank from flash: a drum grid's accents only on its hits, one note a step",
                 up_used(1) && bk->r[1].note[0][0] == 5u && !bk->r[1].note[0][1] && bk->r[1].flags[0] == 5u);
    bad += check("a record of another version or of an engine past the last: empty", !up_used(2) && !up_used(3));
    bk->magic ^= 1u;
    up_bank_check(0, sizeof *bk);
    bad += check("a bank of another magic: empty", !up_used(0) && !up_used(1));
    return bad;
}

static int stop_after_checks(void)
{
    int bad = 0;
    uint8_t a[16] = {0};
    reset();
    song.playing = 1; host_progress = 1;                    /* the transport runs and could be stopped */
    a[0] = 0; a[1] = 1; a[2] = 2;
    request(ED_SMP_END, a, 3);                              /* user samples: gone in Phreak, ignored */
    bad += check("SMP_END (no user samples) is ignored without stopping the transport", song.playing);
    a[0] = 0; a[1] = 2;
    request(ED_BACKUP_PUT, a, 2);                           /* BEGIN without its arguments */
    bad += check("a malformed BACKUP_PUT is refused without stopping the transport", host_wire[7] == 1 && song.playing);
    a[0] = 1; a[1] = 2;
    request(ED_BACKUP_PUT, a, 9);                           /* data with no session */
    bad += check("BACKUP_PUT data without a session: refused, the transport runs", host_wire[7] == 5 && song.playing);
    song.playing = 0;
    return bad;
}

int main(void)
{
    int bad = projects() + user_presets() + stop_after_checks();
    printf("%s\n", bad ? "ROBUSTNESS TEST FAILED" : "robustness test passed");
    return bad != 0;
}
