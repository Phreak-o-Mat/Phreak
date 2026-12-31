/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Parameter descriptors, formatting and the page table. */
static const char *const N_LWAVE[] = {"SIN", "TRI", "SAW", "SQR", "S&H", "SRND", "EXP+", "EXP-"};   /* (append-only;
                                                       * Phreak: SRND S&H gliding, EXP+ rising faster, EXP- a decay) */
/* LFO 2 (1.2, #154). SYNC: OFF (RATE), or one cycle per note value of the tempo, longest first (LSYNC_DIV: its N_DIV);
 * TRIG: NOTE restarts it at PHS on a fresh phrase (as before), FREE never; POL: BI -1..+1 (as before), UNI 0..+1 */
static const char *const N_LSYNC[] = {"OFF", "4BAR", "2BAR", "1/1", "1/2", "1/4", "1/8", "8T", "1/16", "16T", "1/32",
                                     "8BAR", "16BAR", "1/4D", "1/8D", "1/16D", "4T"};   /* (Phreak: 8BAR .. appended) */
static const uint8_t LSYNC_DIV[11] = {0, 9, 8, 7, 6, 0, 1, 4, 2, 5, 3};
/* Phreak's appended SYNC values (11..): the cycle in quarter notes, num / den (voice.c lfo_sync_inc) */
static const uint8_t LSYNC_Q[6][2] = {{32, 1}, {64, 1}, {3, 2}, {3, 4}, {3, 8}, {2, 3}};
static const char *const N_LTRIG[] = {"NOTE", "FREE", "BAR"};   /* Phreak: BAR, from PHS on each bar's first beat */
/* Phreak: the LFOs' MODE, DEST (where its own DEPTH goes: mod.c lfo_dst), STEP (the cycle in STEP equal steps) */
static const char *const N_LMODE[] = {"LOOP", "ONE"};
static const char *const N_LMODE23[] = {"LOOP", "ONE", "ENV"};   /* (Phreak 2) LFO 2 / 3: ENV, an envelope (voice.c lfo_env) */
static const char *const N_LDEST[] = {"OFF", "PITCH", "CUTOFF", "RESO", "F.ENV", "F.DEC", "DRIVE", "A.DEC", "PAN",
                                      "LEVEL", "SPREAD", "DELAY", "REVERB", "KNOB1", "KNOB2", "KNOB3", "KNOB4",
                                      "RATE1", "RATE2", "RATE3"};
static const char *const N_LSTEP[] = {"OFF", "2", "3", "4", "6", "8", "12", "16", "24", "32"};

static const uint8_t LSTEP_N[10] = {0, 2, 3, 4, 6, 8, 12, 16, 24, 32};
/* Phreak: CHORD GEN, each track's chord generator (cgen.c): its settings, not track parameters (the editor protocol's
 * 127 are taken): the sequencer's, kept by the project (project.c PB_CGEN) */
enum { CG_ON, CG_RATE, CG_DENS, CG_DJVU, CG_SPRD, CG_BIAS, CG_LEN, CG_ROOT, CG_OCT, CG_LOCK, CG_VLEAD, CG_JIT,
       CG_CDET,                                  /* (SCL > CHORD 2: each POLY tone detuned, voice.c voice_start) */
       CG_N };
static const char *const N_CGRATE[] = {"1/16", "1/8", "1/4", "1/2", "1/1", "2BAR", "4BAR"};
static const uint8_t CGRATE_Q[7][2] = {{1, 4}, {1, 2}, {1, 1}, {2, 1}, {4, 1}, {8, 1}, {16, 1}};   /* quarters */
static const char *const N_CGON[] = {"OFF", "ON"};
/* each LFO's parameters: RATE WAVE PHS FADE SYNC TRIG POL MODE DEST DEPTH STEP (voice.c LK_*) */
static const uint8_t LFO_ID[3][11] = {
    {P_LRATE, P_LWAVE, P_LPHASE, P_LFADE, P_LSYNC, P_LTRIG, P_LPOL, P_L1MODE, P_L1DEST, P_L1DEPTH, P_L1STEP},
    {P_L2RATE, P_L2WAVE, P_L2PHASE, P_L2FADE, P_L2SYNC, P_L2TRIG, P_L2POL, P_L2MODE, P_L2DEST, P_L2DEPTH, P_L2STEP},
    {P_L3RATE, P_L3WAVE, P_L3PHASE, P_L3FADE, P_L3SYNC, P_L3TRIG, P_L3POL, P_L3MODE, P_L3DEST, P_L3DEPTH, P_L3STEP},
};
static const char *const N_LPOL[] = {"BI", "UNI"};
static const char *const N_AMODE[] = {"OFF", "UP", "DN", "UPDN", "RND", "ORD", "REPEAT",   /* (append-only: seq.c AM_*) */
                                       "DNUP", "UP+8", "CONV", "DIVG", "PINKY", "THUMB", "WALK", "CHORD"};
static const char *const N_DIV[] = {"1/4", "1/8", "1/16", "1/32", "8T", "16T", "1/2", "1/1", "2BAR", "4BAR"};
/* the delay's TIME (G_DTIME): N_DIV's ten (their values kept), then 1.5.1's dotted ones appended (stored values:
 * append-only). A list of its own: ARP RATE, SEQ DIV and LFO SYNC keep N_DIV's ten (fx.c delay_samples) */
static const char *const N_DTIME[] = {"1/4", "1/8", "1/16", "1/32", "8T", "16T", "1/2", "1/1", "2BAR", "4BAR",
                                      "1/8D", "1/16D", "1/4D"};
static const char *const N_SCALE[] = {"CHR", "MAJ", "MIN", "DOR", "MIX", "PEN", "MPEN", "HARM",
                                    "PHRY", "LYD", "LOC", "MEL", "BLUES", "WHOLE", "DIMHW", "DIMWH"};
static const char *const N_ONOFF[] = {"OFF", "ON"};
static const char *const N_DMODE[] = {"MONO", "PING", "WIDE", "RAND"};   /* Phreak: the delay's MODE (fx.c dly_dub) */
/* ANALOG's filter TYPE (1.5, #104; eng_analog.c): the SVF's low-pass (as always), band-pass, high-pass output */
static const char *const N_FTYPE[] = {"LP", "BP", "HP"};
/* ENV SYNC (1.5, #175; voice.c esync_coef): ATK DEC REL as note values of the tempo, shortest first. 0..127 split
 * evenly over these 25 (param_format's F_INT name list: value v is ESYNC_NAMES[v * 25 / 128]); ESYNC_UNITS: each in
 * 1/384 of a bar of 4/4 (a quarter 96), 0 = the shortest time ATK / DEC / REL 0 has. 0-terminated (param_format) */
#define ESYNC_N 25u
static const char *const ESYNC_NAMES[ESYNC_N + 1u] = {
    "0", "1/64T", "1/64", "1/32T", "1/64D", "1/32", "1/16T", "1/32D", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D",
    "1/4", "1/2T", "1/4D", "1/2", "1/1T", "1/2D", "1/1", "1/1D", "2BAR", "3BAR", "4BAR", 0};
static const uint16_t ESYNC_UNITS[ESYNC_N] = {0, 4, 6, 8, 9, 12, 16, 18, 24, 32, 36, 48, 64, 72,
                                              96, 128, 144, 192, 256, 288, 384, 576, 768, 1152, 1536};
