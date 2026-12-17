/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Phreak-o-Mat */
/* Phreak 2: parameter locks of a D track (a RACK's lane): motion.c llk_*, eng_rack.c rk_lock_take, seq_lane.c rk_lock_rec,
 * ui_input.c rk_lock_turn, SEQ > AUTOMATION's rows, the tools, projects, MIDI CC 16..31 / 40..51.
 * Run by tests/run_tests.sh (needs build/gen from one firmware build). */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static int bad_ll;
static void check_ll(const char *what, int ok)
{
    printf("llock: %-104s %s\n", what, ok ? "ok" : "FAIL");
    bad_ll += !ok;
}
static void fresh_ll(void)
{
    uint32_t i;
    ui_power_on();
    song.g[G_CLOCK] = 0;
    song.g[G_BPM] = 120;
    song.rec = 0;
    memset(rk_lkm, 0, sizeof rk_lkm);
    memset(&rk_ro, 0, sizeof rk_ro);
    events_block(CTL);
    song.sel = 0;
    ui.lane = 0;
    set_engine_of(&trk[0], ENGI_RACK);
    trk[0].engine = trk[0].eng_req;
    trk[0].xf_on = 0;
    rack_init();
    rk_bank = 0;
    motion_clear(&trk[0]);
    for (i = 0; i < NSTEP; i++)
        step_clear(&trk[0].step[i]);
    trk[0].p[P_SLEN] = 16; trk[0].p[P_SDIV] = 2; trk[0].p[P_SSWING] = 0; trk[0].p[P_SQNT] = 1; trk[0].p[P_SGATE] = 64;
    song.g[G_SWING] = 0;
    rack_mirror(&trk[0]);
}
static void lane_sel(uint32_t l) { uint32_t x = l; ui.lane = (uint8_t)l; rack_ui_sync(&x, rk_bank); }
/* PLAY for n 1/16 steps; seen[k]: lane l's k-th hit: value i as it sounds, and its step's count */
static uint32_t hits_ll, seen[256];
static void play_ll(uint32_t n, uint32_t l, uint32_t i)
{
    uint32_t b;
    uint8_t eb[RK_NV];
    hits_ll = 0;
    for (b = 0; b < n * 5512u / CTL; b++) {
        rk_at[0][l] = 1;
        events_block(CTL);
        if (!rk_at[0][l] && hits_ll < 256u)
            seen[hits_ll++] = rk_eff(0, l, eb)[i];
    }
}
static void page_ll(const char *t)                         /* the sound page whose knobs a held step locks */
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (str_eq(PAGES[i].title, t) && lock_page_ok(i)) { ui.plk_src = (uint8_t)(i + 1u); return; }
    printf("  no page %s\n", t);
}
static double render_ll(int32_t *sum)                      /* a bar: its samples hashed, and its level */
{
    uint32_t b, i, h = 2166136261u;
    double e = 0;
    int32_t y[CTL];
    for (b = 0; b < 1378u; b++) {
        events_block(CTL);
        memset(y, 0, sizeof y);
        rack_bus_clear(0);
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &trk[0].v[i];
            vmod_t m;
            memset(&m, 0, sizeof m);
            m.amp0 = m.amp1 = 32767 << 4;
            m.pitch16 = v->pitch_cur;
            if (v->active && rack_amp(&trk[0], v, 32767))
                rack_render(&trk[0], v, y, CTL, &m);
        }
        for (i = 0; i < CTL; i++) { h = (h ^ (uint32_t)y[i]) * 16777619u; e += (double)y[i] * y[i]; }
    }
    *sum = (int32_t)h;
    return e;
}

