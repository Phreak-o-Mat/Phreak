/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Phreak-o-Mat */
/* Phreak's RACK (firmware/src/eng_rack.c): 8 lanes on DRUM's grid, each its own machine and values.
 *   machines   every machine on a lane sounds (a hit of its lane's note), rings out and frees its voice; KICK2's pitch
 *              sweep falls; a lane's TUNE moves it
 *   lanes      a lane plays one voice at a time (struck again: the same voice); lanes ring together; a closed hat
 *              chokes the open ones; a muted lane is silent while the others play
 *   knobs      P_E0..P_E7 show ui.lane's lane: a knob moves that lane only; another lane puts its values on them;
 *              a key played on the track picks its lane; the grid's names are the machines'
 *   presets    the kits load the lanes (RACK KIT, DUB KIT, HARD KIT)
 *   projects   the lanes and the lane shown survive save and load (PB_RACK); a project without them: the first kit
 *   DUCK       a kick lane with DUCK pulls another part down at its hits
 *   power-on   Phreak's parts: RACK KIT, STAB, CMPLX, ANALOG ACID (the host tests, version "t" / "TEST", keep Felucca's)
 * Run by tests/run_tests.sh (needs build/gen from one firmware build). */
#define EDITOR_TEST_NO_MAIN 1
#include "editor_test.c"

static int bad_rk;
static void check_rk(const char *what, int ok)
{
    printf("rack: %-96s %s\n", what, ok ? "ok" : "FAIL");
    bad_rk += !ok;
}

static void fresh_rk(void)                                 /* track 1: RACK KIT, dry; the others silent */
{
    uint32_t k;
    memset(dly_buf, 0, sizeof dly_buf);
    memset(cho_buf, 0, sizeof cho_buf);
    memset(rev_comb, 0, sizeof rev_comb);
    memset(rev_ap, 0, sizeof rev_ap);
    memset(&fx, 0, sizeof fx);
    memset(&pf, 0, sizeof pf);
    for (k = 0; k < NTRK; k++)
        pf.mg[k] = 32768;
    perf_held = perf_latched = 0;
    lim_env = LIM_T;
    dc_l = dc_r = dce_l = dce_r = 0;
    panic_req = 0;                                      /* (a project load's: not into the next test) */
    vage = 0;
    rng_state = 0x1234567u;
    mod_seed = 0x2545F491u;
    memset(trk, 0, sizeof trk);
    MOD_W_CLEAR();
    memset(T_ESYNC(&trk[0]), 0, 3u * sizeof(uint32_t));
    memset(eng_mem, 0, sizeof eng_mem);                 /* (no lane rings on from the test before) */
    host_tracks_init();
    for (k = 0; k < NPART; k++)
        host_preset(&trk[k], k ? 0u : ENGI_RACK, 0);
    for (k = 1; k < NPART; k++)
        trk[k].p[P_LEVEL] = 0;
    trk[0].p[P_DIST] = trk[0].p[P_CHOR] = trk[0].p[P_DLY] = trk[0].p[P_REV] = 0;
    for (k = 0; k < NLANE; k++)                         /* (Phreak 2: the kits' sends are the lanes': dry here too) */
        rack_lane[0][k][RK_DLY] = rack_lane[0][k][RK_REV] = 0;
    memset(drum_mute, 0, sizeof drum_mute);
    song.sel = 0;
}

static int32_t sbuf[1 << 16];
static uint32_t render_rk(uint32_t nblk)
{
    static int32_t out[2 * CTL];
    uint32_t b, i, n = 0;
    for (b = 0; b < nblk; b++) {
        mix_block(out, CTL);
        for (i = 0; i < CTL && n < NELEM(sbuf); i++)
            sbuf[n++] = out[2u * i];
    }
    return n;
}
static int32_t peak_rk(uint32_t from, uint32_t to)
{
    int32_t m = 0;
    uint32_t i;
    for (i = from; i < to; i++)
        m = abs(sbuf[i]) > m ? abs(sbuf[i]) : m;
    return m;
}
static double rms_rk(uint32_t from, uint32_t to)
{
    double e = 0;
    uint32_t i;
    for (i = from; i < to; i++)
        e += (double)sbuf[i] * sbuf[i];
    return sqrt(e / (to - from));
}
static uint32_t active_rk(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active;
    return n;
}
/* zero crossings over [a, b): the pitch's measure */
static uint32_t zc_rk(uint32_t a, uint32_t b)
{
    uint32_t i, n = 0;
    for (i = a + 1u; i < b; i++)
        n += (sbuf[i - 1u] < 0) != (sbuf[i] < 0);
    return n;
}
static void hit_rk(uint32_t lane, uint32_t vel) { trk_note_on(&trk[0], DRUM_LANE_NOTE[lane], vel); }

