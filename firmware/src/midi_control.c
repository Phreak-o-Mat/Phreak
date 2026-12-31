/* SPDX-License-Identifier: GPL-3.0-only
 * Adapted from MIDI control contribution by ChanceTheMaker (2026).
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Shared USB/TRS channel controls. Included by seq.c after its input helpers.
 * USB and TRS intentionally share channel state, matching the existing routing.
 * A synth part has one live bend/wheel state; channels assigned to the same part
 * share it (last controller wins). Drum hits ignore bend and sustain. CC1 keeps the existing matrix routing. */
typedef struct {
    int16_t bend;                           /* signed 14-bit value, zero = centre */
    uint8_t wheel, pedal, targets;
    uint8_t owned[NTRK];                    /* held/pedal notes per track, at most 128 per channel */
    uint8_t ready, semis, cents;
    uint8_t rpn_msb, rpn_lsb;
} midi_channel_t;
static midi_channel_t midi_ch[16];
/* Low bits: track + 1. High bit: key released, held by its channel's pedal. */
static uint8_t midi_sel_on[16][128];
#define midi_notes midi_sel_on
static uint16_t midi_owners[NTRK];           /* avoids rescanning all 2048 entries for CC123 */
#define MIDI_PEDAL_NOTE 0x80u

static midi_channel_t *midi_channel(uint32_t ch)
{
    midi_channel_t *c = &midi_ch[ch];
    if (!c->ready) {
        c->semis = 2;
        c->rpn_msb = c->rpn_lsb = 127;
        c->ready = 1;
    }
    return c;
}

static uint32_t midi_targets(uint32_t ch)
{
    return midi_channel(ch)->targets | (1u << trk_index(midi_track(ch)));
}

static void midi_expression(track_t *t, const midi_channel_t *c)
{
    int32_t range = ((int32_t)c->semis * 100 + c->cents) * 256 / 100;
    if (drum_track(t))
        return;
    midi_bend_target[trk_index(t)] = (int32_t)c->bend * range / (c->bend < 0 ? 8192 : 8191);
}

static void midi_expression_channel(uint32_t ch)
{
    uint32_t i, mask = midi_targets(ch);
    for (i = 0; i < NPART; i++)
        if (mask & (1u << i))
            midi_expression(&trk[i], midi_channel(ch));
}

/* a MIDI note of track t sounds note: one played as itself, or a tone of one played as a chord (chord.c) */
static int midi_note_held(const track_t *t, uint32_t note)
{
    uint32_t ch, id = trk_index(t) + 1u;
    for (ch = 0; ch < 16u; ch++)
        if ((midi_notes[ch][note] & 0x7Fu) == id && !mchord_of(ch, note, id))
            return 1;
    return mchord_held(id, note);
}

/* a key held on track t sounds note (the key's own note, or a tone of its chord) */
static int midi_local_held(const track_t *t, uint32_t note)
{
    uint32_t k, i;
    for (k = 0; k < 27u; k++)
        if (kb_chn[k] && kb_trk[k] == trk_index(t))
            for (i = 0; i < kb_chn[k]; i++)
                if (kb_chord[k][i] == note)
                    return 1;
    return 0;
}

static void midi_release(uint32_t ch, uint32_t note)
{
    uint32_t id = midi_notes[ch][note] & 0x7Fu;
    midi_notes[ch][note] = 0;
    if (id) {
        midi_owners[id - 1u]--;
        if (!--midi_ch[ch].owned[id - 1u])
            midi_ch[ch].targets &= (uint8_t)~(1u << (id - 1u));
    }
    if (id) {
        mchord_t *m = mchord_of(ch, note, id);
        uint8_t nn[CHORD_MAX];
        uint32_t n = 1, i;
        nn[0] = (uint8_t)note;
        if (m) {                                  /* a chord: exactly the notes it started */
            n = m->n;
            for (i = 0; i < n; i++)
                nn[i] = m->note[i];
            m->id = 0;
        }
        for (i = 0; i < n; i++)
            if (!midi_local_held(&trk[id - 1u], nn[i]))
                input_off(&trk[id - 1u], nn[i]);  /* input_off also checks other MIDI owners */
    }
}

