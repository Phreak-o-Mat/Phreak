/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Phreak-o-Mat */
/* Phreak's filter (STAB, CMPLX), with an AD-R envelope of its own. CMPLX: a filter of each voice's own, after the
 * engine's sound and before its amplitude (vf_block). STAB: one over the part's voices, after their amplitude
 * (eng_stab.c stab_post: vf_env, vf_cut, vf_run). The engine's EDIT 3 and EDIT 4 (P_E8..P_E15):
 *
 *   EDIT 3 FILTER   CUTOFF (0..127, F_CUTOFF), RESO (0..127), ENV (-64..63: the envelope's sweep, up to the whole
 *                   range up or down), DRIVE (0..127: tanh before the filter, 1x .. 8x; 0 none)
 *   (the parameters' order; on the pages TYPE CUTOFF RESO DRIVE and ENV ATK DEC REL: params.c page_id)
 *   EDIT 4 F.ENV    ATK, DEC, REL (the amplitude envelope's times, its tables: voice.c), TYPE
 *
 *   TYPE  OFF   none (the engine's sound as it is)
 *         LP24  two 12 dB low-passes in a row (RESO on the second): 24 dB a octave
 *         LP12  the trapezoidal SVF's low-pass (STAB's TONE up to Phreak 0.x: the same numbers)
 *         LP6   a one-pole low-pass (no resonance)
 *         BP    the SVF's band-pass, HP its high-pass (12 dB)
 *
 * The envelope: from 0 up in ATK, then down to 0 in DEC (no sustain: a stab's sweep); a note let go falls from where
 * it is in REL. It restarts with every note. The engine adds its own cutoff modulation (STAB: the host's ENV ->
 * FILTER, LFO, the matrix: vmod_t.cutoff) to CUTOFF.
 *
 * CMPLX's voice state, the engine's s[] (kept s[1], s[2], s[6], s[7] over a retrigger: .keep 0xC6):
 * s[6], s[7] the first SVF; s[1], s[2] the second (LP24) or the one-pole (s[1], LP6); s[3] the envelope (Q24, bit 30:
 * its attack is over). Fixed point only: the engines' interface (felucca_engine.h, dsp.c). */

enum { VF_OFF, VF_LP24, VF_LP12, VF_LP6, VF_BP, VF_HP, VF_NTYPE };
static const char *const N_VF_TYPE[] = {"OFF", "LP24", "LP12", "LP6", "BP", "HP"};
#define VF_ENV1 (1 << 24)
#define VF_DONE (1 << 30)                    /* s[3]: the attack is over */
#define VF_CUT (P_E8)
#define VF_RESO (P_E9)
#define VF_ENVAMT (P_E10)
#define VF_DRIVE (P_E11)
#define VF_ATK (P_E12)
#define VF_DEC (P_E13)
#define VF_REL (P_E14)
#define VF_TYPE (P_E15)

/* the edit descriptors, EDIT 3 and EDIT 4 of an engine with the filter (defaults: open, no envelope) */
#define VF_EDITS(type_def, cut_def, reso_def) \
    {"CUTOFF", F_CUTOFF, 0, 127, cut_def, 0, 0}, \
    {"RESO", F_PCT, 0, 127, reso_def, 0, 0}, \
    {"ENV", F_BIPCT, -64, 63, 0, 0, 0}, \
    {"DRIVE", F_PCT, 0, 127, 0, 0, 0}, \
    {"ATK", F_TIME, 0, 127, 0, 0, 0}, \
    {"DEC", F_TIME, 0, 127, 60, 0, 0}, \
    {"REL", F_TIME, 0, 127, 50, 0, 0}, \
    {"TYPE", F_ENUM, 0, VF_NTYPE - 1, type_def, N_VF_TYPE, 0}