int main(void)
{
    track_t *t = &trk[0];
    char w[200];
    uint32_t k, l, i;
    int ok;
    {   /* they play */
        fresh_ll();
        for (i = 0; i < 16u; i += 4u) { grid_hit(t, i, 3, 1); grid_hit(t, i, 1, 1); }
        ok = !llk_put(t, 3, 4, RK_CUT, 33) && !llk_put(t, 3, 12, RK_CUT, 44);
        transport_req = 1; play_ll(32, 3, RK_CUT);
        ok &= hits_ll == 8u && seen[0] == 127u && seen[1] == 33u && seen[2] == 127u && seen[3] == 44u && seen[5] == 33u;
        check_ll("a lock sounds on its step only, the lane's other hits as the sound is", ok);
        transport_req = 2; events_block(CTL); transport_req = 1; play_ll(16, 1, RK_CUT);
        for (k = 0, ok = hits_ll == 4u; k < hits_ll; k++) ok &= seen[k] == 127u;
        check_ll("the other lanes on that step take nothing", ok);
        motion_set_enabled(t, 0); transport_req = 2; events_block(CTL); transport_req = 1; play_ll(16, 3, RK_CUT);
        ok = seen[1] == 127u; motion_set_enabled(t, 1);
        transport_req = 2; events_block(CTL); transport_req = 1; play_ll(6, 3, RK_CUT);
        rk_at[0][3] = 1; trk_note_on(t, DRUM_LANE_NOTE[3], 100);
        check_ll("AUTOMATION's PLAY OFF: none; a hit by hand: none", ok && hits_ll == 2u && seen[1] == 33u && !rk_lkm[0][3]);
        transport_req = 2; events_block(CTL);
    }
    {   /* in the lane's own LEN, RATCH, NUDGE, DIV */
        fresh_ll();
        grid_hit(t, 0, 3, 1); grid_hit(t, 4, 3, 1); rack_lane[0][3][RK_LEN] = 6;
        llk_put(t, 3, 4, RK_ADEC, 20);
        transport_req = 1; play_ll(36, 3, RK_ADEC);
        for (k = 0, ok = hits_ll == 12u; k < hits_ll; k++) ok &= seen[k] == (k & 1u ? 20u : 127u);
        check_ll("a lane of LEN 6: the lock comes round every 6 steps", ok);
        fresh_ll();
        grid_hit(t, 2, 3, 1); grid_hit(t, 9, 3, 1); step_set_ratchet(&t->step[2], 3); step_set_nudge(&t->step[9], -4);
        t->p[P_SQNT] = 0; llk_put(t, 3, 2, 2, 11); llk_put(t, 3, 9, 2, 12);
        transport_req = 1; play_ll(16, 3, 2);
        ok = hits_ll == 4u && seen[0] == 11u && seen[1] == 11u && seen[2] == 11u && seen[3] == 12u;
        rack_lane[0][3][RK_MISS] = 1;                          /* (seq_lane.c's way) */
        rack_lane[0][3][RK_MISS] = 0; rack_lane[0][3][RK_DIV] = 3;
        transport_req = 2; events_block(CTL); transport_req = 1; play_ll(16, 3, 2);
        check_ll("every RATCH part and an early NUDGE with their step's lock, the same on the lane's own clock", ok && hits_ll == 4u &&
                 seen[0] == 11u && seen[1] == 11u && seen[2] == 11u && seen[3] == 12u);
    }
    {   /* locked to X = the sound set to X, bit for bit, every kind of value */
        static const uint8_t V[][3] = {{0, 2, 30}, {0, 17, 0}, {0, 18, 120}, {0, 19, 100}, {0, 4, 90}, {0, RKK_CLICK, 100}, {0, 5, 110}, {3, 1, 90}, {3, 2, 20}, {1, 5, 90},
                                       {3, RK_FTYPE, 5}, {1, RK_PAN, 20}, {1, RK_LEVEL, 40}, {4, RK_ADEC, 30}, {4, RK_ATK, 60}, {1, 0, RM_BELL},
                                       {6, 3, 120}};
        uint32_t n = 0, diff = 0;
        for (k = 0; k < NELEM(V); k++) {
            int32_t h[3];
            uint32_t pass;
            double e = 0;
            l = V[k][0];
            for (pass = 0; pass < 3u; pass++) {               /* the sound as it is, set, locked */
                fresh_ll();
                for (i = 0; i < NVOICE; i++) memset(&t->v[i], 0, sizeof t->v[i]);
                memset(ENG_MEM(0), 0, sizeof(drum_lane_t) * DV_NLANE);
                memset(rk_fst, 0, sizeof rk_fst); memset(rk_kp, 0, sizeof rk_kp); memset(rk_fenv, 0, sizeof rk_fenv);
                vage = 0; t->rr = 0;
                for (i = 0; i < 16u; i += 4u) grid_hit(t, i, l, 1);
                if (pass == 1u) { if (V[k][1] == RK_LEVEL) t->p[P_LN0 + l] = V[k][2]; else rack_lane[0][l][V[k][1]] = V[k][2]; }
                for (i = 0; pass == 2u && i < 16u; i += 4u) llk_put(t, l, i, V[k][1], V[k][2]);
                transport_req = 1;
                e = render_ll(&h[pass]);
                transport_req = 2; events_block(CTL);
            }
            n += h[0] != h[1] && e > 0;
            if (h[1] != h[2]) { diff++; printf("  lane %u value %u: differs\n", l, V[k][1]); }
        }
        snprintf(w, sizeof w, "locked = set, sample for sample: %u values of SOUND MORE FILTER MIX ENV, MCHN (%u of them heard)", (unsigned)NELEM(V), n);
        check_ll(w, !diff && n == NELEM(V));
    }
    {   /* the grid's knobs */
        uint64_t held = 1u << 4 | 1u << 8;
        fresh_ll(); lane_sel(0);
        for (i = 0; i < 16u; i += 4u) { grid_hit(t, i, 0, 1); grid_hit(t, i, 3, 1); }
        page_ll("MORE 2"); ok = rk_lock_idx(0) == 16 && rk_lock_idx(3) == 19;
        lock_turn(0, 3, held);
        ok &= llk_find(t, 0, 4, 16) >= 0 && llk_find(t, 0, 8, 16) >= 0 && llk_count(t) == 2u && !motion_count(t) &&
              motion.lv[llk_find(t, 0, 4, 16)] > rack_lane[0][0][16];
        ui.plk_src = 0; ok &= rk_lock_idx(0) >= 0 && rk_lock_idx(0) < 4;
        for (i = 0; i < NPAGES; i++) if (PAGES[i].graph == GR_RKENV) ui.plk_src = (uint8_t)(i + 1u);
        ok &= rk_lock_idx(0) == RK_ATK && rk_lock_idx(2) == RK_ADEC && rk_lock_idx(3) < 0;
        lock_turn(2, -5, held);
        ok &= llk_count(t) == 4u && llk_steps(t, 0) == held && !llk_steps(t, 3);
        check_ll("a step held, a knob: SOUND, MORE 2, ENV lock that lane's value on the steps held", ok);
        undo_swap(); ok = llk_count(t) == 2u; undo_swap(); ok &= llk_count(t) == 4u;
        check_ll("SAVE held: the last turn back, and again", ok);
        llk_put(t, 3, 4, 2, 9); lock_clear(1u << 4);
        ok = llk_count(t) == 3u && llk_steps(t, 0) == 1u << 8 && llk_steps(t, 3) == 1u << 4;
        undo_swap(); ok &= llk_count(t) == 5u;
        check_ll("EDIT with a step held: that lane's locks there go, the other lanes' stay; UNDO", ok);
        step_undo_take(t, 0); grid_hit(t, 4, 0, 0); motion_undo_done(t);
        ok = llk_steps(t, 0) == 1u << 8; undo_swap(); ok &= llk_steps(t, 0) == held && (t->step[4].hit & 1u);
        check_ll("a hit taken away takes its locks along; UNDO brings both", ok);
        for (i = 0; i < NPAGES; i++) if (lock_page_ok(i) && (PAGES[i].id[0] == P_DIST || PAGES[i].id[1] == P_DIST)) ui.plk_src = (uint8_t)(i + 1u);
        for (k = 0; k < 4u && lock_id(k) != P_DIST; k++) ;
        ok = k < 4u && rk_lock_idx(k) == RK_DIST; held = llk_count(t); lock_turn(k, 5, 1u << 4);
        check_ll("FX' DST: the drum sound's lock (0.9.209), not the track's", ok && !motion_count(t) && llk_count(t) == held + 1u);
    }
    {   /* the sequence's tools */
        fresh_ll(); lane_sel(3);
        for (i = 0; i < 16u; i += 4u) grid_hit(t, i, 3, 1);
        grid_hit(t, 2, 1, 1); rack_lane[0][1][RK_LEN] = 6; llk_put(t, 1, 2, 2, 50);
        llk_put(t, 3, 4, 2, 60);
        tl_do(t, TL_RIGHT, 0); ok = llk_steps(t, 3) == 1u << 5 && llk_steps(t, 1) == 1u << 3;
        tl_do(t, TL_LEFT, 0); ok &= llk_steps(t, 3) == 1u << 4 && llk_steps(t, 1) == 1u << 2;
        tl_do(t, TL_REV, 0); ok &= llk_steps(t, 3) == 1u << 11 && llk_steps(t, 1) == 1u << 3;
        tl_do(t, TL_REV, 0);
        tl_do(t, TL_DOUBLE, 0); ok &= llk_steps(t, 3) == (1u << 4 | 1u << 20) && llk_steps(t, 1) == 1u << 2;
        tl_do(t, TL_HALF, 0); ok &= llk_steps(t, 3) == 1u << 4 && llk_steps(t, 1) == 1u << 2;
        tl_do(t, TL_LREV, 3); ok &= llk_steps(t, 3) == 1u << 11;
        poly_turn(2, 2); ok &= llk_steps(t, 3) == 1u << 13;
        check_ll("SHIFT REVERSE DOUBLE HALF, REVERSE LANE, LENGTH's SHIFT: the locks go with their hits", ok);
        tl_do(t, TL_LCLR, 3); ok = !llk_steps(t, 3) && llk_steps(t, 1); tl_do(t, TL_CLEAR, 0);
        check_ll("CLEAR LANE, CLEAR: none left", ok && !llk_count(t));
    }
    {   /* stored */
        static project_t a;
        uint32_t n;
        fresh_ll();
        for (l = 0; l < NLANE; l++) for (i = 0; i < 32u; i++) { grid_hit(t, i, l, 1); llk_put(t, l, i, (i * 5u + l) % RK_LEN, i * 4u); }
        ok = motion.lkn == LLK_MAX && llk_put(t, 0, 40, 1, 1) == 2 && motion_full; motion_full = 0;
        for (i = 0; motion.count < MOTION_MAX && i < 256u; i++) motion_set_lock(&trk[1 + (i >> 7)], i & 63u, P_REV + (i >> 6 & 1u) * 0u - (i >> 6 & 1u), 5);
        project_capture(&proj_scratch); a = proj_scratch;
        n = proj_pack(proj_wire.raw, sizeof proj_wire, &proj_scratch);
        ok &= n && proj_import(&proj_scratch, &proj_wire, (int)n) && !memcmp(&a.motion, &proj_scratch.motion, sizeof a.motion);
        snprintf(w, sizeof w, "a project with all %u lane locks and %u records: %u of %u bytes, back exactly", LLK_MAX, motion.count, n, PROJ_STORE_MAX);
        check_ll(w, ok && n < PROJ_STORE_MAX);
        n = autosave_sig(); motion.lv[3] ^= 1u; ok = n != autosave_sig();
        pat_load(t, 11); ok &= !llk_count(t); undo_swap(); ok &= llk_count(t) == LLK_MAX;
        rack_kit_load(t, 1); ok &= llk_count(t) == LLK_MAX;
        load_begin(t, UNDO_SOUND); t->eng_req = ENGI_STAB; load_end(t); ok &= !llk_count(t);
        check_ll("the autosave sees them; a phrase clears them (UNDO), a kit keeps them, another engine drops them", ok);
        fresh_ll();
        ok = motion_set_event(t, 1, P_E1, 5) == 1;
        motion.count = 1; motion.event[0].place = 1; motion.event[0].param = P_E1 | MOTION_LOCK; motion.event[0].value = 5; motion.on |= 1;
        project_capture(&proj_scratch); n = proj_pack(proj_wire.raw, sizeof proj_wire, &proj_scratch);
        ok &= n && proj_import(&proj_scratch, &proj_wire, (int)n) && !proj_scratch.motion.count;
        check_ll("a RACK's records on E1..E16 (up to 0.9.187): not made, dropped from a project", ok);
    }
    {   /* live recording */
        uint32_t x;
        uint8_t was;
        fresh_ll(); lane_sel(3);
        for (i = 0; i < 16u; i += 4u) grid_hit(t, i, 3, 1);
        was = rack_lane[0][3][2];
        song.rec = 1; transport_req = 1; play_ll(2, 3, 2);
        for (k = 0; k < 4u; k++) {
            t->p[P_E2] = (int16_t)(10 + k); motion_capture(t, P_E2, t->p[P_E2]);
            x = 3; rack_ui_sync(&x, 0);
            play_ll(4, 3, 2); fm1_ms += 100;
        }
        ok = llk_count(t) == 4u && motion.lv[llk_find(t, 3, 4, 2)] == 10u && motion.lv[llk_find(t, 3, 0, 2)] == 13u && rack_lane[0][3][2] == 13u;
        fm1_ms += 900; rack_ui_sync(&x, 0);
        ok &= rack_lane[0][3][2] == was && t->p[P_E2] == was;
        play_ll(16, 3, 2); ok &= hits_ll == 4u && seen[0] == 10u && seen[3] == 13u;
        check_ll("REC, a knob turned over four hits: each its lock; then the sound's own value is back", ok);
        t->p[P_E0 + RK_LEVEL] = 20; motion_capture(t, P_E0 + RK_LEVEL, 20); rack_ui_sync(&x, 0);
        ok = t->p[P_LN3] == 20; song.rec = 0; rack_ui_sync(&x, 0);
        check_ll(".. LEVEL too, REC off ends it", ok && t->p[P_LN3] == 127 && t->p[P_E0 + RK_LEVEL] == 127);
        transport_req = 2; events_block(CTL);
    }
    {   /* MIDI CC */
        uint32_t x = 0;
        fresh_ll(); lane_sel(0);
        rack_ui_sync(&x, 1);                                  /* (MORE 2 open) */
        midi_cc_map(t, 18, 40); midi_cc_map(t, 25, 50); midi_cc_map(t, 28, 60); midi_cc_map(t, 40, 70); midi_cc_map(t, 50, 80);
        rack_ui_sync(&x, 1); rack_ui_sync(&x, 0); rack_ui_sync(&x, 0);
        ok = rack_lane[0][0][2] == 40 && rack_lane[0][0][RK_CUT] == 50 && t->p[P_LN0] == 60 && rack_lane[0][0][16] == 70 && rack_lane[0][0][RK_ADEC] == 80;
        midi_cc_map(t, 18, 41); midi_cc_map(t, 41, 71); rack_ui_sync(&x, 0);
        ok &= rack_lane[0][0][2] == 41 && rack_lane[0][0][17] == 71;
        lane_sel(3); midi_cc_map(t, 40, 99); midi_cc_map(t, 51, 99); rack_ui_sync(&x, 0);
        x = 3; ok &= rack_lane[0][0][RK_LEN] == 0 && rack_lane[0][3][RK_LEN] == 0 && rack_lane[0][3][16] == 0;
        check_ll("MIDI CC 16..31 and 40..51: the D track's values whichever page is open; none the machine lacks", ok);
    }
    {   /* SEQ > AUTOMATION */
        uint16_t rw[EV_ROWS];
        uint32_t n, r;
        fresh_ll(); lane_sel(3);
        for (i = 0; i < 16u; i += 4u) grid_hit(t, i, 3, 1);
        grid_hit(t, 4, 1, 1);
        llk_put(t, 3, 4, 2, 60); llk_put(t, 1, 4, 2, 61);
        ui.home = 0;
        for (i = 0; i < NPAGES; i++) if (PAGES[i].graph == GR_EVENTS) ui.page = (uint8_t)i;
        page_entered();
        n = ev_list(rw);
        for (r = 0; r < n && rw[r] >> 8 != EVK_LLK; r++) ;
        ok = r < n && (r + 1u == n || rw[r + 1u] >> 8 != EVK_LLK);
        ui.ev_row = (uint16_t)r;
        ev_knob(3, 3); ok &= motion.lv[0] > 60u;
        ev_knob(1, 1); ok &= llk_steps(t, 3) == 1u << 8;
        ev_knob(2, 1); ok &= llk_find(t, 3, 8, 3) >= 0 && llk_count(t) == 2u;
        ev_delete(); ok &= !llk_steps(t, 3) && llk_steps(t, 1);
        undo_swap(); ok &= llk_steps(t, 3) == 1u << 8;
        check_ll("AUTOMATION lists the selected D track's locks: value, step, parameter, EDIT deletes, UNDO", ok);
    }
    printf(bad_ll ? "lane lock tests FAILED\n" : "lane lock tests passed\n");
    return bad_ll != 0;
}
