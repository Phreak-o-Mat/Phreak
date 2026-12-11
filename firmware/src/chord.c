/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Chord keys (SCL > CHORD: P_CHRD, P_VOIC): one key, MIDI note or arp input plays a chord. Included by seq.c
 * after kb_map; runs in the audio ISR with the rest of the note input.
 *   CHRD OFF; DIA3 / DIA7: the triad / seventh of the track's scale (ROOT, SCALE) built on the key, every tone
 *        in key (a key outside the scale takes the scale note below it, as QNT SNAP does; CHR builds on the
 *        major scale of ROOT); MAJ MIN DOM7 MAJ7 MIN7 SUS4 POW: that shape on the key, whatever the scale.
 *        Phreak (appended, 5 and 6 notes): DIA9 / DIA11 (the scale's ninth / eleventh chord, as DIA3 / DIA7), MIN9
 *        MIN11 MAJ9 DOM9 6/9 M7#11 (shapes).
 *   VOIC CLOSE (root position); OPEN (the second tone an octave up: 1-5-3); INV1 / INV2 (the lowest tone, then
 *        the next, an octave up); +OCT (the root an octave down added; a seventh, and a chord of six, drops its
 *        fifth). At most CHORD_MAX notes, notes outside 0..127 left out.
 * The key is mapped first (kb_map: QNT SNAP / WHITE, TRN, the octave), the chord is built on the note it gives.
 * MONO / LEGATO / UNISON parts play the chord's root only; a kit (the DRUM engine, slices: an
 * engine that maps the keys itself) ignores CHRD. Every source keeps the notes it started (kb_chord for a
 * key, mchord for a MIDI note) and its release ends exactly those, so CHRD / VOIC changed while it is held
 * leave nothing hanging. A note several sources hold sounds once and ends with the last of them. */
enum { CH_OFF, CH_DIA3, CH_DIA7, CH_MAJ, CH_MIN, CH_DOM7, CH_MAJ7, CH_MIN7, CH_SUS4, CH_POW,
       CH_DIA9, CH_DIA11, CH_MIN9, CH_MIN11, CH_MAJ9, CH_DOM9, CH_69, CH_M7S11, CH_N };   /* (append-only) */
enum { VC_CLOSE, VC_OPEN, VC_INV1, VC_INV2, VC_BASS };
#define CHORD_MAX 6u                     /* (Phreak: 6; core.h SNOTES, a step's notes) */
#define MCHORD_N 24u                     /* MIDI notes held as chords at once (more: their root alone) */
_Static_assert(CHORD_MAX == SNOTES, "a chord fits a step");

/* the shapes: MAJ .. POW, then MIN9 .. M7#11 (chord_shape) */
static const int8_t CHORD_SHAPE[13][CHORD_MAX] = {
    {0, 4, 7, -1, -1, -1}, {0, 3, 7, -1, -1, -1}, {0, 4, 7, 10, -1, -1}, {0, 4, 7, 11, -1, -1}, {0, 3, 7, 10, -1, -1},
    {0, 5, 7, -1, -1, -1}, {0, 7, 12, -1, -1, -1},
    {0, 3, 7, 10, 14, -1}, {0, 3, 7, 10, 14, 17}, {0, 4, 7, 11, 14, -1}, {0, 4, 7, 10, 14, -1}, {0, 4, 7, 9, 14, -1},
    {0, 4, 7, 11, 14, 18},
};
/* a shape mode's row of CHORD_SHAPE, -1: a scale chord (DIA*) */
static int32_t chord_shape(uint32_t mode)
{
    return mode >= CH_MAJ && mode <= CH_POW ? (int32_t)(mode - CH_MAJ) : mode >= CH_MIN9 && mode < CH_N ? (int32_t)(7u + mode - CH_MIN9) : -1;
}
/* a scale chord's tones: DIA3 3, DIA7 4, DIA9 5, DIA11 6 */
static uint32_t chord_dia_n(uint32_t mode) { return mode == CH_DIA3 ? 3u : mode == CH_DIA7 ? 4u : mode == CH_DIA9 ? 5u : 6u; }

static uint8_t kb_chord[27][CHORD_MAX], kb_chn[27];   /* the notes key k started (kb_chn 0: none) */
typedef struct { uint8_t id, ch, src, n, note[CHORD_MAX]; } mchord_t;   /* id: track + 1, 0 = free */
static mchord_t mchord[MCHORD_N];
/* the last chord played per track (the CHORD page shows it): its root, notes, and the shape's tones above the
 * root (bit i = i semitones, 0..11) */
static struct { uint8_t root, n, note[CHORD_MAX]; uint16_t mask; uint8_t gen; } chord_last[NTRK];

/* 1 = the track's keys are a kit: no chords */
static int chord_kit(const track_t *t)
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    return e->oneshot || (e->keys && e->keys(t, 0) >= 0);
}

