/* SPDX-License-Identifier: GPL-3.0-or-later */
/* (Phreak) RACK: a drum machine of 8 lanes on DRUM's grid, each lane its own MACHINE and its own 7 values.
 *
 * Machines: KICK (KICK's resonator kick, eng_kick.c), KICK2 (a modern sine kick: pitch sweep, click, drive), 808
 * (Felucca's ROUND kick), SNARE CLAP TOM HAT C HAT O CYM BELL RIM CONGA CLAVE (Felucca's own drums, drum_voice.c).
 * A lane's values (rack_lane[track][lane]): 0 MACHINE, 1 TUNE (64: as designed, +-12 semitones), 2 DECAY, 3 TONE
 * (64: as designed), 4..7 the machine's own:
 *   KICK   SWEEP PUNCH CHAR CLICK DUCK  (TONE: SWEEP; the rest of KICK's sound: its TECHNO preset)
 *   KICK2  SWEEP P.DEC DRIVE CLICK DUCK
 *   drums  TONE  <extra> DRIVE ACC -    (extra: SNAP, SPREAD, BEND, NOISE, STRIKE, GRIT as drum_voice.c's)
 * The newer ones (KICK3 SNAR2 METAL STRNG CRUSH FOLD): eng_rack_x.c.
 * DUCK (KICK, KICK2, KICK3): the other parts pulled down at the lane's hits (fx.c duck_tick; D.REL ~290 ms). LEVEL: the
 * LANES pages (P_LN0..7, as DRUM). The lanes' mutes: EDIT's black keys (drum_mute, as DRUM).
 *
 * The EDIT pages show the selected lane (ui.lane: the grid's lane, the black keys 1..8 in SEQ TOOLS and on the grid;
 * a key played on a RACK track picks its lane): P_E0..P_E7 mirror it (rack_ui_sync, the main loop, every frame), so
 * the knobs, MIDI CC and the editor move that lane. Stored: PB_RACK in projects (project.c), the kits in RACK's
 * presets (rack_kit_load).
 *
 * Voices: a lane plays one at a time (its owner, as DRUM's lanes); a voice's lane and machine in ph[2] (lane | machine
 * << 8); the drums' state in the part's lanes (drum_lane_t, as DRUM), KICK's and KICK2's in the voice (s[], ph[0]).
 * A closed hat chokes every lane playing an open hat. */
enum { RM_KICK, RM_KICK2, RM_808, RM_SNARE, RM_CLAP, RM_TOM, RM_HATC, RM_HATO, RM_CYM, RM_BELL, RM_RIM, RM_CONGA,
       RM_CLAVE,
       RM_KICK3, RM_SNAR2, RM_METAL, RM_STRNG, RM_CRUSH, RM_FOLD,   /* (Phreak 2) eng_rack_x.c's */
       RM_MORPH, RM_FMBD, RM_MSNR, RM_INDUS,          /* (0.9.213) */
       RM_COUNT };                                    /* (projects hold the number: new ones at the end) */
#define RK_NV 33u                                     /* (32 up to 0.9.208: project.c) */
/* (Phreak 2) a lane's values 8..15: its FILTER page (8 TYPE as vfilt.c's, 9 CUT, 10 RES, 11 ENV + 64) and MIX page (12
 * LEVEL: not stored here, the part's P_LN0 + lane; 13 PAN + 64, 14 DLY, 15 REV) */
enum { RK_FTYPE = 8, RK_CUT, RK_RES, RK_FENV, RK_LEVEL, RK_PAN, RK_DLY, RK_REV,
       RK_B1 = 16,                                    /* (Phreak 2) the second window: MORE 2 (16..19), MORE 3 (20..23) */
       RK_ATK = 24, RK_HOLD, RK_ADEC,                 /* .. the ENV key's page: a lane's level envelope (rack_amp_env) */
       RK_DIST = 27, RK_CHO,                          /* (0.9.209) FX: the lane's DST and CHO, on the track's two knobs: a D
                                                       * track's P_DIST and P_CHOR mirror them, in either window */
       RK_LEN, RK_DIV, RK_SHIFT, RK_MISS };      /* (Phreak 2) SEQ > LENGTH, the lane's pattern (seq_lane.c): all 0: with
                                                       * the track's; LEN 1..64, DIV + 1, SHIFT (how far its hits were turned:
                                                       * shown only), 100 - CHANCE. A kit leaves them (rack_kit_put) */
/* KICK's lane: 1 FREQ 2 DEPTH 3 P.DEC 4 RESO 5 PUNCH 6 CHAR 7 RIPPLE, 16 CLICK 17 DYN 18 BASS 19 GAIN 20 VEL 21 TRACK
 * 22 DUCK 23 D.REL (KICK's sixteen, eng_kick.c, in its order) */
enum { RKK_CLICK = 16, RKK_DUCK = 22 };
static uint8_t rk_bank;                               /* the window the knobs show: 0 lane 0..15, 1 lane 16..26 (ui) */
#define RKX , VF_OFF, 127, 0, 64, 0, 64, 0, 0        /* (the kits' lanes: filter open, centre, DRY: no kit brings a send */
                                                      /* or a track effect; the player adds them on MIX and FX) */
#define RKB , 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 127, 0, 0, 0, 0, 0   /* (16..31: no MORE 2 / 3; ENV: no attack, no decay) */
#define RKB_K(click) , click, 85, 55, 44, 64, 0, 0, 64, 0, 0, 127, 0, 0, 0, 0, 0   /* KICK's: TECHNO's rest */
static const char *const N_RACK_M[RM_COUNT] = {"KICK", "KICK2", "808", "SNARE", "CLAP", "TOM", "HAT C", "HAT O",
                                               "CYM", "BELL", "RIM", "CONGA", "CLAVE", "KICK3", "SNAR2", "METAL", "STRNG",
                                               "CRUSH", "FOLD", "MORPH", "FM BD", "M SNR", "INDUS"};
static const char *const RACK_ABBR[RM_COUNT] = {"BD", "B2", "88", "SD", "CP", "TM", "CH", "OH", "CY", "CB", "RS",
                                                "CG", "CL", "B3", "S2", "MT", "ST", "CR", "FD", "MO", "FB", "MS", "IN"};
/* (Phreak 2) the order the MCHN knob and the sound browser show them in: what makes a kick, the snares, the clap, hats and
 * noise, the rest (the numbers stay: projects hold them) */
static const uint8_t RM_ORDER[RM_COUNT] = {RM_KICK, RM_KICK2, RM_KICK3, RM_MORPH, RM_FMBD, RM_808, RM_TOM, RM_FOLD, RM_SNARE, RM_SNAR2, RM_MSNR, RM_INDUS, RM_CLAP,
                                           RM_HATC, RM_HATO, RM_CYM, RM_CRUSH, RM_RIM, RM_METAL, RM_BELL, RM_CONGA, RM_CLAVE,
                                           RM_STRNG};
