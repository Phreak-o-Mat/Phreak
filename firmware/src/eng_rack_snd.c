/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Phreak-o-Mat */
/* (Phreak 2) The sounds of RACK's machines, one list machine by machine in RM_ORDER's order (included by eng_rack.c): the PRESETS knob and
 * page of a D track (ui.c preset_step, ui_graph.c). A sound is a lane's MACHINE and its values; loading one sets the
 * lane's FILTER OFF and its ENV to none (it sounds as designed) and leaves its MIX (LEVEL PAN DLY REV), its LENGTH and its
 * locks alone. KICK's are the KICK engine's presets, every value of them. Dry, as the kits. */
typedef struct {
    const char *name;
    uint8_t m, v[7];                                /* MACHINE, values 1..7 (TUNE DECAY and the machine's own) */
} rk_snd_t;
#define S_(m, n, a, b, c, d, e, f, g) {n, m, {a, b, c, d, e, f, g}}
static const rk_snd_t RK_SND[] = {                  /* (KICK's, in front of these: KICK_PRESETS) */
    /*                         TUNE DEC SWEEP P.DEC DRIVE CLICK DUCK */
    S_(RM_KICK2, "CLEAN",        64, 64, 60, 36, 20, 24, 0),
    S_(RM_KICK2, "DEEP",         54, 88, 48, 50, 16, 8, 0),
    S_(RM_KICK2, "KNOCK",        70, 44, 84, 22, 48, 60, 0),
    S_(RM_KICK2, "TIGHT",        68, 30, 72, 26, 36, 44, 0),
    S_(RM_KICK2, "LONG",         58, 112, 56, 40, 40, 20, 0),
    S_(RM_KICK2, "WARM DRV",     62, 70, 64, 40, 96, 30, 0),
    /*                         TUNE DEC SWEEP P.DEC DIST HOLD DUCK */
    S_(RM_KICK3, "HARD",         66, 56, 70, 30, 70, 30, 0),
    S_(RM_KICK3, "WAREHOUSE",    62, 74, 80, 40, 96, 40, 0),
    S_(RM_KICK3, "PEAK TIME",    68, 48, 96, 24, 54, 26, 0),
    S_(RM_KICK3, "GABBER",       72, 60, 110, 46, 127, 56, 0),
    S_(RM_KICK3, "BLOCK",        64, 24, 50, 22, 40, 60, 0),
    S_(RM_KICK3, "SOFT HARD",    62, 66, 56, 34, 20, 24, 0),
    /* (0.9.213)               TUNE DEC SWEEP P.DEC WAVE W.ENV CLICK */
    S_(RM_MORPH, "EDGE BODY",    64, 60, 80, 40, 0, 90, 20),
    S_(RM_MORPH, "TRIANGLE",     62, 64, 70, 36, 40, 0, 16),
    S_(RM_MORPH, "SAW BOOM",     58, 80, 74, 44, 80, 20, 10),
    S_(RM_MORPH, "SQUARE",       66, 50, 84, 30, 127, 0, 30),
    S_(RM_MORPH, "DEEP MORPH",   52, 96, 60, 50, 30, 50, 8),
    S_(RM_MORPH, "MORPH DRONE",  60, 127, 40, 40, 50, 0, 0),
    /*                         TUNE DEC SWEEP P.DEC RATIO FM F.DEC */
    S_(RM_FMBD, "FM CLEAN",      64, 60, 76, 34, 40, 50, 30),
    S_(RM_FMBD, "FM KNOCK",      68, 44, 90, 26, 90, 80, 20),
    S_(RM_FMBD, "FM SUB",        54, 90, 60, 44, 10, 40, 40),
    S_(RM_FMBD, "FM GROWL",      60, 76, 70, 40, 64, 110, 70),
    S_(RM_FMBD, "FM METAL",      66, 56, 80, 30, 120, 90, 24),
    S_(RM_FMBD, "FM DRONE",      58, 127, 50, 40, 40, 70, 127),
    /* Felucca's drums:        TUNE DEC TONE extra DRIVE ACC */
    S_(RM_808, "ROUND",          64, 64, 64, 64, 0, 100, 0),
    S_(RM_808, "LONG SUB",       52, 108, 56, 50, 0, 100, 0),
    S_(RM_808, "SHORT",          70, 36, 70, 70, 20, 100, 0),
    S_(RM_808, "DIRTY",          58, 84, 70, 76, 90, 110, 0),
    /* Felucca's drums:        TUNE DEC TONE extra DRIVE ACC */
    S_(RM_TOM, "TOM",            64, 64, 64, 40, 0, 100, 0),
    S_(RM_TOM, "LOW TOM",        44, 78, 56, 48, 0, 100, 0),
    S_(RM_TOM, "ELECTRIC",       70, 60, 72, 110, 30, 110, 0),
    /*                         TUNE DEC FOLD F.DEC SYMM SWEEP DRIVE */
    S_(RM_FOLD, "WEST COAST",    64, 60, 70, 46, 20, 10, 0),
    S_(RM_FOLD, "BONGO",         80, 44, 40, 24, 10, 30, 0),
    S_(RM_FOLD, "TWIST",         58, 70, 110, 70, 50, 20, 10),
    S_(RM_FOLD, "KNOCK",         44, 46, 60, 20, 0, 70, 30),
    S_(RM_FOLD, "GROWL",         36, 84, 127, 100, 70, 0, 60),
    S_(RM_FOLD, "LASER",         92, 50, 80, 60, 30, 127, 0),
    /* Felucca's drums:        TUNE DEC TONE extra DRIVE ACC */
    S_(RM_SNARE, "CLASSIC",      64, 64, 64, 64, 0, 100, 0),
    S_(RM_SNARE, "TIGHT",        72, 40, 74, 70, 20, 110, 0),
    S_(RM_SNARE, "DARK",         54, 72, 40, 52, 10, 100, 0),
    S_(RM_SNARE, "HARD",         68, 58, 82, 88, 70, 115, 0),
    /*                         TUNE DEC TONE SNAP SPACE BEND DRIVE */
    S_(RM_SNAR2, "SPACE",        64, 50, 64, 70, 70, 30, 20),
    S_(RM_SNAR2, "WIDE ROOM",    58, 60, 48, 60, 110, 20, 10),
    S_(RM_SNAR2, "SNAP",         70, 30, 84, 96, 24, 44, 30),
    S_(RM_SNAR2, "NOISE WALL",   62, 64, 70, 100, 96, 10, 90),
    S_(RM_SNAR2, "ZAP",          78, 36, 90, 40, 40, 127, 40),
    S_(RM_SNAR2, "WOOD",         74, 40, 50, 24, 30, 60, 0),
    /* (0.9.213)               TUNE DEC BODY METAL COLOR RING SNAP */
    S_(RM_MSNR, "TIN SNARE",     64, 60, 60, 90, 60, 40, 100),
    S_(RM_MSNR, "STEEL SNARE",   60, 72, 80, 110, 40, 70, 100),
    S_(RM_MSNR, "CAN",           76, 40, 40, 110, 90, 30, 40),
    S_(RM_MSNR, "CLANG SNARE",   56, 80, 60, 127, 30, 100, 50),
    S_(RM_MSNR, "TRASH",         66, 70, 40, 100, 110, 60, 127),
    S_(RM_MSNR, "RIM METAL",     70, 44, 100, 70, 70, 24, 30),
    /*                         TUNE DEC BODY CLANK N.LEN C.ATK DIRT */
    S_(RM_INDUS, "FACTORY",      64, 96, 90, 90, 80, 0, 60),
    S_(RM_INDUS, "GATED",        60, 90, 70, 50, 110, 0, 40),
    S_(RM_INDUS, "HAMMER",       56, 110, 110, 127, 0, 0, 80),
    S_(RM_INDUS, "RUST",         66, 84, 60, 80, 90, 0, 70),
    S_(RM_INDUS, "PISTON",       72, 56, 100, 60, 30, 0, 100),
    S_(RM_INDUS, "SWELL",        58, 110, 60, 110, 0, 70, 60),
    /* Felucca's drums:        TUNE DEC TONE extra DRIVE ACC */
    S_(RM_CLAP, "CLAP",          64, 64, 64, 64, 0, 100, 0),
    S_(RM_CLAP, "TIGHT",         70, 40, 72, 40, 10, 110, 0),
    S_(RM_CLAP, "WIDE",          58, 92, 58, 100, 0, 100, 0),
    S_(RM_CLAP, "CRUNCH",        66, 60, 80, 70, 90, 115, 0),
    S_(RM_HATC, "CLOSED",        64, 48, 70, 64, 0, 100, 0),
    S_(RM_HATC, "TICK",          78, 18, 90, 60, 0, 100, 0),
    S_(RM_HATC, "DARK",          50, 52, 40, 70, 0, 100, 0),
    S_(RM_HATC, "GRIT",          66, 40, 84, 100, 60, 110, 0),
    S_(RM_HATO, "OPEN",          64, 70, 70, 64, 0, 100, 0),
    S_(RM_HATO, "SIZZLE",        70, 92, 90, 90, 20, 105, 0),
    S_(RM_HATO, "SHORT",         66, 44, 76, 60, 0, 100, 0),
    S_(RM_HATO, "DARK",          50, 80, 40, 64, 0, 100, 0),
    S_(RM_CYM, "CRASH",          64, 64, 64, 64, 0, 100, 0),
    S_(RM_CYM, "RIDE",           74, 48, 56, 40, 0, 100, 0),
    S_(RM_CYM, "TRASH",          56, 56, 84, 90, 70, 110, 0),
    /*                         TUNE DEC RATE BITS SWEEP TONAL CUT */
    S_(RM_CRUSH, "BIT HAT",      64, 34, 110, 40, 0, 0, 127),
    S_(RM_CRUSH, "BIT SNARE",    64, 60, 60, 30, 40, 30, 110),
    S_(RM_CRUSH, "FALLING",      56, 84, 40, 50, 110, 20, 100),
    S_(RM_CRUSH, "ARCADE",       76, 52, 90, 60, 90, 127, 120),
    S_(RM_CRUSH, "GRAVEL",       44, 76, 20, 20, 20, 0, 90),
    S_(RM_CRUSH, "STATIC",       90, 100, 80, 10, 0, 0, 80),
    /* Felucca's drums:        TUNE DEC TONE extra DRIVE ACC */
    S_(RM_RIM, "RIM",            64, 64, 64, 64, 0, 100, 0),
    S_(RM_RIM, "LOW STICK",      44, 74, 52, 56, 0, 100, 0),
    S_(RM_RIM, "HARD RIM",       76, 52, 84, 84, 60, 115, 0),
    /*                         TUNE DEC RATIO FM RING F.DEC DRIVE */
    S_(RM_METAL, "ANVIL",        64, 62, 70, 74, 60, 40, 20),
    S_(RM_METAL, "GONG",         36, 112, 44, 60, 40, 96, 0),
    S_(RM_METAL, "PIPE",         56, 50, 52, 46, 90, 30, 10),
    S_(RM_METAL, "RAIL",         72, 70, 96, 90, 80, 70, 50),
    S_(RM_METAL, "GLASS",        92, 60, 84, 40, 10, 50, 0),
    S_(RM_METAL, "SCRAP",        50, 40, 110, 120, 100, 60, 80),
    /* Felucca's drums:        TUNE DEC TONE extra DRIVE ACC */
    S_(RM_BELL, "COWBELL",       64, 64, 64, 64, 0, 100, 0),
    S_(RM_BELL, "LOW BELL",      46, 88, 54, 56, 0, 100, 0),
    S_(RM_BELL, "CLANK",         80, 40, 84, 90, 60, 110, 0),
    S_(RM_CONGA, "CONGA",        64, 64, 64, 64, 0, 100, 0),
    S_(RM_CONGA, "LOW CONGA",    46, 76, 56, 50, 0, 100, 0),
    S_(RM_CONGA, "SLAP",         76, 40, 84, 96, 30, 110, 0),
    S_(RM_CLAVE, "CLAVE",        64, 64, 64, 64, 0, 100, 0),
    S_(RM_CLAVE, "WOODBLOCK",    44, 56, 56, 64, 0, 100, 0),
    S_(RM_CLAVE, "BLIP",         96, 30, 70, 64, 0, 100, 0),
    /*                         TUNE DEC TONE PICK BEND BUZZ DRIVE */
    S_(RM_STRNG, "PLUCK",        64, 70, 90, 80, 0, 0, 10),
    S_(RM_STRNG, "MUTED",        58, 34, 40, 60, 10, 0, 20),
    S_(RM_STRNG, "WIRE",         84, 88, 120, 110, 0, 50, 0),
    S_(RM_STRNG, "RUBBER",       44, 60, 56, 50, 70, 20, 30),
    S_(RM_STRNG, "TIN DRUM",     72, 44, 110, 120, 40, 100, 60),
    S_(RM_STRNG, "LOW STRING",   38, 100, 84, 70, 0, 30, 40),
};
#undef S_
#define RK_NKSND ((uint32_t)NELEM(KICK_PRESETS))
#define RK_NSND (RK_NKSND + (uint32_t)NELEM(RK_SND))
_Static_assert(NELEM(KICK_PRESETS) + NELEM(RK_SND) < 255u, "the sounds' numbers fit a byte");