/* the tones of the chord (semitones above *root, ascending, iv[0] = 0) -> their number; DIA may move *root
 * down onto the scale */
static uint32_t chord_tones(const track_t *t, uint32_t mode, int32_t *root, int32_t *iv)
{
    uint32_t n = 0, i;
    int32_t row = chord_shape(mode);
    if (row >= 0) {
        for (i = 0; i < CHORD_MAX && CHORD_SHAPE[row][i] >= 0; i++)
            iv[n++] = CHORD_SHAPE[row][i];
        return n;
    }
    {
        uint32_t mask = scale_mask(t), deg[12], c = 0, at = 0, guard = 12;
        int32_t r = t->p[P_ROOT];
        if (mask == 0xFFFu)
            mask = SCALE_MASK[1];                       /* CHR: no key of its own, the major scale of ROOT */
        while (guard-- && !((mask >> (uint32_t)((*root - r + 120) % 12)) & 1u))
            (*root)--;                                  /* outside the scale: the scale note below */
        for (i = 0; i < 12u; i++)
            if ((mask >> i) & 1u) {
                if (i == (uint32_t)((*root - r + 120) % 12))
                    at = c;
                deg[c++] = i;
            }
        for (i = 0; i < chord_dia_n(mode); i++) {      /* every other note of the scale */
            uint32_t k = at + 2u * i;
            iv[n++] = (int32_t)deg[k % c] + 12 * (int32_t)(k / c) - (int32_t)deg[at];
        }
        return n;
    }
}

/* the chord on note `root` as track t plays it now -> out (ascending), the number of notes (1..CHORD_MAX);
 * *rp its root, *maskp its tones above the root (bit i: i semitones; 0 = no chord). The root alone when CHRD
 * is OFF, on a kit, or for MONO / LEGATO / UNISON (their chord's root) */
static uint32_t chord_make_m(const track_t *t, uint32_t root, uint32_t mode, uint8_t *out, int32_t *rp, uint16_t *maskp);
static uint32_t chord_make(const track_t *t, uint32_t root, uint8_t *out, int32_t *rp, uint16_t *maskp)
{
    return chord_make_m(t, root, (uint32_t)t->p[P_CHRD], out, rp, maskp);
}
/* .. with the chord type mode (CHRD's values) instead of the track's (cgen.c: CHORD GEN) */
static uint32_t chord_make_m(const track_t *t, uint32_t root, uint32_t mode, uint8_t *out, int32_t *rp, uint16_t *maskp)
{
    int32_t iv[CHORD_MAX + 1u], r = (int32_t)root, x;
    uint32_t n, i, j, m = 0;
    uint16_t mask = 0;
    *rp = r;
    *maskp = 0;
    if (!mode || mode >= CH_N || chord_kit(t)) {
        out[0] = (uint8_t)root;
        return 1;
    }
    n = chord_tones(t, mode, &r, iv);
    for (i = 0; i < n; i++)
        mask |= (uint16_t)(1u << (iv[i] % 12));
    *rp = r;
    *maskp = mask;
    if (trk_vmode(t) != V_POLY) {                       /* one voice: the root */
        out[0] = (uint8_t)clamp(r, 0, 127);
        return 1;
    }
    switch (t->p[P_VOIC]) {
    case VC_OPEN:                                       /* 1-5-3(-7): the second tone an octave up */
        if (n >= 3u)
            iv[1] += 12;
        break;
    case VC_INV2:
    case VC_INV1:
        for (j = 0; j < (t->p[P_VOIC] == VC_INV2 ? 2u : 1u); j++) {   /* the lowest tone an octave up */
            x = iv[0] + 12;
            for (i = 1; i < n; i++)
                iv[i - 1u] = iv[i];
            iv[n - 1u] = x;
        }
        break;
    case VC_BASS:                                       /* the root an octave down; a seventh (four tones: as before)
                                                         * and a chord of six drop their fifth (iv[2]) */
        if (n == 4u || n == CHORD_MAX) {
            for (i = 2; i + 1u < n; i++)
                iv[i] = iv[i + 1u];
            n--;
        }
        for (i = n; i > 0; i--)
            iv[i] = iv[i - 1u];
        iv[0] = -12;
        n++;
        break;
    default:
        break;
    }
    for (i = 1; i < n; i++)                             /* ascending */
        for (j = i; j > 0 && iv[j - 1u] > iv[j]; j--) {
            x = iv[j];
            iv[j] = iv[j - 1u];
            iv[j - 1u] = x;
        }
    for (i = 0; i < n && m < CHORD_MAX; i++) {          /* inside 0..127, each note once */
        x = r + iv[i];
        if (x < 0 || x > 127 || (m && out[m - 1u] == (uint8_t)x))
            continue;
        out[m++] = (uint8_t)x;
    }
    if (!m) {
        out[0] = (uint8_t)clamp(r, 0, 127);
        return 1;
    }
    return m;
}

