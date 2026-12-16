/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Phreak-o-Mat */
/* KICK: a dual-core resonator kick after the analog dual-resonator kick modules (a main core that rings, a damped
 * character core it excites, a saturator between them, a dynamics section after): kicks first, but also booms,
 * toms, sub bass and FM-ish tones. Written against the Felucca-Engines interface (felucca_engine.h, dsp.c): fixed
 * point only, no allocation, no library calls.
 *
 *   KICK   FREQ   the main core's pitch at rest: a note, C0 .. B3 (G1: 49 Hz); the played note moves it by TRACK
 *          DEPTH  the pitch envelope's height: 0 .. 5 octaves above FREQ at the hit
 *          P.DEC  how fast the pitch falls back: 2 .. 1200 ms (to -40 dB); it also opens the character core's
 *                 resonance (the two cores beat against each other at the attack, longer with a longer P.DEC)
 *          RESO   how long the main core rings: 10 ms .. 4 s (to -40 dB); 127: it sustains while the note is held (a bass,
 *                 a tone), then falls in REL (AMP > REL). A new hit retunes the ringing core, its phase goes on
 *   SHAPE  PUNCH  a soft clipper between the cores: about clean at 0, then gain and round, warm saturation
 *          CHAR   the character core: a damped resonant low-pass at the main core's pitch x 0.2 .. 28, swept by
 *                 the pitch envelope with it. Below the main core: darker, softer; at it (about 40): a boost in
 *                 unison; above: shapes the attack
 *          RIPPLE the main core frequency-modulates the character core: a little varies the attack, more is FM
 *                 and wave shaping (toms, bongos, metallic booms)
 *          CLICK  a short noise burst on the cores' output: the beater
 *   DYN    DYN    the part's compressor, dry .. fully compressed (a parallel blend); 0: off
 *          BASS   a high-pass in the compressor's detector (20 .. 530 Hz): the lows pass it uncompressed and
 *                 come out louder, into the limiter: the bass drive
 *          GAIN   the compressor's make-up gain, 1 .. 8x: past the limiter's knee it distorts
 *          VEL    how much the velocity changes DEPTH and PUNCH as well as the level (0: the level only)
 *   TRACK  TRACK  how far the played note moves FREQ (from C2, the grid's first lane): 0 every lane the same kick,
 *                 100 % in tune (lanes 2..8 a semitone, 2, 3, 6, 9, 10, 20 above: classic drum-machine toms; notes from MIDI: a
 *                 bass); bend, glide's offset and the pitch LFOs always
 *   DUCK   DUCK   the sidechain: each hit pulls every other track and the delay's and the reverb's returns down
 *                 by this much (0 off .. 100 %: to silence), then they come back in D.REL
 *          D.REL  50 .. 1000 ms, a smooth return (held down at first, then easing back: fx.c duck_tick)
 * The track is a drum track (seq.c drum_track): the DRUM grid, every lane strikes the kick (with TRACK, tuned).
 * The limiter: a soft knee on the part's output, always on (clean below it).
 *
 * The engine's envelopes are the voice's amplitude (ownenv): the ring of the main core, independent of the note's
 * length (a drum step's short gate does not cut the tail), the velocity; on top the ENV page's ADSR (kick_adsr): ATK
 * fades the hit in, DEC falls to SUS (SUS 127: the full ring, as the factory sounds), REL the fall after the key (a
 * held note at RESO 127, or a shorter one than the ring's).
 * Voice state: ph[0] the main core; s[0] the pitch envelope, s[1] the ring (Q24, 1 << 24 = 1); s[2] the ADSR's
 * ATK / DEC level (Q24), s[3] its stage (1 ATK, 2 DEC / SUS); s[4], s[5] the
 * character core (low, band; kept over a retrigger), s[6] the click's envelope (Q15), s[7] its noise.
 * The part's (its engine memory): kick_part_t, the dynamics section. */

#define KICK_E1 (1 << 24)
static volatile uint8_t kick_duck_hit;   /* (fx.c duck_tick) the parts a KICK note started on since the last block */

typedef struct {
    int32_t lp;                  /* BASS: the detector's high-pass (its low-pass state) */
    int32_t det;                 /* the detector's level */
    int32_t g;                   /* the gain reduction at the block's end, Q15 */
} kick_part_t;

