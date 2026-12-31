/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Sound categories (1.2, Discussion #90): every sound in the PRESETS list belongs to one, so KNOB 4 (LIST) can show
 * only the basses, the pads, .. (ui.c list_mode). Factory presets: a static table here (a letter per preset, in the
 * engine's preset order); user presets: a byte of their record (upreset.c up_cat, set on the NAME screen when saving
 * or renaming, ui_name.c). Included by ui.c and upreset.c (the host build of the user presets needs the numbers only).
 * The numbers are stored (a user preset's record, the editor's UP_LIST / UP_GET / UP_PUT): append-only. CAT_NONE is a
 * record of before (or the editor's without one): its category follows from its engine (cat_of_engine) */
#ifndef FELUCCA_CATEGORY
#define FELUCCA_CATEGORY 1
enum { CAT_NONE, CAT_BASS, CAT_LEAD, CAT_PAD, CAT_PLUCK, CAT_KEYS, CAT_DRUM, CAT_FX, CAT_OTHER, CAT_N };
static const char *const CAT_NAME[CAT_N] = {"-", "BASS", "LEAD", "PAD", "PLUCK", "KEYS", "DRUM", "FX", "OTHER"};
/* the category a sound without one is listed under: a kit (DRUM: engine 10; TDRUM: its own string) DRUM, any other OTHER */
static uint32_t cat_of_engine(uint32_t e) { return e == 10u ? CAT_DRUM : CAT_OTHER; }

#ifndef UP_HOST
/* the factory presets' categories: per engine number (engines.c ENGINES[]), a letter per preset in its order (B BASS,
 * L LEAD, P PAD, U PLUCK, K KEYS, D DRUM, F FX, O OTHER); a preset past its string (DIGITAL's, FELUCCA_FM4 builds
 * only; SAMPLE's retired PERC, past SMP_NPRESETS): its engine's (cat_of_engine). tests/ui_test.c checks every string
 * against its engine's preset count. A preset's category is a hint for browsing: nothing else reads it */
static const char *const PRESET_CAT[16] = {
    "LPBPBKLBULLP",              /* 0 ANALOG: SAW LEAD, SOFT PAD, SQR BASS, PWM STR, ACID, SINE KEY, RAVE, SUB BASS,
                                  * PLUCK, BRASS, WIND, STRINGS */
    "",                          /* 1 DIGITAL (retired) */
    "LKPLUU",                    /* 2 PHASE: BRASS, ORGAN, STRING, RESO, BELL, WIRE */
    "LBLLL",                     /* 3 LOFI: PULSE LD, WAVE BASS, ARP 8BIT, WAVE LEAD, STEP LEAD */
    "", "", "", "", "", "",      /* 4..9: removed in Phreak (SAMPLE VOICE TRIO WHEEL GRAIN PHYS) */
    "D",                         /* 10 DRUM: DRUM KIT (Phreak: the kits with KIT; 1.5.6 had DEEP TIGHT PERC KIT too) */
    "FFFF",                      /* 11 NOISE: WIND, RAIN, ARCADE, METAL */
    "KUBLPUKU",                  /* 12 FM6: TINE EP, BELL, FM BASS, BRASS, PAD, MARIMBA, ORGAN, PLUCK */
};
#if FELUCCA_STAB
/* STAB, CMPLX, TDRUM, KICK, RACK, METAL, ACID, PH-20, PH-3: engines 13..21 (core.h ENGI_STAB) */
static const char *const PRESET_CAT_STAB[9] = {
    "KKPKF",                     /* STAB: PHREAK, FACHWERK, DUB CHRD, METAL, KAPUTT */
    "LBBKUP",                    /* CMPLX: RAW FM, SQR BASS, WEST FOLD, CHEBY, RING BELL, DETUNE */
    "DDDD",                      /* TDRUM: TECHNO, HARD, DUB, TIGHT */
    "DDDDDDDD",                  /* KICK: BOOM, PUNCH, SUB, CLUB, DRIVE, TECHNO, RUMBLE, DUB */
    "DDDDD",                     /* RACK: RACK KIT, DUB KIT, HARD KIT, STEEL KIT, CRUSH KIT */
    "KKKKPUBF",                  /* METAL: COLD DUB, ANVIL, RAIL STAB, GLASS, GONG PAD, PIPE PLUCK, TUBE BASS, SCRAP */
    "BBBBBBLB",                  /* ACID: ACID LINE, ACID DUB, SQUELCH, RUBBER, DEEP SUB, DIRTY ACID, SCREAM, HOLLOW */
    "BBBBBBLB",                  /* PH-20: FLAT BASS, RUBBER, FUZZ, WAH, KNARZ, NASAL, SCREAM, SUB GROWL */
    "KLBKFKLF",                  /* PH-3: KEYS POLY, UNISON LEAD, OCTAVE BASS, FIFTH STAB, RING BELL, POLY RING, HOOVER, ZAP */
};
#endif
static uint32_t preset_cat(uint32_t e, uint32_t k)    /* factory preset k of engine e */
{
    static const char L[] = "?BLPUKDFO";               /* (a letter's index is its CAT_*) */
    const char *s = e < NELEM(PRESET_CAT) && PRESET_CAT[e] ? PRESET_CAT[e] : "";
#if FELUCCA_STAB
    if (e >= ENGI_STAB && e < ENGI_STAB + 9u)   /* (Phreak: ACID the seventh, PH-20 the eighth, PH-3 the ninth) */
        s = PRESET_CAT_STAB[e - ENGI_STAB];
#endif
    uint32_t i, c;
    for (i = 0; i < k && s[i]; i++)
        ;
    for (c = 1; s[i] && L[c] && L[c] != s[i]; c++)
        ;
    return s[i] && L[c] ? c : cat_of_engine(e);
}
#endif
#endif
