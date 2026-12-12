/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Phreak-o-Mat */
/* Phreak's MIDI CC map (firmware/src/midi_control.c MIDI_CC_MORE, midi_cc_out; MIDI_CC.md), both ways:
 *   in     CC16..31 EDIT 1..16 of the track's engine; CC81 the delay's FDBK (any channel); CHORD GEN CC106 GEN, CC115
 *          ROLL (a new sequence, locked); a learned CC still first
 *   out    a knob turned: its CC on the track's channel (EDIT 1 -> CC16), a global's (DLY FDBK -> CC81), a CHORD GEN
 *          setting's (DENS -> CC108); the same value again: not sent twice; a CC that came in: not sent back
 * Run by tests/run_tests.sh. */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static int bad_m;
static void ck(const char *what, int ok)
{
    printf("midicc: %-92s %s\n", what, ok ? "ok" : "FAIL");
    bad_m += !ok;
}
static void cc_in(uint32_t ch, uint32_t cc, uint32_t v)
{
    midi_in_event(0x0Bu | (0xB0u | ch) << 8 | cc << 16 | v << 24);
    events_block(CTL);
}
static uint32_t out_n(void) { return mo_w - mo_r; }
static uint32_t out_last(void) { return mo_w != mo_r ? midi_out_q[(mo_w - 1u) % MQ] : 0u; }
static uint32_t pkt(uint32_t ch, uint32_t cc, uint32_t v) { return 0x0Bu | (0xB0u | ch) << 8 | cc << 16 | v << 24; }

int main(void)
{
    uint32_t n0, k;
    uint8_t before[CG_LOOP][3];

    ui_power_on();
    song.sel = 0;
    usb.config = 1;                                     /* (a host connected: MIDI out queues) */
    /* in */
    cc_in(0, 16, 127);
    ck("CC16 on channel 1: EDIT 1 of track 1's engine to its top", trk[0].p[P_E0] == param_desc_of(eng_idx(trk[0].eng_req), P_E0)->max);
    cc_in(0, 17, 0);
    ck("CC17: EDIT 2 to its bottom", trk[0].p[P_E1] == param_desc_of(eng_idx(trk[0].eng_req), P_E1)->min);
    cc_in(1, 16, 0);
    ck("CC16 on channel 2: track 2's EDIT 1 (the channel's track)", trk[1].p[P_E0] == param_desc_of(eng_idx(trk[1].eng_req), P_E0)->min);
    cc_in(2, 81, 127);
    ck("CC81 (any channel): the delay's FDBK to its top", song.g[G_DFDBK] == GP[G_DFDBK].max);
    cc_in(0, 9, 127), cc_in(0, 15, 127), cc_in(0, 3, 0);
    ck("CC9 / CC15 / CC3: the reverb's PRE to its top, FREEZE ON, LEVEL 0",
       song.g[G_RPRE] == 127 && song.g[G_RFRZ] == 1 && song.g[G_RLVL] == 0);
    cc_in(0, 15, 0), cc_in(0, 3, 64), cc_in(0, 9, 0);
    cc_in(0, 106, 127);
    ck("CC106: CHORD GEN on (track 1)", cg_set[0][CG_ON] == 1);
    cg_set[0][CG_LOCK] = 0;
    memcpy(before, cgs[0].mem, sizeof before);
    cc_in(0, 115, 127);
    ck("CC115 (ROLL, 64 and up): a new sequence, locked", cg_set[0][CG_LOCK] == 1 && memcmp(before, cgs[0].mem, sizeof before));
    cc_in(0, 76, 64);
    ck("CC76: LFO 1 RATE", trk[0].p[P_LRATE] == TP[P_LRATE].min + (64 * (TP[P_LRATE].max - TP[P_LRATE].min) + 63) / 127);
    n0 = out_n();
    ck("CCs that came in are not sent back", out_n() == n0);

    /* out */
    go_title("EDIT 1"); frames(20);
    n0 = out_n();
    turn(EN_K1, -3); frame();
    k = mcc_scale_out(param_desc_of(eng_idx(trk[0].eng_req), P_E0), trk[0].p[P_E0]);
    ck("EDIT 1 KNOB 1 turned: CC16 on channel 1, its value", out_n() > n0 && out_last() == pkt(trk_midi_ch(0), 16, k));
    go_title("DLY"); frames(20);
    turn(EN_K2, -5); frame();
    ck("DLY FDBK turned: CC81 (on the selected track's channel)",
       out_last() == pkt(trk_midi_ch(0), 81, mcc_scale_out(&GP[G_DFDBK], song.g[G_DFDBK])));
    go_title("CHORD GEN"); frames(20);
    turn(EN_K3, 2); frame();
    ck("CHORD GEN DENS turned: CC108", out_last() == pkt(trk_midi_ch(0), 108, mcc_scale_out(&CGP[CG_DENS], cg_set[0][CG_DENS])));
    n0 = out_n();
    midi_cc_out(MCK_CG, CG_DENS, 0, cg_set[0][CG_DENS]);
    ck("the same value again: not sent twice", out_n() == n0);
    song.sel = 1;
    go_title("EDIT 1"); frames(20);
    turn(EN_K1, 4); frame();
    ck("track 2's EDIT 1: on track 2's channel", (out_last() & 0xFFFF00u) == ((uint32_t)(0xB0u | trk_midi_ch(1)) << 8 | 16u << 16));

    /* MUTE (CC13, the track's channel): in, and out however it changed */
    cc_in(trk_midi_ch(1), 13, 127); frame();
    ck("CC13 127 on track 2's channel: track 2 muted", trk[1].p[P_MUTE] == 1 && !trk[0].p[P_MUTE]);
    n0 = out_n(); frame();
    ck("  the CC that muted it: not sent back", out_n() == n0);
    trk[2].p[P_MUTE] = 1; frame();
    ck("track 3 muted another way (the mixer, a scene): CC13 127 on track 3's channel",
       out_n() == n0 + 1u && out_last() == pkt(trk_midi_ch(2), 13, 127));
    trk[2].p[P_MUTE] = 0; frame();
    ck("  unmuted: CC13 0", out_last() == pkt(trk_midi_ch(2), 13, 0));
    cc_in(trk_midi_ch(1), 13, 0); frame();
    ck("CC13 0: track 2 unmuted", !trk[1].p[P_MUTE]);

    printf(bad_m ? "midicc tests FAILED\n" : "midicc tests passed\n");
    return bad_m != 0;
}