int main(void)
{
    uint32_t m, k;
    char what[200];
    {   /* power-on: Phreak's table (the firmware's: TRK_DEF_NEW), the host tests' Felucca's */
        int ok = TRK_DEF_PHR[0][0] == ENGI_RACK && TRK_DEF_PHR[1][0] == ENGI_STAB && TRK_DEF_PHR[2][0] == ENGI_STAB + 1u &&
                 TRK_DEF_PHR[3][0] == 0u && TRK_DEF_PHR[3][1] == 4u && !TRK_DEF_NEW && trk_def_engine(1) == ENGI_FM6;
        check_rk("power-on: RACK KIT, STAB, CMPLX, ANALOG ACID (Phreak); the host tests (version \"TEST\") Felucca's", ok);
    }
    for (m = 0; m < RM_COUNT; m++) {   /* every machine on lane 2 */
        uint32_t n, ok;
        int32_t pk, tail;
        fresh_rk();
        rack_lane[0][2][0] = (uint8_t)m;
        hit_rk(2, 110);
        n = render_rk(1400);                                /* ~1 s */
        pk = peak_rk(0, 4096);
        render_rk(m == RM_CYM ? 12000u : 4000u);            /* ~3 s more (the cymbal: ~9 s) */
        n = render_rk(40);
        tail = peak_rk(0, n);
        ok = pk > 1500 && tail == 0 && !active_rk(&trk[0]);
        snprintf(what, sizeof what, "machine %-5s: sounds (peak %6d), rings out, its voice free (after it: %d, %u voices)",
                 N_RACK_M[m], pk, tail, active_rk(&trk[0]));
        check_rk(what, ok);
    }
    {   /* KICK2's sweep falls; TUNE moves it */
        uint32_t z0, z1, z2;
        fresh_rk();
        rack_lane[0][0][0] = RM_KICK2; rack_lane[0][0][3] = 100;
        hit_rk(0, 100); render_rk(300);
        z0 = zc_rk(0, 441); z1 = zc_rk(4410, 8820);          /* 0..10 ms, 100..200 ms */
        fresh_rk();
        rack_lane[0][0][0] = RM_KICK2; rack_lane[0][0][3] = 0; rack_lane[0][0][1] = 127;
        hit_rk(0, 100); render_rk(300);
        z2 = zc_rk(4410, 8820);
        fresh_rk();
        rack_lane[0][0][0] = RM_KICK2; rack_lane[0][0][3] = 0; rack_lane[0][0][1] = 64;
        hit_rk(0, 100); render_rk(300);
        snprintf(what, sizeof what, "KICK2: the sweep falls (crossings a ms: 0..10 ms %.2f, 100..200 ms %.2f); TUNE 127 an "
                 "octave up (%u vs %u)", z0 / 10.0, z1 / 100.0, z2, zc_rk(4410, 8820));
        check_rk(what, z0 * 10u > z1 * 2u && z2 * 10u > zc_rk(4410, 8820) * 17u && z2 * 10u < zc_rk(4410, 8820) * 23u);
    }
    {   /* a lane: one voice; lanes together; the choke; a mute */
        uint32_t a1, a2, ok;
        int32_t oh, ohc, solo, muted;
        fresh_rk();
        hit_rk(1, 100); render_rk(4); hit_rk(1, 100); render_rk(4);
        a1 = active_rk(&trk[0]);
        hit_rk(0, 100); hit_rk(5, 100); render_rk(4);
        a2 = active_rk(&trk[0]);
        check_rk("a lane plays one voice (struck again: the same), lanes ring together", a1 == 1u && a2 == 3u);
        fresh_rk();
        hit_rk(4, 100); render_rk(400);
        oh = peak_rk(4096, 8192);
        fresh_rk();
        hit_rk(4, 100); render_rk(4); hit_rk(3, 100); render_rk(396);
        ohc = peak_rk(4096, 8192);
        snprintf(what, sizeof what, "a closed hat chokes the open one (the open hat 90..180 ms: %d, choked %d)", oh, ohc);
        check_rk(what, oh > 300 && ohc * 8 < oh);
        fresh_rk();
        hit_rk(5, 100); render_rk(100);
        solo = peak_rk(0, 3200);
        fresh_rk();
        drum_mute[0] = 1u << 5;
        hit_rk(5, 100); render_rk(100);
        muted = peak_rk(0, 3200);
        ok = solo > 1000 && muted == 0;
        snprintf(what, sizeof what, "a muted lane is silent (TOM %d, muted %d)", solo, muted);
        check_rk(what, ok);
    }
    {   /* the knobs show the selected lane */
        uint32_t ln = 3, ok;
        fresh_rk();
        rack_sel[0] = 0;
        rack_mirror(&trk[0]);
        rack_ui_sync(&ln, 0);
        ok = rack_sel[0] == 3u && trk[0].p[P_E0] == RM_HATC && trk[0].p[P_E2] == rack_lane[0][3][2];
        trk[0].p[P_E2] = 11;
        rack_ui_sync(&ln, 0);
        ok &= rack_lane[0][3][2] == 11u && rack_lane[0][2][2] != 11u;
        ln = 0;
        rack_ui_sync(&ln, 0);
        ok &= trk[0].p[P_E0] == RM_KICK && trk[0].p[P_E2] == rack_lane[0][0][2] && rack_lane[0][3][2] == 11u;
        rack_pick = 0x80u | 5u;
        rack_ui_sync(&ln, 0);
        ok &= ln == 5u && trk[0].p[P_E0] == RM_TOM;
        ok &= !strcmp(drum_lane_name(&trk[0], 3), "HAT C") && !strcmp(drum_lane_abbr(&trk[0], 6), "B2") &&
              !strcmp(ENGINES[ENGI_RACK]->desc(&trk[0], 4)->label, "BEND");
        check_rk("the knobs show the selected lane: a knob moves it alone, another lane its values; a key picks its lane; "
              "the grid's names the machines'", ok);
    }
    {   /* the kits */
        uint32_t ok = 1;
        fresh_rk();
        for (k = 0; k < RACK_NKIT; k++) {
            host_preset(&trk[0], ENGI_RACK, k);
            ok &= !memcmp(rack_lane[0], RACK_KITS[k].l, sizeof rack_lane[0]);
        }
        check_rk("the presets load their kits into the lanes (RACK, DUB, HARD, STEEL, CRUSH KIT)", ok && RACK_NKIT == 5u);
    }
    {   /* projects */
        static project_t a;
        static uint8_t wire[PROJ_STORE_MAX];
        uint8_t want[NLANE][RK_NV];
        uint32_t n, ok;
        fresh_rk();
        trk[0].engine = trk[0].eng_req = ENGI_RACK;
        rack_lane[0][6][0] = RM_CLAVE; rack_lane[0][6][2] = 7;
        rack_sel[0] = 6;
        memcpy(want, rack_lane[0], sizeof want);
        project_capture(&a);
        n = proj_pack(wire, sizeof wire, &a);
        memset(rack_lane, 0, sizeof rack_lane);
        rack_sel[0] = 0;
        ok = n && proj_import(&proj_scratch, wire, (int)n) && !project_restore_runtime(&proj_scratch);
        ok = ok && !memcmp(rack_lane[0], want, sizeof want) && rack_sel[0] == 6u;
        snprintf(what, sizeof what, "a project keeps the lanes and the lane shown (%u bytes)", n);
        check_rk(what, ok);
        {   /* one without PB_RACK: the first kit */
            uint32_t pos = 16, nb = wire[6] | wire[7] << 8, b2, keep = 16, ob = 0;
            static uint8_t w2[PROJ_STORE_MAX];
            memcpy(w2, wire, 16);
            for (b2 = 0; b2 < nb; b2++) {
                uint32_t len = wire[pos + 2u] | wire[pos + 3u] << 8;
                if (wire[pos] != PB_RACK) {
                    memcpy(w2 + keep, wire + pos, 4u + len);
                    keep += 4u + len;
                    ob++;
                }
                pos += 4u + len;
            }
            w2[6] = (uint8_t)ob; w2[7] = (uint8_t)(ob >> 8);
            w2[8] = (uint8_t)keep; w2[9] = (uint8_t)(keep >> 8); w2[10] = w2[11] = 0;
            ok = proj_import(&proj_scratch, w2, (int)keep) && !memcmp(proj_scratch.rack[0], RACK_KITS[0].l, sizeof want);
            check_rk("  a project without RACK's block: the first kit", ok);
        }
    }
    {   /* DUCK from a kick lane */
        double with, without;
        uint32_t d;
        for (d = 0; d < 2u; d++) {
            fresh_rk();
            host_preset(&trk[1], ENGI_STAB, 2);          /* a held chord on track 2 */
            trk[1].p[P_LEVEL] = 100; trk[1].p[P_SUS] = 127; trk[1].p[P_DLY] = trk[1].p[P_REV] = 0;
            trk[0].p[P_LEVEL] = 0;                       /* (the kick unheard: only its DUCK) */
            rack_lane[0][0][RKK_DUCK] = d ? 100 : 0;     /* (Phreak 2: KICK's DUCK, its own place) */
            trk_note_on(&trk[1], 60, 100);
            render_rk(300);
            hit_rk(0, 120);
            render_rk(40);
            *(d ? &with : &without) = rms_rk(320, 1280);    /* (10 .. 30 ms after it) */
        }
        snprintf(what, sizeof what, "DUCK: a kick lane pulls another part down at its hit (DUCK 100: %.0f, 0: %.0f RMS)", with,
                 without);
        check_rk(what, with * 3 < without);
    }
    {   /* (Phreak 2) a lane's own PAN, FILTER and sends (rack_post) */
        static int32_t lr[2][1 << 13];
        int32_t out[2 * CTL];
        double el[3], er[3], hi[2];
        uint32_t k, b, i, n;
        for (k = 0; k < 3u; k++) {                      /* PAN: centre, hard left, hard right on the snare lane */
            fresh_rk();
            rack_lane[0][1][RK_PAN] = (uint8_t)(k == 0u ? 64 : k == 1u ? 0 : 127);
            hit_rk(1, 110);
            for (b = n = 0; b < 100u; b++) {
                mix_block(out, CTL);
                for (i = 0; i < CTL; i++, n++)
                    lr[0][n] = out[2u * i], lr[1][n] = out[2u * i + 1u];
            }
            el[k] = er[k] = 0;
            for (i = 0; i < n; i++)
                el[k] += (double)lr[0][i] * lr[0][i], er[k] += (double)lr[1][i] * lr[1][i];
        }
        snprintf(what, sizeof what, "lane PAN: centre L/R %.2f, hard left %.2f, hard right %.2f (energy L over R)",
                 el[0] / (er[0] + 1), el[1] / (er[1] + 1), el[2] / (er[2] + 1));
        check_rk(what, el[0] / (er[0] + 1) > 0.9 && el[0] / (er[0] + 1) < 1.1 && el[1] > 20 * er[1] && er[2] > 20 * el[2]);
        for (k = 0; k < 2u; k++) {                      /* FILTER: LP24 at a low CUTOFF on the closed hat: its zero crossings */
            fresh_rk();
            rack_lane[0][3][RK_FTYPE] = (uint8_t)(k ? VF_LP24 : VF_OFF);
            rack_lane[0][3][RK_CUT] = 30;
            rack_lane[0][3][RK_FENV] = 64;
            hit_rk(3, 110);
            n = render_rk(60);
            hi[k] = zc_rk(0, n);
        }
        snprintf(what, sizeof what, "lane FILTER: LP24 at CUTOFF 30 dulls the closed hat (crossings %.0f, OFF %.0f)", hi[1], hi[0]);
        check_rk(what, hi[1] * 3 < hi[0]);
        for (k = 0; k < 2u; k++) {                      /* REV send: the lane's reverb send rings on after the hit */
            fresh_rk();
            song.g[G_RLVL] = 127;
            rack_lane[0][1][RK_REV] = (uint8_t)(k ? 127 : 0);
            hit_rk(1, 110);
            render_rk(400);
            n = render_rk(200);
            hi[k] = rms_rk(0, n);
        }
        snprintf(what, sizeof what, "lane REV: its send rings on in the reverb (tail RMS %.0f, send 0: %.0f)", hi[1], hi[0]);
        check_rk(what, hi[1] > 4 * hi[0] + 10);
        {   /* MIX's LEVEL is the lane's P_LN; ENV and PAN on the knobs -64..63 */
            uint32_t lane = 0;
            fresh_rk();
            rack_sel[0] = 2; rack_mirror(&trk[0]);
            trk[0].p[P_E0 + RK_LEVEL] = 33; trk[0].p[P_E0 + RK_PAN] = -20; trk[0].p[P_E0 + RK_FENV] = 10;
            rack_ui_sync(&lane, 0);
            lane = 2;
            rack_ui_sync(&lane, 0);
            {
                int ok = trk[0].p[P_LN0 + 2] == 33 && rack_lane[0][2][RK_PAN] == 44 && rack_lane[0][2][RK_FENV] == 74;
                trk[0].p[P_LN0 + 2] = 90;                /* (the LANES page moves it: MIX follows) */
                rack_ui_sync(&lane, 0);
                ok &= trk[0].p[P_E0 + RK_LEVEL] == 90 && trk[0].p[P_LN0 + 2] == 90;
                check_rk("MIX's LEVEL goes to the lane's P_LN (and follows the LANES page), PAN and ENV stored + 64", ok);
            }
        }
    }
    {   /* (Phreak 2) a lane's level envelope: a slow ATK starts it quiet, a short DEC ends it early; neutral: as before */
        double early[3], late[3];
        uint32_t k, n;
        for (k = 0; k < 3u; k++) {
            fresh_rk();
            if (k == 1u) rack_lane[0][1][RK_ATK] = 90;          /* ~500 ms up */
            if (k == 2u) rack_lane[0][1][RK_ADEC] = 10;         /* ~30 ms down */
            hit_rk(1, 110);
            n = render_rk(30);                                  /* the first ~22 ms */
            early[k] = rms_rk(0, n);
            n = render_rk(80);                                  /* ~22 .. 80 ms */
            late[k] = rms_rk(0, n);
        }
        snprintf(what, sizeof what, "lane ENV: ATK 90 starts quiet (%.0f vs %.0f), DEC 10 ends early (%.0f vs %.0f)",
                 early[1], early[0], late[2], late[0]);
        check_rk(what, early[1] * 4 < early[0] && late[2] * 4 < late[0]);
    }
    {   /* the second window: MORE 2 / ENV show the lane's values 16..31; KICK's FREQ on SOUND */
        uint32_t lane = 0;
        int ok;
        fresh_rk();
        rack_sel[0] = 0; rack_mirror(&trk[0]);
        ok = rack_desc(&trk[0], 1) && str_eq(rack_desc(&trk[0], 1)->label, "FREQ") && trk[0].p[P_E1] == 19;
        rack_ui_sync(&lane, 1);                                 /* the window moves: the knobs show 16..31 */
        ok &= trk[0].p[P_E0] == rack_lane[0][0][RKK_CLICK] && trk[0].p[P_E10] == 127 && str_eq(rack_desc(&trk[0], 0)->label, "CLICK");
        trk[0].p[P_E8] = 40;                                    /* ENV's ATK */
        rack_ui_sync(&lane, 1);
        ok &= rack_lane[0][0][RK_ATK] == 40 && rack_lane[0][0][8] == VF_OFF;   /* (and FILTER's TYPE untouched) */
        rack_ui_sync(&lane, 0);
        ok &= trk[0].p[P_E8] == VF_OFF && trk[0].p[P_E1] == 19;
        check_rk("the second window: MORE 2 / ENV knobs move the lane's values 16..31, back to SOUND .. MIX", ok);
    }
    {   /* the ENV key on a D track opens its lane's envelope (not the hidden track ADSR, not EDIT) */
        uint32_t i = page_first(FAM_ENV);
        fresh_rk();
        set_engine_of(&trk[0], ENGI_RACK);
        song.sel = 0;
        i = page_first(FAM_ENV);
        check_rk("ENV on a D track: the lane's level envelope page", PAGES[i].graph == GR_RKENV && page_visible(i));
    }
    {   /* PRESETS: a D track lists RACK's kits only; S1..S3 no RACK, DRUM, TDRUM (KICK stays) */
        uint32_t tot, i, k, e, ok = 1, kick = 0;
        fresh_rk();
        eng_lock_test = 1;                                      /* (Phreak's layout: the host's power-on is Felucca's) */
        set_engine_of(&trk[0], ENGI_RACK);
        song.sel = 0;
        preset_all_pos(&tot);
        for (i = 0; i < tot; i++)
            ok &= preset_all_at(i, &k) == ENGI_RACK;
        ok &= tot == ENG_RACK.npresets && eng_step_ok(ENGI_RACK, 1) == ENGI_RACK;
        song.sel = 1;
        preset_all_pos(&tot);
        for (i = 0; i < tot; i++) {
            e = preset_all_at(i, &k);
            ok &= e != ENGI_RACK && e != ENGI_DRUM && e != ENGI_TDRUM;
            kick |= e == ENGI_KICK;
        }
        for (i = 0, e = ENGI_STAB; i < 20u; i++)
            ok &= (e = eng_step_ok(e, 1)) != ENGI_RACK;
        song.sel = 0;
        eng_lock_test = 0;
        check_rk("PRESETS / ENG: a D track RACK only, S1..S3 no RACK DRUM TDRUM (KICK stays)", ok && kick);
    }
    printf(bad_rk ? "rack tests FAILED\n" : "rack tests passed\n");
    return bad_rk != 0;
}
