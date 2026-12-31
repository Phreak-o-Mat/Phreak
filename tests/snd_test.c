/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Phreak-o-Mat */
/* Phreak 2: a D track's sound browser (eng_rack_snd.c; ui.c snd_*, kit_*), the kits with OCT- + PRESETS, their undo, user
 * kits with their lanes (upreset.c up_lanes), and the newer machines (eng_rack_x.c).
 * Run by tests/run_tests.sh (needs build/gen from one firmware build). */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static int bad_sn;
static void check_sn(const char *what, int ok)
{
    printf("snd: %-106s %s\n", what, ok ? "ok" : "FAIL");
    bad_sn += !ok;
}
static void fresh_sn(void)
{
    ui_power_on();
    eng_lock_test = 1;                                 /* (Phreak's layout: the host's power-on is Felucca's) */
    song.g[G_CLOCK] = 0;
    song.sel = 0;
    ui.lane = 0;
    set_engine_of(&trk[0], ENGI_RACK);
    trk[0].engine = trk[0].eng_req;
    rack_init();
    rk_snd_clear(0);
    rk_bank = 0;
    rack_mirror(&trk[0]);
    undo.trk = undo.keep = 0;
    oct_used = 0;
    song.octave = 0;
    go_home();
    frames(64);
}
static void pick(uint32_t l) { ui.lane = (uint8_t)l; frame(); }

static int32_t sn_buf[44100 * 5];
static uint32_t ring_sn(uint32_t l, uint32_t vel, uint32_t nb)   /* lane l struck, nb blocks of the RACK alone */
{
    uint32_t b, i, n = 0;
    int32_t y[CTL];
    trk_note_on(&trk[0], DRUM_LANE_NOTE[l], vel);
    for (b = 0; b < nb && n + CTL <= NELEM(sn_buf); b++) {
        memset(y, 0, sizeof y);
        rack_bus_clear(0);
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &trk[0].v[i];
            vmod_t m;
            memset(&m, 0, sizeof m);
            m.amp0 = m.amp1 = 32767;
            m.pitch16 = v->pitch_cur;
            if (v->active && rack_amp(&trk[0], v, 32767))
                rack_render(&trk[0], v, y, CTL, &m);
        }
        for (i = 0; i < CTL; i++)
            sn_buf[n++] = y[i];
    }
    return n;
}
static int32_t peak_sn(uint32_t a, uint32_t b)
{
    int32_t m = 0;
    for (; a < b; a++)
        m = abs(sn_buf[a]) > m ? abs(sn_buf[a]) : m;
    return m;
}