/* a MIDI note-on (ch, note) of track t: its chord (chord.c) or the note alone. A note another key or MIDI
 * note holds already sounds: not started again */
static void midi_play(track_t *t, uint32_t ch, uint32_t note, uint32_t vel)
{
    uint8_t nn[CHORD_MAX];
    uint32_t n = chord_build(t, note, nn), i, f = 0;
    if (n > 1u || nn[0] != note)
        for (f = 0; f < MCHORD_N && mchord[f].id; f++)
            ;
    if (f == MCHORD_N) {                          /* no room to keep a chord: the note alone */
        n = 1;
        nn[0] = (uint8_t)note;
    }
    for (i = 0; i < n; i++)
        if (!midi_note_held(t, nn[i]) && !midi_local_held(t, nn[i]))
            input_on(t, nn[i], vel);
    if (n > 1u || nn[0] != note) {
        mchord_t *m = &mchord[f];
        m->ch = (uint8_t)ch;
        m->src = (uint8_t)note;
        m->n = (uint8_t)n;
        for (i = 0; i < n; i++)
            m->note[i] = nn[i];
        m->id = (uint8_t)(trk_index(t) + 1u);
    }
}

static void midi_note_event(uint32_t ch, uint32_t note, uint32_t vel)
{
    midi_channel_t *c = midi_channel(ch);
    uint32_t id = midi_notes[ch][note] & 0x7Fu;
    if (vel) {
        track_t *t = midi_track(ch);
        /* Repeated notes replace the previous press, including a pedal-held one. */
        if (id)
            midi_release(ch, note);
        midi_expression(t, c);
        if (t != TSEL)
            midi_hint = (uint8_t)(trk_index(t) + 1u);
        midi_seen |= (uint8_t)(1u << trk_index(t));   /* (1.5.5: only noted; the UI does the rest) */
        c->targets |= (uint8_t)(1u << trk_index(t));
        midi_play(t, ch, note, vel);
        midi_notes[ch][note] = (uint8_t)(trk_index(t) + 1u);
        midi_owners[trk_index(t)]++;
        c->owned[trk_index(t)]++;
    } else if (id) {
        if (c->pedal && !drum_track(&trk[id - 1u]))
            midi_notes[ch][note] |= MIDI_PEDAL_NOTE;
        else
            midi_release(ch, note);
    }
}

static void midi_pedal_up(uint32_t ch)
{
    uint32_t note;
    midi_channel(ch)->pedal = 0;
    for (note = 0; note < 128u; note++)
        if (midi_notes[ch][note] & MIDI_PEDAL_NOTE)
            midi_release(ch, note);
}

/* Preset/project panic and CC120 must discard ownership so a later pedal-up
 * or note-off cannot release notes subsequently started on another patch. */
static void __attribute__((noinline)) midi_forget_track(uint32_t track)
{
    uint32_t ch, note;
    for (ch = 0; ch < 16u; ch++) {
        if (!(midi_ch[ch].targets & (1u << track)))
            continue;
        for (note = 0; note < 128u; note++)
            if ((midi_notes[ch][note] & 0x7Fu) == track + 1u)
                midi_notes[ch][note] = 0;
        midi_ch[ch].targets &= (uint8_t)~(1u << track);
        midi_ch[ch].owned[track] = 0;
    }
    midi_owners[track] = 0;
    mchord_forget(track);
    midi_bend_q8[track] = midi_bend_target[track] = 0;
}