static const uint8_t RM_ROLE[RM_COUNT] = {0, 0, DVT_ROUND, DVT_SNARE, DVT_CLAP, DVT_TOM, DVT_HATC, DVT_HATO, DVT_CYM,
                                          DVT_BELL, DVT_RIM, DVT_CONGA, DVT_CLAVE};
static uint8_t rack_lane[NTRK][NLANE][RK_NV];   /* each track's lanes (a RACK track's; the others keep the default) */
static uint8_t rack_sel[NTRK];                  /* the lane P_E0..P_E7 mirror */
static volatile uint8_t rack_pick;              /* seq.c: a key played on a RACK track: 0x80 | its lane */
static uint8_t rack_duck[NPART];                /* the part's DUCK at its last kick hit (fx.c duck_tick) */
/* (Phreak 2) the lanes' FILTER and MIX (rack_post) */
static int32_t rk_side[NTRK][CTL], rk_dly[NTRK][CTL], rk_rev[NTRK][CTL], rk_cho[NTRK][CTL];
static int32_t rk_dst[NTRK][NLANE][3];              /* the lanes' DIST states (fx.c dist_run) */
static int16_t rk_mdc[NTRK][2];                     /* what the matrix and the LFOs add to DST and CHO (fx.c mix_part) */
static void dist_run(int32_t d, int32_t *st, int32_t *b, uint32_t n);   /* fx.c */
static int32_t rk_fst[NTRK][NLANE][4];              /* the lanes' filter states */
static int32_t rk_fenv[NTRK][NLANE];                /* their filter envelopes (Q24; a hit: the top, then down) */
static int16_t rk_vfp[NTRK][P_E15 + 1];             /* vf_run's parameters (VF_TYPE .. VF_REL), the lane's */
static uint8_t rk_used[NTRK];                       /* something went into rk_side / rk_dly / rk_rev this block */
static int16_t rk_lastlv[NTRK];                     /* MIX's LEVEL as last mirrored (rack_ui_sync) */
static uint32_t rk_at[NTRK][NLANE];                 /* samples since the lane's hit (its ENV, rack_amp_env) */
/* (Phreak 2) PARAMETER LOCKS of a lane: the values its last hit brought along (rk_lkm: a bit a value, rk_lkv), in the
 * lane's place until its next hit: a drum rings out as it was struck. rk_armed: the sequencer plays the track's step
 * rk_armed - 1 now (seq_step, rk_lane_play), 0: the hit is played by hand and takes none */
static motion_store_t motion;                       /* (motion.c's) */
static uint32_t rk_lkm[NTRK][NLANE];
static uint8_t rk_lkv[NTRK][NLANE][RK_LEN];
static uint8_t rk_armed[NTRK];
static uint8_t rk_snd[NTRK][NLANE];                 /* the sound a lane loaded last (eng_rack_snd.c; + 1, 0 none) */
static kick_part_t rk_kp[NTRK][NLANE];              /* a KICK lane's dynamics (DYN BASS GAIN, eng_kick.c kick_comp) */
static struct {                                     /* live recording: the values turned, as they were (rk_ro_back) */
    uint32_t mask, ms;
    uint8_t trk, lane, v[RK_LEN];
} rk_ro;

static int rack_track(const track_t *t) { return t->engine == ENGI_RACK || t->eng_req == ENGI_RACK; }
static uint32_t rack_ti(const track_t *t) { return (uint32_t)(t - trk) % NTRK; }
static uint32_t rack_m(const uint8_t *l) { return l[0] < RM_COUNT ? l[0] : 0u; }
static int rm_drum(uint32_t m) { return m >= RM_808 && m <= RM_CLAVE; }

/* the kits (RACK's presets): 8 lanes of {MACHINE, TUNE, DECAY, TONE, 4..7} */
typedef struct { uint8_t l[NLANE][RK_NV]; } rack_kit_t;
static const rack_kit_t RACK_KITS[] = {
    {{{RM_KICK, 19, 76, 28, 64, 62, 56, 0 RKX RKB_K(24)}, {RM_SNARE, 64, 64, 64, 64, 0, 100, 0 RKX RKB}, {RM_CLAP, 64, 64, 64, 64, 0, 100, 0 RKX RKB},
      {RM_HATC, 64, 48, 70, 64, 0, 100, 0 RKX RKB}, {RM_HATO, 64, 70, 70, 64, 0, 100, 0 RKX RKB}, {RM_TOM, 58, 64, 64, 40, 0, 100, 0 RKX RKB},
      {RM_KICK2, 64, 64, 60, 40, 30, 40, 0 RKX RKB}, {RM_CYM, 64, 64, 64, 64, 0, 100, 0 RKX RKB}}},           /* RACK KIT */
    {{{RM_KICK, 19, 50, 28, 80, 30, 32, 0 RKX RKB_K(6)}, {RM_SNARE, 60, 80, 52, 48, 0, 100, 0 RKX RKB}, {RM_RIM, 64, 64, 64, 64, 0, 100, 0 RKX RKB},
      {RM_HATC, 60, 52, 54, 64, 0, 100, 0 RKX RKB}, {RM_HATO, 60, 96, 54, 64, 0, 100, 0 RKX RKB}, {RM_CONGA, 60, 70, 64, 40, 0, 100, 0 RKX RKB},
      {RM_808, 52, 90, 64, 56, 0, 100, 0 RKX RKB}, {RM_BELL, 64, 80, 60, 64, 0, 100, 0 RKX RKB}}},           /* DUB KIT */
    {{{RM_KICK2, 66, 56, 84, 30, 90, 70, 0 RKX RKB}, {RM_SNARE, 66, 52, 80, 84, 40, 110, 0 RKX RKB}, {RM_CLAP, 66, 52, 76, 72, 30, 110, 0 RKX RKB},
      {RM_HATC, 66, 30, 84, 80, 20, 110, 0 RKX RKB}, {RM_HATO, 66, 56, 84, 80, 20, 110, 0 RKX RKB}, {RM_TOM, 66, 52, 70, 60, 40, 110, 0 RKX RKB},
      {RM_KICK, 19, 84, 28, 52, 96, 72, 0 RKX RKB_K(50)}, {RM_CYM, 66, 56, 76, 64, 20, 110, 0 RKX RKB}}},          /* HARD KIT */
    {{{RM_KICK3, 66, 56, 70, 30, 70, 30, 0 RKX RKB}, {RM_SNAR2, 62, 64, 70, 90, 60, 20, 60 RKX RKB}, {RM_METAL, 64, 50, 70, 74, 60, 40, 20 RKX RKB},
      {RM_HATC, 72, 30, 84, 84, 30, 110, 0 RKX RKB}, {RM_HATO, 68, 60, 84, 84, 30, 110, 0 RKX RKB}, {RM_METAL, 56, 46, 52, 46, 90, 30, 10 RKX RKB},
      {RM_STRNG, 60, 44, 110, 120, 40, 100, 60 RKX RKB}, {RM_METAL, 40, 104, 44, 60, 40, 96, 0 RKX RKB}}},     /* STEEL KIT */
    {{{RM_KICK2, 62, 60, 64, 36, 90, 50, 0 RKX RKB}, {RM_CRUSH, 64, 60, 60, 30, 40, 30, 110 RKX RKB}, {RM_SNAR2, 78, 36, 90, 40, 40, 110, 40 RKX RKB},
      {RM_CRUSH, 64, 34, 110, 40, 0, 0, 127 RKX RKB}, {RM_CRUSH, 70, 76, 110, 30, 0, 0, 120 RKX RKB}, {RM_FOLD, 70, 52, 70, 46, 20, 20, 0 RKX RKB},
      {RM_FOLD, 44, 60, 100, 60, 40, 30, 30 RKX RKB}, {RM_CRUSH, 76, 52, 90, 60, 90, 127, 120 RKX RKB}}},      /* CRUSH KIT */
};
#define RACK_NKIT (sizeof RACK_KITS / sizeof RACK_KITS[0])

