/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Phreak-o-Mat */
/* Phreak 2: polymeter, a RACK's lanes with a LEN, DIV, SHIFT, CHANCE of their own (firmware/src/seq_lane.c, SEQ > LENGTH).
 *   as before   lanes told to use the track's own DIV go through seq_lane.c and hit in exactly the blocks seq_step hits
 *               in (random grids, RATCH, NUDGE, conditions, SWING, GATE, odd LEN; internal and external clock)
 *   LEN         12 and 7 over 16: each lane's hits where they belong, all together again; 64 over 16; with SWING no drift
 *   DIV         8T and 1/8 against 1/16, internal and on a MIDI clock whose tempo moves: on the quarters together
 *   turned while playing    LEN and DIV land where they would be had they been so since PLAY
 *   CHANCE, live recording, stop / PLAY, a:b on the lane's own loops
 *   stored      projects (LEN .. CHANCE; older ones: the track's), a kit keeps them, a phrase clears them, UNDO
 *   tools, the grid, the page's knobs in the lane's LEN; the kits dry
 * Run by tests/run_tests.sh (needs build/gen from one firmware build). */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static int bad_pl;
static void check_pl(const char *what, int ok)
{
    printf("poly: %-100s %s\n", what, ok ? "ok" : "FAIL");
    bad_pl += !ok;
}
static void fresh_pl(void)
{
    uint32_t i;
    ui_power_on();
    memset(&midi_clock, 0, sizeof midi_clock);
    mi_r = mi_w = 0;
    midi_beat_samples = 0;
    fm1_ms = 0;
    song.g[G_CLOCK] = 0;
    song.g[G_BPM] = 120;
    events_block(CTL);
    song.sel = 0;
    ui.lane = 0;
    set_engine_of(&trk[0], ENGI_RACK);
    trk[0].engine = trk[0].eng_req;
    trk[0].xf_on = 0;
    rack_init();
    for (i = 0; i < NSTEP; i++)
        step_clear(&trk[0].step[i]);
    trk[0].p[P_SLEN] = 16; trk[0].p[P_SDIV] = 2; trk[0].p[P_SSWING] = 0; trk[0].p[P_SQNT] = 1; trk[0].p[P_SGATE] = 64;
    song.g[G_SWING] = 0;
    rng_state = 0x1234567u;
}
#define NB 24000u
static uint8_t hits[NB];                                  /* block -> the lanes struck in it */
static uint32_t nb;
static void run_pl(uint32_t n)
{
    uint32_t l;
    for (; n-- && nb < NB; nb++) {
        for (l = 0; l < NLANE; l++)
            rk_at[0][l] = 1;
        events_block(CTL);
        for (hits[nb] = 0, l = 0; l < NLANE; l++)
            hits[nb] |= (uint8_t)((rk_at[0][l] == 0) << l);
    }
}
static void play_pl(uint32_t n) { nb = 0; transport_req = 1; run_pl(n); }
static void lane_set(uint32_t l, uint32_t k, uint32_t v) { rack_lane[0][l][k] = (uint8_t)v; }
/* the k-th hit of lane l: its block, ~0 none */
static uint32_t nth(uint32_t l, uint32_t k)
{
    uint32_t i;
    for (i = 0; i < nb; i++)
        if (((hits[i] >> l) & 1u) && !k--)
            return i;
    return ~0u;
}
static uint32_t count_pl(uint32_t l) { uint32_t i, n = 0; for (i = 0; i < nb; i++) n += (hits[i] >> l) & 1u; return n; }
static int near_pl(uint32_t b, double samples) { return fabs((double)b - samples / CTL) <= 1.5; }
static void pkt(uint32_t st, uint32_t ms) { fm1_ms = ms; midi_enqueue(0xFu | st << 8, 1); run_pl(1); }
/* a MIDI clock of p pulses, tempo bpm(i) */
static void clocked(uint32_t pulses, int move)
{
    double ms = 10;
    uint32_t i;
    nb = 0;
    pkt(0xFA, 10); pkt(0xF8, 10);
    for (i = 1; i < pulses; i++) {
        ms += 60000.0 / 24 / (!move || i < 100 ? 120.0 : i < 260 ? 97.0 : 171.0);
        while (fm1_ms + 1u < (uint32_t)ms) { fm1_ms++; run_pl(1); }
        pkt(0xF8, (uint32_t)ms);
    }
}
static void random_grid(uint32_t seed, int nudge, int cond)
{
    uint32_t i;
    srand(seed);
    for (i = 0; i < NSTEP; i++) {
        step_t *s = &trk[0].step[i];
        if (rand() % 4 == 0)
            continue;
        s->time = ST_NOTE;
        s->hit = (uint8_t)(rand() & rand());
        s->acc = (uint8_t)(rand() & s->hit);
        if (!s->hit) { step_clear(s); continue; }
        if (rand() % 4 == 0) step_set_ratchet(s, 1u + (uint32_t)rand() % 4u);
        if (nudge && rand() % 2) step_set_nudge(s, rand() % 16 - 8);
        if (cond && rand() % 3 == 0) s->probability = (uint8_t)(COND_FIRST + (uint32_t)rand() % 9u);
    }
}
static const int16_t LENS[] = {16, 5, 16, 33, 64, 1, 12, 7}, DIVS[] = {2, 2, 3, 4, 2, 2, 1, 5};