static const int16_t VF_TANH8[257] = {   /* tanh(i / 32) x 32767, i = 0..256: tanh over 0..8 */
    0, 1024, 2045, 3063, 4075, 5079, 6073, 7056, 8025, 8980, 9919, 10840,
    11742, 12625, 13486, 14325, 15142, 15936, 16706, 17451, 18173, 18869, 19541, 20189,
    20812, 21411, 21986, 22537, 23065, 23570, 24053, 24515, 24955, 25375, 25775, 26156,
    26518, 26863, 27190, 27501, 27796, 28075, 28340, 28592, 28829, 29054, 29267, 29469,
    29659, 29839, 30009, 30169, 30321, 30464, 30599, 30726, 30846, 30959, 31066, 31166,
    31261, 31350, 31435, 31514, 31588, 31658, 31725, 31787, 31845, 31900, 31952, 32001,
    32047, 32090, 32131, 32169, 32205, 32239, 32270, 32300, 32328, 32355, 32380, 32403,
    32425, 32446, 32465, 32483, 32500, 32516, 32531, 32546, 32559, 32572, 32583, 32595,
    32605, 32615, 32624, 32633, 32641, 32648, 32656, 32662, 32669, 32675, 32680, 32685,
    32690, 32695, 32699, 32703, 32707, 32711, 32714, 32717, 32720, 32723, 32726, 32728,
    32731, 32733, 32735, 32737, 32739, 32740, 32742, 32744, 32745, 32746, 32748, 32749,
    32750, 32751, 32752, 32753, 32754, 32754, 32755, 32756, 32757, 32757, 32758, 32758,
    32759, 32759, 32760, 32760, 32761, 32761, 32761, 32762, 32762, 32762, 32763, 32763,
    32763, 32763, 32764, 32764, 32764, 32764, 32764, 32765, 32765, 32765, 32765, 32765,
    32765, 32765, 32765, 32766, 32766, 32766, 32766, 32766, 32766, 32766, 32766, 32766,
    32766, 32766, 32766, 32766, 32766, 32766, 32766, 32766, 32766, 32767, 32767, 32767,
    32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767,
    32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767,
    32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767,
    32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767,
    32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767,
    32767, 32767, 32767, 32767, 32767,
};
/* tanh(x / 32768) x 32767 for |x| up to 8 x 32768 (dsp.c's softclip stops at 2) */
static inline int32_t vf_tanh(int32_t x)
{
    int32_t a = x < 0 ? -x : x, i = a >> 10, y;
    if (i >= 256)
        y = VF_TANH8[256];
    else
        y = VF_TANH8[i] + (((VF_TANH8[i + 1] - VF_TANH8[i]) * (a & 1023)) >> 10);
    return x < 0 ? -y : y;
}

static void vf_note_on(const int16_t *p, voice_t *v)
{
    v->s[3] = p[VF_ATK] ? 0 : VF_ENV1 | VF_DONE;         /* (ATK 0: at the top at once) */
}

/* the envelope's step, once a block (the amplitude envelope's tables): *es its state (Q24, VF_DONE: the attack is
 * over); gate: a note held. Returns the envelope, 0 .. VF_ENV1 */
static inline int32_t vf_env(const int16_t *p, int32_t *es, uint32_t gate)
{
    int32_t e = *es & ~VF_DONE, done = *es & VF_DONE;
    if (!gate)
        e -= mulq16(e, ENV_EXP[p[VF_REL] & 127]);
    else if (!done) {
        e += (int32_t)ENV_LIN[p[VF_ATK] & 127];
        if (e >= VF_ENV1) {
            e = VF_ENV1;
            done = VF_DONE;
        }
    } else
        e -= mulq16(e, ENV_EXP[p[VF_DEC] & 127]);
    if (e < 0)
        e = 0;
    *es = e | done;
    return e;
}

/* the cutoff (0..127 << 8): CUTOFF + modcut (the engine's own modulation) + ENV x the envelope */
static inline int32_t vf_cut(const int16_t *p, int32_t e, int32_t modcut)
{
    int32_t cut = (p[VF_CUT] << 8) + modcut + ((p[VF_ENVAMT] * (e >> 12)) >> 3);   /* (ENV 63: + 127 << 8 at the top) */
    return clamp(cut, 0, 127 << 8);
}

/* the samples: DRIVE, then TYPE at cut, on buf[n]; st[4] the filter's state (the first SVF, the second / the one-pole).
 * dmul: the drive's input gain, Q8 (256: a voice's sound at full scale; STAB's part filter: its quieter sum, see there) */