static void rack_kit_put(uint32_t ti, uint32_t kit)
{
    uint32_t l;                                 /* (the sounds: a lane's LEN DIV CHANCE are its pattern's, they stay) */
    for (l = 0; l < NLANE; l++)
        memcpy(rack_lane[ti % NTRK][l], RACK_KITS[kit % RACK_NKIT].l[l], RK_LEN);
}
static void rack_init(void)                     /* power-on: every track the first kit */
{
    uint32_t k;
    memset(rack_lane, 0, sizeof rack_lane);
    for (k = 0; k < NTRK; k++) {
        rack_kit_put(k, 0);
        rack_sel[k] = 0;
    }
}
/* a lane's stored value (0..127) <-> what its knob shows (ENV and PAN -64..63); i: the lane's value */
static int16_t rk_shown(uint32_t i, uint32_t v)
{
    return (int16_t)(i == RK_FENV || i == RK_PAN ? (int32_t)v - 64 : (int32_t)v);
}
static uint8_t rk_stored(uint32_t i, int32_t v)
{
    if (i == RK_FENV || i == RK_PAN)
        return (uint8_t)clamp(v + 64, 0, 127);
    return (uint8_t)clamp(v, 0, !i ? RM_COUNT - 1 : i == RK_FTYPE ? VF_NTYPE - 1 : i == RK_LEVEL ? 0 : 127);
}
static uint8_t rk_lstored(uint32_t i, int32_t v) { return i == RK_LEVEL ? (uint8_t)clamp(v, 0, 127) : rk_stored(i, v); }
/* a lane's value as it is stored, LEVEL too (the part's P_LN) */
static uint8_t rk_base(const track_t *t, uint32_t l, uint32_t i)
{
    return i == RK_LEVEL ? (uint8_t)clamp(t->p[P_LN0 + l % NLANE], 0, 127) : rack_lane[rack_ti(t)][l % NLANE][i];
}
/* lane l is struck: its locks on the step that plays, or none */
static __attribute__((noinline)) void rk_lock_take(uint32_t ti, uint32_t l)
{
    uint32_t m = 0, i, s = rk_armed[ti], key;
    if (s && ((motion.on >> ti) & 1u)) {
        key = LLK_KEY(ti, l, s - 1u, 0);
        for (i = 0; i < motion.lkn; i++)
            if ((motion.lk[i] & ~31u) == key && (motion.lk[i] & 31u) < RK_LEN) {
                rk_lkv[ti][l][motion.lk[i] & 31u] = motion.lv[i];
                m |= 1u << (motion.lk[i] & 31u);
            }
    }
    rk_lkm[ti][l] = m;
}
/* the lane's values as they sound: its own, or (locks) a copy in b with them */
static const uint8_t *rk_eff(uint32_t ti, uint32_t l, uint8_t b[RK_NV])
{
    uint32_t m = rk_lkm[ti][l];
    if (!m)
        return rack_lane[ti][l];
    memcpy(b, rack_lane[ti][l], RK_NV);
    for (; m; m &= m - 1u)
        b[__builtin_ctz(m)] = rk_lkv[ti][l][__builtin_ctz(m)];
    return b;
}
#define RK_WIN(k) ((uint32_t)(k) + (rk_bank ? RK_B1 : 0u))   /* the lane's value knob slot k shows */
#define RK_WIN_N (rk_bank ? RK_DIST - RK_B1 : 16u)   /* the knobs of the window (LENGTH's values are on none: ui_input.c) */
/* track parameters that are a D track's lanes': E1..E16, and FX's four (DST CHO; DLY REV: MIX's 14, 15) */
#define RK_PID(id) (((id) >= P_E0 && (id) <= P_E15) || ((id) >= P_DIST && (id) <= P_REV))
#define RK_FX_I(id) ((id) == P_DIST ? (uint32_t)RK_DIST : (id) == P_CHOR ? (uint32_t)RK_CHO : (id) == P_DLY ? (uint32_t)RK_DLY : (uint32_t)RK_REV)
/* P_E0..P_E15 <- the selected lane's window */
static void rack_mirror(track_t *t)
{
    uint32_t ti = rack_ti(t), i, ln = rack_sel[ti] % NLANE;
    for (i = 0; i < 16u; i++)
        t->p[P_E0 + i] = i < RK_WIN_N ? rk_shown(RK_WIN(i), rack_lane[ti][ln][RK_WIN(i)]) : 0;
    if (!rk_bank)
        t->p[P_E0 + RK_LEVEL] = t->p[P_LN0 + ln];     /* (MIX's LEVEL: the lane's level, P_LN) */
    rk_lastlv[ti] = t->p[P_E0 + RK_LEVEL];
    t->p[P_DIST] = rack_lane[ti][ln][RK_DIST];
    t->p[P_CHOR] = rack_lane[ti][ln][RK_CHO];
    t->p[P_DLY] = t->p[P_REV] = 0;                    /* (the lanes': 14, 15; what the matrix adds is the whole kit's) */
}
/* a kit or project from before 0.9.209: FX's DST and CHO were the whole kit's: every lane gets them, it sounds much the
 * same; sends of the whole track (from before 0.9.180) too */
static void rk_fx_spread(int16_t *p, uint8_t lane[NLANE][RK_NV])
{
    uint32_t l;
    for (l = 0; l < NLANE; l++) {
        lane[l][RK_DIST] = (uint8_t)clamp(p[P_DIST], 0, 127);
        lane[l][RK_CHO] = (uint8_t)clamp(p[P_CHOR], 0, 127);
        lane[l][RK_DLY] = (uint8_t)clamp(p[P_DLY], lane[l][RK_DLY], 127);
        lane[l][RK_REV] = (uint8_t)clamp(p[P_REV], lane[l][RK_REV], 127);
    }
    p[P_DLY] = p[P_REV] = 0;
}
/* a RACK preset: its kit into the track's lanes (ui.c apply_preset_to) */
static void rack_kit_load(track_t *t, uint32_t kit)
{
    rack_kit_put(rack_ti(t), kit);
    memset(rk_snd[rack_ti(t)], 0, sizeof rk_snd[0]);    /* (no lane plays one of the browser's sounds) */
    rk_ro.mask = 0;                                     /* (nor do a recording's moved knobs come back into the kit) */
    rack_mirror(t);
}
/* live recording moved a lane's knobs (seq_lane.c rk_lock_rec: each turn became locks of the hits it was turned over):
 * the sound's own values come back once the knobs rest, or the lane, the window or the recording changes */