static void midi_silence_track(uint32_t track)
{
    track_t *t = &trk[track];
    uint32_t i;
    trk_all_off(t);
    t->nheld = t->arp_phys = t->rh_n = 0;
    arp_forget(t);
    t->seq_n = t->seq_hold = t->slide_glide = 0;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active)
            voice_kill(&t->v[i]);             /* one-block fade, regardless of RELEASE */
    sl[track].rec = sl[track].loop = 0;       /* do not keep replaying captured sound */
    midi_forget_track(track);
}

static int midi_track_held(uint32_t track)
{
    uint32_t k;
    if (midi_owners[track])
        return 1;
    for (k = 0; k < 27u; k++)
        if ((fm1_in.notes & (1u << k)) && kb_trk[k] == track)
            return 1;
    return 0;
}

/* The standard CC map (#103): always on, these CCs only, on the track the channel plays (ROUT as notes). A CC
 * sets its parameter as a knob would, 0..127 over the parameter's range (64: the middle of a bipolar one), and
 * AUTOMATION records it as a knob move (motion_capture: the selected track, armed and playing). CC74 / CC71 are
 * the engine's own brightness / resonance (MIDI_CC_ENG); an engine without one ignores them. CC121 resets none
 * of them (RP-015: they are the sound's) */
#define MCC_CUT 0xFEu
#define MCC_RES 0xFFu
static const uint8_t MIDI_CC_MAP[][2] = {
    {5, P_GLIDE}, {7, P_LEVEL}, {10, P_PAN}, {71, MCC_RES}, {72, P_REL}, {73, P_ATK}, {74, MCC_CUT}, {75, P_DEC},
    {91, P_REV}, {93, P_CHOR}, {94, P_DLY},
};
/* per engine (ENGINES[] order): CC74's E index + 1 in the high nibble, CC71's in the low one, 0 = none (E0..E14) */
static const uint8_t MIDI_CC_ENG[NENGINES] = {
    0x56, 0x00, 0x30, 0x80, 0x00, 0x00, 0x00, 0x00,   /* ANALOG CUT RES, -, PHASE DCW, LOFI TONE, 4..7 removed */
    0x00, 0x00, 0x30, 0x34, 0x30,                     /* 8, 9 removed, DRUM TONE, NOISE FREQ RES, FM6 MLVL */
    0x9A, 0x3A, 0x00,                                 /* STAB CUTOFF RESO, CMPLX INDEX RESO, TDRUM - (Phreak;
                                                       * the voice filter: vfilt.c, E8 E9) */
    0x64, 0x00, 0x9A, 0x23,                           /* KICK CHAR RESO, RACK -, METAL, ACID CUTOFF RESO (Phreak) */
    0xF0,                                             /* PH-20 LP (its PEAK, E15, past the nibble: CC 16..31 has it) */
    0x9A,                                             /* PH-3 CUTOFF PEAK */
};

/* Phreak's CC map (MIDI_CC.md): the standard map above, and more on the same terms: on the track's channel EDIT 1..16
 * of its engine (CC16..31), its SUS, LFOs, DIST send, DETUNE, SPREAD, chord type and CHORD GEN; on any channel the
 * global effects. Each is sent too, as a knob moves it (midi_cc_out: the track's channel; a global one the selected
 * track's): a controller learns it by turning the knob */