static const param_desc_t ESYNC_DESC[3] = {   /* ATK DEC REL with ENV SYNC on: the range and defaults as ever */
    {"ATK", F_INT, 0, 127, 10, ESYNC_NAMES, 0},
    {"DEC", F_INT, 0, 127, 70, ESYNC_NAMES, 0},
    {"REL", F_INT, 0, 127, 60, ESYNC_NAMES, 0},
};
static uint32_t esync_idx(int32_t v) { return (uint32_t)(v & 127) * ESYNC_N >> 7; }   /* (param_format's split) */
/* seq.c kb_map; 1 = SNAP (stored projects: the former ON); 3 = SEQ: SNAP, and the sequencer's notes snap too as
 * they play (seq.c seq_step; the steps keep what was written). Append-only: older projects hold 0..2 */
static const char *const N_QUANT[] = {"OFF", "SNAP", "WHITE", "SEQ", "SEQ+T"};
/* chord keys (chord.c): OFF, the diatonic triad / seventh of the track's ROOT and SCALE on the key, fixed shapes */
static const char *const N_CHRD[] = {"OFF", "DIA3", "DIA7", "MAJ", "MIN", "DOM7", "MAJ7", "MIN7", "SUS4", "POW",
                                     "DIA9", "DIA11", "MIN9", "MIN11", "MAJ9", "DOM9", "6/9", "M7#11"};   /* (Phreak:
                                                       * DIA9 .. appended: 5 and 6 notes, chord.c) */
static const char *const N_VOIC[] = {"CLOSE", "OPEN", "INV1", "INV2", "+OCT"};   /* VC_CLOSE .. VC_BASS */
static const char *const N_VOICE[] = {"POLY", "MONO", "LEG", "UNI"};   /* V_POLY .. V_UNISON */
static const char *const N_GLMODE[] = {"RATE", "TIME"};
static const char *const N_PRIO[] = {"LAST", "LOW", "HIGH"};
static const char *const N_ALLOC[] = {"ROT", "REUSE"};
static const char *const N_ORDER[] = {"NOTE", "PLAY"};
static const char *const N_CLOCK[] = {"INT", "USB", "TRS"};
static const char *const N_MIDI_INPUT[] = {"USB", "TRS"};
/* MIDI IN (seq.c midi_base): 1..4 -> parts, 5..16 ignored / all -> selected / (1.2, append-only) 5..8, 9..12, 13..16 -> parts
 * / (1.5.5, #202) TRACK: each track its own channel (song.mch, MENU > MIDI > T1..T4 CHANNEL) */