static void rk_ro_back(void)
{
    uint32_t i, k = rk_ro.trk % NTRK, l = rk_ro.lane % NLANE;
    for (i = 0; i < RK_LEN; i++)
        if ((rk_ro.mask >> i) & 1u) {
            if (i == RK_LEVEL)
                trk[k].p[P_LN0 + l] = rk_ro.v[i];
            else
                rack_lane[k][l][i] = rk_ro.v[i];
        }
    rk_ro.mask = 0;
    if (rack_sel[k] % NLANE == l)
        rack_mirror(&trk[k]);
}
static void rk_ro_check(uint32_t lane, uint32_t bank)
{
    if (rk_ro.mask && (fm1_ms - rk_ro.ms > 800u || !song.playing || !((song.rec >> rk_ro.trk) & 1u) || bank != rk_bank ||
                       lane % NLANE != rk_ro.lane || !rack_track(&trk[rk_ro.trk % NTRK])))
        rk_ro_back();
}
/* the main loop, every frame: the selected track's lane follows ui.lane (and a key played on it); the knobs' values
 * (P_E0..P_E7) go to the lane they show */
static void rack_ui_sync(uint32_t *lane, uint32_t bank)
{
    uint32_t k, pk = rack_pick;
    rk_ro_check(pk & 0x80u ? pk & (NLANE - 1u) : *lane, bank);
    if (bank != rk_bank) {                              /* (Phreak 2) another window: its values on the knobs first */
        rk_bank = (uint8_t)bank;
        for (k = 0; k < NTRK; k++)
            if (rack_track(&trk[k]))
                rack_mirror(&trk[k]);
    }
    if (pk & 0x80u) {
        rack_pick = 0;
        if (rack_track(&trk[song.sel % NTRK]))
            *lane = pk & (NLANE - 1u);
    }
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        uint32_t i;
        if (!rack_track(t))
            continue;
        for (i = 0; i < RK_WIN_N; i++)                  /* the knobs -> the lane's values they show */
            rack_lane[k][rack_sel[k] % NLANE][RK_WIN(i)] = rk_stored(RK_WIN(i), t->p[P_E0 + i]);
        rack_lane[k][rack_sel[k] % NLANE][RK_DIST] = rk_stored(RK_DIST, t->p[P_DIST]);
        rack_lane[k][rack_sel[k] % NLANE][RK_CHO] = rk_stored(RK_CHO, t->p[P_CHOR]);
        if (!rk_bank) {   /* MIX's LEVEL <-> the lane's P_LN: whichever moved since the last frame (the LANES pages move P_LN) */
            int16_t *ln = &t->p[P_LN0 + rack_sel[k] % NLANE], *e = &t->p[P_E0 + RK_LEVEL];
            if (*e != rk_lastlv[k])
                *ln = (int16_t)clamp(*e, 0, 127);
            else if (*ln != *e)
                *e = *ln;
            rk_lastlv[k] = *e;
        }
        if (k == song.sel % NTRK && rack_sel[k] != *lane % NLANE) {   /* another lane: its values on the knobs */
            rack_sel[k] = (uint8_t)(*lane % NLANE);
            rack_mirror(t);
        }
    }
}

/* (Phreak 2) a lane's pattern: its own LEN / DIV / CHANCE, else the track's. Bit l of rk_own_mask: lane l plays on its own
 * (seq_lane.c); 0 on any other engine */
static uint32_t rk_lane_len(const track_t *t, uint32_t l)
{
    uint32_t v = rack_track(t) ? rack_lane[rack_ti(t)][l % NLANE][RK_LEN] : 0u;
    v = v ? v : t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u;
    return v < NSTEP ? v : NSTEP;
}
static uint32_t rk_lane_div(const track_t *t, uint32_t l)
{
    uint32_t v = rack_lane[rack_ti(t)][l % NLANE][RK_DIV];
    return v && v <= 10u ? v - 1u : (uint32_t)t->p[P_SDIV];
}
static uint32_t rk_lane_chance(const track_t *t, uint32_t l)
{
    uint32_t v = rack_lane[rack_ti(t)][l % NLANE][RK_MISS];
    return v < 100u ? 100u - v : 0u;
}
static uint32_t rk_own_mask(const track_t *t)
{
    uint32_t l, m = 0;
    const uint8_t (*k)[RK_NV] = (const uint8_t (*)[RK_NV])rack_lane[rack_ti(t)];
    if (!rack_track(t))
        return 0;
    for (l = 0; l < NLANE; l++)
        m |= (uint32_t)((k[l][RK_LEN] | k[l][RK_DIV] | k[l][RK_MISS]) != 0) << l;
    return m;
}
/* .. the four of every lane out and in (the undo copy) and cleared (a pattern load: all with the track) */
static void rk_seq_get(const track_t *t, uint8_t q[NLANE][4])
{
    uint32_t l;
    for (l = 0; l < NLANE; l++)
        memcpy(q[l], &rack_lane[rack_ti(t)][l][RK_LEN], 4);
}
static void rk_seq_put(const track_t *t, uint8_t q[NLANE][4])
{
    uint32_t l;
    for (l = 0; l < NLANE; l++)
        memcpy(&rack_lane[rack_ti(t)][l][RK_LEN], q[l], 4);
}
static void rk_seq_clear(const track_t *t)
{
    uint32_t l;
    for (l = 0; l < NLANE; l++)
        memset(&rack_lane[rack_ti(t)][l][RK_LEN], 0, 4);
}

/* the grid's lane names: the machines' */
static const char *rack_lane_name(const track_t *t, uint32_t l)
{
    return N_RACK_M[rack_m(rack_lane[rack_ti(t)][l % NLANE])];
}
static const char *rack_lane_abbr(const track_t *t, uint32_t l)
{
    return RACK_ABBR[rack_m(rack_lane[rack_ti(t)][l % NLANE])];
}

/* the labels of the selected lane's machine (engine_t.desc) */
#define RD_(l) {l, F_PCT, 0, 127, 64, 0, 0}
static const param_desc_t RD_KICK[7] = {{"FREQ", F_ENUM, 0, 47, 19, N_KICK_FREQ, 0}, RD_("DEPTH"), RD_("P.DEC"),
                                        RD_("RESO"), RD_("PUNCH"), RD_("CHAR"), RD_("RIPPLE")};   /* (Phreak 2) all of */
static const param_desc_t RD_KICKB[8] = {RD_("CLICK"), RD_("DYN"), RD_("BASS"), RD_("GAIN"), RD_("VEL"), RD_("TRACK"),
                                         RD_("DUCK"), RD_("D.REL")};                        /* KICK's, RKK's order */