enum { MCK_TRK, MCK_CG, MCK_GLB, MCK_ROLL };           /* a track parameter, a CHORD GEN setting, a global one, ROLL */
static const uint8_t MIDI_CC_MORE[][3] = {             /* {cc, kind, id} */
    {12, MCK_TRK, P_DIST}, {13, MCK_TRK, P_MUTE}, {70, MCK_TRK, P_SUS}, {76, MCK_TRK, P_LRATE}, {77, MCK_TRK, P_L1DEPTH},
    {78, MCK_TRK, P_L2RATE}, {79, MCK_TRK, P_L2DEPTH}, {102, MCK_TRK, P_L3RATE}, {103, MCK_TRK, P_L3DEPTH},
    {104, MCK_TRK, P_DETUNE}, {105, MCK_TRK, P_SPRD}, {119, MCK_TRK, P_CHRD},
    {106, MCK_CG, CG_ON}, {107, MCK_CG, CG_RATE}, {108, MCK_CG, CG_DENS}, {109, MCK_CG, CG_DJVU},
    {110, MCK_CG, CG_SPRD}, {111, MCK_CG, CG_BIAS}, {112, MCK_CG, CG_LEN}, {113, MCK_CG, CG_OCT},
    {114, MCK_CG, CG_LOCK}, {115, MCK_ROLL, 0}, {116, MCK_CG, CG_CDET}, {117, MCK_CG, CG_VLEAD}, {118, MCK_CG, CG_JIT},
    {80, MCK_GLB, G_DTIME}, {81, MCK_GLB, G_DFDBK}, {82, MCK_GLB, G_DCOLOR}, {83, MCK_GLB, G_DMIX},
    {84, MCK_GLB, G_DMODE}, {85, MCK_GLB, G_DLOCUT}, {86, MCK_GLB, G_DSAT}, {87, MCK_GLB, G_DWOW},
    {88, MCK_GLB, G_RTYPE}, {89, MCK_GLB, G_RSIZE}, {90, MCK_GLB, G_RDAMP}, {92, MCK_GLB, G_CRATE},
    {95, MCK_GLB, G_CDEPTH}, {3, MCK_GLB, G_RLVL}, {9, MCK_GLB, G_RPRE}, {14, MCK_GLB, G_RMOD}, {15, MCK_GLB, G_RFRZ},
};
#define MCC_E0 16u                                      /* EDIT 1..16: CC16..31 */
static int32_t mcc_scale_in(const param_desc_t *d, uint32_t value)
{
    int32_t v = d->min + ((int32_t)value * (d->max - d->min) + 63) / 127;
    return d->names == N_RTYPE ? RTYPE_ORDER[v - d->min] + d->min : v;   /* (Phreak) the reverbs as the knob steps them */
}
static uint32_t mcc_scale_out(const param_desc_t *d, int32_t v)
{
    if (d->names == N_RTYPE || d->names == N_RACK_M)
        v = enum_rank(d, v);
    return d->max > d->min ? (uint32_t)clamp(((v - d->min) * 127 + (d->max - d->min) / 2) / (d->max - d->min), 0, 127) : 0u;
}
/* (Phreak 2) a RACK: CC16..31 are the selected D track's first sixteen values (SOUND MORE FILTER MIX), CC40..50 the
 * next eleven (KICK's MORE 2 and MORE 3, ENV), whichever page is open */
#define MCC_RK1 40u
static int midi_cc_rack(track_t *t, uint32_t i, uint32_t value)   /* i: the lane's value; 1: it is one */
{
    uint32_t k = trk_index(t), l = rack_sel[k] % NLANE;
    const param_desc_t *d;
    int32_t v;
    if (!rack_track(t) || i >= RK_LEN)
        return 0;
    d = rk_lock_desc(t, l, NSTEP, i);
    if (!d)
        return 1;                                       /* (the machine has none there) */
    v = d->min + ((int32_t)value * (d->max - d->min) + 63) / 127;
    if (d->names == N_RACK_M)                           /* (the machines as the knob steps them, and as mcc_scale_out sends) */
        v = RM_ORDER[v];
    if (i == RK_DIST || i == RK_CHO) {                  /* (FX's two: on the track's knobs in either window) */
        if (t->p[i == RK_DIST ? P_DIST : P_CHOR] != v) {
            t->p[i == RK_DIST ? P_DIST : P_CHOR] = (int16_t)v;
            rk_lock_rec(t, i, v);
        }
        return 1;
    }
    if (i >> 4 == rk_bank) {                            /* on the knobs now: as a knob (rack_ui_sync takes it) */
        if (t->p[P_E0 + (i & 15u)] != v) {
            t->p[P_E0 + (i & 15u)] = (int16_t)v;
            rk_lock_rec(t, i, v);
        }
        return 1;
    }
    rk_lock_rec(t, i, v);
    if (i == RK_LEVEL)
        t->p[P_LN0 + l] = (int16_t)v;
    else
        rack_lane[k][l][i] = rk_stored(i, v);
    return 1;
}