static const char *const N_ROUTE[] = {"CH1-4", "SEL", "CH5-8", "CH9-12", "CH13-16", "TRACK"};
static const char *const N_NOTE[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const N_DASH[] = {"--"};
static const char *const N_RTYPE[] = {"ROOM", "PLATE", "HALL", "SHIMR", "ROOM2"};   /* (Phreak: PLATE in SPRING's place, SHIMMER, ROOM2) */   /* G_RTYPE: the reverb bus's model (fx.c) */
static const char *const N_GO[] = {"--", "GO"};
static const char *const N_SLCR[] = {"OFF", "GATE", "STUT"};             /* SL_OFF .. SL_STUT (slicer.c) */
static const char *const N_SLDIV[] = {"1/8", "1/16", "1/32", "8T", "16T", "32T"};   /* SL_DEN */
/* the INSERT's types (1.5, fx.c IT_*; append-only: stored). Its three values A B C mean what the type says (ins_desc) */
static const char *const N_ITYPE[] = {"OFF", "SOFT", "HARD", "FOLD", "FUZZ", "CRUSH", "PHASR", "FLANG", "CHOR"};
/* CRUSH: BITS 1..16 and RATE (the held sample's rate, fx.c INS_HOLD) over the range in 16 even parts (0-terminated) */
static const char *const N_IBITS[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15",
                                      "16", 0};
static const char *const N_IRATE[] = {"689", "919", "1.1k", "1.4k", "1.8k", "2.2k", "2.8k", "3.7k", "4.4k", "5.5k",
                                      "7.4k", "8.8k", "11k", "15k", "22k", "44k", 0};
/* modulation matrix (mod.c): sources, destinations (E1..E8 = P_E0..P_E7: shown with the engine's labels).
 * Append-only (stored values keep their meaning): S&H SLEW and DEPTH (#132) came after EXPR and E8; VEL and TIME
 * (1.5.6, #213: at the note) after DEPTH */
static const char *const N_MSRC[] = {"OFF", "LFO", "ENV", "VEL", "KEY", "RAND", "MODW", "AT", "EXPR", "S&H", "SLEW",
                                     "LFO2", "LFO3"};   /* (Phreak: LFO 2, LFO 3) */
static const char *const N_MDST[] = {"OFF", "PITCH", "CUT", "SHP", "AMP", "PAN", "DIST", "CHO", "DLY", "REV", "RATE",
                                     "VIB", "E1", "E2", "E3", "E4", "E5", "E6", "E7", "E8", "DEPTH", "VEL", "TIME", "SPRD",
                                     "F.CUT", "RESO", "F.ENV", "F.DEC", "F.DRV", "A.DEC", "KNOB1", "KNOB2", "KNOB3",
                                     "KNOB4", "RATE2", "RATE3"};   /* (Phreak: F.CUT .. RATE3; F.*: vfilt.c's engines) */
/* 1.8: AFTERTOUCH SENS, the keys' pressure (keytouch.c): OFF (the keys send none; the routing still takes MIDI's), 1 the
 * firmest lean for full pressure .. 10 the lightest */
static const char *const N_ATSNS[] = {"OFF", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10"};
static const char *const N_ENGNAME[] = {"ANALOG", "-", "PHASE", "LOFI", "-", "-", "-", "-", "-", "-",
                                             "DRUM", "NOISE", "FM6",
#if FELUCCA_STAB
                                             "STAB", "CMPLX", "TDRUM", "KICK", "RACK", "METAL", "ACID", "PH-20", "PH-3",
#endif
};

static const char *const N_SLOT[] = {"A", "B", "C", "D", "E", "F", "G", "H", 0};   /* G_SLOT 1..8 (F_INT: the names split its range) */
#define PD(l, f, mn, mx, df) {l, f, mn, mx, df, 0, 0}
#define PE(l, n, df) {l, F_ENUM, 0, (int16_t)(sizeof(n) / sizeof(n[0]) - 1), df, n, 0}

static const param_desc_t TP[P_COUNT] = {
    [P_LEVEL] = PD("LVL", F_DB, 0, 127, 104),
    [P_ATK] = PD("ATK", F_TIME, 0, 127, 10),
    [P_DEC] = PD("DEC", F_TIME, 0, 127, 70),
    [P_SUS] = PD("SUS", F_PCT, 0, 127, 90),
    [P_REL] = PD("REL", F_TIME, 0, 127, 60),
    [P_ED_FLT] = PD("FLT", F_BIPCT, -64, 63, 0),
    [P_ED_PIT] = PD("PIT", F_BIPCT, -64, 63, 0),
    [P_ED_SHP] = PD("SHP", F_BIPCT, -64, 63, 0),
    [P_LRATE] = PD("RATE", F_LFOHZ, 0, 127, 60),
    [P_LWAVE] = PE("WAVE", N_LWAVE, 0),
    [P_LPHASE] = PD("PHS", F_INT, 0, 127, 0),
    [P_LFADE] = PD("FADE", F_TIME, 0, 127, 0),
    [P_LD_PIT] = PD("PIT", F_BIPCT, -64, 63, 0),
    [P_LD_FLT] = PD("FLT", F_BIPCT, -64, 63, 0),
    [P_LD_SHP] = PD("SHP", F_BIPCT, -64, 63, 0),
    [P_LD_AMP] = PD("AMP", F_PCT, 0, 127, 0),
    [P_AMODE] = PE("MODE", N_AMODE, 0),
    [P_ARATE] = PE("RATE", N_DIV, 2),
    [P_AOCT] = PD("OCT", F_INT, 1, 4, 1),
    [P_AGATE] = PD("GATE", F_PCT, 1, 127, 64),
    [P_ASWING] = PD("SWG", F_PCT, 0, 100, 0),
    [P_APROB] = PD("PROB", F_PCT, 0, 127, 127),
    [P_AHOLD] = PE("HOLD", N_ONOFF, 0),
    [P_AORDER] = PE("ORD", N_ORDER, 0),
    [P_ROOT] = PD("ROOT", F_NOTE, 0, 11, 0),
    [P_SCALE] = PE("SCL", N_SCALE, 0),
    [P_QUANT] = PE("QNT", N_QUANT, 0),
    [P_TRANS] = PD("TRN", F_SEMI, -24, 24, 0),
    [P_SLEN] = PD("LEN", F_STEPS, 1, NSTEP, 16),
    [P_SDIV] = PE("DIV", N_DIV, 2),
    [P_SSWING] = PD("SWG", F_PCT, 0, 100, 0),
    [P_SGATE] = PD("GATE", F_PCT, 1, 127, 64),
    [P_DIST] = PD("DST", F_PCT, 0, 127, 0),
    [P_CHOR] = PD("CHO", F_PCT, 0, 127, 0),
    [P_DLY] = PD("DLY", F_PCT, 0, 127, 0),
    [P_REV] = PD("REV", F_PCT, 0, 127, 0),
    [P_VOICE] = PE("VCE", N_VOICE, 0),
    [P_GLIDE] = PD("GLD", F_TIME, 0, 127, 0),
    [P_GLMODE] = PE("GLMOD", N_GLMODE, 0),
    [P_PRIO] = PE("PRIO", N_PRIO, 0),
    [P_ALLOC] = PE("ALLOC", N_ALLOC, 0),
    [P_DETUNE] = PD("DTUNE", F_INT, 0, 127, 40),
    [P_PAN] = PD("PAN", F_BIPCT, -64, 63, 0),
    [P_MUTE] = PE("MUTE", N_ONOFF, 0),
    [P_SLCR] = PE("SLCR", N_SLCR, 0),
    [P_SLPAT] = PD("PAT", F_INT, 1, 16, 1),        /* SL_PAT[] */
    [P_SLRATE] = PE("RATE", N_SLDIV, 1),
    [P_SLDEPTH] = PD("DEPTH", F_PCT, 0, 127, 127),
#define MSLOT(k) [P_M##k##SRC] = PE("SRC" #k, N_MSRC, 0), [P_M##k##DST] = PE("DST" #k, N_MDST, 0), \
                 [P_M##k##AMT] = PD("AMT" #k, F_BIPCT, -64, 63, 0)
    MSLOT(1), MSLOT(2), MSLOT(3), MSLOT(4),
#undef MSLOT
    [P_CHRD] = PE("CHRD", N_CHRD, 0),
    [P_VOIC] = PE("VOIC", N_VOIC, 0),
/* the DRUM engine's lane levels (eng_drum.c, #97): 100 % = the kit as designed (the sound before 1.1) */
#define LANE(k, l) [P_LN0 + (k)] = PD(l, F_PCT, 0, 127, 127)
    LANE(0, "KICK"), LANE(1, "SNARE"), LANE(2, "CLAP"), LANE(3, "HATCL"),
    LANE(4, "HATOP"), LANE(5, "TOM"), LANE(6, "RIM"), LANE(7, "BELL"),
#undef LANE
    [P_LSYNC] = PE("SYNC", N_LSYNC, 0),
    [P_LTRIG] = PE("TRIG", N_LTRIG, 0),
    [P_LPOL] = PE("POL", N_LPOL, 0),
    [P_SQNT] = PE("QNTZ", N_ONOFF, 1),            /* ON: every step on its start, as before 1.2 */
    [P_SPRD] = PD("SPRD", F_PCT, 0, 127, 0),      /* #148: 0 = every voice on PAN, as before (fx.c mix_spread) */
    /* the INSERT (1.5, fx.c track_insert): TYPE OFF = as before. A B C as the editor protocol names them; the device
     * shows the type's own labels (ins_desc) */
    [P_ITYPE] = PE("INSRT", N_ITYPE, 0),
    [P_IA] = PD("INS A", F_PCT, 0, 127, 64),
    [P_IB] = PD("INS B", F_PCT, 0, 127, 96),
    [P_IC] = PD("INS C", F_PCT, 0, 127, 96),
    [P_IMIX] = PD("MIX", F_PCT, 0, 127, 127),
    [P_FTYPE] = PE("TYPE", N_FTYPE, 0),           /* 1.5 (#104): ANALOG's filter, LP = as before (eng_analog.c) */
    [P_ESYNC] = PE("ESYNC", N_ONOFF, 0),          /* 1.5 (#175): OFF = ATK DEC REL in ms, as before (voice.c esync) */
    /* 1.8 AFTERTOUCH: the track's aftertouch (the keys', MIDI's) to DEST by AMT, a modulation slot of its own (mod.c);
     * DEST OFF = as before */
    [P_ATSNS] = PE("AT", N_ATSNS, 0),
    [P_ATDST] = PE("ATDST", N_MDST, 0),
    /* Phreak: LFO 1's new values (OFF / LOOP: as before), LFO 2 and LFO 3 (DEST OFF: nothing; voice.c, mod.c) */
    [P_L1MODE] = PE("MODE", N_LMODE, 0),
    [P_L1DEST] = PE("DEST", N_LDEST, 0),
    [P_L1DEPTH] = PD("DEPTH", F_BIPCT, -64, 63, 0),
    [P_L1STEP] = PE("STEP", N_LSTEP, 0),
#define LFOX(n) \
    [P_L##n##RATE] = PD("RATE", F_LFOHZ, 0, 127, 60), [P_L##n##WAVE] = PE("WAVE", N_LWAVE, 0), \
    [P_L##n##PHASE] = PD("PHS", F_INT, 0, 127, 0), [P_L##n##FADE] = PD("FADE", F_TIME, 0, 127, 0), \
    [P_L##n##SYNC] = PE("SYNC", N_LSYNC, 0), [P_L##n##TRIG] = PE("TRIG", N_LTRIG, 0), \
    [P_L##n##POL] = PE("POL", N_LPOL, 0), [P_L##n##MODE] = PE("MODE", N_LMODE23, 0), \
    [P_L##n##DEST] = PE("DEST", N_LDEST, 0), [P_L##n##DEPTH] = PD("DEPTH", F_BIPCT, -64, 63, 0), \
    [P_L##n##STEP] = PE("STEP", N_LSTEP, 0)
    LFOX(2),
    LFOX(3),
#undef LFOX
    [P_ATAMT] = PD("ATAMT", F_BIPCT, -64, 63, 0),
};

/* the INSERT's A B C as its TYPE means them (TP's ranges and defaults): the drives DRIVE TONE LEVEL, CRUSH BITS RATE
 * LPF, the swept ones RATE DEPTH FDBK; OFF TP's own */
#define PU(l, f, df, n, u) {l, f, 0, 127, df, n, u}
static const param_desc_t INS_DESC[3][3] = {
    {PU("DRIVE", F_PCT, 64, 0, 0), PU("TONE", F_CUTOFF, 96, 0, 0), PU("LEVEL", F_DB, 96, 0, 0)},
    {PU("BITS", F_INT, 64, N_IBITS, 0), PU("RATE", F_INT, 96, N_IRATE, "Hz"), PU("LPF", F_CUTOFF, 96, 0, 0)},
    {PU("RATE", F_LFOHZ, 64, 0, 0), PU("DEPTH", F_PCT, 96, 0, 0), PU("FDBK", F_PCT, 96, 0, 0)},
};
#undef PU
static const param_desc_t *ins_desc(int32_t type, uint32_t k)
{
    if (type <= 0 || type >= (int32_t)NELEM(N_ITYPE))
        return &TP[P_IA + k];
    return &INS_DESC[type < 5 ? 0 : type == 5 ? 1 : 2][k];   /* (IT_SOFT .. IT_FUZZ, IT_CRUSH, the swept ones) */
}

static const param_desc_t GP[G_COUNT] = {
    [G_BPM] = PD("BPM", F_BPM, 40, 240, 120),
    [G_SWING] = PD("SWG", F_PCT, 0, 100, 0),
    [G_CLOCK] = PE("CLK", N_CLOCK, 0),
    [G_TUNE] = PD("TUNE", F_INT, -50, 50, 0),     /* cents; edited on MENU > AUDIO TUNE (1.2: menu_items.c MI_TUNE) */
    [G_DTIME] = PE("TIME", N_DTIME, 1),
    [G_DFDBK] = PD("FDBK", F_PCT, 0, 120, 60),
    [G_DCOLOR] = PD("COLR", F_PCT, 0, 127, 70),
    [G_DMIX] = PD("MIX", F_PCT, 0, 127, 90),
    [G_RSIZE] = PD("SIZE", F_PCT, 0, 127, 90),
    [G_RDAMP] = PD("DAMP", F_PCT, 0, 127, 60),
    [G_CRATE] = PD("CRT", F_LFOHZ, 0, 127, 40),
    [G_CDEPTH] = PD("CDP", F_PCT, 0, 127, 60),
    /* G_MIDI, G_SYNC, G_INFO: the old SYSTEM page's (gone in 1.2), on no page: MIDI's value was never read (its card
     * showed the USB state), SYNC was a placeholder, CPU a reading; the USB state and the CPU load are MENU > SYSTEM >
     * INFO's now (ui_menu.c). Kept: the ids and G_COUNT are fixed by the formats and the protocol */
    [G_MIDI] = PE("MIDI", N_MIDI_INPUT, 0),
    [G_SYNC] = PE("SYNC", N_DASH, 0),
    /* MIDI IN's routing, edited on MENU > MIDI > MIDI IN (1.2: menu_items.c MI_MIDIIN; up to 1.1.5 GLO > SYSTEM ROUT),
     * stored with the project as before. (was "--": stored 0 = CH1-4, as MIDI IN always was) */
    [G_ROUTE] = PE("ROUT", N_ROUTE, 0),
    [G_INFO] = PD("CPU", F_INT, 0, 0, 0),
    [G_SLOT] = {"SLOT", F_INT, 1, NPROJ, 1, N_SLOT, 0},   /* A..H as the list and the header (values 1..8) */
    [G_NAME] = PE("NAME", N_DASH, 0),
    [G_LOAD] = PE("LOAD", N_GO, 0),
    [G_SAVE] = PE("SAVE", N_GO, 0),
    [G_ENGSEL] = PE("ENG", N_ENGNAME, 0),
    [G_ENGGO] = PE("SET", N_GO, 0),
    [G_CLRSEQ] = PE("CLRSQ", N_GO, 0),
    [G_INITSND] = PE("INIT", N_GO, 0),
    /* the reverb's model on the REVERB page: the id of the old GM drum channel (G_DRCH, inert since 1.0) */
    [G_RTYPE] = PE("TYPE", N_RTYPE, 2),         /* HALL at power-on since 1.2 (ROOM before; projects keep theirs) */
    /* inert: they set the GM drum part (level, reverb send), which is gone (drums are the DRUM engine
     * on any part). On no page; kept so the ids and G_COUNT, which the project format and the
     * editor protocol depend on, do not move */
    [G_DRLVL] = PD("-", F_INT, 0, 0, 0),
    [G_DRREV] = PD("-", F_INT, 0, 0, 0),
    [G_DMODE] = PE("MODE", N_DMODE, 0),           /* Phreak: the dub delay (fx.c dly_dub) */
    [G_DLOCUT] = PD("LOCUT", F_PCT, 0, 127, 0),
    [G_DSAT] = PD("SAT", F_PCT, 0, 127, 0),
    [G_DWOW] = PD("WOW", F_PCT, 0, 127, 0),
    [G_RLVL] = PD("LEVEL", F_PCT, 0, 127, 64),     /* Phreak: the reverb (fx.c rev_pre, rev_hall) */
    [G_RPRE] = PD("PRE", F_PCT, 0, 127, 0),
    [G_RMOD] = PD("MOD", F_PCT, 0, 127, 64),
    [G_RFRZ] = PE("FREEZE", N_ONOFF, 0),
};

/* EDIT k of engine e (Phreak: k < 16); one the engine does not have (no label: EDIT 3 / 4 of most) reads as "-", 0 */
/* Phreak: the stable id of every parameter (param_ids.h), + 1 (0: none: a parameter without one, which
 * tests/param_ids_test.py refuses) */
#include "param_ids.h"
#define PARAM_ID_AT(p, id) [p] = (id) + 1u,
static const uint8_t PARAM_ID1[P_COUNT] = { PARAM_IDS(PARAM_ID_AT) };
#undef PARAM_ID_AT
static uint32_t param_id(uint32_t p) { return p < P_COUNT && PARAM_ID1[p] ? PARAM_ID1[p] - 1u : 0xFFu; }
/* the P_* parameter of a stable id, P_COUNT: none this firmware has. A table (the ISR's MIDI LEARN reads it too:
 * midi_control.c ml_id); Phreak's LFOs made a common parameter's id differ from its place */
#define PARAM_OF_ID_AT(p, id) [id] = (p) + 1u,
static const uint8_t PARAM_OF_ID1[256] = { PARAM_IDS(PARAM_OF_ID_AT) };
#undef PARAM_OF_ID_AT
static uint32_t param_of_id(uint32_t id) { return id < 256u && PARAM_OF_ID1[id] ? PARAM_OF_ID1[id] - 1u : P_COUNT; }

static const param_desc_t PD_NONE = PD("-", F_INT, 0, 0, 0);
static const param_desc_t *eng_edit(const engine_t *e, uint32_t k)
{
    return k < 16u && e->edit[k].label ? &e->edit[k] : &PD_NONE;
}
static int eng_has_edit(const engine_t *e, uint32_t k) { return k < 16u && e->edit[k].label != 0; }

static const param_desc_t *track_desc(const track_t *t, uint32_t id)
{
    if (id >= P_E0 && id <= P_E15) {                  /* the engine asked for (t->engine follows after a fade) */
        const engine_t *e = ENGINES[eng_idx(t->eng_req)];
        const param_desc_t *d = e->desc && eng_has_edit(e, id - P_E0) ? e->desc(t, id - P_E0) : 0;   /* a mode-
                                                                       * dependent label / names */
        return d ? d : eng_edit(e, id - P_E0);
    }
    {   /* (Phreak 2) LFO 2 / 3 in MODE ENV: FADE RATE PHS are its ATK DEC SUS (the ranges as ever) */
        static const param_desc_t LENV[3] = {{"ATK", F_TIME, 0, 127, 0, 0, 0}, {"DEC", F_TIME, 0, 127, 60, 0, 0},
                                             {"SUS", F_PCT, 0, 127, 0, 0, 0}};
        uint32_t n;
        for (n = 1; n < 3u; n++)
            if (t->p[LFO_ID[n][7]] == 2) {
                if (id == LFO_ID[n][3]) return &LENV[0];
                if (id == LFO_ID[n][0]) return &LENV[1];
                if (id == LFO_ID[n][2]) return &LENV[2];
            }
    }
    if (id >= P_IA && id <= P_IC)                     /* the INSERT's values as its TYPE names them */
        return ins_desc(t->p[P_ITYPE], id - P_IA);
    if (t->p[P_ESYNC] && (id == P_ATK || id == P_DEC || id == P_REL))   /* ENV SYNC: note values (1.5, #175) */
        return &ESYNC_DESC[id == P_ATK ? 0 : id == P_DEC ? 1 : 2];
    return &TP[id];
}

/* the descriptor of parameter id for engine e without the engine's desc hook (the device display
 * only; range and default are the same): what the editor protocol, user presets and projects use */
static const param_desc_t *param_desc_of(uint32_t e, uint32_t id)
{
    return id >= P_E0 ? eng_edit(ENGINES[e], id - P_E0) : &TP[id];
}

/* a retired F_ENUM value kept as an alias, so stored values stay valid: SAMPLE SET and GRAIN SRC 1, once
 * TRANH, and 4, once PERC (a SAMPLE sound of it loads as DRUM: core.h drum_from_perc), play PIANO
 * (tools/gen_samples.py SMP_SET_ORIG); DRUM KIT 1..3, once HAND CYM H+CYM, play 66 10 77 (eng_drum.c DK_PLAYS).
 * It shows the original's name; knobs step over it and the editor's SET lands on the original. -> the value v
 * stands for */
static int32_t enum_orig(const param_desc_t *d, int32_t v)
{
    if (d->names == N_DRUM_KIT)
        return v >= 0 && v < DK_COUNT ? (int32_t)DK_PLAYS[v] : v;
    return v;
}

/* a stored value as the parameter takes it (projects, user presets, motion): inside d's range, and a retired
 * DRUM KIT (1..3) as the kit it plays, so KIT never holds one again. (SAMPLE / GRAIN's aliases keep their
 * number: they are what the sound was saved with, and play the original anyway.) FM6's SLOT is never stored as a
 * bank slot: 9..40 (1.4.1's B1..B32; 1.0.2's B1..B27 were 8..34) is 8, OWN, and the patch comes with what is loaded */
static int32_t param_fit(const param_desc_t *d, int32_t v)
{
    v = clamp(v, d->min, d->max);
    if (d->names == N_FM6_PATCH)
        return v > (int32_t)FM6_OWN ? (int32_t)FM6_OWN : v;
    return d->names == N_DRUM_KIT ? enum_orig(d, v) : v;
}

/* v is a value a knob passes over: an alias, or one of FM6's bank slots without a voice */
static int enum_skip(const param_desc_t *d, int32_t v)
{
    return enum_orig(d, v) != v || (d->names == N_FM6_PATCH && !fm6_slot_ok(v));
}
/* a knob moved an F_ENUM from `from` to v: past any value it skips in that direction; with none left to the end, the
 * last one it does not skip on the way from `from` (else `from`) */
static int32_t enum_step(const param_desc_t *d, int32_t from, int32_t v)
{
    int32_t dir = v > from ? 1 : -1, w = v;
    while (w != from && enum_skip(d, w))
        w = w + dir > d->max || w + dir < d->min ? from : w + dir;
    while (w == from && v != from && enum_skip(d, v))
        v -= dir;
    return w == from ? v : w;
}

/* #48: the note divisions in the order of their length, longest first (triplets between their neighbours), on the
 * knobs and the gauges; the stored values (N_DIV, N_SLDIV indices: projects, presets, the editor protocol) stay.
 * -> the shown order of d's values (index: position, entry: value), 0 = the values' own order */
static const uint8_t DIV_ORDER[10] = {9, 8, 7, 6, 0, 1, 4, 2, 5, 3};   /* 4BAR 2BAR 1/1 1/2 1/4 1/8 8T 1/16 16T 1/32 */
static const uint8_t SLDIV_ORDER[6] = {0, 3, 1, 4, 2, 5};              /* 1/8 8T 1/16 16T 1/32 32T */
static const uint8_t DTIME_ORDER[13] = {9, 8, 7, 6, 12, 0, 10, 1, 11, 4, 2, 5, 3};   /* 4BAR 2BAR 1/1 1/2 1/4D 1/4 1/8D
                                                                                      * 1/8 1/16D 8T 1/16 16T 1/32 */
static const uint8_t RTYPE_ORDER[5] = {0, 4, 1, 2, 3};   /* (Phreak) ROOM ROOM2 PLATE HALL SHIMR (stored as before) */
static const uint8_t *enum_order(const param_desc_t *d)
{
#if FELUCCA_STAB
    if (d->names == N_RACK_M)                         /* (Phreak 2) RACK's machines: by kind (eng_rack.c RM_ORDER) */
        return RM_ORDER;
#endif
    return d->names == N_DIV ? DIV_ORDER : d->names == N_SLDIV ? SLDIV_ORDER : d->names == N_DTIME ? DTIME_ORDER :
           d->names == N_RTYPE ? RTYPE_ORDER : 0;
}
static int32_t enum_rank(const param_desc_t *d, int32_t v)   /* v's place in the shown order (+ min): the gauges */
{
    const uint8_t *o = enum_order(d);
    int32_t r;
    for (r = 0; o && r < d->max - d->min; r++)
        if (o[r] == v - d->min)
            break;
    return o ? r + d->min : v;
}
/* a knob turned `steps` (signed) from v: clamped, over the shown order, past aliases (enum_step) */
static int32_t param_turn(const param_desc_t *d, int32_t v, int32_t steps)
{
    const uint8_t *o = enum_order(d);
    if (o)
        return o[clamp(enum_rank(d, v) - d->min + steps, 0, d->max - d->min)] + d->min;
    if (d->names == ESYNC_NAMES) {                    /* ENV SYNC: a note value a step (the first value showing it) */
        int32_t k = clamp((int32_t)esync_idx(v) + steps, 0, ESYNC_N - 1);
        return (k * 128 + ESYNC_N - 1) / ESYNC_N;
    }
    return enum_step(d, v, clamp(v + steps, d->min, d->max));
}

/* a knob's range for accel (ui_input.c): a list's is negative (no acceleration; TURBO past 32 entries: KICK's FREQ) */
static int32_t knob_range(const param_desc_t *d) { return d->fmt == F_ENUM ? d->min - d->max : d->max - d->min; }

static uint8_t fmt_named;        /* the last param_format was a name (F_ENUM, even "4"): ui_draw.c's digits do not roll it */

/* value string (<= 5 chars) and unit for a parameter value */
static void param_format(const param_desc_t *d, int32_t v, char *val, const char **unit)
{
    *unit = "";
    fmt_named = d->fmt == F_ENUM;
    switch (d->fmt) {
    case F_PCT:                                     /* a 0..100 range (SWG) is its value, others a share of 127 */
        fmt_int(val, d->max == 100 ? v : (v * 100 + 63) / 127);
        *unit = "%";
        break;
    case F_BIPCT:                                   /* -64..63 as -100..+100 % (1.5.5, #199: each side over its own
                                                     * range; up to 1.5.1 / 64 both ways, the top read +98) */
        fmt_int(val, v * 100 / 64);
        if (v > 0) {
            char t[8];
            fmt_int(t, v * 100 / 63);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "%";
        break;
    case F_TIME: {
        uint32_t ms10 = TIME_MS_X10[v & 127];
        if (ms10 < 100u) {
            fmt_fix(val, (int32_t)ms10, 1);
            *unit = "ms";
        } else if (ms10 < 10000u) {
            fmt_int(val, (int32_t)((ms10 + 5u) / 10u));
            *unit = "ms";
        } else {
            fmt_fix(val, (int32_t)(ms10 / 100u), 2);
            if (ms10 >= 100000u)
                fmt_fix(val, (int32_t)(ms10 / 1000u), 1);
            *unit = "s";
        }
        break;
    }
    case F_LFOHZ: {
        uint32_t h = LFO_HZ_X100[v & 127];
        if (h < 1000u)
            fmt_fix(val, (int32_t)h, 2);
        else
            fmt_fix(val, (int32_t)(h / 10u), 1);
        *unit = "Hz";
        break;
    }
    case F_CUTOFF: {
        uint32_t h = CUTOFF_HZ[v & 127];
        if (h < 1000u) {
            fmt_int(val, (int32_t)h);
            *unit = "Hz";
        } else {
            fmt_fix(val, (int32_t)(h / 100u), 1);
            *unit = "kHz";
        }
        break;
    }
    case F_DB:
        if (v <= 0) {
            str_cpy(val, "OFF", 6);
        } else {
            fmt_fix(val, LEVEL_DB_X10[v], 1);
            *unit = "dB";
        }
        break;
    case F_SEMI:
        fmt_int(val, v);
        if (v > 0) {
            char t[8];
            fmt_int(t, v);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "st";
        break;
    case F_ENUM:
        str_cpy(val, d->names[v < d->min ? d->min : v > d->max ? d->max : v], 7);
        if (d->unit)
            *unit = d->unit;
        break;
    case F_BPM:
        fmt_int(val, v);
        *unit = "BPM";
        break;
    case F_NOTE:
        str_cpy(val, N_NOTE[v % 12], 7);
        break;
    case F_ONOFF:
        str_cpy(val, N_ONOFF[v ? 1 : 0], 7);
        break;
    case F_STEPS:
        fmt_int(val, v);
        *unit = "STEP";
        break;
    default:
        if (d->names) {                               /* F_INT with a 0-terminated name list: the range */
            uint32_t k = 0;                           /* split evenly over the names (engine desc hooks) */
            while (d->names[k])
                k++;
            str_cpy(val, d->names[(uint32_t)(clamp(v, d->min, d->max) - d->min) * k / (uint32_t)(d->max - d->min + 1)], 7);
        } else {
            fmt_int(val, v);
        }
        if (d->unit)
            *unit = d->unit;
        break;
    }
}

/* ------------------------------------------------------------ pages --- */
enum { FAM_HOME, FAM_ENV, FAM_LFO, FAM_FX, FAM_SCL, FAM_EDIT, FAM_GLO, FAM_SAVE, FAM_ARP, FAM_SEQ, FAM_TRK,
       FAM_COUNT };
enum { SC_TRACK, SC_GLOBAL, SC_ENGINE, SC_STEP, SC_TRK, SC_CGEN };   /* SC_TRK: the TRACKS page (ui_input.c tracks_edit);
                                                     * SC_CGEN: the selected track's CHORD GEN settings (cg_set) */
enum { GR_NONE, GR_ADSR, GR_LFO, GR_STEPS, GR_ARP, GR_SCALE, GR_FX, GR_ROLL, GR_BROWSE, GR_SLOTS, GR_USER, GR_TRK,
       GR_SLCR, GR_MOD, GR_PATS, GR_TOOLS, GR_CHORD, GR_EVENTS,
       GR_FMOP, GR_FMOP2, GR_FMENV, GR_INS, GR_CGEN, GR_RKB, GR_RKENV, GR_POLY };   /* (GR_CGEN: CHORD GEN, Phreak) */   /* (GR_STEPS: SEQ TOOLS' knobs; GR_FMOP..: FM6's operator pages, ui_fm6op.c) */

typedef struct {
    const char *title;
    uint8_t fam, scope, graph;
    uint8_t id[4];               /* param ids; 0xFF = empty slot */
} page_t;

static const page_t PAGES[] = {
    {"ENV", FAM_ENV, SC_TRACK, GR_ADSR, {P_ATK, P_DEC, P_SUS, P_REL}},
    {"ENV DEST", FAM_ENV, SC_TRACK, GR_NONE, {P_ED_FLT, P_ED_PIT, P_ED_SHP, P_ESYNC}},   /* (P_ED_FX: nothing reads it);
                                                                             * 1.5: ESYNC, ENV's times as note values */
    /* Phreak: three LFOs, three pages each (RATE WAVE DEST DEPTH; SYNC TRIG MODE PHS; FADE POL STEP), LFO 1's fixed
     * depths (Felucca's LFO DEST) after its own */
    {"LFO 1", FAM_LFO, SC_TRACK, GR_LFO, {P_LRATE, P_LWAVE, P_L1DEST, P_L1DEPTH}},
    {"LFO 1 B", FAM_LFO, SC_TRACK, GR_LFO, {P_LSYNC, P_LTRIG, P_L1MODE, P_LPHASE}},
    {"LFO 1 C", FAM_LFO, SC_TRACK, GR_LFO, {P_LFADE, P_LPOL, P_L1STEP, 0xFF}},
    {"LFO 1 FIX", FAM_LFO, SC_TRACK, GR_LFO, {P_LD_PIT, P_LD_FLT, P_LD_SHP, P_LD_AMP}},
    {"LFO 2", FAM_LFO, SC_TRACK, GR_LFO, {P_L2RATE, P_L2WAVE, P_L2DEST, P_L2DEPTH}},
    {"LFO 2 B", FAM_LFO, SC_TRACK, GR_LFO, {P_L2SYNC, P_L2TRIG, P_L2MODE, P_L2PHASE}},
    {"LFO 2 C", FAM_LFO, SC_TRACK, GR_LFO, {P_L2FADE, P_L2POL, P_L2STEP, 0xFF}},
    {"LFO 3", FAM_LFO, SC_TRACK, GR_LFO, {P_L3RATE, P_L3WAVE, P_L3DEST, P_L3DEPTH}},
    {"LFO 3 B", FAM_LFO, SC_TRACK, GR_LFO, {P_L3SYNC, P_L3TRIG, P_L3MODE, P_L3PHASE}},
    {"LFO 3 C", FAM_LFO, SC_TRACK, GR_LFO, {P_L3FADE, P_L3POL, P_L3STEP, 0xFF}},
    {"MOD", FAM_LFO, SC_TRACK, GR_MOD, {0xFF, P_M1SRC, P_M1DST, P_M1AMT}},   /* KNOB 1: the slot (mod_ui_slot) */
    {"FX", FAM_FX, SC_TRACK, GR_FX, {P_DIST, P_CHOR, P_DLY, P_REV}},
#if FELUCCA_STAB
    {"FX", FAM_FX, SC_TRACK, GR_FX, {P_DIST, P_CHOR, P_E14, P_E15}},   /* (Phreak 2) a D track: DLY REV its lane's (MIX's) */
#endif
    {"SLICER", FAM_FX, SC_TRACK, GR_SLCR, {P_SLCR, P_SLPAT, P_SLRATE, P_SLDEPTH}},
    {"INSERT", FAM_FX, SC_TRACK, GR_INS, {P_ITYPE, P_IA, P_IB, P_IC}},   /* 1.5: the track's INSERT (fx.c) */
    {"INSERT 2", FAM_FX, SC_TRACK, GR_INS, {P_IMIX, 0xFF, 0xFF, 0xFF}},  /* .. its dry / wet */
    {"DLY", FAM_GLO, SC_GLOBAL, GR_NONE, {G_DTIME, G_DFDBK, G_DCOLOR, G_DMIX}},   /* Phreak: the global effects */
    {"DLY 2", FAM_GLO, SC_GLOBAL, GR_NONE, {G_DMODE, G_DLOCUT, G_DSAT, G_DWOW}},   /* Phreak: the dub delay */
    {"REVERB", FAM_GLO, SC_GLOBAL, GR_NONE, {G_RTYPE, G_RSIZE, G_RDAMP, G_RLVL}},   /* on GLO (Felucca's SONG went); */
    {"REVERB 2", FAM_GLO, SC_GLOBAL, GR_NONE, {G_RPRE, G_RMOD, G_RFRZ, 0xFF}},   /* Phreak: PRE, HALL's MOD, FREEZE */
    {"CHORUS", FAM_GLO, SC_GLOBAL, GR_NONE, {G_CRATE, G_CDEPTH, 0xFF, 0xFF}},     /* TYPE: ROOM / PLATE / HALL / SHIMR / ROOM2 */
    {"SCL", FAM_SCL, SC_TRACK, GR_SCALE, {P_ROOT, P_SCALE, P_QUANT, P_TRANS}},
    {"CHORD", FAM_SCL, SC_TRACK, GR_CHORD, {P_CHRD, P_VOIC, 0xFF, 0xFF}},   /* SCL again: the chord keys (chord.c) */
    {"CHORD 2", FAM_SCL, SC_CGEN, GR_CHORD, {CG_CDET, 0xFF, 0xFF, 0xFF}},   /* Phreak: the tones' detune (a CHORD GEN
                                                                             * setting's array: the track's, the project's) */
    {"EDIT 1", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E0, P_E1, P_E2, P_E3}},
    {"EDIT 2", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E4, P_E5, P_E6, P_E7}},
#if FELUCCA_STAB
    {"MORE 2", FAM_EDIT, SC_ENGINE, GR_RKB, {P_E0, P_E1, P_E2, P_E3}},   /* (Phreak 2) a D track's machine with more */
    {"MORE 3", FAM_EDIT, SC_ENGINE, GR_RKB, {P_E4, P_E5, P_E6, P_E7}},   /* (KICK): the second window, values 16..23 */
#endif
    {"EDIT 3", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E8, P_E9, P_E10, P_E11}},     /* Phreak: an engine with EDIT 9..12 */
    {"EDIT 4", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E12, P_E13, P_E14, P_E15}},   /* (ui.c page_visible) */
    {"FILTER", FAM_EDIT, SC_TRACK, GR_NONE, {P_FTYPE, P_E4, P_E5, P_E7}},   /* ANALOG only (1.5, #104): TYPE CUT RES KTR */
    {"LANES", FAM_EDIT, SC_TRACK, GR_NONE, {P_LN0, P_LN1, P_LN2, P_LN3}},   /* DRUM only: the lane levels */
    {"LANES 2", FAM_EDIT, SC_TRACK, GR_NONE, {P_LN4, P_LN5, P_LN6, P_LN7}},
    {"OPERATOR", FAM_EDIT, SC_TRACK, GR_FMOP, {0xFF, 0xFF, 0xFF, 0xFF}},    /* FM6 only: KNOB 1 the operator, then its */
    {"OP ENV", FAM_EDIT, SC_TRACK, GR_FMENV, {0xFF, 0xFF, 0xFF, 0xFF}},     /* bytes of the track's patch (ui_fm6op.c): */
    {"OPERATOR 2", FAM_EDIT, SC_TRACK, GR_FMOP2, {0xFF, 0xFF, 0xFF, 0xFF}}, /* CRS FINE LEVEL / STG RATE LEVEL / MODE DTUN VEL */
    {"VOICE", FAM_EDIT, SC_TRACK, GR_NONE, {P_VOICE, P_GLIDE, P_GLMODE, P_PRIO}},
    {"VOICE 2", FAM_EDIT, SC_TRACK, GR_NONE, {P_ALLOC, P_DETUNE, P_PAN, P_MUTE}},
    {"VOICE 3", FAM_EDIT, SC_TRACK, GR_NONE, {P_SPRD, P_ATSNS, P_ATDST, P_ATAMT}},   /* #148: SPREAD; 1.8: AFTERTOUCH */
    /* 1.2 (Discussion #153): a family's pages go round in this order, a tap of its button each (ui.c open_family) */
    /* SAVE's taps (1.5, #173): USER (SAVE from another page: the quick save, SAVE OCT+ OCT+), PRESETS (the engines and
     * sounds one tap on; up to 1.4.1 the last), PHRASES, PROJECT, TOOLS */
    {"USER", FAM_SAVE, SC_GLOBAL, GR_USER, {0xFF, 0xFF, 0xFF, 0xFF}},       /* user presets: SLOT LOAD ERASE SAVE */
    {"PRESETS", FAM_SAVE, SC_GLOBAL, GR_BROWSE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* browser: PRESETS knob / KNOB 1 */
    {"PHRASES", FAM_SAVE, SC_GLOBAL, GR_PATS, {0xFF, 0xFF, 0xFF, 0xFF}},    /* pattern loader: PAT LOAD (ui.c pat_load);
                                                                             * the tap after PRESETS (up to 1.1.5 SEQ's) */
    {"PROJECT", FAM_SAVE, SC_GLOBAL, GR_SLOTS, {G_SLOT, 0xFF, G_LOAD, G_SAVE}},
    {"TOOLS", FAM_SAVE, SC_GLOBAL, GR_TOOLS, {G_CLRSEQ, G_INITSND, 0xFF, 0xFF}},
    {"ARP", FAM_ARP, SC_TRACK, GR_ARP, {P_AMODE, P_ARATE, P_AOCT, P_AGATE}},
    {"ARP 2", FAM_ARP, SC_TRACK, GR_NONE, {P_ASWING, P_APROB, P_AHOLD, P_AORDER}},
    {"STEP", FAM_SEQ, SC_STEP, GR_ROLL, {0, 1, 2, 3}},
#if FELUCCA_STAB
    {"LENGTH", FAM_SEQ, SC_STEP, GR_POLY, {0, 1, 2, 3}},   /* (Phreak 2) a D track: its LEN DIV SHIFT CHANCE, the eight lanes
                                                             * below each other (seq_lane.c, ui_input.c poly_turn) */
#endif
    {"DETAIL", FAM_SEQ, SC_STEP, GR_ROLL, {0, 1, 2, 3}},   /* 1.5.1 (#199): the cursor step's CHANCE RATCH NUDGE VEL
                                                             * (ui.c detail_on, ui_input.c sd_turn) */
    {"AUTOMATION", FAM_SEQ, SC_TRACK, GR_EVENTS, {0xFF, 0xFF, 0xFF, 0xFF}},  /* the locks, events, CHANCE and RATCH as a
                                                                             * list, PLAY and CLEAR (ui_events.c) */
    /* Phreak: CHORD GEN, each track's chord generator (cgen.c), after its sequencer */
    {"CHORD GEN", FAM_SEQ, SC_CGEN, GR_CGEN, {CG_ON, CG_RATE, CG_DENS, CG_DJVU}},
    {"CHORD GEN 2", FAM_SEQ, SC_CGEN, GR_CGEN, {CG_SPRD, CG_BIAS, CG_LEN, CG_ROOT}},
    {"CHORD GEN 3", FAM_SEQ, SC_CGEN, GR_CGEN, {CG_OCT, CG_LOCK, CG_VLEAD, CG_JIT}},
    /* HOME's pages (1.2): HOME tapped on HOME the MIXER (up to 1.1.5 GLO's; LEVEL PAN REV MUTE), again CLOCK (up to 1.1.5
     * GLO > GLOBAL; its TUNE is MENU > AUDIO's now), again HOME (ui.c home_tap) */
    {"MIXER", FAM_TRK, SC_TRK, GR_TRK, {0, 1, 2, 3}},
    {"CLOCK", FAM_TRK, SC_GLOBAL, GR_NONE, {G_BPM, G_SWING, G_CLOCK, 0xFF}},
#if FELUCCA_STAB   /* (Phreak 2: last, PAGES[]'s places as they were; its family: ENV) */
    {"ENV", FAM_ENV, SC_ENGINE, GR_RKENV, {P_E8, P_E9, P_E10, 0xFF}},   /* (Phreak 2) a D track: its lane's level envelope
                                                                     * (eng_rack.c: the second window, values 24..26) */
#endif
};
#define NPAGES (sizeof(PAGES) / sizeof(PAGES[0]))
static uint8_t mod_ui_slot;      /* the MOD page: the matrix slot (0..3) KNOB 2..4 edit */

static const char *const N_CGLOCK[] = {"FREE", "LOCK"};
static const param_desc_t CGP[CG_N] = {        /* (the defaults: the browser prototype's) */
    [CG_ON] = PE("GEN", N_CGON, 0),
    [CG_RATE] = PE("RATE", N_CGRATE, 0),
    [CG_DENS] = PD("DENS", F_PCT, 0, 127, 57),
    [CG_DJVU] = PD("DJVU", F_PCT, 0, 127, 89),
    [CG_SPRD] = PD("SPRD", F_PCT, 0, 127, 57),
    [CG_BIAS] = PD("BIAS", F_PCT, 0, 127, 51),
    [CG_LEN] = PD("LEN", F_INT, 1, 16, 8),
    [CG_ROOT] = PD("ROOT", F_NOTE, 0, 11, 0),   /* (the track's ROOT itself: page_desc) */
    [CG_OCT] = PD("OCT", F_INT, -2, 2, 0),
    [CG_LOCK] = PE("SEQ", N_CGLOCK, 0),
    [CG_VLEAD] = PE("VLEAD", N_CGON, 0),
    [CG_JIT] = PD("JIT", F_PCT, 0, 127, 0),
    [CG_CDET] = PD("DTUNE", F_PCT, 0, 127, 0),   /* (the track's chord tones: up to +-20 cents each, 0 none) */
};
static int16_t cg_set[NTRK][CG_N];   /* each track's (cgen.c cgen_defaults at power-on and for a project without them) */

/* the parameter on knob `slot` of a page. (Phreak 2) The engines with vfilt.c's filter (STAB CMPLX METAL LOFI): EDIT 3 FILTER
 * shows TYPE CUTOFF RESO DRIVE, EDIT 4 F.ENV its ENV ATK DEC REL (TYPE beside CUTOFF: switching the filter on takes no other
 * page); the parameters themselves, and so sounds, projects and CCs, stay where they were */
static uint32_t page_id(const page_t *pg, uint32_t slot)
{
    uint32_t id = pg->id[slot & 3u];
    if (pg->graph == GR_LFO && pg->scope == SC_TRACK) {   /* (Phreak 2) LFO 2 / 3 in MODE ENV: ATK DEC SUS DEPTH, then */
        uint32_t n;                                   /* DEST and MODE (the C page hidden: ui.c page_visible) */
        for (n = 1; n < 3u; n++)
            if (TSEL->p[LFO_ID[n][7]] == 2) {
                if (pg->id[0] == LFO_ID[n][0]) {
                    static const uint8_t K[4] = {3, 0, 2, 9};
                    return LFO_ID[n][K[slot & 3u]];
                }
                if (pg->id[2] == LFO_ID[n][7])
                    return (slot & 3u) == 0u ? LFO_ID[n][8] : (slot & 3u) == 2u ? LFO_ID[n][7] : 0xFFu;
            }
    }
#if FELUCCA_STAB
    static const uint8_t VFP[8] = {P_E15, P_E8, P_E9, P_E11, P_E10, P_E12, P_E13, P_E14};
    if (pg->scope == SC_ENGINE && pg->graph == GR_NONE && id >= P_E8 && id <= P_E15 &&
        ENGINES[TSEL->eng_req % NENGINES]->edit[15].names == N_VF_TYPE)
        return VFP[id - P_E8];
#endif
    return id;
}
static const param_desc_t *page_desc(const page_t *pg, uint32_t slot, int16_t **valp)
{
    uint32_t id = page_id(pg, slot);
    if (id == 0xFFu) {
        *valp = 0;
        return 0;
    }
    if (pg->scope == SC_STEP || pg->scope == SC_TRK) {
        *valp = 0;
        return 0;
    }
    if (pg->scope == SC_CGEN) {
        if (id == CG_ROOT) {                         /* GRUNDTON: the track's ROOT (its scale stays its own) */
            *valp = &trk[song.sel % NTRK].p[P_ROOT];
            return &TP[P_ROOT];
        }
        *valp = id < CG_N ? &cg_set[song.sel % NTRK][id] : 0;
        return id < CG_N ? &CGP[id] : 0;
    }
    if (pg->scope == SC_GLOBAL) {
        *valp = &song.g[id];
        return &GP[id];
    }
    if (pg->graph == GR_MOD)                          /* SRC DST AMT of the slot shown */
        id += 3u * mod_ui_slot;
    *valp = &TSEL->p[id];
    return track_desc(TSEL, id);
}