static const param_desc_t RD_KICK2[4] = {RD_("P.DEC"), RD_("DRIVE"), RD_("CLICK"), RD_("DUCK")};
static const param_desc_t RD_SWEEP = RD_("SWEEP");
static const param_desc_t RD_X[7] = {RD_("SNAP"), RD_("SPRD"), RD_("BEND"), RD_("NOISE"), RD_("STRIKE"), RD_("GRIT"),
                                     RD_("XTRA")};
static const param_desc_t RD_DRUM[3] = {RD_("DRIVE"), RD_("ACC"), {"-", F_PCT, 0, 127, 0, 0, 0}};
static const param_desc_t RD_ENV[4] = {{"ATK", F_PCT, 0, 127, 0, 0, 0}, {"HOLD", F_PCT, 0, 127, 0, 0, 0},
                                       {"DEC", F_PCT, 0, 127, 127, 0, 0}, {"-", F_PCT, 0, 127, 0, 0, 0}};
static const param_desc_t RD_KX[10][5] = {        /* (Phreak 2) eng_rack_x.c's machines, from KICK3: values 3..7 */
    {RD_("SWEEP"), RD_("P.DEC"), RD_("DIST"), RD_("HOLD"), RD_("DUCK")},
    {RD_("TONE"), RD_("SNAP"), RD_("SPACE"), RD_("BEND"), RD_("DRIVE")},
    {RD_("RATIO"), RD_("FM"), RD_("RING"), RD_("F.DEC"), RD_("DRIVE")},
    {RD_("TONE"), RD_("PICK"), RD_("BEND"), RD_("BUZZ"), RD_("DRIVE")},
    {RD_("RATE"), RD_("BITS"), RD_("SWEEP"), RD_("TONAL"), RD_("CUT")},
    {RD_("FOLD"), RD_("F.DEC"), RD_("SYMM"), RD_("SWEEP"), RD_("DRIVE")},
    {RD_("SWEEP"), RD_("P.DEC"), RD_("WAVE"), RD_("W.ENV"), RD_("CLICK")},
    {RD_("SWEEP"), RD_("P.DEC"), RD_("RATIO"), RD_("FM"), RD_("F.DEC")},
    {RD_("BODY"), RD_("METAL"), RD_("COLOR"), RD_("RING"), RD_("SNAP")},
    {RD_("BODY"), RD_("CLANK"), RD_("N.LEN"), RD_("C.ATK"), RD_("DIRT")},
};
static const param_desc_t RD_NONE = {"-", F_PCT, 0, 127, 0, 0, 0};
static int rack_has_more2(uint32_t m) { return m == RM_KICK; }   /* (machines with MORE 2 / MORE 3) */
static const param_desc_t *rack_desc_at(uint32_t m, uint32_t k, uint32_t bank)   /* knob k of machine m's window bank; 0: */
{                                                                               /* the engine's own (ENG_RACK.edit) */
    if (bank) {                                      /* (Phreak 2) the second window: MORE 2 / 3, ENV */
        if (k >= 8u)
            return k < 12u ? &RD_ENV[k - 8u] : &RD_NONE;
        return m == RM_KICK ? &RD_KICKB[k] : &RD_NONE;
    }
    if (m == RM_KICK && k >= 1u && k < 8u)
        return &RD_KICK[k - 1u];
    if (k < 3u || k >= 8u)
        return 0;
    if (m >= RM_KICK3)
        return &RD_KX[m - RM_KICK3][k - 3u];
    if (m == RM_KICK2) {
        if (k == 3u)
            return &RD_SWEEP;
        return &RD_KICK2[k - 4u];
    }
    if (k == 3u)
        return 0;                                       /* (TONE) */
    if (k == 4u) {
        static const uint8_t XI[RM_COUNT] = {0, 0, 5, 0, 1, 2, 3, 3, 4, 4, 5, 6, 6};
        return &RD_X[XI[m]];
    }
    return &RD_DRUM[k - 5u];
}
static const param_desc_t *rack_desc(const track_t *t, uint32_t k)
{
    return rack_desc_at(rack_m(rack_lane[rack_ti(t)][rack_sel[rack_ti(t)] % NLANE]), k, rk_bank);
}

static drum_lane_t *rack_lanes_of(const track_t *t)
{
    return t >= &trk[0] && t < &trk[NPART] ? (drum_lane_t *)ENG_MEM(t - trk) : 0;
}
/* the lane voice v plays (its owner), 0 when it plays none any more */
static drum_lane_t *rack_lane_of(track_t *t, const voice_t *v)
{
    drum_lane_t *K = rack_lanes_of(t), *L;
    uint32_t i = (uint32_t)(v - t->v);
    if (!K || i >= NVOICE)
        return 0;
    L = &K[v->ph[2] & (NLANE - 1u)];
    return L->owner == i + 1u ? L : 0;
}
/* a lane's sounding voice, struck again (voice.c voice_alloc) */
static voice_t *rack_reuse(track_t *t, uint32_t note)
{
    drum_lane_t *K = rack_lanes_of(t);
    uint32_t lane = drum_lane(note), owner = K ? K[lane].owner : 0;
    voice_t *v;
    if (!owner || owner > NVOICE)
        return 0;
    v = &t->v[owner - 1u];
    return v->active && (v->ph[2] & (NLANE - 1u)) == lane ? v : 0;
}

/* KICK's 16 values from a lane's (Phreak 2: all of them, RKK's layout); st: the key's semitones from the lane's */
static void rack_kick_e(const uint8_t *l, int32_t st, int16_t *e)
{
    uint32_t i;
    e[0] = (int16_t)clamp(l[1] + st, 0, 47);                          /* FREQ (+ the key) */
    for (i = 1; i < 7u; i++)
        e[i] = l[i + 1u];                                            /* DEPTH P.DEC RESO PUNCH CHAR RIPPLE */
    for (i = 0; i < 8u; i++)
        e[7u + i] = l[RKK_CLICK + i];                                /* CLICK DYN BASS GAIN VEL TRACK DUCK D.REL */
    e[15] = 0;
}

/* KICK2: a sine, its pitch sweeping down from SWEEP (up to 4 octaves) in P.DEC (5 .. 200 ms), DECAY (60 .. 1500 ms to
 * -40 dB), a click of noise, DRIVE (tanh, x1 .. x8). s[0] the level (Q24), s[1] the sweep (Q24), s[2] the click
 * (Q15), s[3] its noise. (0.9.170) DRIVE from x2.5: the sine's overtones carry on small speakers, as loud as KICK */