/* a CC sets parameter id of track t as a knob would: 0..127 over its range */
static volatile uint8_t mcc_mute_seen;                 /* (Phreak) the tracks' MUTE as last sent or heard */
static void midi_cc_set(track_t *t, uint32_t id, uint32_t value)
{
    const param_desc_t *d = param_desc_of(eng_idx(t->eng_req), id);
    int32_t v = d->min + ((int32_t)value * (d->max - d->min) + 63) / 127;
    if (id >= P_E0 && id <= P_E15 && midi_cc_rack(t, id - P_E0, value))   /* (a learned CC too) */
        return;
    if (id >= P_DIST && id <= P_REV && midi_cc_rack(t, RK_FX_I(id), value))   /* (a D track's DST CHO DLY REV: its lane's) */
        return;
    if (d->max <= d->min || t->p[id] == v)
        return;
    t->p[id] = (int16_t)v;
    (void)motion_capture(t, id, (int16_t)v);
    if (id == P_MUTE)                                   /* (Phreak: midi_cc_mutes sends it not back) */
        mcc_mute_seen = (uint8_t)((mcc_mute_seen & ~(1u << trk_index(t))) | (uint32_t)(v != 0) << trk_index(t));
}
/* MIDI LEARN (1.5, Discussion #170): up to ML_N CCs (Phreak: 64), each set to one parameter of one track, whatever
 * channel it comes on (a channel ROUT ignores stays ignored) and whichever track that channel plays. Kept with the
 * settings (favorites.learn, favorites.c), an entry a 32-bit word: bits 0..6 the CC, 7..8 the track, 9..17 the
 * parameter's stable id (param_ids.h) + 1, 0 = an empty entry. A learned CC no longer reaches the standard map (#103)
 * on any channel: the controller is the user's now. The CCs with a meaning of their own (midi_control's cases, CC0 /
 * 32 bank select, CC11 EXPR, CC96 / 97 data increment, CC120..127) are never learned. The UI (midi_learn.c) writes
 * whole words; ml_arm / ml_heard hand a CC heard while learning to it */
static uint32_t *const ml_tab;              /* favorites.learn (midi_learn.c: a build without the UI, none) */
static volatile uint8_t *const ml_io;       /* ui.ml.io (midi_learn.c; not globals here: the ISR's data keeps its layout) */
#define ml_arm (ml_io[0])                   /* the UI waits for a CC (MIDI LEARN with a parameter picked) */
#define ml_heard (ml_io[1])                 /* .. the CC that came meanwhile, + 1 (0 none) */
/* an entry's code (stable id + 1) -> P_* id, P_COUNT: none this firmware knows. Without a search (the ISR): params.c's
 * table of the stable ids (checked by tests/project_test.c against param_of_id) */
static uint32_t ml_id(uint32_t code) { return code ? param_of_id(code - 1u) : P_COUNT; }
static int ml_free_cc(uint32_t cc)          /* (CC1 6 38 64 98..101 120..127: midi_control's own) */
{
    return cc && cc < 120u && cc != 1u && cc != 6u && cc != 11u && cc != 32u && cc != 38u && cc != 64u &&
           (cc < 96u || cc > 101u);
}
/* 1: cc is learned (set here) or taken by MIDI LEARN waiting for one */
static int __attribute__((noinline)) midi_learned(uint32_t cc, uint32_t value)
{
    uint32_t i, e, id, hit = 0;
    if (!ml_tab || !ml_free_cc(cc))
        return 0;
    if (ml_arm) {
        if (!ml_heard)
            ml_heard = (uint8_t)(cc + 1u);
        return 1;
    }
    for (i = 0; i < ML_N; i++) {
        e = ml_tab[i];
        if ((e >> 9) && (e & 127u) == cc) {
            if ((id = ml_id(e >> 9)) < P_COUNT)
                midi_cc_set(&trk[(e >> 7) & 3u], id, value);
            hit = 1;
        }
    }
    return hit;
}

