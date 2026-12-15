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
 * DUCK (KICK, KICK2): the other parts pulled down at the lane's hits (fx.c duck_tick; D.REL ~290 ms). LEVEL: the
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
       RM_CLAVE, RM_COUNT };
#define RK_NV 16u
/* (Phreak 2) a lane's values 8..15: its FILTER page (8 TYPE as vfilt.c's, 9 CUT, 10 RES, 11 ENV + 64) and MIX page (12
 * LEVEL: not stored here, the part's P_LN0 + lane; 13 PAN + 64, 14 DLY, 15 REV) */
enum { RK_FTYPE = 8, RK_CUT, RK_RES, RK_FENV, RK_LEVEL, RK_PAN, RK_DLY, RK_REV };
#define RKX , VF_OFF, 127, 0, 64, 0, 64, 0, 16       /* (the kits' lanes: filter open, centre; their sends: */
#define RKX_DUB , VF_OFF, 127, 0, 64, 0, 64, 30, 30  /* the kit's own, the track's DLY / REV were before) */
#define RKX_HARD , VF_OFF, 127, 0, 64, 0, 64, 0, 10
static const char *const N_RACK_M[RM_COUNT] = {"KICK", "KICK2", "808", "SNARE", "CLAP", "TOM", "HAT C", "HAT O",
                                               "CYM", "BELL", "RIM", "CONGA", "CLAVE"};
static const char *const RACK_ABBR[RM_COUNT] = {"BD", "B2", "88", "SD", "CP", "TM", "CH", "OH", "CY", "CB", "RS",
                                                "CG", "CL"};
static const uint8_t RM_ROLE[RM_COUNT] = {0, 0, DVT_ROUND, DVT_SNARE, DVT_CLAP, DVT_TOM, DVT_HATC, DVT_HATO, DVT_CYM,
                                          DVT_BELL, DVT_RIM, DVT_CONGA, DVT_CLAVE};
static uint8_t rack_lane[NTRK][NLANE][RK_NV];   /* each track's lanes (a RACK track's; the others keep the default) */
static uint8_t rack_sel[NTRK];                  /* the lane P_E0..P_E7 mirror */
static volatile uint8_t rack_pick;              /* seq.c: a key played on a RACK track: 0x80 | its lane */
static uint8_t rack_duck[NPART];                /* the part's DUCK at its last kick hit (fx.c duck_tick) */
/* (Phreak 2) the lanes' FILTER and MIX (rack_post) */
static int32_t rk_side[NTRK][CTL], rk_dly[NTRK][CTL], rk_rev[NTRK][CTL];
static int32_t rk_fst[NTRK][NLANE][4];              /* the lanes' filter states */
static int32_t rk_fenv[NTRK][NLANE];                /* their filter envelopes (Q24; a hit: the top, then down) */
static int16_t rk_vfp[NTRK][P_E15 + 1];             /* vf_run's parameters (VF_TYPE .. VF_REL), the lane's */
static uint8_t rk_used[NTRK];                       /* something went into rk_side / rk_dly / rk_rev this block */
static int16_t rk_lastlv[NTRK];                     /* MIX's LEVEL as last mirrored (rack_ui_sync) */

static int rack_track(const track_t *t) { return t->engine == ENGI_RACK || t->eng_req == ENGI_RACK; }
static uint32_t rack_ti(const track_t *t) { return (uint32_t)(t - trk) % NTRK; }
static uint32_t rack_m(const uint8_t *l) { return l[0] < RM_COUNT ? l[0] : 0u; }
static int rm_drum(uint32_t m) { return m >= RM_808; }