static kick_part_t *kick_part_of(const track_t *t)
{
    return t >= &trk[0] && t < &trk[NPART] ? (kick_part_t *)ENG_MEM(t - trk) : 0;
}

/* a decay of ms milliseconds (to -40 dB) as its time constant in blocks (ms x 44.1 / 32 / 4.6) */
static inline int32_t kick_tau(int32_t ms)
{
    int32_t tau = FE_T((ms * 2996 + 5000) / 10000);
    return tau < 1 ? 1 : tau;
}
static inline uint32_t kick_isqrt(uint32_t x)          /* floor(sqrt(x)) */
{
    uint32_t r = 0, b = 1u << 30;
    while (b > x)
        b >>= 2;
    while (b) {
        if (x >= r + b) {
            x -= r + b;
            r = (r >> 1) + b;
        } else
            r >>= 1;
        b >>= 2;
    }
    return r;
}

static void kick_note_on(track_t *t, voice_t *v)
{
    if (t >= &trk[0] && t < &trk[NPART])
        kick_duck_hit |= (uint8_t)(1u << (t - trk));   /* DUCK: the other parts down from this hit (fx.c) */
    v->s[0] = KICK_E1;
    v->s[1] = KICK_E1;
    v->s[2] = t->p[P_ATK] ? 0 : KICK_E1;                 /* the ADSR (kick_adsr): ATK 0 at once */
    v->s[3] = t->p[P_ATK] ? 1 : 2;
    v->s[4] = v->s[5] = 0;                               /* (a sounding voice's come back: engine_t.keep) */
    v->s[6] = 32767;
    v->s[7] = (int32_t)(v->age * 0x9E3779B9u) | 1;
}

static int kick_done(track_t *t, voice_t *v)
{
    (void)t;
    return v->s[1] < (KICK_E1 >> 13);                    /* -78 dB */
}

/* The ENV page's ATK, DEC, SUS on the kick: its level over this block (Q24, at the start: the return; at the end:
 * v->s[2]); SUS 127 and ATK 0 (the factory sounds): 1 throughout */