/* a chord that sounds now -> chord_last (the CHORD page shows it) */
static void chord_keep(track_t *t, int32_t r, uint16_t mask, const uint8_t *out, uint32_t m)
{
    uint32_t i, k = trk_index(t);
    if (m > 1u) {
        chord_last[k].root = (uint8_t)clamp(r, 0, 127);
        chord_last[k].mask = mask;
        chord_last[k].n = (uint8_t)m;
        for (i = 0; i < CHORD_MAX; i++)
            chord_last[k].note[i] = i < m ? out[i] : 0u;
        chord_last[k].gen++;
    }
}
/* chord_make for a note played now: a chord is kept in chord_last (the CHORD page shows it) */
static uint32_t chord_build(track_t *t, uint32_t root, uint8_t *out)
{
    int32_t r;
    uint16_t mask;
    uint32_t m = chord_make(t, root, out, &r, &mask);
    chord_keep(t, r, mask, out, m);
    return m;
}

/* a chord's name from its root and tones (bit i: i semitones above the root): "C", "Cm7", "F#m7b5", "Gsus4",
 * "A5" -> b (12 bytes) */
static void chord_name(char *b, uint32_t root, uint32_t mask)
{
    uint32_t mi = (mask >> 3) & 1u, ma = (mask >> 4) & 1u, b5 = (mask >> 6) & 1u, p5 = (mask >> 7) & 1u;
    uint32_t s5 = (mask >> 8) & 1u, d7 = (mask >> 9) & 1u, m7 = (mask >> 10) & 1u, M7 = (mask >> 11) & 1u;
    const char *q, *x = "";
    str_cpy(b, N_NOTE[root % 12u], 12);
    if (mi && !ma && b5 && !p5)
        q = d7 ? "dim7" : m7 ? "m7b5" : "dim";
    else if (ma && !mi && s5 && !p5)
        q = m7 ? "+7" : M7 ? "+M7" : "aug";
    else if (ma && !mi)
        q = m7 ? "7" : M7 ? "maj7" : d7 ? "6" : "";
    else if (mi)
        q = m7 ? "m7" : M7 ? "mM7" : d7 ? "m6" : "m";
    else if ((mask >> 5) & 1u) {                        /* no third: suspended */
        q = m7 ? "7" : "";
        x = "sus4";
    } else if ((mask >> 2) & 1u) {
        q = m7 ? "7" : "";
        x = "sus2";
    } else
        q = "5";
    if (mi || ma) {                                     /* Phreak: the 9th (2), 11th (5), #11 (6 with the fifth) */
        uint32_t n9 = (mask >> 2) & 1u, n11 = (mask >> 5) & 1u, s11 = ma && p5 && b5;
        static const char *const Q7[] = {"7", "m7", "maj7", "6", "m6", "m7b5", "+7", "+M7", "mM7", "dim7", 0};
        static const char *const Q9[] = {"9", "m9", "maj9", "6/9", "m6/9", "m9b5", "+9", "+M9", "mM9", "dim9", 0};
        static const char *const Q11[] = {"11", "m11", "maj11", "6/9", "m6/9", "m11b5", "+11", "+M11", "mM11", "dim11", 0};
        uint32_t k;
        for (k = 0; Q7[k] && !str_eq(q, Q7[k]); k++)
            ;
        if ((n9 || n11) && Q7[k])
            q = n11 ? Q11[k] : Q9[k];                   /* m7 + 9 = m9, + 11 (with or without the 9) = m11 */
        else if (n9)
            x = n11 ? "add11" : "add9";
        else if (n11)
            x = "add11";
        if (s11)
            x = "#11";
    }
    str_cpy(b + str_len(b), q, 12 - str_len(b));
    str_cpy(b + str_len(b), x, 12 - str_len(b));
}

/* the MIDI note (ch, src) of track id - 1 that plays a chord, 0 = none */
static mchord_t *mchord_of(uint32_t ch, uint32_t src, uint32_t id)
{
    uint32_t i;
    for (i = 0; i < MCHORD_N; i++)
        if (mchord[i].id == id && mchord[i].ch == ch && mchord[i].src == src)
            return &mchord[i];
    return 0;
}

/* a MIDI-held chord of track id - 1 sounds note */
static int mchord_held(uint32_t id, uint32_t note)
{
    uint32_t i, j;
    for (i = 0; i < MCHORD_N; i++)
        if (mchord[i].id == id)
            for (j = 0; j < mchord[i].n; j++)
                if (mchord[i].note[j] == note)
                    return 1;
    return 0;
}

static void mchord_forget(uint32_t track)               /* panic: the track's MIDI chords are gone */
{
    uint32_t i;
    for (i = 0; i < MCHORD_N; i++)
        if (mchord[i].id == track + 1u)
            mchord[i].id = 0;
}