static void k2_note_on(voice_t *v)
{
    v->s[0] = v->s[1] = KICK_E1;
    v->s[2] = 32767;
    v->s[3] = (int32_t)(v->age * 0x9E3779B9u) | 1;
    v->ph[0] = 0;
}
static __attribute__((noinline)) void k2_render(voice_t *v, const uint8_t *l, int32_t st, int32_t *out, uint32_t n,
                                                const vmod_t *m)
{
    int32_t base = clamp((31 + (l[1] - 64) * 12 / 64 + st) * 16 + (m->pitch16 - v->pitch_cur), 0, 2047);
    int32_t depth = l[3] * 768 / 127, pd = l[4], dc = l[2];
    int32_t a0 = v->s[0], a1 = a0 - a0 / kick_tau(60 + dc * dc * 1440 / (127 * 127));
    int32_t e0 = v->s[1], e1 = e0 - e0 / kick_tau(5 + pd * pd * 195 / (127 * 127));
    int32_t g = 640 + l[5] * l[5] * 1408 / (127 * 127), ck = l[6] * 258, ce = v->s[2], velamp = (v->vel ? v->vel : 100) * 258;
    uint32_t inc0 = pitch_inc((uint32_t)clamp(base + ((depth * (e0 >> 12)) >> 12), 0, 2047));
    uint32_t inc1 = pitch_inc((uint32_t)clamp(base + ((depth * (e1 >> 12)) >> 12), 0, 2047)), ph = v->ph[0], inc = inc0, i;
    int32_t dinc = ((int32_t)(inc1 >> 1) - (int32_t)(inc0 >> 1)) >> (CTL_LOG2 - 1);
    v->s[0] = a1;
    v->s[1] = e1;
    for (i = 0; i < n; i++) {
        int32_t amp = (a0 + (((a1 - a0) >> CTL_LOG2) * (int32_t)i)) >> 9, x = mulq15(sine_i(ph), amp);
        if (ck && ce > 16) {
            x += mulq15((int32_t)(noise32(&v->s[3]) >> 17) - 16384, mulq15(ce, ck));
            ce -= ce >> 5;
        }
        x = vf_tanh((x * g) >> 8);
        out[i] += voice_amp(mulq15(x, velamp), m, i) * 7 >> 2;
        ph += inc;
        inc += (uint32_t)dinc;
    }
    v->ph[0] = ph;
    v->s[2] = ce;
}

#include "eng_rack_x.c"                       /* (Phreak 2) KICK3 SNAR2 METAL STRNG CRUSH FOLD */

static void rack_note_on(track_t *t, voice_t *v)
{
    drum_lane_t *K = rack_lanes_of(t), *L;
    uint32_t i = (uint32_t)(v - t->v), lane, m, n, ti = rack_ti(t);
    uint8_t lb[RK_NV];
    const uint8_t *l;
    int32_t st = 0;
    if (!K || i >= NVOICE)
        return;
    lane = drum_lane(v->note);
    {
        uint32_t nn = v->note >= 35u && v->note <= 81u ? v->note : 36u + (v->note + 120u - 36u) % 12u;
        st = DRUM_GM[nn - 35u][1] - DRUM_GM[DRUM_LANE_NOTE[lane] - 35u][1];   /* (the lane's note: 0) */
    }
    rk_lock_take(ti, lane);                              /* (Phreak 2) the step's locks, or none */
    l = rk_eff(ti, lane, lb);
    m = rack_m(l);
    L = &K[v->ph[2] & (NLANE - 1u)];
    if (L->owner == i + 1u)                              /* this voice played another lane: it stops there */
        L->owner = 0;
    L = &K[lane];
    L->st = (int8_t)st;
    L->owner = (uint8_t)(i + 1u);
    v->ph[2] = lane | m << 8;
    rk_fenv[ti % NTRK][lane] = 1 << 24;               /* (Phreak 2) its filter's envelope from the top */
    rk_at[ti % NTRK][lane] = 0;                       /* .. its level envelope from the start */
    v->env_out = v->vel * 258;
    v->env = 1 << 24;
    if (rm_drum(m)) {
        uint32_t role = RM_ROLE[m];
        if (L->role != role || L->v.type != dv_run_type(role)) {   /* another drum on this lane: from rest */
            dv_init(&L->v, role);
            L->key.type = 0xFF;
            L->role = (uint8_t)role;
        }
        dv_trigger(&L->v);
        if (m == RM_HATC)                                /* a closed hat chokes the open ones */
            for (n = 0; n < NLANE; n++)
                if (K[n].role == RM_ROLE[RM_HATO] && K[n].v.live)
                    dv_choke(&K[n].v);
    } else {
        L->role = 0xFF;
        if (m == RM_KICK) {
            int32_t a = t->p[P_ATK];
            t->p[P_ATK] = 0;                             /* (the ring's ADSR: none, kick_adsr) */
            kick_note_on(t, v);
            t->p[P_ATK] = (int16_t)a;
            if (!l[RKK_DUCK])                            /* (kick_note_on's DUCK: the lane's) */
                kick_duck_hit &= (uint8_t)~(1u << (t - trk));
        } else {
            if (rm_x(m))
                rx_note_on(v, m);
            else
                k2_note_on(v);
            if (l[7] && m != RM_KICK2 && m != RM_KICK3)  /* (value 7: only the kicks' is DUCK) */
                return;
            if (l[7] && t < &trk[NPART])
                kick_duck_hit |= (uint8_t)(1u << (t - trk));
        }
        if (t < &trk[NPART] && (!rm_x(m) || m == RM_KICK3))
            rack_duck[t - trk] = m == RM_KICK ? l[RKK_DUCK] : l[7];
    }
}

static int32_t rack_amp(track_t *t, voice_t *v, int32_t adsr)
{
    const drum_lane_t *L = rack_lane_of(t, v);
    uint32_t m = (v->ph[2] >> 8) % RM_COUNT;
    (void)adsr;
    if (!v->active)
        return 0;
    if (!L || (rm_drum(m) ? (!L->v.live && !L->v.trig) : v->s[m == RM_KICK ? 1 : 0] < (KICK_E1 >> 13))) {
        v->active = v->gate = 0;
        v->stage = 0;
        v->env = 0;
        return 0;
    }
    v->env = 1 << 24;
    return 32767;
}

/* (Phreak 2) the lanes' own FILTER and MIX: each voice renders into tb, then its lane's filter (vfilt.c vf_run on the
 * lane's values), and it goes into the part's buffer (out: the mid) with its PAN's side in rk_side and its sends in
 * rk_dly / rk_rev; fx.c mix_part adds those (a part at a time, on one core: a buffer each) */