/* the kits (RACK's presets): 8 lanes of {MACHINE, TUNE, DECAY, TONE, 4..7} */
typedef struct { uint8_t l[NLANE][RK_NV]; } rack_kit_t;
static const rack_kit_t RACK_KITS[] = {
    {{{RM_KICK, 64, 72, 70, 62, 56, 24, 0 RKX}, {RM_SNARE, 64, 64, 64, 64, 0, 100, 0 RKX}, {RM_CLAP, 64, 64, 64, 64, 0, 100, 0 RKX},
      {RM_HATC, 64, 48, 70, 64, 0, 100, 0 RKX}, {RM_HATO, 64, 70, 70, 64, 0, 100, 0 RKX}, {RM_TOM, 58, 64, 64, 40, 0, 100, 0 RKX},
      {RM_KICK2, 64, 64, 60, 40, 30, 40, 0 RKX}, {RM_CYM, 64, 64, 64, 64, 0, 100, 0 RKX}}},           /* RACK KIT */
    {{{RM_KICK, 60, 88, 44, 30, 32, 6, 0 RKX_DUB}, {RM_SNARE, 60, 80, 52, 48, 0, 100, 0 RKX_DUB}, {RM_RIM, 64, 64, 64, 64, 0, 100, 0 RKX_DUB},
      {RM_HATC, 60, 52, 54, 64, 0, 100, 0 RKX_DUB}, {RM_HATO, 60, 96, 54, 64, 0, 100, 0 RKX_DUB}, {RM_CONGA, 60, 70, 64, 40, 0, 100, 0 RKX_DUB},
      {RM_808, 52, 90, 64, 56, 0, 100, 0 RKX_DUB}, {RM_BELL, 64, 80, 60, 64, 0, 100, 0 RKX_DUB}}},           /* DUB KIT */
    {{{RM_KICK2, 66, 56, 84, 30, 90, 70, 0 RKX_HARD}, {RM_SNARE, 66, 52, 80, 84, 40, 110, 0 RKX_HARD}, {RM_CLAP, 66, 52, 76, 72, 30, 110, 0 RKX_HARD},
      {RM_HATC, 66, 30, 84, 80, 20, 110, 0 RKX_HARD}, {RM_HATO, 66, 56, 84, 80, 20, 110, 0 RKX_HARD}, {RM_TOM, 66, 52, 70, 60, 40, 110, 0 RKX_HARD},
      {RM_KICK, 62, 60, 78, 96, 72, 50, 0 RKX_HARD}, {RM_CYM, 66, 56, 76, 64, 20, 110, 0 RKX_HARD}}},          /* HARD KIT */
};
#define RACK_NKIT (sizeof RACK_KITS / sizeof RACK_KITS[0])

static void rack_kit_put(uint32_t ti, uint32_t kit)
{
    memcpy(rack_lane[ti % NTRK], RACK_KITS[kit % RACK_NKIT].l, sizeof rack_lane[0]);
}
static void rack_init(void)                     /* power-on: every track the first kit */
{
    uint32_t k;
    for (k = 0; k < NTRK; k++) {
        rack_kit_put(k, 0);
        rack_sel[k] = 0;
    }
}
/* a lane's stored value (0..127) <-> what its knob shows (ENV and PAN -64..63) */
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
/* P_E0..P_E15 <- the selected lane */
static void rack_mirror(track_t *t)
{
    uint32_t ti = rack_ti(t), i, ln = rack_sel[ti] % NLANE;
    for (i = 0; i < RK_NV; i++)
        t->p[P_E0 + i] = rk_shown(i, rack_lane[ti][ln][i]);
    t->p[P_E0 + RK_LEVEL] = t->p[P_LN0 + ln];         /* (MIX's LEVEL: the lane's level, P_LN) */
    rk_lastlv[ti] = t->p[P_E0 + RK_LEVEL];
}
/* a RACK preset: its kit into the track's lanes (ui.c apply_preset_to) */
static void rack_kit_load(track_t *t, uint32_t kit)
{
    rack_kit_put(rack_ti(t), kit);
    rack_mirror(t);
}
/* the main loop, every frame: the selected track's lane follows ui.lane (and a key played on it); the knobs' values
 * (P_E0..P_E7) go to the lane they show */