static int32_t kick_adsr(const track_t *t, voice_t *v)
{
    const int16_t *p = t->p;
    int32_t g = v->s[2], g0 = g, sus = p[P_SUS] >= 127 ? KICK_E1 : p[P_SUS] << 17;
    if (v->s[3] == 1) {                                  /* ATK: linear up, TIME_MS_X10 */
        int32_t nb = (int32_t)(TIME_MS_X10[p[P_ATK] & 127] * 441u / 100u / CTL) + 1;   /* (44.1 kHz) */
        g += KICK_E1 / nb;
        if (g >= KICK_E1)
            g = KICK_E1, v->s[3] = 2;
    } else
        g += (sus - g) / kick_tau((int32_t)(TIME_MS_X10[p[P_DEC] & 127] / 10u) + 1);
    v->s[2] = g;
    return g0;
}
/* (Phreak) e: the 16 EDIT values (t->p + P_E0, or a RACK lane's, eng_rack.c), rel: the release (P_REL) */
static __attribute__((noinline)) void kick_render_e(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m,
                                                    const int16_t *e, int32_t rel)
{
    int32_t vel = v->vel ? v->vel : 100, vs = e[11], i;
    int32_t acc = 127 * 127 - vs * (127 - vel);         /* VEL: the velocity's share, x 127^2 at full */
    int32_t base = clamp((12 + e[0]) * 16 + (v->pitch_cur - 36 * 16) * e[12] / 127 + (m->pitch16 - v->pitch_cur),
                         0, 2047);                       /* FREQ, TRACK of the note, the modulation */
    int32_t depth = e[1] * 960 / 127 * acc / (127 * 127);          /* 1/16 semitones at the top: up to 5 oct */
    int32_t pd = e[2], ms = 2 + pd * pd * 1198 / (127 * 127);    /* P.DEC: 2 .. 1200 ms to -40 dB */
    int32_t r = e[3], e0 = v->s[0], e1, a0 = v->s[1], a1, tau;
    int32_t punch = e[4] * acc / (127 * 127);
    int32_t pg = 230 + punch * punch * 1300 / (127 * 127);   /* PUNCH's gain, Q8: 0.9 .. 6x (a square curve) */
    int32_t cr = e[5], rip = e[6] * 2 * 258, ck = e[7] * 258;
    int32_t velamp = vel * 258;
    uint32_t inc0, inc1, inc, ph = v->ph[0], crq, clim;
    int32_t dinc, lo = v->s[4], bd = v->s[5], ce = v->s[6], q0, q1;

    /* the pitch envelope and the ring over this block */
    e1 = e0 - e0 / kick_tau(ms);
    v->s[0] = e1;
    tau = r >= 127 ? 0 : kick_tau(10 + r * r * r / 520);   /* 10 ms .. ~3.9 s (127^3 / 520 = 3938) */
    if (!v->gate) {                                      /* let go: REL, when it is the shorter (RESO 127: always) */
        int32_t rt = kick_tau((int32_t)(TIME_MS_X10[rel & 127] / 10u) + 5);
        if (!tau || rt < tau)
            tau = rt;
    }
    a1 = tau ? a0 - a0 / tau : a0;
    v->s[1] = a1;
    {   /* the ADSR on the level (not on the ring: kick_done still ends the voice with it) */
        int32_t g0 = kick_adsr(t, v), g1 = v->s[2];
        if (g0 != KICK_E1 || g1 != KICK_E1)
            a0 = (a0 >> 12) * (g0 >> 12), a1 = (a1 >> 12) * (g1 >> 12);
    }

    /* the main core's increments at the block's start and end (the pitch envelope on top of FREQ) */
    inc0 = pitch_inc((uint32_t)clamp(base + ((depth * (e0 >> 12)) >> 12), 0, 2047));
    inc1 = pitch_inc((uint32_t)clamp(base + ((depth * (e1 >> 12)) >> 12), 0, 2047));
    dinc = ((int32_t)(inc1 >> 1) - (int32_t)(inc0 >> 1)) >> (CTL_LOG2 - 1);   /* (inc1 - inc0) / CTL */
    inc = inc0;

    /* CHAR: the character core's ratio to the main core, Q8: 2^((CHAR - 40) / 18), 0.21 .. 28 */
    {
        int32_t x = (cr - 40) * 16 * 12 / 18;            /* the ratio in 1/16 semitones (pitch_inc's octaves) */
        crq = pitch_inc((uint32_t)clamp(69 * 16 + x, 0, 2047)) / (pitch_inc(69 * 16) >> 8);
        clim = 584000000u / crq;                         /* (inc >> 8 past it: the core at ~6 kHz) */
    }
    /* its damping, Q15: 0.88 at rest .. 0.33 at the hit (the pitch envelope opens its resonance) */
    q0 = 28836 - ((e0 >> 9) * 18000 >> 15);
    q1 = 28836 - ((e1 >> 9) * 18000 >> 15);

    for (i = 0; i < (int32_t)n; i++) {
        int32_t amp = (a0 + (((a1 - a0) >> CTL_LOG2) * i)) >> 9;      /* Q15 */
        int32_t q = q0 + (((q1 - q0) * i) >> CTL_LOG2);
        int32_t x = mulq15(sine_i(ph), amp), f, hi, cl = 0;
        uint32_t ic;
        if (ck && ce > 16) {                             /* CLICK (after the character core: not filtered by it) */
            cl = mulq15((int32_t)(noise32(&v->s[7]) >> 17) - 16384, mulq15(ce, ck));
            ce -= ce >> 6;
        }
        x = vf_tanh((x * pg) >> 8);                      /* PUNCH */
        /* the character core (Chamberlin SVF at half scale): f = 2 sin(pi fc / FS), fc = main x CHAR (+ RIPPLE) */
        ic = (inc >> 8) >= clim ? 584000000u : (inc >> 8) * crq;
        if (rip)                                         /* (|ripple| < 2^31 - 5.84e8: no wrap) */
            ic += (uint32_t)((int32_t)(ic >> 15) * mulq15(x, rip));
        if ((int32_t)ic < 0)                             /* held between 0 and ~6 kHz (the SVF's range) */
            ic = 0;
        else if (ic > 584000000u)
            ic = 584000000u;
        f = 2 * sine_i(ic >> 1);
        lo += (f * bd) >> 15;
        hi = (x >> 1) - lo - ((q * bd) >> 15);
        bd += (f * hi) >> 15;
        lo = clamp(lo, -65535, 65535);
        bd = clamp(bd, -65535, 65535);
        x = clamp(soft_knee((lo << 1) + cl, 26000), -32767, 32767);
        out[i] += voice_amp(mulq15(x, velamp), m, (uint32_t)i) * 3 >> 1;   /* (a kick: 1.5 x a voice's level) */
        ph += inc;
        inc += (uint32_t)dinc;
    }
    v->ph[0] = ph;
    v->s[4] = lo;
    v->s[5] = bd;
    v->s[6] = ce;
}
static void kick_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    kick_render_e(t, v, out, n, m, t->p + P_E0, t->p[P_REL]);
}