static void rack_bus_clear(uint32_t ti)             /* (mix_part: before the part renders) */
{
    ti %= NTRK;
    if (rk_used[ti]) {
        memset(rk_side[ti], 0, sizeof rk_side[ti]);
        memset(rk_dly[ti], 0, sizeof rk_dly[ti]);
        memset(rk_rev[ti], 0, sizeof rk_rev[ti]);
        memset(rk_cho[ti], 0, sizeof rk_cho[ti]);
        rk_used[ti] = 0;
    }
}
static __attribute__((noinline)) void rack_post(uint32_t ti, uint32_t lane, const uint8_t *l, int32_t *tb, int32_t *out,
                                                uint32_t n)
{
    uint32_t i;
    int32_t pan = (int32_t)l[RK_PAN] - 64, d = l[RK_DLY] * 258, r = l[RK_REV] * 258;
    int32_t c = clamp(l[RK_CHO] + rk_mdc[ti][1], 0, 127) * 258, ds = clamp(l[RK_DIST] + rk_mdc[ti][0], 0, 127);
    int32_t gl = 4096 - (pan > 0 ? pan * 64 : 0), gr = 4096 + (pan < 0 ? pan * 64 : 0);
    int32_t mid = (gl + gr) >> 1, sd = (gl - gr) >> 1;
    if (l[RK_FTYPE] != VF_OFF && l[RK_FTYPE] < VF_NTYPE) {   /* FILTER: vf_run with the lane's values */
        int16_t *fp = rk_vfp[ti];
        int32_t e = rk_fenv[ti][lane];
        fp[VF_TYPE] = l[RK_FTYPE];
        fp[VF_CUT] = l[RK_CUT];
        fp[VF_RESO] = l[RK_RES];
        fp[VF_ENVAMT] = (int16_t)((int32_t)l[RK_FENV] - 64);
        fp[VF_DRIVE] = 0;
        vf_run(fp, vf_cut(fp, e, 0), rk_fst[ti][lane], tb, n, 256);
        rk_fenv[ti][lane] = e - (e >> 5);           /* (~25 ms) */
    }
    if (ds)                                          /* DST: after the filter, as a synth track's */
        dist_run(ds, rk_dst[ti][lane], tb, n);
    if (!sd && !d && !r && !c) {
        for (i = 0; i < n; i++)
            out[i] += tb[i];
        return;
    }
    rk_used[ti] = 1;
    for (i = 0; i < n; i++) {
        int32_t x = tb[i];
        out[i] += (x * mid) >> 12;
        rk_side[ti][i] += (x * sd) >> 12;
        if (d)
            rk_dly[ti][i] += mulq15(x, d);
        if (r)
            rk_rev[ti][i] += mulq15(x, r);
        if (c)
            rk_cho[ti][i] += mulq15(x, c);
    }
}

static __attribute__((noinline)) void rack_voice(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m,
                                                 const uint8_t *l, int32_t lv)
{
    drum_lane_t *L = rack_lane_of(t, v);
    uint32_t lane = v->ph[2] & (NLANE - 1u), mc = (v->ph[2] >> 8) % RM_COUNT, i;
    int32_t y[CTL], mb[CTL];
    vmod_t ml = *m;
    if (!L)
        return;
    if (n > CTL)
        n = CTL;
    if (lv < 127 && mc != RM_KICK) {                     /* the lane's LEVEL (square law), as DRUM's */
        int32_t gl = lv * lv * 2 + (lv * lv >> 6);
        ml.amp0 = (m->amp0 >> 4) * gl >> 11;
        ml.amp1 = (m->amp1 >> 4) * gl >> 11;
    }
    if ((drum_mute[(uint32_t)(t - trk) % NPART] >> lane) & 1u) {   /* (a muted lane rings on unheard) */
        static int32_t sink[CTL];
        out = sink;
        memset(sink, 0, sizeof sink);
    }
    if (mc == RM_KICK) {
        int16_t e[16];
        int16_t sus = t->p[P_SUS];
        rack_kick_e(l, L->st, e);
        t->p[P_SUS] = 127;                               /* (the track's ADSR: none on a lane, its ENV is its own) */
        memset(y, 0, sizeof y);
        kick_render_e(t, v, y, n, m, e, 100);
        t->p[P_SUS] = sus;
        kick_comp(&rk_kp[rack_ti(t)][lane], e, y, 0, n);   /* DYN BASS GAIN, then the lane's LEVEL: it does not drive them */
        lv = lv < 127 ? lv * lv * 2 + (lv * lv >> 6) : 32768;   /* (32768: as it is; one loop for both) */
        for (i = 0; i < n; i++)
            out[i] += mulq15(y[i], lv);
        return;
    }
    if (mc == RM_KICK2) {
        k2_render(v, l, L->st, out, n, &ml);
        return;
    }
    if (rm_x(mc)) {
        rx_render(mc, v, l, L->st, out, n, &ml);
        return;
    }
    {
        dv_param_t k;
        int32_t acc = clamp(l[6] * v->vel * 4, 0, 65536), drv = l[5], g = 0, mk = 0;
        dv_default(&k, L->role);
        k.tune = (int16_t)(L->st * 16 + (l[1] - 64) * 3);
        k.decay = (uint8_t)clamp(k.decay + l[2] - 64, 0, 127);
        k.tone = (uint8_t)clamp(k.tone + l[3] - 64, 0, 127);
        k.extra = (uint8_t)clamp(k.extra + l[4] - 64, 0, 127);
        k.accent = (uint8_t)clamp(acc >> 9, 0, 127);
        if (((const uint32_t *)&k)[0] != ((const uint32_t *)&L->key)[0] ||
            ((const uint32_t *)&k)[1] != ((const uint32_t *)&L->key)[1]) {
            dv_setup(&L->c, &k);
            L->key = k;
            if (dv_uses_metal(L->c.type))
                dv_metal_tune(&L->mb, &L->c);
        }
        if (dv_uses_metal(L->c.type) && (L->v.live || L->v.trig))
            dv_metal_run(&L->mb, mb, n);
        dv_run(&L->c, &L->v, mb, y, n);
        if (drv > 0) {
            g = 4096 + drv * 3 * 4096 / 127;
            mk = (int32_t)((19661u << 15) / (uint32_t)softclip((19661 * g) >> 12));
        }
        for (i = 0; i < n; i++) {
            int32_t s = y[i];
            if (g)
                s = (softclip((s * g) >> 12) * mk) >> 15;
            out[i] += voice_amp(soft_knee(s + (s >> 2), 24000), &ml, i) << 1;
        }
    }
}

/* (Phreak 2) a lane's level envelope (the ENV key on a D track): ATK 0 .. 1 s up, HOLD 0 .. 2 s at the top, then DEC
 * 10 ms .. 3 s to -60 dB (127: no decay, the machine's own); Q15 at t samples after the hit */
static int32_t rack_amp_env(const uint8_t *l, uint32_t t)
{
    uint32_t a = l[RK_ATK], h = l[RK_HOLD], d = l[RK_ADEC];
    uint32_t as = a * a * 4410u / 16129u * 10u, hs = h * h * 8820u / 16129u * 10u, ts, z;
    int32_t g;
    if (t < as)
        return (int32_t)((uint64_t)t * 32767u / as);
    if (d >= 127u || t < as + hs)
        return 32767;
    ts = (441u + d * d * 132300u / 16129u) / 7u;          /* tau (samples): DEC to -60 dB in ~6.9 tau */
    z = (uint32_t)((uint64_t)(t - as - hs) * 369u / (ts ? ts : 1u));   /* log2 of the fall, Q8 */
    if (z >= 15u << 8)
        return 0;
    g = 32767 >> (z >> 8);
    {   /* 2^-f ~ 1 - 0.6564 f + 0.1564 f^2 (exact at 0 and 1: no step from octave to octave) */
        int32_t q = (int32_t)(z & 255u), m = 65536 - ((43017 * q) >> 8) + ((10250 * q * q) >> 16);
        return (g * m) >> 16;
    }
}
static int rack_amp_on(const uint8_t *l) { return l[RK_ATK] || l[RK_ADEC] < 127u; }