static void rack_ui_sync(uint32_t *lane)
{
    uint32_t k, pk = rack_pick;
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
        for (i = 0; i < RK_NV; i++)                     /* the knobs -> the lane they show */
            rack_lane[k][rack_sel[k] % NLANE][i] = rk_stored(i, t->p[P_E0 + i]);
        {   /* MIX's LEVEL <-> the lane's P_LN: whichever moved since the last frame (the LANES pages move P_LN) */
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
static const param_desc_t RD_KICK[4] = {RD_("PUNCH"), RD_("CHAR"), RD_("CLICK"), RD_("DUCK")};
static const param_desc_t RD_KICK2[4] = {RD_("P.DEC"), RD_("DRIVE"), RD_("CLICK"), RD_("DUCK")};
static const param_desc_t RD_SWEEP = RD_("SWEEP");
static const param_desc_t RD_X[7] = {RD_("SNAP"), RD_("SPRD"), RD_("BEND"), RD_("NOISE"), RD_("STRIKE"), RD_("GRIT"),
                                     RD_("XTRA")};
static const param_desc_t RD_DRUM[3] = {RD_("DRIVE"), RD_("ACC"), {"-", F_PCT, 0, 127, 0, 0, 0}};
static const param_desc_t *rack_desc(const track_t *t, uint32_t k)
{
    uint32_t m = rack_m(rack_lane[rack_ti(t)][rack_sel[rack_ti(t)] % NLANE]);
    if (k < 3u || k >= 8u)
        return 0;
    if (m == RM_KICK || m == RM_KICK2) {
        if (k == 3u)
            return &RD_SWEEP;
        return m == RM_KICK ? &RD_KICK[k - 4u] : &RD_KICK2[k - 4u];
    }
    if (k == 3u)
        return 0;                                       /* (TONE) */
    if (k == 4u) {
        static const uint8_t XI[RM_COUNT] = {0, 0, 5, 0, 1, 2, 3, 3, 4, 4, 5, 6, 6};
        return &RD_X[XI[m]];
    }
    return &RD_DRUM[k - 5u];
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

/* KICK's 16 values from a lane's (the rest: KICK's TECHNO) */
static void rack_kick_e(const uint8_t *l, int32_t st, int16_t *e)
{
    static const int16_t TECHNO[16] = {19, 70, 28, 56, 62, 56, 0, 24, 85, 55, 44, 64, 0, 0, 64, 0};
    memcpy(e, TECHNO, sizeof TECHNO);
    e[0] = (int16_t)clamp(19 + (l[1] - 64) * 12 / 64 + st, 0, 47);   /* TUNE: FREQ +-12 semitones around G1 */
    e[3] = (int16_t)clamp(l[2] - 8, 0, 127);                         /* DECAY: RESO */
    e[1] = (int16_t)clamp(l[3] + 6, 0, 127);                         /* SWEEP: DEPTH */
    e[4] = l[4];                                                     /* PUNCH */
    e[5] = l[5];                                                     /* CHAR */
    e[7] = l[6];                                                     /* CLICK */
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

static void rack_note_on(track_t *t, voice_t *v)
{
    drum_lane_t *K = rack_lanes_of(t), *L;
    uint32_t i = (uint32_t)(v - t->v), lane, m, n, ti = rack_ti(t);
    const uint8_t *l;
    int32_t st = 0;
    if (!K || i >= NVOICE)
        return;
    lane = drum_lane(v->note);
    {
        uint32_t nn = v->note >= 35u && v->note <= 81u ? v->note : 36u + (v->note + 120u - 36u) % 12u;
        st = DRUM_GM[nn - 35u][1] - DRUM_GM[DRUM_LANE_NOTE[lane] - 35u][1];   /* (the lane's note: 0) */
    }
    l = rack_lane[ti][lane];
    m = rack_m(l);
    L = &K[v->ph[2] & (NLANE - 1u)];
    if (L->owner == i + 1u)                              /* this voice played another lane: it stops there */
        L->owner = 0;
    L = &K[lane];
    L->st = (int8_t)st;
    L->owner = (uint8_t)(i + 1u);
    v->ph[2] = lane | m << 8;
    rk_fenv[ti % NTRK][lane] = 1 << 24;               /* (Phreak 2) its filter's envelope from the top */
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
                if (rack_m(rack_lane[ti][n]) == RM_HATO && K[n].v.live)
                    dv_choke(&K[n].v);
    } else {
        L->role = 0xFF;
        if (m == RM_KICK) {
            int32_t a = t->p[P_ATK];
            t->p[P_ATK] = 0;                             /* (the ring's ADSR: none, kick_adsr) */
            kick_note_on(t, v);
            t->p[P_ATK] = (int16_t)a;
            if (!l[7])                                   /* (kick_note_on's DUCK: the lane's) */
                kick_duck_hit &= (uint8_t)~(1u << (t - trk));
        } else {
            k2_note_on(v);
            if (l[7] && t < &trk[NPART])
                kick_duck_hit |= (uint8_t)(1u << (t - trk));
        }
        if (t < &trk[NPART])
            rack_duck[t - trk] = l[7];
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
        rk_used[ti] = 0;
    }
}
static __attribute__((noinline)) void rack_post(uint32_t ti, uint32_t lane, const uint8_t *l, int32_t *tb, int32_t *out,
                                                uint32_t n)
{
    uint32_t i;
    int32_t pan = (int32_t)l[RK_PAN] - 64, d = l[RK_DLY] * 258, r = l[RK_REV] * 258;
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
    if (!sd && !d && !r) {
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
    }
}

static __attribute__((noinline)) void rack_voice(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    drum_lane_t *L = rack_lane_of(t, v);
    uint32_t lane = v->ph[2] & (NLANE - 1u), mc = (v->ph[2] >> 8) % RM_COUNT, i;
    const uint8_t *l = rack_lane[rack_ti(t)][lane];
    int32_t lv = clamp(t->p[P_LN0 + lane], 0, 127), y[CTL], mb[CTL];
    vmod_t ml = *m;
    if (!L)
        return;
    if (n > CTL)
        n = CTL;
    if (lv < 127) {                                      /* the lane's LEVEL (square law), as DRUM's */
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
        rack_kick_e(l, L->st, e);
        kick_render_e(t, v, out, n, &ml, e, 100);
        return;
    }
    if (mc == RM_KICK2) {
        k2_render(v, l, L->st, out, n, &ml);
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

/* a lane's voice: straight into the part's buffer when its FILTER is OFF, its PAN centre and its sends 0 (no cost);
 * else through rack_post */
static __attribute__((noinline)) void rack_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = rack_ti(t), lane = v->ph[2] & (NLANE - 1u);
    const uint8_t *l = rack_lane[ti][lane];
    int32_t tb[CTL];
    if (n > CTL)
        n = CTL;
    if ((l[RK_FTYPE] == VF_OFF || l[RK_FTYPE] >= VF_NTYPE) && l[RK_PAN] == 64u && !l[RK_DLY] && !l[RK_REV]) {
        rack_voice(t, v, out, n, m);
        return;
    }
    memset(tb, 0, n * sizeof tb[0]);
    rack_voice(t, v, tb, n, m);
    rack_post(ti, lane, l, tb, out, n);
}

/* the kits; e: the first lane's values (rack_kit_load puts the kit's, then mirrors the selected lane) */
static const preset_t RACK_PRESETS[] = {
    {"RACK KIT", {RM_KICK, 64, 72, 70, 62, 56, 24, 0}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 0), PAT(12)},   /* (the */
    {"DUB KIT", {RM_KICK, 60, 88, 44, 30, 32, 6, 0}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 0), PAT(12)},    /* sends: */
    {"HARD KIT", {RM_KICK2, 66, 56, 84, 30, 90, 70, 0}, {0, 100, 127, 100}, 0, 0, FX(16, 0, 0, 0), PAT(12)},  /* the lanes') */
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