int main(void)
{
    static uint8_t ref[NB];
    char w[200];
    uint32_t k, l, i;
    for (k = 0; k < 32u; k++) {   /* the same blocks as seq_step */
        uint32_t pass, n = 0, diff = 0, own = 0;
        int ext = k >= 24u;
        for (pass = 0; pass < 2u; pass++) {
            fresh_pl();
            random_grid(k + 1u, k & 1u, k & 2u);
            trk[0].p[P_SLEN] = LENS[k % 8u]; trk[0].p[P_SDIV] = DIVS[k % 8u];
            trk[0].p[P_SSWING] = (int16_t)(k & 4u ? 60 : 0);
            trk[0].p[P_SQNT] = !(k & 1u);
            for (l = 0; pass && l < NLANE; l++)
                lane_set(l, RK_DIV, (uint32_t)DIVS[k % 8u] + 1u);
            own = rk_own_mask(&trk[0]);
            if (ext) { song.g[G_CLOCK] = 1; events_block(CTL); clocked(400, 1); }
            else play_pl(9000);
            if (!pass) memcpy(ref, hits, nb);
        }
        for (i = 0; i < nb; i++) { n += ref[i] != 0; diff += ref[i] != hits[i]; }
        snprintf(w, sizeof w, "seq_lane.c hits as seq_step: LEN %d DIV %d%s%s%s%s (%u blocks with hits, %u differ)", LENS[k % 8u],
                 DIVS[k % 8u], k & 1u ? " NUDGE" : "", k & 2u ? " a:b" : "", k & 4u ? " SWING" : "", ext ? " MIDI clock" : "", n, diff);
        check_pl(w, n > 10u && !diff && own == 0xFFu);
    }
    {   /* LEN 12, 7, 64 over 16 */
        double st;
        int ok;
        fresh_pl();
        st = div_samples(2);
        for (l = 0; l < 4u; l++) grid_hit(&trk[0], 0, l, 1);
        lane_set(1, RK_LEN, 12); lane_set(2, RK_LEN, 7); lane_set(3, RK_LEN, 64);
        play_pl(17000);
        for (ok = 1, k = 0; k < 6u; k++)
            ok &= near_pl(nth(0, k), k * 16 * st) && near_pl(nth(1, k), k * 12 * st) && near_pl(nth(2, k), k * 7 * st);
        ok &= near_pl(nth(3, 1), 64 * st) && nth(0, 3) == nth(1, 4) && nth(0, 7) == nth(2, 16);
        check_pl("LEN 12, 7 and 64 over 16: every loop where it belongs; 12 / 16 together at 48, 7 / 16 at 112 steps", ok);
        fresh_pl();
        for (l = 0; l < 2u; l++) for (k = 0; k < 16u; k++) grid_hit(&trk[0], k, l, 1);
        lane_set(1, RK_LEN, 7); trk[0].p[P_SSWING] = 80;
        play_pl(17000);
        for (ok = 1, i = 0; i < nb; i++) ok &= (hits[i] & 1u) == (hits[i] >> 1 & 1u);
        check_pl("LEN 7 with SWING 80: its steps swing with the track's, no drift", ok && count_pl(1) > 90u);
    }
    {   /* DIV */
        double q;
        int ok;
        fresh_pl();
        q = beat_samples();
        for (l = 0; l < 3u; l++) for (k = 0; k < 16u; k++) grid_hit(&trk[0], k, l, 1);
        lane_set(1, RK_DIV, 4u + 1u); lane_set(2, RK_DIV, 1u + 1u);
        play_pl(17000);
        for (ok = 1, k = 0; k < 20u; k++)
            ok &= near_pl(nth(0, 4u * k), k * q) && near_pl(nth(1, 3u * k), k * q) && near_pl(nth(2, 2u * k), k * q);
        check_pl("DIV 8T and 1/8 against 1/16: together on every quarter", ok);
        for (i = 0; i < 20u * 44100u * 60u / CTL; i += NB - 1u) {   /* 20 minutes */
            nb = 1;
            run_pl(NB - 1u);
        }
        for (ok = 1, i = 2, k = 0; i + 2u < nb; i++)          /* a quarter: the 1/16's step 1 mod 4 */
            if ((hits[i] & 1u)) {
                uint32_t j = hits[i - 1u] | hits[i] | hits[i + 1u];
                k += (j & 6u) == 6u;
            }
        snprintf(w, sizeof w, ".. and after 20 minutes still (%u quarters of the last 17 s within a block)", k);
        check_pl(w, k >= 33u);
        fresh_pl();
        for (l = 0; l < 3u; l++) for (k = 0; k < 16u; k++) grid_hit(&trk[0], k, l, 1);
        lane_set(1, RK_DIV, 4u + 1u); lane_set(2, RK_DIV, 1u + 1u);
        song.g[G_CLOCK] = 1; events_block(CTL);
        clocked(600, 1);
        {
            uint32_t worst = 0;
            for (k = 0; k < 24u; k++) {
                uint32_t a = nth(0, 4u * k), b = nth(1, 3u * k), c = nth(2, 2u * k);
                b = b > a ? b - a : a - b; c = c > a ? c - a : a - c;
                worst = b > worst ? b : worst; worst = c > worst ? c : worst;
            }
            snprintf(w, sizeof w, "DIV on a MIDI clock, 120 -> 97 -> 171 BPM: at most %u ms apart on the quarters", worst);
            check_pl(w, worst <= 3u);
        }
    }
    {   /* turned while playing */
        uint32_t from, ok = 1, n = 0;
        for (k = 0; k < 6u; k++) {
            static const uint8_t V[6][2] = {{12, 0}, {0, 5}, {7, 2}, {12, 4}, {0, 7}, {5, 6}};
            uint32_t pass;
            for (pass = 0; pass < 2u; pass++) {
                fresh_pl();
                for (i = 0; i < 16u; i += 3u) grid_hit(&trk[0], i, 1, 1);
                if (!pass) { lane_set(1, RK_LEN, V[k][0]); lane_set(1, RK_DIV, V[k][1]); }
                play_pl(5000);
                if (pass) { lane_set(1, RK_LEN, V[k][0]); lane_set(1, RK_DIV, V[k][1]); }
                run_pl(11000);
                if (!pass) memcpy(ref, hits, nb);
            }
            for (from = 8000, i = from; i + 1u < nb; i++)
                if (ref[i] & 2u) { n++; ok &= ((hits[i - 1u] | hits[i] | hits[i + 1u]) >> 1) & 1u; }
                else if (hits[i] & 2u) ok &= ((ref[i - 1u] | ref[i + 1u]) >> 1) & 1u;
        }
        snprintf(w, sizeof w, "LEN / DIV turned while playing: as had they been so since PLAY (%u hits)", n);
        check_pl(w, ok && n > 60u);
    }
    {   /* CHANCE; a:b on the lane's own loops */
        uint32_t a, b, c;
        fresh_pl();
        for (l = 0; l < 3u; l++) for (k = 0; k < 16u; k++) grid_hit(&trk[0], k, l, 1);
        lane_set(1, RK_MISS, 50); lane_set(2, RK_MISS, 100);
        play_pl(NB);
        a = count_pl(0); b = count_pl(1); c = count_pl(2);
        snprintf(w, sizeof w, "CHANCE 50: %u of %u, 0: %u, the other lanes every step", b, a, c);
        check_pl(w, a > 130u && b * 100u > a * 35u && b * 100u < a * 65u && !c);
        fresh_pl();
        grid_hit(&trk[0], 0, 1, 1); lane_set(1, RK_LEN, 6); trk[0].step[0].probability = COND_FIRST + 1u;   /* 2:2 */
        play_pl(9000);
        check_pl("a condition 2:2 on a lane of 6: its own every second loop", near_pl(nth(1, 0), 6 * 5512.0) && near_pl(nth(1, 1), 18 * 5512.0));
    }
    {   /* live recording into the lane's own step; not twice */
        uint32_t ok;
        fresh_pl();
        lane_set(1, RK_LEN, 6);
        song.rec = 1;
        play_pl(172u * 20u + 10u);                              /* ~ step 20 of the song: lane step 2 */
        rec_note(&trk[0], DRUM_LANE_NOTE[1], 100);
        ok = (trk[0].step[2].hit == 2u) && trk[0].step[4].hit == 0;
        run_pl(140);                                            /* late in step 20: onto the next, lane step 3 */
        rec_note(&trk[0], DRUM_LANE_NOTE[1], 100);
        ok &= trk[0].step[3].hit == 2u;
        k = count_pl(1);
        run_pl(40);
        ok &= count_pl(1) == k;                                 /* (it sounded already) */
        run_pl(172u * 6u);
        ok &= count_pl(1) == k + 2u;
        transport_req = 2; run_pl(2);
        ok &= !rk_seq[0][1].note;
        nb = 0; transport_req = 1; run_pl(800);
        ok &= near_pl(nth(1, 0), 2 * 5512.0);
        check_pl("live recording: into the lane's own step, not sounded twice; STOP, PLAY: from its first step", ok);
        song.rec = 0;
    }
    {   /* stored, kits, phrases, undo */
        uint8_t q[NLANE][4], z[NLANE][4];
        int ok;
        fresh_pl();
        memset(z, 0, sizeof z);
        lane_set(3, RK_LEN, 12); lane_set(3, RK_DIV, 5); lane_set(3, RK_SHIFT, 2); lane_set(3, RK_MISS, 25);
        rk_seq_get(&trk[0], q);
        rack_kit_load(&trk[0], 2);
        ok = !memcmp(&rack_lane[0][3][RK_LEN], q[3], 4) && rack_lane[0][0][0] == RM_KICK2;
        check_pl("a kit loaded: the sounds change, the lanes' LEN DIV CHANCE stay", ok);
        project_capture(&proj_scratch);
        k = proj_pack(proj_wire.raw, sizeof proj_wire, &proj_scratch);
        rack_init();
        ok = k && proj_import(&proj_scratch, &proj_wire, (int)k) && !project_restore_runtime(&proj_scratch);
        check_pl("a project keeps them", ok && !memcmp(&rack_lane[0][3][RK_LEN], q[3], 4));
        pat_load(&trk[0], 11);
        rk_seq_get(&trk[0], z);
        for (ok = 1, l = 0; l < NLANE; l++) ok &= !z[l][0] && !z[l][1] && !z[l][3];
        undo_swap();
        check_pl("a phrase loaded: every lane with the track; UNDO brings them back", ok && !memcmp(&rack_lane[0][3][RK_LEN], q[3], 4));
        {
            uint32_t ln = 3, s0;
            s0 = autosave_sig(); lane_set(5, RK_LEN, 9);
            ok = autosave_sig() != s0;
            rack_ui_sync(&ln, 1); rack_ui_sync(&ln, 1); rack_ui_sync(&ln, 0);
            check_pl("the autosave sees them; the knobs' second window leaves them", ok && !memcmp(&rack_lane[0][3][RK_LEN], q[3], 4) &&
                     rack_lane[0][5][RK_LEN] == 9u);
        }
    }
    {   /* the page's knobs, the cursor, the tools */
        int ok;
        fresh_pl();
        ui.lane = 2;
        grid_hit(&trk[0], 0, 2, 1); grid_acc(&trk[0], 0, 2, 1); grid_hit(&trk[0], 11, 2, 1); grid_hit(&trk[0], 0, 0, 1);
        for (k = 0; k < 4u; k++) poly_turn(0, -1);
        ok = rk_lane_len(&trk[0], 2) == 12u && rk_lane_len(&trk[0], 1) == 16u;
        cursor_set(12); ok &= ui.cursor == 0u;
        poly_turn(2, 1);
        ok &= trk[0].step[1].hit == 4u && trk[0].step[1].acc == 4u && trk[0].step[0].hit == 5u && trk[0].step[0].acc == 0u &&
              !trk[0].step[11].hit && rack_lane[0][2][RK_SHIFT] == 1u;
        poly_turn(2, -1);
        ok &= trk[0].step[0].hit == 5u && trk[0].step[0].acc == 4u && trk[0].step[11].hit == 4u && !rack_lane[0][2][RK_SHIFT];
        poly_turn(3, -5); ok &= rk_lane_chance(&trk[0], 2) < 100u;
        poly_turn(1, 1); ok &= rk_lane_div(&trk[0], 2) != 2u;
        poly_turn(1, -1); ok &= !rack_lane[0][2][RK_DIV];
        for (k = 0; k < 4u; k++) poly_turn(0, 1);
        ok &= !rack_lane[0][2][RK_LEN];
        check_pl("LENGTH's knobs: LEN, DIV (back on the track's: with it again), SHIFT round in LEN with the accents, CHANCE", ok);
        fresh_pl();
        for (k = 0; k < 16u; k++) grid_hit(&trk[0], k, 0, k % 4u == 0u);
        grid_hit(&trk[0], 0, 1, 1); grid_hit(&trk[0], 20, 1, 1); lane_set(1, RK_LEN, 24);
        tl_do(&trk[0], TL_RIGHT, 0);
        ok = trk[0].step[1].hit == 3u && trk[0].step[21].hit == 2u && !trk[0].step[20].hit && !trk[0].step[0].hit;
        tl_do(&trk[0], TL_LEFT, 0);
        tl_do(&trk[0], TL_DOUBLE, 0);
        ok &= trk[0].p[P_SLEN] == 32 && trk[0].step[16].hit == 1u && trk[0].step[20].hit == 3u && trk[0].step[0].hit == 3u;
        tl_do(&trk[0], TL_LCLR, 1);
        ok &= !(trk[0].step[20].hit & 2u) && (trk[0].step[20].hit & 1u);
        tl_do(&trk[0], TL_LFILL, 1);
        ok &= (trk[0].step[23].hit & 2u) && !(trk[0].step[24].hit & 2u);
        check_pl("SEQ TOOLS: SHIFT, DOUBLE, CLEAR / FILL LANE in the lane's own LEN", ok);
    }
    {   /* dry kits */
        int ok = 1;
        for (k = 0; k < RACK_NKIT; k++) {
            for (l = 0; l < NLANE; l++)
                ok &= !RACK_KITS[k].l[l][RK_DLY] && !RACK_KITS[k].l[l][RK_REV];
            fresh_pl();
            apply_preset_to(&trk[0], k);
            ok &= !trk[0].p[P_DIST] && !trk[0].p[P_CHOR] && !trk[0].p[P_DLY] && !trk[0].p[P_REV] && !trk[0].p[P_ITYPE];
        }
        check_pl("every kit dry: no DLY, REV, DIST, CHORUS, INSERT", ok);
        for (ok = 1, k = 0; k < 8u; k++) {
            fresh_pl();
            set_engine_of(&trk[1], ENGI_KICK);
            trk[1].engine = trk[1].eng_req;
            apply_preset_to(&trk[1], k);
            ok &= !trk[1].p[P_DIST] && !trk[1].p[P_CHOR] && !trk[1].p[P_DLY] && !trk[1].p[P_REV] == (k != 6u);
        }
        check_pl("KICK's presets dry too, RUMBLE alone with its REV", ok);
    }
    printf(bad_pl ? "polymeter tests FAILED\n" : "polymeter tests passed\n");
    return bad_pl != 0;
}