/* a lane's voice: straight into the part's buffer when its FILTER is OFF, its PAN centre, its sends 0 and its ENV
 * none (no cost); else through rack_post (its ENV first) */
static __attribute__((noinline)) void rack_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = rack_ti(t), lane = v->ph[2] & (NLANE - 1u);
    uint8_t lb[RK_NV];
    const uint8_t *l = rk_eff(ti, lane, lb);             /* (its locks in) */
    int32_t tb[CTL], lv = clamp((rk_lkm[ti][lane] >> RK_LEVEL) & 1u ? l[RK_LEVEL] : t->p[P_LN0 + lane], 0, 127);
    if (n > CTL)
        n = CTL;
    if ((l[RK_FTYPE] == VF_OFF || l[RK_FTYPE] >= VF_NTYPE) && l[RK_PAN] == 64u && !l[RK_DLY] && !l[RK_REV] &&
        l[RK_DIST] + rk_mdc[ti][0] <= 0 && l[RK_CHO] + rk_mdc[ti][1] <= 0 && !rack_amp_on(l)) {
        rack_voice(t, v, out, n, m, l, lv);
        rk_at[ti][lane] += n;
        return;
    }
    memset(tb, 0, n * sizeof tb[0]);
    rack_voice(t, v, tb, n, m, l, lv);
    if (rack_amp_on(l)) {                                /* ENV: the level over the block, a straight line */
        uint32_t i, t0 = rk_at[ti][lane];
        int32_t g0 = rack_amp_env(l, t0), g1 = rack_amp_env(l, t0 + n);
        for (i = 0; i < n; i++)
            tb[i] = mulq16(tb[i], (uint32_t)(g0 + (g1 - g0) * (int32_t)i / (int32_t)n) << 1);   /* (no 64-bit multiply: */
                                                         /* bsp/docs/CPU.md) */
    }
    rk_at[ti][lane] += n;
    rack_post(ti, lane, l, tb, out, n);
}

/* the kits; e: the first lane's values (rack_kit_load puts the kit's, then mirrors the selected lane) */
static const preset_t RACK_PRESETS[] = {
    {"RACK KIT", {RM_KICK, 64, 72, 70, 62, 56, 24, 0}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 0), PAT(12)},   /* (the */
    {"DUB KIT", {RM_KICK, 60, 88, 44, 30, 32, 6, 0}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 0), PAT(12)},    /* sends: */
    {"HARD KIT", {RM_KICK2, 66, 56, 84, 30, 90, 70, 0}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 0), PAT(12)},  /* none, dry) */
    {"STEEL KIT", {RM_KICK3, 66, 56, 70, 30, 70, 30, 0}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 0), PAT(12)},   /* (Phreak 2: the */
    {"CRUSH KIT", {RM_KICK2, 62, 60, 64, 36, 90, 50, 0}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 0), PAT(12)},   /* newer machines) */
};
_Static_assert(sizeof RACK_PRESETS / sizeof RACK_PRESETS[0] == RACK_NKIT, "a kit a preset");

static const engine_t ENG_RACK = {
    .name = "RACK",
    .page_title = {"SOUND", "MORE", "FILTER", "MIX"},   /* (Phreak 2: a D track's pages) */
    .edit = {
        {"MCHN", F_ENUM, 0, RM_COUNT - 1, 0, N_RACK_M, 0},   /* ("MACHINE" does not fit a card: MACHI...) */
        {"TUNE", F_PCT, 0, 127, 64, 0, 0},
        {"DECAY", F_PCT, 0, 127, 64, 0, 0},
        {"TONE", F_PCT, 0, 127, 64, 0, 0},
        {"X1", F_PCT, 0, 127, 64, 0, 0},
        {"X2", F_PCT, 0, 127, 0, 0, 0},
        {"X3", F_PCT, 0, 127, 100, 0, 0},
        {"X4", F_PCT, 0, 127, 0, 0, 0},
        {"TYPE", F_ENUM, 0, VF_NTYPE - 1, VF_OFF, N_VF_TYPE, 0},   /* (Phreak 2) FILTER: the lane's (vfilt.c) */
        {"CUTOFF", F_CUTOFF, 0, 127, 127, 0, 0},
        {"RESO", F_PCT, 0, 127, 0, 0, 0},
        {"ENV", F_BIPCT, -64, 63, 0, 0, 0},
        {"LEVEL", F_PCT, 0, 127, 100, 0, 0},                       /* MIX: LEVEL (the lane's P_LN), PAN, sends */
        {"PAN", F_BIPCT, -64, 63, 0, 0, 0},
        {"DLY", F_PCT, 0, 127, 0, 0, 0},
        {"REV", F_PCT, 0, 127, 0, 0, 0},
    },
    .presets = RACK_PRESETS,
    .npresets = NELEM(RACK_PRESETS),
    .note_on = rack_note_on,
    .render = rack_render,
    .amp = rack_amp,
    .desc = rack_desc,
    .knob = {P_E1, P_E2, P_E3, P_E4},
    .poly = NLANE,
    .oneshot = 1,
    .keys = drum_keys,
    .mem = sizeof(drum_lane_t) * DV_NLANE,
};

static const param_desc_t RK_FXD[2] = {{"DST", F_PCT, 0, 127, 0, 0, 0}, {"CHO", F_PCT, 0, 127, 0, 0, 0}};
/* (Phreak 2) the card of lane l's value i (0..28) on a step it may be locked on (s; NSTEP: none): its machine's there,
 * 0 = the machine has none */
static const param_desc_t *rk_lock_desc(const track_t *t, uint32_t l, uint32_t s, uint32_t i)
{
    const param_desc_t *d;
    uint32_t m = rack_m(rack_lane[rack_ti(t)][l % NLANE]), j, key = LLK_KEY(rack_ti(t), l % NLANE, s, 0);
    for (j = 0; i && s < NSTEP && j < motion.lkn; j++)
        if (motion.lk[j] == key && motion.lv[j] < RM_COUNT)
            m = motion.lv[j];
    if (i >= RK_LEN)
        return 0;
    if (i >= RK_DIST)
        return &RK_FXD[i - RK_DIST];                  /* (FX's) */
    d = rack_desc_at(m, i & 15u, i >> 4);
    d = d ? d : &ENG_RACK.edit[i];
    return d->label && d->label[0] != '-' ? d : 0;
}

#include "eng_rack_snd.c"                     /* (Phreak 2) the machines' sounds: the sound browser of a D track */