static void __attribute__((noinline)) midi_cc_map(track_t *t, uint32_t cc, uint32_t value)
{
    uint32_t i, id = 0xFFFFu, e;
    if (midi_learned(cc, value))                /* (a learned CC is the user's: not the map's) */
        return;
    if (cc >= MCC_RK1 && cc < MCC_RK1 + RK_DIST - RK_B1) {
        (void)midi_cc_rack(t, cc - MCC_RK1 + RK_B1, value);
        return;
    }
    if (cc >= MCC_E0 && cc < MCC_E0 + 16u) {    /* (Phreak) EDIT 1..16 of the track's engine */
        id = P_E0 + cc - MCC_E0;
        if (param_desc_of(eng_idx(t->eng_req), id)->label)
            midi_cc_set(t, id, value);
        return;
    }
    for (i = 0; i < NELEM(MIDI_CC_MORE); i++)   /* (Phreak) the rest of the map */
        if (MIDI_CC_MORE[i][0] == cc) {
            uint32_t k = MIDI_CC_MORE[i][1], x = MIDI_CC_MORE[i][2], tk = trk_index(t) % NTRK;
            if (k == MCK_TRK)
                midi_cc_set(t, x, value);
            else if (k == MCK_CG)
                cg_set[tk][x] = (int16_t)mcc_scale_in(&CGP[x], value);
            else if (k == MCK_GLB)
                song.g[x] = (int16_t)mcc_scale_in(&GP[x], value);
            else if (value >= 64u)
                cgen_roll(tk);                  /* ROLL: a new sequence, locked */
            return;
        }
    for (i = 0; i < NELEM(MIDI_CC_MAP); i++)
        if (MIDI_CC_MAP[i][0] == cc)
            id = MIDI_CC_MAP[i][1];
    if (id >= MCC_CUT) {
        if (id == 0xFFFFu)
            return;
        e = MIDI_CC_ENG[eng_idx(t->eng_req)] >> (id == MCC_CUT ? 4 : 0) & 15u;
        if (!e)
            return;
        id = P_E0 + e - 1u;
    }
    midi_cc_set(t, id, value);
}

static void midi_control(uint32_t ch, uint32_t cc, uint32_t value)
{
    midi_channel_t *c = midi_channel(ch);
    uint32_t i, mask;
    switch (cc) {
    case 1:
        c->wheel = (uint8_t)value;
        break;
    case 120:                                      /* All Sound Off: ignores the pedal */
        mask = midi_targets(ch);
        for (i = 0; i < NTRK; i++)
            if (mask & (1u << i))
                midi_silence_track(i);
        break;
    case 123:                                      /* All Notes Off: normal releases, honours pedal */
        mask = midi_targets(ch);
        for (i = 0; i < 128u; i++)
            if (midi_notes[ch][i])
                midi_note_event(ch, i, 0);
        for (i = 0; i < NTRK; i++)
            if ((mask & (1u << i)) && !midi_track_held(i)) {
                trk_all_off(&trk[i]);
                trk[i].nheld = trk[i].arp_phys = trk[i].rh_n = 0;
                arp_forget(&trk[i]);
            }
        break;
    case 121:                                      /* Reset All Controllers, keep bend sensitivity */
        c->bend = 0;
        c->wheel = 0;
        c->rpn_msb = c->rpn_lsb = 127;
        midi_expression_channel(ch);
        midi_pedal_up(ch);
        break;
    case 64:
        if (value >= 64u)
            c->pedal = 1;
        else
            midi_pedal_up(ch);
        break;
    case 101: c->rpn_msb = (uint8_t)value; break;
    case 100: c->rpn_lsb = (uint8_t)value; break;
    case 99: case 98:                              /* NRPN selection cancels RPN data entry */
        c->rpn_msb = c->rpn_lsb = 127;
        break;
    case 6: case 38:
        if (!c->rpn_msb && !c->rpn_lsb) {           /* RPN 0: +/-0..24 semitones, 0..99 cents */
            if (cc == 6u)
                c->semis = (uint8_t)(value > 24u ? 24u : value);
            else
                c->cents = (uint8_t)(value > 99u ? 99u : value);
            midi_expression_channel(ch);
        }
        break;
    default:
        midi_cc_map(midi_track(ch), cc, value);
        break;
    }
}