static uint32_t rk_snd_m(uint32_t n) { return n < RK_NKSND ? RM_KICK : RK_SND[(n - RK_NKSND) % NELEM(RK_SND)].m; }
static const char *rk_snd_name(uint32_t n)
{
    return n < RK_NKSND ? KICK_PRESETS[n].name : RK_SND[(n - RK_NKSND) % NELEM(RK_SND)].name;
}
/* the first sound of machine m */
static uint32_t rk_snd_first(uint32_t m)
{
    uint32_t n;
    for (n = 0; n < RK_NSND; n++)
        if (rk_snd_m(n) == m)
            return n;
    return 0;
}
/* the sound lane l plays (its machine not turned since), RK_NSND: none of these */
static uint32_t rk_snd_of(uint32_t ti, uint32_t l)
{
    uint32_t n = rk_snd[ti % NTRK][l % NLANE];
    return n && n <= RK_NSND && rk_snd_m(n - 1u) == rack_m(rack_lane[ti % NTRK][l % NLANE]) ? n - 1u : RK_NSND;
}
static void rk_snd_clear(uint32_t ti) { memset(rk_snd[ti % NTRK], 0, sizeof rk_snd[0]); }
/* the sound's values 0..26 into v (LEVEL PAN DLY REV DST CHO untouched) */
static void rk_snd_values(uint32_t n, uint8_t *v)
{
    uint32_t i;
    for (i = RK_B1; i < RK_DIST; i++)
        v[i] = 0;
    v[0] = (uint8_t)rk_snd_m(n);
    if (n < RK_NKSND) {                             /* a KICK preset: its sixteen (rack_kick_e's order) */
        const int8_t *e = KICK_PRESETS[n].e;
        for (i = 0; i < 7u; i++)
            v[1u + i] = (uint8_t)e[i];
        for (i = 0; i < 8u; i++)
            v[RKK_CLICK + i] = (uint8_t)e[7u + i];
    } else {
        memcpy(v + 1, RK_SND[n - RK_NKSND].v, 7);
    }
    v[RK_FTYPE] = VF_OFF, v[RK_CUT] = 127, v[RK_RES] = 0, v[RK_FENV] = 64;
    v[RK_ADEC] = 127;
}
static void rk_snd_put(track_t *t, uint32_t l, uint32_t n)
{
    uint32_t ti = rack_ti(t);
    l %= NLANE;
    n %= RK_NSND;
    rk_snd_values(n, rack_lane[ti][l]);
    rk_snd[ti][l] = (uint8_t)(n + 1u);
    if (rack_sel[ti] % NLANE == l)
        rack_mirror(t);
}