int main(void)
{
    uint32_t i, k, n, ok;
    char w[200];
    track_t *t = &trk[0];
    {   /* the list */
        uint32_t seen = 0, m = RM_COUNT;
        for (i = 0, ok = 1; i < RK_NSND; i++) {
            uint8_t v[RK_NV];
            memset(v, 0xEE, sizeof v);
            rk_snd_values(i, v);
            for (k = 0; k < RK_DIST; k++)
                ok &= k >= RK_LEVEL && k <= RK_REV ? v[k] == 0xEEu : v[k] < 128u;
            for (; k < RK_NV; k++)
                ok &= v[k] == 0xEEu;                   /* (LENGTH's: not a sound's) */
            ok &= v[0] < RM_COUNT && v[1] < 128u && str_len(rk_snd_name(i)) <= 12u;
            if (rk_snd_m(i) != m) { m = rk_snd_m(i); ok &= !((seen >> m) & 1u); seen |= 1u << m; }   /* a machine in one piece */
        }
        snprintf(w, sizeof w, "the list: %u sounds, every machine once, in one piece, values in range", (unsigned)RK_NSND);
        check_sn(w, ok && seen == (1u << RM_COUNT) - 1u);
    }
    {   /* the knob on HOME: the selected lane alone */
        uint8_t was[NLANE][RK_NV];
        fresh_sn();
        pick(2);
        rack_lane[0][2][RK_PAN] = 30; rack_lane[0][2][RK_DLY] = 44; rack_lane[0][2][RK_LEN] = 7; rack_lane[0][2][RK_FTYPE] = VF_LP24;
        rack_lane[0][2][RK_ADEC] = 50; t->p[P_LN0 + 2] = 77; drum_mute[0] = 1u << 4;
        rack_mirror(t); frame();
        memcpy(was, rack_lane[0], sizeof was);
        turn(EN_PRESET, 1); frame(); frame();
        ok = snd_cur() == rk_snd_first(RM_CLAP) && rack_lane[0][2][0] == RM_CLAP && rack_lane[0][2][RK_PAN] == 30u &&
             rack_lane[0][2][RK_DLY] == 44u && rack_lane[0][2][RK_LEN] == 7u && t->p[P_LN0 + 2] == 77 &&
             rack_lane[0][2][RK_FTYPE] == VF_OFF && rack_lane[0][2][RK_ADEC] == 127u && drum_mute[0] == 1u << 4;
        for (i = 0; i < NLANE; i++)
            if (i != 2u) ok &= !memcmp(was[i], rack_lane[0][i], RK_NV);
        check_sn("PRESETS on a D track: its machine's first sound into that lane alone; MIX, LENGTH, the mutes stay", ok);
        turn(EN_PRESET, 1); frame(); frame();
        ok = snd_cur() == rk_snd_first(RM_CLAP) + 1u && t->p[P_E2] == rack_lane[0][2][2];
        turn(EN_PRESET, -1); frame(); turn(EN_PRESET, -1); frame(); frame();
        ok &= snd_cur() == rk_snd_first(RM_CLAP) - 1u && rack_lane[0][2][0] == rk_snd_m(rk_snd_first(RM_CLAP) - 1u);
        check_sn("  on and back, past the machine's ends into its neighbours; the knobs show it", ok);
        undo_swap(); frame();
        ok = !memcmp(was, rack_lane[0], sizeof was) && t->p[P_E0] == was[2][0] && snd_cur() == RK_NSND;
        undo_swap(); frame();
        ok &= snd_cur() == rk_snd_first(RM_CLAP) - 1u;
        check_sn("  SAVE held: the lane as before the first turn (and again: the sound)", ok);
        pick(5); ok = snd_cur() == RK_NSND;
        undo_swap(); frame();
        ok &= !memcmp(was, rack_lane[0], sizeof was) && t->p[P_E0] == was[5][0] && t->p[P_E1] == was[5][1];
        check_sn("  the same with another lane selected meanwhile: each lane its own values", ok);
        pick(0); turn(EN_PRESET, 1); frame(); frame();
        ok = snd_cur() == 0u && rack_lane[0][0][1] == (uint8_t)KICK_PRESETS[0].e[0] && rack_lane[0][0][RKK_DUCK + 1] == (uint8_t)KICK_PRESETS[0].e[14] &&
             rack_lane[0][0][16] == (uint8_t)KICK_PRESETS[0].e[7];
        check_sn("  KICK's sounds: the KICK engine's presets, all fifteen values", ok);
    }
    {   /* the PRESETS page */
        fresh_sn(); pick(1);
        for (i = 0; i < NPAGES; i++) if (PAGES[i].graph == GR_BROWSE) ui.page = (uint8_t)i;
        ui.home = 0; frame();
        turn(EN_K2, 1); frame(); frame();
        ok = rack_lane[0][1][0] == RM_SNAR2 && snd_cur() == rk_snd_first(RM_SNAR2);
        turn(EN_K1, 1); frame(); frame();
        ok &= snd_cur() == rk_snd_first(RM_SNAR2) + 1u;
        turn(EN_K2, -1); frame(); frame();
        ok &= snd_cur() == rk_snd_first(RM_SNARE);
        turn(EN_K3, 1); frame();
        turn(EN_K4, 1); frame(); frame();
        ok &= kit_view() && t->preset == 1u && !memcmp(rack_lane[0], RACK_KITS[1].l, sizeof rack_lane[0]) && snd_cur() == RK_NSND;
        frames(1500);
        ok &= !kit_view() && t->eng_req == ENGI_RACK;
        check_sn("the PRESETS page: KNOB 1 the sound, 2 the machine, 4 the kit (its list while it turns)", ok);
    }
    {   /* OCT- + PRESETS */
        fresh_sn();
        song.octave = 1;
        btn_down(B_OCTDN); frame();
        ok = song.octave == 0;
        turn(EN_PRESET, 1); frame(); frame();
        ok &= song.octave == 1 && t->preset == 1u && !memcmp(rack_lane[0], RACK_KITS[1].l, sizeof rack_lane[0]);
        turn(EN_PRESET, 1); frame();
        btn_up(B_OCTDN); frame(); frame();
        ok &= song.octave == 1 && t->preset == 2u;
        undo_swap(); frame();
        ok &= !memcmp(rack_lane[0], RACK_KITS[0].l, sizeof rack_lane[0]) && t->preset == 0u;
        check_sn("OCT- held + PRESETS: the kits, the octave as it was; SAVE held: the kit before, every lane", ok);
        track_select(2); frame(); k = trk[2].eng_req; n = trk[2].preset;
        btn_down(B_OCTDN); frame(); turn(EN_PRESET, -1); frame(); btn_up(B_OCTDN); frame(); frame();
        ok = song.sel == 2u && trk[2].eng_req == k && trk[2].preset == n && t->preset == RACK_NKIT - 1u &&
             !memcmp(rack_lane[0], RACK_KITS[RACK_NKIT - 1u].l, sizeof rack_lane[0]);
        check_sn("  on an S track too: the D tracks' kit, the S track and its sound stay", ok);
        btn_down(B_OCTDN); frame(); btn_up(B_OCTDN); frame();
        ok = song.octave == 0;
        for (i = 0; i < NPAGES; i++) if (PAGES[i].graph == GR_USER) ui.page = (uint8_t)i;
        ui.home = 0; frame();
        btn_down(B_OCTDN); frame(); turn(EN_PRESET, 1); frame(); btn_up(B_OCTDN); frame(); frame();
        ok &= song.octave == 0 && !ui.home && t->preset == 0u;
        btn_down(B_OCTDN); frame(); btn_up(B_OCTDN); frame(); frame();
        ok &= ui.home;
        check_sn("  OCT- alone as ever (the octave; BACK on an action page), not after a kit", ok);
        song.octave = 0;
    }
    {   /* user kits */
        uint8_t want[NLANE][RK_NV];
        int16_t lv[NLANE];
        fresh_sn();
        srand(7);
        for (i = 0; i < NLANE; i++) {
            for (k = 1; k < RK_LEN; k++)
                rack_lane[0][i][k] = (uint8_t)(rand() & 127);
            rack_lane[0][i][0] = (uint8_t)(rand() % RM_COUNT);
            rack_lane[0][i][RK_FTYPE] = (uint8_t)(rand() % VF_NTYPE);
            rack_lane[0][i][RK_LEVEL] = rack_lane[0][i][27] = 0;   /* (27: no knob) */
            t->p[P_LN0 + i] = lv[i] = (int16_t)(40 + i);
        }
        rack_mirror(t); frame();
        memcpy(want, rack_lane[0], sizeof want);
        up_store(4, "MY KIT");
        ok = up_rec(4)->rsv0[0] == 2u && up_rec(4)->fm6_has == 0u;
        {   /* (as it comes back from flash) */
            up_rec_norm(up_rec(4));
        }
        apply_preset(1); frame();
        ok &= memcmp(want, rack_lane[0], sizeof want) != 0;
        apply_preset(RACK_NKIT - 1u); frame();
        btn_down(B_OCTDN); frame(); turn(EN_PRESET, 1); frame(); btn_up(B_OCTDN); frame(); frame();
        for (i = 0; i < NLANE; i++) {
            ok &= t->p[P_LN0 + i] == lv[i];
            for (k = 0; k < RK_LEN; k++)
                ok &= rack_lane[0][i][k] == want[i][k];
        }
        ok &= user_of(t) == 4u;
        check_sn("a user kit (SAVE > USER on a D track): all eight lanes and their LEVELs back; after the kits in their list", ok);
        song.sel = 1; ok = !up_listed(4);
        {   uint32_t tot, e; preset_all_pos(&tot); for (i = 0; i < tot; i++) { e = preset_all_at(i, &k); ok &= !(e == NENGINES && k == 4u); } }
        n = trk[1].eng_req; up_ui(0, 4); ok &= trk[1].eng_req == n;
        check_sn("  not for S1..S3: not in their list, LOAD refuses it", ok);
        up_put(4, 0);
    }
    {   /* the newer machines: velocity, the string's pitch, five strings */
        int32_t hi, lo;
        for (k = RM_KICK3, ok = 1; k < RM_COUNT; k++) {
            fresh_sn();
            rk_snd_put(t, 2, rk_snd_first(k));
            memset(t->v, 0, sizeof t->v); memset(ENG_MEM(0), 0, sizeof(drum_lane_t) * DV_NLANE);
            hi = peak_sn(0, ring_sn(2, 127, 300));
            memset(t->v, 0, sizeof t->v); memset(ENG_MEM(0), 0, sizeof(drum_lane_t) * DV_NLANE);
            lo = peak_sn(0, ring_sn(2, 40, 300));
            ok &= hi > 3000 && lo > 200 && lo * 2 < hi;
        }
        check_sn("KICK3 SNAR2 METAL STRNG CRUSH FOLD MORPH FM BD M SNR INDUS: a soft hit is softer", ok);
        {   /* (0.9.213) MORPH's WAVE and FM BD's FM brighten; DECAY 127 holds (a drone) */
            static const uint8_t MK[2] = {RM_MORPH, RM_FMBD}, KN[2] = {5, 6};
            double br[2][2];
            uint32_t a, b;
            for (a = 0; a < 2u; a++)
                for (b = 0; b < 2u; b++) {
                    double d = 0, e = 1;
                    fresh_sn();
                    rk_snd_put(t, 2, rk_snd_first(MK[a]));
                    rack_lane[0][2][KN[a]] = b ? 127 : 0;
                    if (!a) rack_lane[0][2][6] = 0;                            /* (no W.ENV) */
                    rack_mirror(t);
                    memset(t->v, 0, sizeof t->v); memset(ENG_MEM(0), 0, sizeof(drum_lane_t) * DV_NLANE);
                    n = ring_sn(2, 110, 4410 / CTL * 3);
                    for (i = 1; i < n; i++) { d += (double)(sn_buf[i] - sn_buf[i - 1]) * (sn_buf[i] - sn_buf[i - 1]); e += (double)sn_buf[i] * sn_buf[i]; }
                    br[a][b] = d / e;
                }
            snprintf(w, sizeof w, "MORPH: WAVE 127 brighter than 0 (%.2e > %.2e); FM BD: FM 127 brighter (%.2e > %.2e)",
                     br[0][1], br[0][0], br[1][1], br[1][0]);
            check_sn(w, br[0][1] > br[0][0] * 4 && br[1][1] > br[1][0] * 2);
            for (a = 0, ok = 1; a < 2u; a++)
                for (b = 0; b < 2u; b++) {
                    fresh_sn();
                    rk_snd_put(t, 2, rk_snd_first(MK[a]));
                    rack_lane[0][2][2] = b ? 127 : 90;
                    rack_mirror(t);
                    memset(t->v, 0, sizeof t->v); memset(ENG_MEM(0), 0, sizeof(drum_lane_t) * DV_NLANE);
                    n = ring_sn(2, 110, 44100 / CTL * 4);
                    ok &= b ? peak_sn(n - 4410, n) > 3000 : peak_sn(n - 4410, n) < 300;
                }
            check_sn("MORPH and FM BD: DECAY 127 still sounds after 4 s (a drone), DECAY 90 has ended", ok);
        }
        fresh_sn();
        {
            double r[700], best = 0, ct;
            rk_snd_put(t, 2, rk_snd_first(RM_STRNG));
            rack_lane[0][2][2] = 127; rack_lane[0][2][5] = rack_lane[0][2][6] = rack_lane[0][2][7] = 0;
            rack_mirror(t);
            memset(t->v, 0, sizeof t->v);
            ring_sn(2, 110, 800);
            for (i = 200; i < 700u; i++) {
                double s = 0, a = 1;
                for (k = 8000; k < 16000u; k++) { s += (double)sn_buf[k] * sn_buf[k + i]; a += (double)sn_buf[k + i] * sn_buf[k + i]; }
                r[i] = s / sqrt(a);
                if (r[i] > best && i < 400u) { best = r[i]; n = i; }
            }
            ct = 1200 * log2(44100.0 / (n + 0.5 * (r[n - 1] - r[n + 1]) / (r[n - 1] - 2 * r[n] + r[n + 1])) / 146.83);
            snprintf(w, sizeof w, "STRNG in tune: D3 %+.1f cents", ct);
            check_sn(w, fabs(ct) < 5);
        }
        fresh_sn();
        memset(t->v, 0, sizeof t->v); memset(ENG_MEM(0), 0, sizeof(drum_lane_t) * DV_NLANE);
        for (i = 0; i < 6u; i++) { rk_snd_put(t, i, rk_snd_first(RM_STRNG)); rack_lane[0][i][2] = 127; }
        rack_mirror(t);
        for (i = 0, ok = 1; i < 6u; i++) ring_sn(i, 110, 4);
        for (i = 0; i < 200u; i++) { ring_sn(i % 6u, 100, 8); ok &= peak_sn(0, 8 * CTL) < 200000; }
        for (i = 0, n = 0; i < NVOICE; i++) n += t->v[i].active;
        check_sn("six lanes of STRNG share four strings: the oldest gives way, none hangs", ok && n <= 4u);
    }
    {   /* locks on a newer machine's values name them */
        const param_desc_t *d;
        fresh_sn();
        for (k = RM_KICK3, ok = 1; k < RM_COUNT; k++)
            for (i = 3; i < 8u; i++) { rack_lane[0][0][0] = (uint8_t)k; d = rk_lock_desc(t, 0, NSTEP, i); ok &= d && str_len(d->label) >= 2u && str_len(d->label) <= 5u; }
        check_sn("their knobs have names", ok);
    }
    {   /* METAL as a synth (eng_metal.c): every preset, then knobs at random over the keyboard: sounds, stays bounded, ends */
        int32_t o[2 * CTL], pk;
        uint32_t b, silent = 0, hang = 0, loud = 0, j;
        fresh_sn();
        song.sel = 1;
        song.master_q12 = MASTER_FULL;
        ok = eng_allowed(ENGI_METAL);
        song.sel = 0; ok &= !eng_allowed(ENGI_METAL); song.sel = 1;
        srand(11);
        for (j = 0; j < ENG_METAL.npresets + 150u; j++) {
            uint32_t nn = j < ENG_METAL.npresets ? 45u : 24u + (uint32_t)rand() % 85u;
            set_engine_of(&trk[1], ENGI_METAL);
            apply_preset_to(&trk[1], j % ENG_METAL.npresets);
            ok &= trk[1].p[P_CHRD] == METAL_PRESET_X[j % ENG_METAL.npresets].chrd - 1;
            if (j >= ENG_METAL.npresets) {
                for (i = 0; i < 8u; i++) trk[1].p[P_E0 + i] = (int16_t)(rand() & 1 ? rand() & 127 : rand() & 1 ? 127 : 0);
                trk[1].p[VF_TYPE] = VF_OFF;
                trk[1].p[P_ATK] = 0; trk[1].p[P_SUS] = 100;
            }
            trk[1].p[P_REL] = 10; trk[1].p[VF_REL] = 10; trk[1].p[P_DLY] = trk[1].p[P_REV] = trk[1].p[P_CHOR] = trk[1].p[P_DIST] = 0;
            for (b = 0; b < 4u; b++) { events_block(CTL); mix_block(o, CTL); }
            input_on(&trk[1], nn, 110);
            for (b = 0, pk = 0; b < 400u; b++) {
                if (b == 200u) input_off(&trk[1], nn);
                events_block(CTL); memset(o, 0, sizeof o); mix_block(o, CTL);
                for (i = 0; i < 2u * CTL; i++) pk = abs(o[i]) > pk ? abs(o[i]) : pk;
            }
            silent += pk < 300; loud += pk > 32767;
            for (b = 0; b < 4000u; b++) { events_block(CTL); mix_block(o, CTL); }
            for (i = 0; i < NVOICE; i++) hang += trk[1].v[i].active;
        }
        snprintf(w, sizeof w, "METAL on S1..S3 (not D1..D8): presets with their chords, 150 random ones: %u silent, %u over, %u hang", silent, loud, hang);
        check_sn(w, ok && !silent && !loud && !hang);
        song.sel = 0;
    }
    {   /* the machines' order, and a machine turned while the old one still rings: the next hit plays the new one */
        const param_desc_t *d = &ENG_RACK.edit[0];
        uint32_t seen = 0, m = RM_COUNT, q;
        int32_t o[2 * CTL], v = RM_KICK;
        for (i = 0, n = 0, ok = 1; i < RK_NSND; i++)
            if (rk_snd_m(i) != m) ok &= (m = rk_snd_m(i)) == RM_ORDER[n++ % RM_COUNT];
        for (i = 0; i < RM_COUNT; i++) { ok &= v == RM_ORDER[i]; seen |= 1u << v; v = param_turn(d, v, 1); }
        check_sn("MCHN steps as the browser lists: kicks, snares, clap, hats and noise, the rest; every one once",
                 ok && n == RM_COUNT && seen == (1u << RM_COUNT) - 1u && v == RM_ORDER[RM_COUNT - 1u]);
        for (q = 0, ok = 1; q < 2u; q++) {
            fresh_sn();
            song.master_q12 = MASTER_FULL;
            for (i = 0; i < NSTEP; i++) for (k = 0; k < NTRK; k++) step_clear(&trk[k].step[i]);
            for (i = 0; i < NPAGES; i++) if (str_eq(PAGES[i].title, "EDIT 1")) ui.page = (uint8_t)i;
            ui.home = 0; frame(); frames(64);
            for (i = 0; i < RM_COUNT; i++) {
                rack_lane[0][0][6] = 100; rack_lane[0][0][2] = 100; rack_mirror(t); frame();   /* (long ones) */
                if (q) trk_note_on(t, DRUM_LANE_NOTE[0], 110); else input_on(t, DRUM_LANE_NOTE[0], 110);
                for (k = 0; k < 40u; k++) { events_block(CTL); mix_block(o, CTL); }
                for (k = 0, n = 0; k < NVOICE; k++)
                    if (t->v[k].active && (t->v[k].ph[2] & 7u) == 0u) { n++; ok &= t->v[k].ph[2] >> 8 == RM_ORDER[i]; }
                ok &= n == 1u;
                if (!q) input_off(t, DRUM_LANE_NOTE[0]);
                turn(EN_K1, 1); frames(30);
            }
        }
        check_sn("  turned with MCHN while the last hit rings: the next hit is the new machine, all of them", ok);
    }
    {   /* TURBO: OCT- held, the knobs run */
        fresh_sn();
        for (i = 0; i < NPAGES; i++) if (str_eq(PAGES[i].title, "EDIT 1")) ui.page = (uint8_t)i;
        ui.home = 0; song.octave = 1; rack_lane[0][0][0] = RM_KICK2; rack_mirror(t); t->p[P_E1] = 0; frame();
        turn(EN_K2, 1); ok = t->p[P_E1] == 1;
        btn_down(B_OCTDN); frame(); ok &= song.octave == 0;
        turn(EN_K2, 1); ok &= t->p[P_E1] == 9 && song.octave == 1;
        for (i = 0; i < 16u; i++) turn(EN_K2, 1);
        ok &= t->p[P_E1] == 127;
        turn(EN_K2, -1); ok &= t->p[P_E1] == 119;
        k = (uint32_t)t->p[P_E0]; turn(EN_K1, 1); ok &= enum_rank(&ENG_RACK.edit[0], t->p[P_E0]) == enum_rank(&ENG_RACK.edit[0], (int32_t)k) + 1;
        btn_up(B_OCTDN); frame(); frame();
        ok &= song.octave == 1 && !ui.home;
        turn(EN_K2, -1); ok &= t->p[P_E1] == 118;
        check_sn("TURBO: OCT- held + KNOB 1..4: a whole range in 16 detents, lists step by step; the octave stays", ok);
        for (i = 0; i < NPAGES; i++) if (PAGES[i].graph == GR_CGEN) { ui.page = (uint8_t)i; break; }
        song.sel = 1; cg_set[1][CG_LOCK] = 0; ui.home = 0; frame(); k = (uint32_t)cg_set[1][CG_LOCK];
        btn_down(B_OCTDN); frame(); turn(EN_K3, 1); btn_up(B_OCTDN); frame(); frame();
        ok = (uint32_t)cg_set[1][CG_LOCK] == k && song.octave == 1;
        btn_down(B_OCTDN); frame(); btn_up(B_OCTDN); frame(); frame();
        ok &= (uint32_t)cg_set[1][CG_LOCK] != k;
        check_sn("  on CHORD GEN too, without its LOCK; OCT- alone locks as ever", ok);
        song.sel = 0; song.octave = 0;
    }
    {   /* the filter's page: TYPE beside CUTOFF RESO DRIVE */
        uint32_t p3 = 0, p4 = 0;
        int16_t *vp;
        for (i = 0; i < NPAGES; i++) { if (str_eq(PAGES[i].title, "EDIT 3")) p3 = i; if (str_eq(PAGES[i].title, "EDIT 4")) p4 = i; }
        fresh_sn(); song.sel = 1;
        for (k = 0, n = 0, ok = 1; k < NENGINES; k++) {
            if (!ENGINES[k] || ENGINES[k]->edit[15].names != N_VF_TYPE) continue;
            n++;
            set_engine_of(&trk[1], k); trk[1].p[VF_TYPE] = VF_OFF; trk[1].p[VF_CUT] = 100;
            ui.home = 0; ui.page = (uint8_t)p3; frame();
            ok &= str_eq(page_desc(&PAGES[p3], 0, &vp)->label, "TYPE") && str_eq(page_desc(&PAGES[p3], 1, &vp)->label, "CUTOFF") &&
                  str_eq(page_desc(&PAGES[p3], 2, &vp)->label, "RESO") && str_eq(page_desc(&PAGES[p3], 3, &vp)->label, "DRIVE") &&
                  str_eq(page_desc(&PAGES[p4], 0, &vp)->label, "ENV") && str_eq(page_desc(&PAGES[p4], 1, &vp)->label, "ATK") &&
                  str_eq(page_desc(&PAGES[p4], 2, &vp)->label, "DEC") && str_eq(page_desc(&PAGES[p4], 3, &vp)->label, "REL");
            turn(EN_K1, 1); turn(EN_K2, -1);
            ok &= trk[1].p[VF_TYPE] == 1 && trk[1].p[VF_CUT] == 99;
        }
        check_sn("STAB CMPLX METAL LOFI: EDIT 3 TYPE CUTOFF RESO DRIVE, EDIT 4 ENV ATK DEC REL; the knobs turn them", ok && n == 4u);
        set_engine_of(&trk[1], ENGI_STAB + 3u);
        check_sn("  KICK's EDIT 3 as before", str_eq(page_desc(&PAGES[p3], 0, &vp)->label, "DYN"));
        song.sel = 0;
    }
    {   /* (0.9.209) FX of a D track: DST CHO DLY REV are the lane's */
        static project_t pj;
        static int32_t x0[60][2 * CTL], x1[60][2 * CTL];
        uint32_t j, l, n, p, fxp = 0;
        int32_t o[2 * CTL];
        static const uint8_t ID[2] = {P_DIST, P_CHOR};
        for (i = 0; i < NPAGES; i++) if (PAGES[i].graph == GR_FX && PAGES[i].id[2] == P_E14) fxp = i;
/* (no noise in it: the same each time) */
#define RKFX_SET do { song.master_q12 = MASTER_FULL; rack_lane[0][4][0] = rack_lane[0][1][0] = RM_KICK2; rack_mirror(t); } while (0)
#define RKFX_HIT(buf, ln) do { trk_note_on(t, DRUM_LANE_NOTE[ln], 100); for (j = 0; j < 60u; j++) { memset(o, 0, sizeof o); mix_block(o, CTL); \
        memcpy((buf)[j], o, sizeof o); } } while (0)
        for (p = 0, ok = 1; p < 2u; p++) {                 /* lane 1's send at full: lane 4's hit as without, lane 1's not */
            static int32_t a0[4][NELEM(sn_buf)];
            uint32_t q, cho[4] = {0}, nn = 0;
            for (q = 0; q < 4u; q++) {
                fresh_sn(); memset(sn_buf, 0, sizeof sn_buf); memset(rk_dst, 0, sizeof rk_dst); memset(rk_cho, 0, sizeof rk_cho);
                rack_lane[0][4][0] = rack_lane[0][1][0] = RM_808;   /* (no noise in it: the same each time) */
                if (q & 2u) rack_lane[0][1][p ? RK_CHO : RK_DIST] = 127;
                rack_mirror(t);
                nn = ring_sn(q & 1u ? 1u : 4u, 100, 40);
                for (i = 0; i < CTL; i++) cho[q] |= (uint32_t)rk_cho[0][i];
                for (i = 0; i < nn; i++) a0[q][i] = sn_buf[i];
            }
            ok &= nn && !memcmp(a0[0], a0[2], nn * 4u) && (p ? cho[3] && !cho[2] && !cho[1] : memcmp(a0[1], a0[3], nn * 4u) != 0);
        }
        check_sn("FX: DST and CHO of one drum sound: the others stay as they are, to the bit", ok);
        fresh_sn(); ui.page = (uint8_t)fxp; ui.home = 0; ui.lane = 2; frames(48);
        turn(EN_K1, 5); turn(EN_K2, 7); frames(48);
        ok = rack_lane[0][2][RK_DIST] == 5u && rack_lane[0][2][RK_CHO] == 7u;
        ui.lane = 5; frames(48);
        ok &= !t->p[P_DIST] && !t->p[P_CHOR]; turn(EN_K1, 9); frames(48);
        for (l = 0; l < NLANE; l++) ok &= rack_lane[0][l][RK_DIST] == (l == 2u ? 5u : l == 5u ? 9u : 0u);
        ui.lane = 2; frames(48); ok &= t->p[P_DIST] == 5 && t->p[P_CHOR] == 7;
        for (i = 0; i < NPAGES; i++) if (PAGES[i].graph == GR_RKENV) ui.page = (uint8_t)i;   /* (the other window) */
        frames(48); turn(EN_K1, 3); frames(48); ok &= rk_bank == 1u && rack_lane[0][2][RK_DIST] == 5u && rack_lane[0][2][RK_CHO] == 7u && rack_lane[0][2][RK_ATK] == 3u;
        check_sn("FX: the knobs are the selected sound's, whatever page was open", ok);
        fresh_sn(); ui.lane = 3; frames(48);
        midi_cc_map(t, 12, 64); midi_cc_map(t, 93, 127); midi_cc_map(t, 94, 100); midi_cc_map(t, 91, 50); frames(48);
        ok = rack_lane[0][3][RK_DIST] == 64u && rack_lane[0][3][RK_CHO] == 127u && rack_lane[0][3][RK_DLY] == 100u && rack_lane[0][3][RK_REV] == 50u;
        midi_cc_map(t, 94, 0); frames(48); ok &= !rack_lane[0][3][RK_DLY] && !t->p[P_DLY] && !t->p[P_REV];
        for (l = 0; l < NLANE; l++) ok &= l == 3u || !(rack_lane[0][l][RK_DIST] | rack_lane[0][l][RK_CHO] | rack_lane[0][l][RK_DLY] | rack_lane[0][l][RK_REV]);
        check_sn("FX: CC 12 93 94 91 are the selected sound's", ok);
        fresh_sn(); motion_reset(t); grid_hit(t, 0, 1, 1); ok = !llk_put(t, 1, 0, RK_DIST, 90) && !llk_put(t, 1, 0, RK_CHO, 44);
        motion.on |= 1u; rk_armed[0] = 1; rk_lock_take(0, 1); rk_armed[0] = 0;
        { uint8_t b[RK_NV]; const uint8_t *e = rk_eff(0, 1, b); ok &= e[RK_DIST] == 90u && e[RK_CHO] == 44u && !rack_lane[0][1][RK_DIST]; }
        ok &= motion_set_lock(t, 0, P_DIST, 5) == 1;
        check_sn("FX: DST and CHO lock per sound and step", ok); motion_reset(t);
        {   /* LFO / matrix into DIST: over every lane's own */
            fresh_sn(); RKFX_SET; t->p[P_M1SRC] = MS_MODW; t->p[P_M1DST] = MD_DIST; t->p[P_M1AMT] = 63; t->mw = 127;
            RKFX_HIT(x1, 4u); ok = memcmp(x0, x1, sizeof x0) != 0 && !t->p[P_DIST];
            check_sn("FX: the matrix into DST still moves the whole kit's", ok);
        }
        for (n = 0, ok = 1; n < 50u; n++) {              /* stored: a user kit, a project */
            uint8_t was[NLANE][RK_NV];
            static up_rec_t r;
            uint8_t b[RK_PACK];
            fresh_sn();
            for (l = 0; l < NLANE; l++) for (i = 0; i < RK_NV; i++) if (i != RK_LEVEL && i != RK_FTYPE) rack_lane[0][l][i] = (uint8_t)(i ? rand() & 127 : rand() % RM_COUNT);
            for (l = 0; l < NLANE; l++) rack_lane[0][l][RK_FTYPE] = (uint8_t)(rand() % VF_NTYPE), rack_lane[0][l][RK_LEN] = (uint8_t)(1 + rand() % 60);
            rack_mirror(t); memcpy(was, rack_lane[0], sizeof was);
            rk_lanes_pack(0, b); memset(&r, 0, sizeof r); r.engine = ENGI_RACK; up_lanes_put(&r, b); memset(b, 0, sizeof b);
            memset(rack_lane[0], 0, sizeof rack_lane[0]); ok &= up_lanes(&r, b) == 2; rk_lanes_unpack(0, b);
            for (l = 0; l < NLANE; l++) ok &= !memcmp(was[l], rack_lane[0][l], RK_LEN);
            r.rsv0[0] = 1; for (l = 0; l < NLANE; l++) was[l][RK_DIST] &= 3u, was[l][RK_CHO] &= 3u;   /* (an old one has no such bits) */
            ok &= up_lanes(&r, b) == 1; rk_lanes_unpack(0, b);
            for (l = 0; l < NLANE; l++) ok &= !memcmp(was[l], rack_lane[0][l], RK_LEN);
        }
        check_sn("FX: in a user kit, exactly; one of the older format reads as before", ok);
        {
            uint8_t was[NLANE][RK_NV];
            uint8_t *q = proj_wire.raw, *e;
            uint32_t sz, len, k2, m;
            fresh_sn();
            for (l = 0; l < NLANE; l++) { rack_lane[0][l][RK_DIST] = (uint8_t)(l * 9u); rack_lane[0][l][RK_CHO] = (uint8_t)(100u - l); rack_lane[0][l][RK_DLY] = (uint8_t)(l * 3u);
                                          rack_lane[0][l][RK_LEN] = (uint8_t)(l + 3u); rack_lane[0][l][RK_MISS] = (uint8_t)(l + 40u); }
            rack_mirror(t); memcpy(was, rack_lane[0], sizeof was);
            project_capture(&proj_scratch); n = proj_pack(q, sizeof proj_wire, &proj_scratch);
            ok = n && proj_import(&pj, q, (int)n) && !memcmp(pj.rack[0], was, sizeof was);
            /* the same as 0.9.208 wrote it: 32 values a lane (no CHO), DST 33 CHO 44 of the whole kit, a DLY of the track */
            for (e = q + 16; e[0] != PB_RACK; e += 4u + pr_u16(e + 2)) ;
            len = pr_u16(e + 2); sz = (uint32_t)(q + n - (e + 4 + len));
            { uint8_t *d = e + 6, *src = e + 6; for (k2 = 0; k2 < NTRK; k2++) { *d++ = *src++; for (l = 0; l < NLANE; l++) for (m = 0; m < RK_NV; m++, src++) if (m != RK_CHO) *d++ = m == RK_DIST ? 0u : *src; }
              memmove(d, src, sz); e[5] = 32; m = (uint32_t)(src - d); len -= m; e[2] = (uint8_t)len; e[3] = (uint8_t)(len >> 8); n -= m; q[8] = (uint8_t)n; q[9] = (uint8_t)(n >> 8); }
            for (e = q + 16; e[0] != PB_TRACK; e += 4u + pr_u16(e + 2)) ;
            for (k2 = 0; k2 < (pr_u16(e + 2) - 2u) / 3u; k2++) { uint8_t *r = e + 6 + 3u * k2; uint32_t id = param_of_id(r[0]); if (id == P_DIST) r[1] = 33; if (id == P_CHOR) r[1] = 44; if (id == P_DLY) r[1] = 10; }
            ok &= proj_import(&pj, q, (int)n);
            for (l = 0; l < NLANE; l++) ok &= pj.rack[0][l][RK_DIST] == 33u && pj.rack[0][l][RK_CHO] == 44u && pj.rack[0][l][RK_DLY] == (l * 3u > 10u ? l * 3u : 10u) &&
                                              pj.rack[0][l][RK_LEN] == l + 3u && pj.rack[0][l][RK_MISS] == l + 40u && pj.rack[0][l][RK_ADEC] == 127u;
            ok &= !pj.t[0].p[P_DLY];
            check_sn("FX: in a project, exactly; one of 0.9.208: the whole kit's DST CHO on every sound, its LENGTHs kept", ok);
        }
    }
    {   /* ACID (eng_acid.c): every preset, then knobs at random over the keyboard and velocities: sounds, stays bounded, ends */
        int32_t o[2 * CTL], pk;
        uint32_t b, silent = 0, hang = 0, loud = 0, one = 1, j;
        fresh_sn();
        song.sel = 1;
        song.master_q12 = MASTER_FULL;
        ok = eng_allowed(ENGI_ACID);
        srand(12);
        for (j = 0; j < ENG_ACID.npresets + 300u; j++) {
            uint32_t nn = j < ENG_ACID.npresets ? 33u : 16u + (uint32_t)rand() % 60u, act = 0;
            set_engine_of(&trk[1], ENGI_ACID);
            apply_preset_to(&trk[1], j % ENG_ACID.npresets);
            ok &= trk[1].p[P_VOICE] == V_LEGATO;
            if (j >= ENG_ACID.npresets) {
                for (i = 0; i < 8u; i++) trk[1].p[P_E0 + i] = (int16_t)(rand() & 1 ? rand() & 127 : rand() & 1 ? 127 : 0);
                trk[1].p[P_E0] &= 1;
                if (trk[1].p[P_E1] < 20) trk[1].p[P_E1] = 20;   /* (a high note under a closed filter: silent as it should) */
                trk[1].p[P_VOICE] = (int16_t)(rand() & 3);   /* (POLY and UNISON too: one voice) */
            }
            trk[1].p[P_DLY] = trk[1].p[P_REV] = trk[1].p[P_CHOR] = trk[1].p[P_DIST] = 0;
            for (b = 0; b < 4u; b++) mix_block(o, CTL);
            input_on(&trk[1], nn, 127);
            input_on(&trk[1], nn + 3u, 90);
            for (b = 0, pk = 0; b < 400u; b++) {
                if (b == 200u) input_off(&trk[1], nn), input_off(&trk[1], nn + 3u);
                memset(o, 0, sizeof o); mix_block(o, CTL);
                for (i = 0; i < 2u * CTL; i++) pk = abs(o[i]) > pk ? abs(o[i]) : pk;
                for (i = 0, act = 0; i < NVOICE; i++) act += trk[1].v[i].active;
                one &= act < 2u;
            }
            silent += pk < 300; loud += pk > 32767;
            for (b = 0; b < 4000u; b++) mix_block(o, CTL);
            for (i = 0; i < NVOICE; i++) hang += trk[1].v[i].active;
        }
        snprintf(w, sizeof w, "ACID: presets, 300 random ones, chords and any VOICE: one voice, %u silent, %u over, %u hang", silent, loud, hang);
        check_sn(w, ok && one && !silent && !loud && !hang);
    }
    {   /* PH-20 (eng_ph20.c): every preset, then all 16 knobs at random over the keyboard and velocities: sounds, stays
         * bounded, one voice, ends; PEAK 127 on both (the filters oscillating): still bounded */
        int32_t o[2 * CTL], pk;
        uint32_t b, silent = 0, hang = 0, loud = 0, one = 1, j;
        fresh_sn();
        song.sel = 1;
        song.master_q12 = MASTER_FULL;
        ok = eng_allowed(ENGI_PH20);
        srand(20);
        for (j = 0; j < ENG_PH20.npresets + 300u; j++) {
            uint32_t nn = j < ENG_PH20.npresets ? 33u : 16u + (uint32_t)rand() % 60u, act = 0;
            set_engine_of(&trk[1], ENGI_PH20);
            apply_preset_to(&trk[1], j % ENG_PH20.npresets);
            ok &= trk[1].p[P_VOICE] == V_LEGATO;
            if (j >= ENG_PH20.npresets) {
                for (i = 0; i < 16u; i++) {
                    const param_desc_t *d = &ENG_PH20.edit[i];
                    trk[1].p[P_E0 + i] = (int16_t)(d->min + rand() % (d->max - d->min + 1));
                }
                if (j % 7u == 0) trk[1].p[P_E13] = trk[1].p[P_E15] = 127;
                if (trk[1].p[P_E8] + trk[1].p[P_E9] + trk[1].p[P_E10] < 40) trk[1].p[P_E8] = 100;   /* (all levels down: silent) */
                if (trk[1].p[P_E14] < 30) trk[1].p[P_E14] = 30;    /* (a high note under a closed filter: silent as it should) */
                if (trk[1].p[P_E12] > trk[1].p[P_E14] - 20) trk[1].p[P_E12] = (int16_t)(trk[1].p[P_E14] - 20);   /* (HP over LP: no band left) */
                trk[1].p[P_VOICE] = (int16_t)(rand() & 3);
            }
            trk[1].p[P_DLY] = trk[1].p[P_REV] = trk[1].p[P_CHOR] = trk[1].p[P_DIST] = 0;
            for (b = 0; b < 4u; b++) mix_block(o, CTL);
            input_on(&trk[1], nn, 127);
            input_on(&trk[1], nn + 3u, 90);
            for (b = 0, pk = 0; b < 400u; b++) {
                if (b == 200u) input_off(&trk[1], nn), input_off(&trk[1], nn + 3u);
                memset(o, 0, sizeof o); mix_block(o, CTL);
                for (i = 0; i < 2u * CTL; i++) pk = abs(o[i]) > pk ? abs(o[i]) : pk;
                for (i = 0, act = 0; i < NVOICE; i++) act += trk[1].v[i].active;
                one &= act < 2u;
            }
            silent += pk < 300; loud += pk > 32767;
            for (b = 0; b < 4000u; b++) mix_block(o, CTL);
            for (i = 0; i < NVOICE; i++) hang += trk[1].v[i].active;
        }
        snprintf(w, sizeof w, "PH-20: presets, 300 random ones, chords and any VOICE: one voice, %u silent, %u over, %u hang", silent, loud, hang);
        check_sn(w, ok && one && !silent && !loud && !hang);
    }
    {   /* PH-3 (eng_ph3.c): every preset, then its 12 knobs at random, chords of three, any VOICE: sounds, stays bounded,
         * three voices at most in POLY / POLY RING, one in the stacks, ends */
        int32_t o[2 * CTL], pk;
        uint32_t b, silent = 0, hang = 0, loud = 0, cap = 1, j;
        fresh_sn();
        song.sel = 1;
        song.master_q12 = MASTER_FULL;
        ok = eng_allowed(ENGI_PH3);
        srand(3);
        for (j = 0; j < ENG_PH3.npresets + 300u; j++) {
            uint32_t nn = j < ENG_PH3.npresets ? 48u : 24u + (uint32_t)rand() % 60u, act = 0, mx;
            set_engine_of(&trk[1], ENGI_PH3);
            apply_preset_to(&trk[1], j % ENG_PH3.npresets);
            if (j >= ENG_PH3.npresets) {
                for (i = 0; i < 12u; i++) {
                    const param_desc_t *d = &ENG_PH3.edit[i];
                    trk[1].p[P_E0 + i] = (int16_t)(d->min + rand() % (d->max - d->min + 1));
                }
                if (trk[1].p[P_E8] < 30) trk[1].p[P_E8] = 30;   /* (a closed filter over a high note: silent as it should) */
                trk[1].p[P_VOICE] = (int16_t)(rand() & 3);
            }
            mx = ph3_stacked(trk[1].p) ? 1u : 3u;
            trk[1].p[P_DLY] = trk[1].p[P_REV] = trk[1].p[P_CHOR] = trk[1].p[P_DIST] = 0;
            for (b = 0; b < 4u; b++) mix_block(o, CTL);
            input_on(&trk[1], nn, 127);
            input_on(&trk[1], nn + 4u, 100);
            input_on(&trk[1], nn + 7u, 90);
            input_on(&trk[1], nn + 11u, 90);
            for (b = 0, pk = 0; b < 400u; b++) {
                if (b == 200u) input_off(&trk[1], nn), input_off(&trk[1], nn + 4u), input_off(&trk[1], nn + 7u), input_off(&trk[1], nn + 11u);
                memset(o, 0, sizeof o); mix_block(o, CTL);
                for (i = 0; i < 2u * CTL; i++) pk = abs(o[i]) > pk ? abs(o[i]) : pk;
                for (i = 0, act = 0; i < NVOICE; i++) act += trk[1].v[i].active && trk[1].v[i].stage != 4u;
                cap &= act <= mx;
            }
            silent += pk < 300; loud += pk > 32767;
            for (b = 0; b < 4000u; b++) mix_block(o, CTL);
            for (i = 0; i < NVOICE; i++) hang += trk[1].v[i].active;
        }
        snprintf(w, sizeof w, "PH-3: presets, 300 random ones, chords of four, any VOICE: voices capped, %u silent, %u over, %u hang", silent, loud, hang);
        check_sn(w, ok && cap && !silent && !loud && !hang);
    }
    {   /* LFO 2 / 3 MODE ENV (voice.c lfo_env): a note starts it, it rises to full in ATK, falls to SUS, holds while the key
         * is held, falls to 0 after; a second note starts it again from where it is; back in LOOP an LFO again */
        int32_t o[2 * CTL], top = 0, held, rel, again;
        uint32_t b;
        track_t *t = &trk[1];
        fresh_sn();
        song.sel = 1;
        set_engine_of(t, ENGI_PH3);
        apply_preset_to(t, 0);
        for (b = 0; b < 8u; b++) mix_block(o, CTL);
        t->p[P_L3MODE] = 2, t->p[P_L3FADE] = 30, t->p[P_L3RATE] = 50, t->p[P_L3PHASE] = 64;
        t->p[P_L3DEST] = 2, t->p[P_L3DEPTH] = 40;
        input_on(t, 48, 100);
        for (b = 0; b < 300u; b++) {
            mix_block(o, CTL);
            top = (int32_t)t->lx[1].ph > top ? (int32_t)t->lx[1].ph : top;
        }
        held = (int32_t)t->lx[1].ph;                    /* SUS 64: 64 x 258 */
        input_off(t, 48);
        for (b = 0; b < 3000u; b++) mix_block(o, CTL);
        rel = (int32_t)t->lx[1].ph;
        input_on(t, 50, 100);
        for (b = 0; b < 3u; b++) mix_block(o, CTL);
        again = (int32_t)t->lx[1].ph;
        input_off(t, 50);
        t->p[P_L3MODE] = 0;
        for (b = 0; b < 4u; b++) mix_block(o, CTL);
        snprintf(w, sizeof w, "LFO 3 ENV: top %d, held %d (SUS 16512), after %d, again %d, LOOP: %d", top, held, rel, again, t->lx[1].rsv);
        check_sn(w, top == 32767 && held > 16000 && held < 17100 && rel == 0 && again > 0 && again < 32767 && t->lx[1].rsv == 0);
    }
    {   /* LINE (ui_tools.c): in the scale, step 1 plays, slides only into notes, the knobs, the next line, OCT- and the undo */
        static step_t was[NSTEP], a[NSTEP];
        track_t *t = &trk[1];
        uint32_t j, n, notes = 0, acc = 0, sl = 0, same = 0, sc, steps = 0;
        int in = 1, first = 1, slok = 1, range = 1;
        fresh_sn();
        song.sel = 1;
        set_engine_of(t, ENGI_ACID);
        for (i = 0; i < 16u; i++) { t->step[i].time = ST_NOTE; t->step[i].n = 1; t->step[i].note[0] = (uint8_t)(50 + i); }
        memcpy(was, t->step, sizeof was);
        for (j = 0; j < 600u; j++) {
            uint32_t len = j % 3u ? 16u : 1u + (uint32_t)rand() % 64u;
            sc = j % 5u;
            t->p[P_SCALE] = (int16_t)sc; t->p[P_ROOT] = (int16_t)(j % 12u); t->p[P_SLEN] = (int16_t)len;
            memcpy(a, t->step, sizeof a);
            ln_open(t);
            same += len == 16u && !memcmp(a, t->step, sizeof a);
            first &= tl_gate(&t->step[0]);
            for (i = 0; i < len; i++) {
                const step_t *s = &t->step[i];
                if (!tl_gate(s)) { slok &= !s->flags; continue; }
                notes += len == 16u; acc += len == 16u && (s->flags & SF_ACCENT); sl += len == 16u && (s->flags & SF_SLIDE);
                in &= tl_in_scale(t, s->note[0]) != 0; range &= s->note[0] >= 24 && s->note[0] <= 63;
                slok &= !(s->flags & SF_SLIDE) || tl_gate(&t->step[(i + 1u) % len]);
            }
            steps += len == 16u ? 16u : 0u;
        }
        snprintf(w, sizeof w, "LINE: 600 lines in their scale, step 1 plays, slides into notes; %u %% play, %u %% accents, %u %% slides",
                 notes * 100u / steps, acc * 100u / notes, sl * 100u / notes);
        check_sn(w, in && first && slok && range && same < 3u && notes * 100u / steps > 45u && notes * 100u / steps < 85u);
        t->p[P_SLEN] = 16;
        ln_open(t);
        for (n = 1, j = 0, ok = 1; j < 30u; j++) {       /* DENS up: the same line with more of it */
            memcpy(a, t->step, sizeof a);
            eu_knob(t, 0, 4);
            for (i = 0; i < 16u; i++) ok &= !tl_gate(&a[i]) || (tl_gate(&t->step[i]) && t->step[i].note[0] == a[i].note[0]);
        }
        for (i = 0, n = 0; i < 16u; i++) n += tl_gate(&t->step[i]);
        eu_knob(t, 0, -127); eu_knob(t, 1, -127); eu_knob(t, 2, -127); eu_knob(t, 3, -127);
        for (i = 0, j = 0; i < 16u; i++) j += tl_gate(&t->step[i]) + (t->step[i].flags != 0);
        check_sn("LINE: DENS adds steps and moves none (100 %: all 16); all at 0: step 1 alone, plain", ok && n == 16u && j == 1u);
        eu_close(t, 0);
        check_sn("LINE: OCT- puts the steps back as they were", !memcmp(was, t->step, 16u * sizeof was[0]) && !eu.on);
        ln_.set = 0;
        song.sel = 0;
    }
    printf(bad_sn ? "sound browser tests FAILED\n" : "sound browser tests passed\n");
    return bad_sn != 0;
}