/* ROUT CH1-4 listens to channels 1..4 only (1.2: CH5-8, CH9-12, CH13-16 to their four). A switch to a block from
 * SEL or another block (events_block, before the queue) lets go of what the other channels hold: their notes
 * released (also pedal-held ones), their pedal, bend, wheel and RPN selection reset, so no note can hang on a
 * channel that is no longer heard. Each part's bend then follows its own channel of the block. */
static void __attribute__((noinline)) midi_route_block(void)
{
    uint32_t ch, note;
    for (ch = 0; ch < 16u; ch++) {
        midi_channel_t *c = midi_channel(ch);
        if (midi_in_block(ch)) {
            midi_expression(midi_track(ch), c);
            continue;
        }
        for (note = 0; note < 128u; note++)
            if (midi_notes[ch][note])
                midi_release(ch, note);
        c->pedal = c->wheel = 0;
        c->bend = 0;
        c->rpn_msb = c->rpn_lsb = 127;
    }
}

/* Program Change (1.5.1, #179 by renebohne): the track the channel plays (ROUT as for notes) takes program d1. Only
 * noted here, 0x80 | d1 per track (a later one before the main loop wins): a sound load is the main loop's work
 * (undo, motion, FM6's patch), never the audio ISR's. ui.mpc (ui.c; a build without the UI: none) */
static volatile uint8_t *const mpc_io;

/* Keep the occasional controller/panic dispatch outside the hot rendering loop. Channel voice messages only
 * (realtime and clock are handled in events_block, SysEx never reaches here). With ROUT CH1-4 channels
 * 5..16 are ignored entirely (with CH5-8 .. CH13-16 every channel outside the block): notes, bend, CCs (CC1/11/64, RPN, and the CC120/121/123 panic and reset),
 * channel aftertouch, Program Change, so they stay free for other instruments. */
static void __attribute__((noinline)) midi_event(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2)
{
    if (song.g[G_ROUTE] != 1 && !midi_in_block(ch))
        return;
    if (st == 0x90u || st == 0x80u)
        midi_note_event(ch, d1, st == 0x90u ? d2 : 0);
    else if (st == 0xE0u) {
        midi_channel(ch)->bend = (int16_t)((int32_t)(d1 | (d2 << 7)) - 8192);
        midi_expression_channel(ch);
    } else if (st == 0xB0u) {
        mod_midi(midi_track(ch), st, d1, d2);
        midi_control(ch, d1, d2);
    } else if (st == 0xD0u)
        mod_midi(midi_track(ch), st, d1, d2);
    else if (st == 0xC0u && mpc_io)                /* Program Change: the main loop loads it (ui.c midi_pc_poll) */
        mpc_io[trk_index(midi_track(ch))] = (uint8_t)(0x80u | d1);
}

/* (Phreak) the CC a knob's parameter is sent as: kind MCK_TRK (id a P_*, engine e), MCK_CG, MCK_GLB; 0 none. A
 * learned one first (MIDI LEARN: the user's), then the map's (EDIT 1..16 as CC16..31, not CC74 / CC71) */