/* a user preset's lanes (upreset.c): every lane's values 0..26 but LEVEL (the track's P_LN) as 7-bit fields, one after the
 * other: RK_PACK bytes */
#define RK_PACKN (RK_DIST - 1u)                     /* 26 a lane: 0..11, 13..26 */
#define RK_PACK0 ((NLANE * RK_PACKN * 7u + 7u) / 8u) /* 182: all there was up to 0.9.208 */
#define RK_PACK (RK_PACK0 + 10u)                    /* 192: (0.9.209) the lanes' DST and CHO, 14 bits a lane: 10 here, the two */
                                                    /* lowest of each in the free top bits of the lane's MCHN and TYPE */
static uint32_t rk_pack_i(uint32_t i) { return i < RK_LEVEL ? i : i + 1u; }
static uint32_t rk_pack_v(const uint8_t *l, uint32_t i)
{
    return l[i] | (!i ? (l[RK_DIST] & 3u) << 5 : i == RK_FTYPE ? (l[RK_CHO] & 3u) << 5 : 0u);
}
static void rk_lanes_pack(uint32_t ti, uint8_t *b)
{
    uint32_t l, i, j, bit = 0;
    memset(b, 0, RK_PACK);
    for (l = 0; l < NLANE; l++)
        for (i = 0; i < RK_PACKN; i++)
            for (j = 0; j < 7u; j++, bit++)
                b[bit >> 3] |= (uint8_t)(((rk_pack_v(rack_lane[ti % NTRK][l], rk_pack_i(i)) >> j) & 1u) << (bit & 7u));
    for (l = 0, bit = RK_PACK0 * 8u; l < NLANE; l++)
        for (j = 0; j < 10u; j++, bit++)
            b[bit >> 3] |= (uint8_t)((((rack_lane[ti % NTRK][l][RK_DIST] >> 2 | rack_lane[ti % NTRK][l][RK_CHO] >> 2 << 5) >> j) & 1u)
                                     << (bit & 7u));
}
static void rk_lanes_unpack(uint32_t ti, const uint8_t *b)
{
    uint32_t l, i, j, bit = 0;
    for (l = 0; l < NLANE; l++)
        for (i = 0; i < RK_PACKN; i++) {
            uint32_t x = 0, k = rk_pack_i(i);
            for (j = 0; j < 7u; j++, bit++)
                x |= (uint32_t)((b[bit >> 3] >> (bit & 7u)) & 1u) << j;
            if (!k || k == RK_FTYPE) {
                rack_lane[ti % NTRK][l][!k ? RK_DIST : RK_CHO] = (uint8_t)(x >> 5);
                x &= 31u;
            }
            rack_lane[ti % NTRK][l][k] = !k && x >= RM_COUNT ? 0u : k == RK_FTYPE && x >= VF_NTYPE ? VF_OFF : (uint8_t)x;
        }
    for (l = 0, bit = RK_PACK0 * 8u; l < NLANE; l++) {
        uint32_t x = 0;
        for (j = 0; j < 10u; j++, bit++)
            x |= (uint32_t)((b[bit >> 3] >> (bit & 7u)) & 1u) << j;
        rack_lane[ti % NTRK][l][RK_DIST] |= (uint8_t)((x & 31u) << 2);
        rack_lane[ti % NTRK][l][RK_CHO] |= (uint8_t)(x >> 5 << 2);
    }
    rk_snd_clear(ti);
}