/* DYN: the part's compressor (a peak detector behind BASS's high-pass, ratio 4:1 above ~-10 dB of a voice's level,
 * an automatic attack ~0.3 ms and release ~60 ms; the gain once a block, ramped), GAIN's make-up, DYN's blend, the
 * limiter (a soft knee) */
#define KICK_THR 5000
/* kp: its state (KICK: the part's; Phreak 2, a RACK's KICK: its lane's, eng_rack.c), e: the 16 EDIT values */
static __attribute__((noinline)) void kick_comp(kick_part_t *kp, const int16_t *e, int32_t *out, int32_t *side, uint32_t n)
{
    int32_t b = e[9], fc = 20 + b * b * b / 3952;    /* BASS: 20 .. 530 Hz (127^3 / 510 = 3952) */
    int32_t c = fc * 4669 / 1000;                        /* 2 pi fc / FS, Q15 */
    int32_t dyn = e[8] * 258, mk = 256 + e[10] * e[10] * 1792 / (127 * 127);   /* DYN Q15, GAIN Q8 (1 .. 8x) */
    int32_t lp, det, g0, g1, gd;
    uint32_t i;
    lp = kp->lp;
    det = kp->det;
    for (i = 0; i < n; i++) {                            /* the detector */
        int32_t x = out[i], h, a;
        lp += mulq15(x - lp, c);
        h = x - lp;
        a = h < 0 ? -h : h;
        det += a > det ? mulq15(a - det, 2500) : -mulq15(det, 12) - 1;
        if (det < 0)
            det = 0;
    }
    kp->lp = lp;
    kp->det = det;
    g0 = kp->g ? kp->g : 32767;
    if (det > KICK_THR) {                                /* (THR / det)^0.75 */
        uint32_t rr = (uint32_t)((KICK_THR << 15) / det), s1 = kick_isqrt(rr << 15);
        g1 = mulq15((int32_t)s1, (int32_t)kick_isqrt(s1 << 15));
    } else
        g1 = 32767;
    kp->g = g1;
    gd = (g1 - g0) >> CTL_LOG2;
    for (i = 0; i < n; i++) {
        int32_t g = g0 + gd * (int32_t)i, x = out[i];
        int32_t w = (mulq15(x, g) * mk) >> 8;
        out[i] = soft_knee(x + mulq15(w - x, dyn), 22000);
        if (side) {
            x = side[i];
            w = (mulq15(x, g) * mk) >> 8;
            side[i] = soft_knee(x + mulq15(w - x, dyn), 22000);
        }
    }
}
static uint32_t kick_post(track_t *t, int32_t *out, int32_t *side, uint32_t n)
{
    kick_part_t *kp = kick_part_of(t);
    if (kp)
        kick_comp(kp, t->p + P_E0, out, side, n);
    return 0;
}