static __attribute__((noinline)) void vf_run(const int16_t *p, int32_t cut, int32_t *st, int32_t *buf, uint32_t n,
                                             int32_t dmul)
{
    uint32_t type = (uint32_t)p[VF_TYPE], i;
    int32_t drv = p[VF_DRIVE], ic1 = st[0], ic2 = st[1], jc1 = st[2], jc2 = st[3];
    tsvf_t c, c2;
    if (type == VF_OFF || type >= VF_NTYPE)
        return;
    if (drv && dmul == 256) {                             /* DRIVE: tanh into the filter, 1x .. 8x */
        int32_t dg = 16 + drv * 112 / 127;                /* Q4 */
        for (i = 0; i < n; i++)
            buf[i] = vf_tanh((clamp(buf[i], -65535, 65535) * dg) >> 4);
    } else if (drv) {                                     /* (Phreak) STAB's part filter: its sum a quarter. The gain */
        int32_t dg = 16 + drv * 112 / 127;                /* 1x .. 8x, the ceiling fixed at 4 voices' full level (47840 */
        for (i = 0; i < n; i++) {                         /* here): DRIVE small, the sound as without it. (It was x5.5 */
            int32_t z = (((clamp(buf[i], -150000, 150000) * dg) >> 4) * 701) >> 10;   /* at any DRIVE: a quiet */
            buf[i] = (vf_tanh(z) * 47840) >> 15;          /* tail, released, came out loud: the delay overdriven) */
        }
    }
    switch (type) {
    case VF_LP12:
        tsvf_coef(&c, cut, p[VF_RESO]);
        for (i = 0; i < n; i++)
            buf[i] = tsvf_lp(&c, buf[i], &ic1, &ic2);
        break;
    case VF_LP24:                                         /* the first without resonance, the second with RESO */
        tsvf_coef(&c, cut, 0);
        tsvf_coef(&c2, cut, p[VF_RESO]);
        for (i = 0; i < n; i++)
            buf[i] = tsvf_lp(&c2, tsvf_lp(&c, buf[i], &ic1, &ic2), &jc1, &jc2);
        break;
    case VF_LP6: {                                        /* y += (x - y) g / (1 + g), g the SVF's (Q12) */
        int32_t ci = cut >> 8, g = SVF_G[ci], a;
        if (ci < 127)
            g += ((SVF_G[ci + 1] - g) * (cut & 255)) >> 8;
        a = (g << 12) / (4096 + g);                       /* Q12 */
        for (i = 0; i < n; i++) {
            jc1 += ((buf[i] - jc1) * a) >> 12;
            buf[i] = jc1;
        }
        break;
    }
    default: {                                            /* BP, HP: the SVF's other outputs */
        int32_t k = 8192 - p[VF_RESO] * 7600 / 127;      /* (tsvf_coef's damping, Q12) */
        tsvf_coef_k(&c, cut, k);
        for (i = 0; i < n; i++) {
            int32_t x = buf[i], v3 = x - ic2;
            int32_t v1 = (c.a1 * ic1 + c.a2 * v3) >> 13;
            int32_t v2 = ic2 + ((c.a2 * ic1 + c.a3 * v3) >> 13);
            ic1 = clamp(2 * v1 - ic1, -150000, 150000);
            ic2 = clamp(2 * v2 - ic2, -150000, 150000);
            buf[i] = type == VF_BP ? v1 : x - ((k * v1) >> 12) - v2;
        }
        break;
    }
    }
    st[0] = ic1;
    st[1] = ic2;
    st[2] = jc1;
    st[3] = jc2;
}

/* one block of a voice's filter on buf[n] (the voice's sound, before its amplitude; CMPLX): the envelope's step, the
 * cutoff at CUTOFF + modcut + the envelope, then the samples. modcut: the engine's own cutoff modulation (0..127 << 8) */
static inline void vf_block(const int16_t *p, voice_t *v, int32_t *buf, uint32_t n, int32_t modcut)
{
    int32_t st[4], e;
    if ((uint32_t)p[VF_TYPE] == VF_OFF || (uint32_t)p[VF_TYPE] >= VF_NTYPE)
        return;
    e = vf_env(p, &v->s[3], v->gate);
    st[0] = v->s[6];
    st[1] = v->s[7];
    st[2] = v->s[1];
    st[3] = v->s[2];
    vf_run(p, vf_cut(p, e, modcut), st, buf, n, 256);
    v->s[6] = st[0];
    v->s[7] = st[1];
    v->s[1] = st[2];
    v->s[2] = st[3];
}