static uint32_t midi_cc_of(uint32_t kind, uint32_t id, uint32_t k)
{
    uint32_t i;
    if (kind == MCK_TRK) {
        uint32_t i2, e;
        for (i2 = 0; ml_tab && i2 < ML_N; i2++)
            if (((e = ml_tab[i2]) >> 9) && ml_id(e >> 9) == id && ((e >> 7) & 3u) == k)
                return e & 127u;
        if (id >= P_E0 && id < P_E0 + 16u)
            return MCC_E0 + id - P_E0;
        for (i = 0; i < NELEM(MIDI_CC_MAP); i++)
            if (MIDI_CC_MAP[i][1] == id)
                return MIDI_CC_MAP[i][0];
    }
    for (i = 0; i < NELEM(MIDI_CC_MORE); i++)
        if (MIDI_CC_MORE[i][1] == kind && MIDI_CC_MORE[i][2] == id)
            return MIDI_CC_MORE[i][0];
    return 0;
}
/* a knob moved a parameter: its CC out (USB, TRS) on the track's channel (a global one: the selected track's), when
 * its 7-bit value changed since it was last sent. The main loop's (the UI's): a CC that came in is not sent back */
static uint8_t midi_cc_last[NTRK + 1u][128];            /* the value last sent + 1, 0 = none yet */
static void midi_cc_out(uint32_t kind, uint32_t id, uint32_t k, int32_t v);
/* (Phreak) a track's MUTE changed anyhow (the mixer, GLO's mute keys, the editor, a scene): its CC13 out, on the
 * track's channel (ui_draw, each frame); one that came in as a CC: not sent back. The first call only notes them */
static void midi_cc_mutes(void)
{
    static uint8_t init;
    uint32_t k, m = 0;
    for (k = 0; k < NTRK; k++)
        m |= (uint32_t)(trk[k].p[P_MUTE] != 0) << k;
    if (!init) {
        init = 1;
        mcc_mute_seen = (uint8_t)m;
        return;
    }
    for (k = 0; k < NTRK; k++)
        if (((m ^ mcc_mute_seen) >> k) & 1u)
            midi_cc_out(MCK_TRK, P_MUTE, k, trk[k].p[P_MUTE]);
    mcc_mute_seen = (uint8_t)m;
}
static void midi_cc_out(uint32_t kind, uint32_t id, uint32_t k, int32_t v)
{
    const param_desc_t *d;
    uint32_t cc = midi_cc_of(kind, id, k % NTRK), ch, x, slot;
    if (kind == MCK_TRK && rk_bank && id >= P_E0 && id <= P_E15 && rack_track(&trk[k % NTRK]))   /* (Phreak 2: MORE 2 .. ENV) */
        cc = id - P_E0 < RK_WIN_N ? MCC_RK1 + id - P_E0 : 0u;
    if (!cc || cc > 119u)
        return;
    d = kind == MCK_CG ? &CGP[id] : kind == MCK_GLB ? &GP[id] : param_desc_of(eng_idx(trk[k % NTRK].eng_req), id);
    if (kind == MCK_TRK && id >= P_E0 && id <= P_E15 && rack_track(&trk[k % NTRK]))
        d = track_desc(&trk[k % NTRK], id);             /* (Phreak 2: the lane's machine's range, as midi_cc_rack) */
    x = mcc_scale_out(d, v);
    slot = kind == MCK_GLB ? NTRK : k % NTRK;
    if (midi_cc_last[slot][cc] == x + 1u)
        return;
    midi_cc_last[slot][cc] = (uint8_t)(x + 1u);
    ch = trk_midi_ch(kind == MCK_GLB ? song.sel % NTRK : k % NTRK);
    midi_out_event(0x0Bu | (0xB0u | ch) << 8 | cc << 16 | x << 24);
}