/* FREQ's notes: C0 .. B3 (MIDI 12 .. 59, 16 .. 247 Hz) */
static const char *const N_KICK_FREQ[48] = {
    "C0", "C#0", "D0", "D#0", "E0", "F0", "F#0", "G0", "G#0", "A0", "A#0", "B0",
    "C1", "C#1", "D1", "D#1", "E1", "F1", "F#1", "G1", "G#1", "A1", "A#1", "B1",
    "C2", "C#2", "D2", "D#2", "E2", "F2", "F#2", "G2", "G#2", "A2", "A#2", "B2",
    "C3", "C#3", "D3", "D#3", "E3", "F3", "F#3", "G3", "G#3", "A3", "A#3", "B3",
};
static const preset_t KICK_PRESETS[] = {
    /* name, {FREQ (0: C0, 19: G1), DEPTH, P.DEC, RESO, PUNCH, CHAR, RIPPLE, CLICK, DYN, BASS, GAIN, VEL, TRACK},
     * DUCK, D.REL}, {A D S R} (on the ring: kick_adsr), fenv, mono */
    {"BOOM", {17, 38, 40, 92, 18, 34, 0, 6, 40, 60, 18, 40, 0, 0, 50}, {0, 0, 127, 110}, 0, 1, FX(0, 0, 0, 0)},
    {"PUNCH", {17, 50, 26, 86, 56, 58, 0, 30, 40, 60, 18, 56, 0, 0, 50}, {0, 0, 127, 110}, 0, 1, FX(0, 0, 0, 0)},
    {"SUB", {14, 30, 44, 98, 30, 40, 0, 4, 35, 70, 16, 40, 0, 0, 50}, {0, 0, 127, 110}, 0, 1, FX(0, 0, 0, 0)},
    {"CLUB", {21, 76, 28, 54, 44, 64, 4, 46, 60, 35, 26, 64, 0, 0, 50}, {0, 0, 127, 110}, 0, 1, FX(0, 0, 0, 0)},
    {"DRIVE", {21, 78, 24, 48, 96, 72, 6, 50, 100, 50, 72, 70, 0, 0, 50}, {0, 0, 127, 110}, 0, 1, FX(0, 0, 0, 0)},
    {"TECHNO", {19, 70, 28, 56, 62, 56, 0, 24, 85, 55, 44, 64, 0, 0, 50}, {0, 0, 127, 110}, 0, 1, FX(0, 0, 0, 0)},
    {"RUMBLE", {17, 60, 36, 98, 70, 36, 4, 10, 110, 95, 60, 64, 0, 0, 50}, {0, 0, 127, 110}, 0, 1, FX(0, 0, 0, 35)},   /* (the one with REV: its hall is the sound) */
    {"DUB", {17, 44, 48, 74, 30, 32, 0, 6, 65, 75, 26, 48, 0, 0, 50}, {0, 0, 127, 110}, 0, 1, FX(0, 0, 0, 0)},
};

static const engine_t ENG_KICK = {
    .name = "KICK",
    .page_title = {"KICK", "SHAPE", "DYN", "DUCK"},
    .edit = {
        {"FREQ", F_ENUM, 0, 47, 19, N_KICK_FREQ, 0},
        {"DEPTH", F_PCT, 0, 127, 70, 0, 0},
        {"P.DEC", F_PCT, 0, 127, 28, 0, 0},
        {"RESO", F_PCT, 0, 127, 56, 0, 0},
        {"PUNCH", F_PCT, 0, 127, 62, 0, 0},
        {"CHAR", F_PCT, 0, 127, 56, 0, 0},
        {"RIPPLE", F_PCT, 0, 127, 0, 0, 0},
        {"CLICK", F_PCT, 0, 127, 24, 0, 0},
        {"DYN", F_PCT, 0, 127, 85, 0, 0},
        {"BASS", F_PCT, 0, 127, 55, 0, 0},
        {"GAIN", F_PCT, 0, 127, 44, 0, 0},
        {"VEL", F_PCT, 0, 127, 64, 0, 0},
        {"TRACK", F_PCT, 0, 127, 0, 0, 0},
        {"DUCK", F_PCT, 0, 127, 0, 0, 0},
        {"D.REL", F_PCT, 0, 127, 50, 0, 0},
    },
    .presets = KICK_PRESETS,
    .npresets = NELEM(KICK_PRESETS),
    .note_on = kick_note_on,
    .render = kick_render,
    .post = kick_post,
    .mem = sizeof(kick_part_t),
    .keep = (1u << 4) | (1u << 5),
    .ownenv = 1,
    .done = kick_done,
    .knob = {P_E0, P_E1, P_E3, P_E4},
};
