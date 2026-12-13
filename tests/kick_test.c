/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Phreak-o-Mat */
/* KICK (firmware/src/eng_kick.c): the dual-core resonator kick on the real voice, mix and sequencer code:
 *   pitch      FREQ G1 rests at 49 Hz whatever note plays (TRACK 0); TRACK 100 %: a note an octave below C2,
 *              an octave lower; a drum track (the grid); DEPTH sweeps it from above at the hit, P.DEC how fast; DEPTH 0: no sweep
 *   ring       RESO: a longer ring; a drum step's short gate does not cut it (the engine's own envelope);
 *              RESO 127 holds while the note is held, then falls in REL
 *   shape      PUNCH, RIPPLE, CLICK: more overtones; CHAR low: darker
 *   dyn        DYN: the tail comes up against the peak; BASS: more of the lows uncompressed; GAIN: louder, held by the
 *              limiter (never past it)
 *   vel        VEL: a soft hit sweeps less; 0: the same sweep, quieter
 *   retrigger  a new hit on a ringing core: no step in the wave
 *   presets    every one: sounds, finite, bounded; the voice ends when it has rung out
 * Run by tests/run_tests.sh. */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static int bad_k;
static void ck(const char *what, int ok)
{
    printf("kick: %-94s %s\n", what, ok ? "ok" : "FAIL");
    bad_k += !ok;
}

#define KN (FS * 2)
#define MS0 ((uint32_t)(FS / 1000))   /* (the high-passes settle a millisecond) */
static int32_t buf[KN + CTL];

static void kick_reset(void)
{
    uint32_t i;
    ui_power_on();
    set_engine_of(&trk[0], ENGI_KICK);
    for (i = 0; i < 8u; i++) events_block(CTL);
    for (i = 0; i < 16u; i++)
        trk[0].p[P_E0 + i] = ENG_KICK.edit[i].label ? ENG_KICK.edit[i].def : 0;
    trk[0].p[P_VOICE] = V_MONO;
    for (i = 0; i < 4u; i++)
        trk[0].p[P_DIST + i] = 0;                      /* no sends */
    trk[0].p[P_REL] = 110;
    for (i = 1; i < NTRK; i++)
        trk[i].p[P_MUTE] = 1;
    song.master_q12 = 4096;                            /* (the master at unity, as hostsim) */
}
/* ns samples of the mix's left channel into buf; note on at 0 (vel), off at gate samples (0: held) */
static uint8_t kn = 60;                                /* (the note played) */
static void hit(uint32_t ns, uint32_t gate, uint32_t vel)
{
    uint32_t b, i;
    int32_t o[2 * CTL];
    trk_note_on(&trk[0], kn, (uint8_t)vel);
    for (b = 0; b < ns; b += CTL) {
        if (gate && b == (gate / CTL) * CTL)
            trk_note_off(&trk[0], kn);
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++)
            buf[b + i] = o[2u * i];
    }
}
static void quiet(void) { uint32_t b; int32_t o[2 * CTL]; trk_note_off(&trk[0], kn); for (b = 0; b < (uint32_t)FS * 4u; b += CTL) mix_block(o, CTL); }
/* the frequency around ms (the zero crossings in a window of w ms) */
static double freq_at(double ms, double w)
{
    uint32_t a = (uint32_t)(ms * FS / 1000), e = (uint32_t)((ms + w) * FS / 1000), i, z0 = 0, z1 = 0, nz = 0;
    for (i = a + 1; i < e && i < KN; i++)
        if ((buf[i - 1] < 0) != (buf[i] < 0)) {
            if (!nz) z0 = i;
            z1 = i;
            nz++;
        }
    return nz > 2 ? (nz - 1) / 2.0 / ((z1 - z0) / (double)FS) : 0;
}
/* the frequency of the first cycle after the onset (|x| past 2 % of the peak), from its zero crossings 1 and 3 */
#define MS(x) ((uint32_t)((x) * FS / 1000))
static double freq_first(void)
{
    uint32_t i = 1, z[3], nz = 0;
    int32_t th = 0;
    for (i = 0; i < (uint32_t)MS(60); i++)
        th = abs(buf[i]) > th ? abs(buf[i]) : th;
    th /= 50;
    i = 1;
    while (i < KN && abs(buf[i]) < th)
        i++;
    for (; i < KN && nz < 3u; i++)
        if ((buf[i - 1] < 0) != (buf[i] < 0))
            z[nz++] = i;
    return nz == 3u ? (double)FS / (z[2] - z[0]) : 0;
}
static double rms(uint32_t a, uint32_t e)
{
    double s = 0;
    uint32_t i;
    for (i = a; i < e; i++) s += (double)buf[i] * buf[i];
    return sqrt(s / (e - a));
}
static int32_t peak(uint32_t a, uint32_t e)
{
    int32_t m = 0;
    uint32_t i;
    for (i = a; i < e; i++) m = abs(buf[i]) > m ? abs(buf[i]) : m;
    return m;
}
/* brightness: the share of the level above ~400 Hz (two one-pole high-passes), against the whole */
static double bright(uint32_t a, uint32_t e)
{
    double l1 = 0, l2 = 0, c = 1 - exp(-2 * M_PI * 400.0 / FS), s = 0, h = 0;
    uint32_t i;
    for (i = a; i < e; i++) {
        double x = buf[i], h1, h2;
        l1 += c * (x - l1); h1 = x - l1;
        l2 += c * (h1 - l2); h2 = h1 - l2;
        if (i > a + MS0) { s += x * x; h += h2 * h2; }
    }
    return s > 0 ? sqrt(h / s) : 0;
}

int main(void)
{
    double f2, f100, a, b;
    uint32_t i;

    kick_reset();
    hit(KN, MS(20), 127);
    f2 = freq_first(); f100 = freq_at(100, 60);
    printf("    the default kick: %.0f Hz at the hit, %.0f Hz at 100 ms\n", f2, f100);
    ck("FREQ G1 rests near 49 Hz; DEPTH sweeps it from well above", fabs(f100 - 49) < 3 && f2 > 2.5 * f100 &&
       str_eq(ENG_KICK.edit[0].names[ENG_KICK.edit[0].def], "G1"));
    ck("  a 20 ms gate does not cut the ring (the engine's own envelope)", rms(MS(150), MS(200)) > rms(MS(20), MS(60)) * 0.05);
    quiet();
    {   /* TRACK */
        double lo0, lo1;
        trk[0].p[P_E3] = 110;                          /* (a long ring: the slow cycles counted) */
        kn = 24; hit(KN, MS(20), 127); lo0 = freq_at(100, 300); quiet();
        trk[0].p[P_E12] = 127; hit(KN, MS(20), 127); lo1 = freq_at(100, 300); quiet();
        trk[0].p[P_E12] = 0; trk[0].p[P_E3] = ENG_KICK.edit[3].def; kn = 60;
        printf("    note C1: TRACK 0 %.1f Hz, TRACK 100 %% %.1f Hz\n", lo0, lo1);
        ck("TRACK 0: the kick whatever note plays; 100 %: an octave below C2 (lane 1), an octave lower", fabs(lo0 - 49) < 3 &&
           fabs(lo1 - 49 / 2.0) < 2);
    }
    trk[0].p[P_E1] = 0; trk[0].p[P_E7] = 0;
    hit(KN, MS(20), 127);
    f2 = freq_first();
    printf("    DEPTH 0: the first cycle %.0f Hz\n", f2);
    ck("DEPTH 0: no sweep", fabs(f2 - 49) < 6);
    quiet();

    kick_reset(); trk[0].p[P_E2] = 10; hit(KN, MS(20), 127); a = freq_at(20, 10); quiet();
    trk[0].p[P_E2] = 80; hit(KN, MS(20), 127); b = freq_at(20, 10); quiet();
    printf("    at 20 ms: P.DEC 10 %.0f Hz, P.DEC 80 %.0f Hz\n", a, b);
    ck("P.DEC: a longer one is still higher at 20 ms", b > a * 1.5);

    kick_reset(); trk[0].p[P_E8] = 0; trk[0].p[P_E3] = 30; hit(KN, MS(20), 127); a = rms(MS(300), MS(400)) / rms(MS(5), MS(50)); quiet();
    trk[0].p[P_E3] = 90; hit(KN, MS(20), 127); b = rms(MS(300), MS(400)) / rms(MS(5), MS(50)); quiet();
    printf("    level at 300-400 ms against the hit: RESO 30 %.4f, RESO 90 %.3f\n", a, b);
    ck("RESO: a longer ring", b > a * 20 && b > 0.1);
    trk[0].p[P_E3] = 127; trk[0].p[P_REL] = 40; hit(KN, MS(1000), 127);
    a = rms(MS(800), MS(900)); b = rms(MS(1400), MS(1500));
    printf("    RESO 127: %.0f at 0.8 s (held), %.0f at 1.4 s (let go at 1 s)\n", a, b);
    ck("RESO 127: holds while the note is held, then falls in REL", a > rms(MS(5), MS(50)) * 0.5 && b < a * 0.05);
    quiet();
    ck("  the voice ends when it has rung out", !trk[0].v[0].active && !trk[0].v[1].active);

    kick_reset(); trk[0].p[P_E8] = 0; trk[0].p[P_E7] = 0; trk[0].p[P_E4] = 0; trk[0].p[P_E5] = 110;   /* (CHAR open) */
    trk[0].p[P_E3] = 100; trk[0].p[P_E1] = 0;          /* (a long ring, no sweep: the shape alone) */
    hit(MS(300), MS(20), 127); a = bright(MS(20), MS(150)); quiet();
    trk[0].p[P_E4] = 127; hit(MS(300), MS(20), 127); b = bright(MS(20), MS(150)); quiet();
    printf("    brightness 20-150 ms: PUNCH 0 %.5f, 127 %.5f\n", a, b);
    ck("PUNCH: saturation, more overtones", b > a * 3);
    trk[0].p[P_E4] = 30; trk[0].p[P_E6] = 0; hit(MS(300), MS(20), 127); a = bright(MS(20), MS(150)); quiet();
    trk[0].p[P_E6] = 100; hit(MS(300), MS(20), 127); b = bright(MS(20), MS(150)); quiet();
    printf("    RIPPLE 0 %.5f, 100 %.5f\n", a, b);
    ck("RIPPLE: FM of the character core, more overtones", b > a * 1.5);
    trk[0].p[P_E6] = 0; trk[0].p[P_E4] = 127; trk[0].p[P_E5] = 110; hit(MS(300), MS(20), 127); a = bright(MS(20), MS(150)); quiet();
    trk[0].p[P_E5] = 20; hit(MS(300), MS(20), 127); b = bright(MS(20), MS(150)); quiet();
    printf("    PUNCH 127: brightness CHAR 110 %.5f, CHAR 20 %.5f\n", a, b);
    ck("CHAR low: a darker kick (the saturation's overtones filtered)", b < a * 0.5);
    trk[0].p[P_E4] = 30;
    {   /* CLICK 127 against 0 (the rest the same, bit for bit): the burst's level against the kick's, first 3 ms */
        static int32_t b0[KN + CTL];
        double dd = 0, ss = 0;
        trk[0].p[P_E5] = 46; trk[0].p[P_E7] = 0; hit(MS(300), MS(20), 127); memcpy(b0, buf, sizeof b0); quiet();
        trk[0].p[P_E7] = 127; hit(MS(300), MS(20), 127); quiet();
        for (i = 0; i < MS(3); i++) { dd += (double)(buf[i] - b0[i]) * (buf[i] - b0[i]); ss += (double)b0[i] * b0[i]; }
        printf("    CLICK 127: the burst's level against the kick's in the first 3 ms %.2f\n", sqrt(dd / ss));
        ck("CLICK: a noise burst at the hit", sqrt(dd / ss) > 0.15);
    }

    kick_reset(); trk[0].p[P_E3] = 60; trk[0].p[P_E8] = 0;
    hit(KN, MS(20), 127); a = rms(MS(150), MS(250)) / peak(0, MS(60)); quiet();
    trk[0].p[P_E8] = 127; hit(KN, MS(20), 127); b = rms(MS(150), MS(250)) / peak(0, MS(60)); quiet();
    printf("    the tail against the peak: DYN 0 %.3f, DYN 127 %.3f\n", a, b);
    ck("DYN: the compressor brings the tail up against the peak", b > a * 1.3);
    trk[0].p[P_E9] = 0; hit(KN, MS(20), 127); a = rms(MS(20), MS(120)); quiet();
    trk[0].p[P_E9] = 127; hit(KN, MS(20), 127); b = rms(MS(20), MS(120)); quiet();
    printf("    DYN 127: BASS 0 %.0f, BASS 127 %.0f\n", a, b);
    ck("BASS: the lows pass the compressor's detector, louder", b > a * 1.15);
    {
        int32_t p0, p1;
        trk[0].p[P_E9] = 45; trk[0].p[P_E10] = 0; hit(KN, MS(20), 127); p0 = peak(0, MS(300)); a = rms(MS(20), MS(120)); quiet();
        trk[0].p[P_E10] = 127; hit(KN, MS(20), 127); p1 = peak(0, MS(300)); b = rms(MS(20), MS(120)); quiet();
        printf("    GAIN 0: peak %d rms %.0f; GAIN 127: peak %d rms %.0f\n", p0, a, p1, b);
        ck("GAIN: louder, held by the limiter", b > a * 1.4 && p1 < 2 * p0 + 4000);
    }

    kick_reset(); trk[0].p[P_E7] = 0; trk[0].p[P_E11] = 127; hit(KN, MS(20), 30); a = freq_first(); quiet();
    hit(KN, MS(20), 127); b = freq_first(); quiet();
    printf("    VEL 127: sweep start at velocity 30 %.0f Hz, 127 %.0f Hz\n", a, b);
    ck("VEL: a soft hit sweeps less", b > a * 1.3);
    trk[0].p[P_E11] = 0; trk[0].p[P_E8] = 0; hit(KN, MS(20), 30); a = freq_first(); f2 = peak(0, MS(60)); quiet();
    hit(KN, MS(20), 127); b = freq_first(); f100 = peak(0, MS(60)); quiet();
    printf("    VEL 0: velocity 30 %.0f Hz peak %.0f, 127 %.0f Hz peak %.0f\n", a, f2, b, f100);
    ck("  VEL 0: about the same sweep (within the saturation's shift), quieter", fabs(a - b) < b * 0.25 && f2 < f100 * 0.5);

    {   /* a retrigger on the ringing core: no step in the wave */
        int32_t o[2 * CTL], prev = 0, jump = 0, d;
        uint32_t s, k;
        kick_reset(); trk[0].p[P_E3] = 100; trk[0].p[P_E1] = 0; trk[0].p[P_E7] = 0; trk[0].p[P_E8] = 0;
        trk_note_on(&trk[0], 60, 127);
        for (s = 0; s < MS(200); s += CTL) mix_block(o, CTL);
        prev = o[2u * (CTL - 1)];
        trk_note_on(&trk[0], 60, 127);
        for (s = 0; s < MS(5); s += CTL) {
            mix_block(o, CTL);
            for (k = 0; k < CTL; k++) {
                d = abs(o[2u * k] - prev);
                jump = d > jump ? d : jump;
                prev = o[2u * k];
            }
        }
        printf("    retrigger: the largest step between samples %d\n", jump);
        ck("a new hit on a ringing core: no step in the wave (its phase goes on)", jump < 1500);
        quiet();
    }

    {   /* every preset */
        int ok = 1;
        for (i = 0; i < ENG_KICK.npresets; i++) {
            const preset_t *p = &ENG_KICK.presets[i];
            uint32_t k;
            int32_t pk;
            kick_reset();
            for (k = 0; k < 16u; k++) trk[0].p[P_E0 + k] = p->e[k];
            trk[0].p[P_REL] = p->env[3];
            hit(KN, MS(100), 127);
            pk = peak(0, KN);
            printf("    %-9s peak %6d, 0-200 ms rms %6.0f\n", p->name, pk, rms(0, MS(200)));
            ok &= pk > 2000 && pk < 40000;
            quiet();
            ok &= !trk[0].v[0].active;
        }
        ck("every preset sounds, bounded, and ends", ok);
    }

    kick_reset();
    {
        uint32_t pg, cg = 0;
        for (pg = 0; pg < NPAGES; pg++)
            cg |= PAGES[pg].scope == SC_CGEN && page_visible(pg);
        ck("a drum track: the DRUM grid (seq.c drum_track), no CHORD GEN pages", drum_track(&trk[0]) && !cg);
    }
    {   /* the grid as on the device: STEP, white keys 1 5 9 13 (lane 1), PLAY: four kicks a bar */
        uint32_t k, b, hits = 0, on = 0;
        int32_t o[2 * CTL];
        kick_reset();
        song.sel = 0;
        for (k = 0; k < NSTEP; k++) trk[0].step[k].time = ST_REST, trk[0].step[k].n = 0, trk[0].step[k].hit = 0;
        trk[0].p[P_SLEN] = 16;
        go_title("STEP"); frames(10);
        for (k = 0; k < 16u; k += 4u) { key_down(white(k)); key_up(white(k)); frame(); }
        for (k = 0; k < 16u; k++) hits += (trk[0].step[k].hit & 1u) != 0;
        song.g[G_BPM] = 120;
        transport_req = 1;
        for (b = 0; b < (uint32_t)(2.0 * FS / CTL); b++) {   /* 2 s: a bar at 120 BPM */
            uint32_t i, a = 0;
            events_block(CTL);
            mix_block(o, CTL);
            for (i = 0; i < CTL; i++) a = (uint32_t)abs(o[2u * i]) > a ? (uint32_t)abs(o[2u * i]) : a;
            on += a > 3000u && b && (b % (uint32_t)(0.5 * FS / CTL)) < 4u;   /* (each beat's first blocks) */
        }
        transport_req = 2; events_block(CTL);
        printf("    the grid: %u hits on lane 1, PLAY: %u beats that sound\n", hits, on);
        ck("STEP grid: white keys set lane 1 hits; PLAY strikes the kick on them", hits == 4u && on >= 3u);
    }

    {   /* the budget (12 voices): while the kick rings out (released after its step), track 2's chord rings out too
         * (released, as a CHORD GEN chord at its next tick) and track 3 strikes a new one: the release tails of the
         * chord go, the kick's stays (a drum part's newest hit: after the other released voices) */
        uint32_t i2, kv = 0, t3 = 0, b2;
        int32_t o[2 * CTL];
        kick_reset();
        for (i2 = 1; i2 < 3u; i2++) {
            trk[i2].p[P_MUTE] = 0; set_engine_of(&trk[i2], 0); trk[i2].p[P_VOICE] = V_POLY; trk[i2].p[P_REL] = 120;
        }
        for (b2 = 0; b2 < 8u; b2++) events_block(CTL);
        trk[0].p[P_E3] = 100;
        trk_note_on(&trk[0], 36, 127);
        for (i2 = 0; i2 < 6u; i2++) trk_note_on(&trk[1], (uint8_t)(48 + 3 * i2), 100);
        for (b2 = 0; b2 < 40u; b2++) mix_block(o, CTL);
        trk_note_off(&trk[0], 36);                     /* (the step's gate: the kick released, ringing) */
        for (i2 = 0; i2 < 6u; i2++) trk_note_off(&trk[1], (uint8_t)(48 + 3 * i2));
        for (b2 = 0; b2 < 10u; b2++) mix_block(o, CTL);
        for (i2 = 0; i2 < 8u; i2++) trk_note_on(&trk[2], (uint8_t)(60 + 2 * i2), 100);   /* 1 + 6 + 8 > 12 */
        for (b2 = 0; b2 < 4u; b2++) mix_block(o, CTL);
        for (i2 = 0; i2 < NVOICE; i2++) {
            kv += trk[0].v[i2].active && trk[0].v[i2].stage != 4u;
            t3 += trk[2].v[i2].active && trk[2].v[i2].stage != 4u;
        }
        printf("    track 2's chord ringing out, track 3 strikes 8 notes: the kick's voice sounding %u, track 3's %u\n", kv, t3);
        ck("the budget takes the chord's release tails before the ringing kick", kv == 1u && t3 == 8u);
        for (i2 = 0; i2 < 8u; i2++) trk_note_off(&trk[2], (uint8_t)(60 + 2 * i2));
        quiet();
    }

    {   /* (Phreak) the ENV page on the kick: ATK fades the hit in, DEC / SUS shorten it; ATK 0 SUS 127: the ring */
        double r0, ra, rs, t0, ts;
        kick_reset(); trk[0].p[P_E3] = 90;
        trk[0].p[P_ATK] = 0; trk[0].p[P_DEC] = 0; trk[0].p[P_SUS] = 127;
        hit(MS(400), 0, 127); r0 = rms(0, MS(4)); t0 = rms(MS(200), MS(300)); trk_note_off(&trk[0], kn); quiet();
        trk[0].p[P_ATK] = 70;
        hit(MS(400), 0, 127); ra = rms(0, MS(4)); trk_note_off(&trk[0], kn); quiet();
        trk[0].p[P_ATK] = 0; trk[0].p[P_DEC] = 40; trk[0].p[P_SUS] = 0;
        hit(MS(400), 0, 127); rs = rms(0, MS(4)); ts = rms(MS(200), MS(300)); trk_note_off(&trk[0], kn); quiet();
        printf("    ENV: the hit's first 4 ms %.0f (ATK 70: %.0f, SUS 0: %.0f); 200-300 ms %.0f (SUS 0 DEC 40: %.0f)\n",
               r0, ra, rs, t0, ts);
        ck("ENV on the kick: ATK softens the hit, DEC + SUS 0 cut the tail, ATK 0 / SUS 127 the full ring",
           ra < r0 * 0.5 && rs > r0 * 0.7 && ts < t0 * 0.2);
        ck("  the factory sounds' TRACK / DUCK / D.REL: 0 / 0 / 50 (D.REL as its default)",
           KICK_PRESETS[0].e[14] == 50 && KICK_PRESETS[NELEM(KICK_PRESETS) - 1u].e[14] == 50);
    }
    {   /* DUCK: a held pad on track 2 (the kick at LEVEL 0: the mix is the pad alone) */
        double hitlvl = 0, after = 0, off_hit = 1, mid = 0, half = 0;
        uint32_t b2;
        int32_t o[2 * CTL];
        kick_reset();
        trk[1].p[P_MUTE] = 0; set_engine_of(&trk[1], 0); trk[1].p[P_VOICE] = V_POLY; trk[1].p[P_SUS] = 127;
        for (b2 = 0; b2 < 8u; b2++) events_block(CTL);
        trk[0].p[P_LEVEL] = 0;
        trk_note_on(&trk[1], 57, 100);
        for (b2 = 0; b2 < 300u; b2++) mix_block(o, CTL);
        for (b2 = 0; b2 < 2u; b2++) {
            uint32_t k3;
            trk[0].p[P_E13] = b2 ? 127 : 0; trk[0].p[P_E14] = 50;
            hit(MS(300), MS(20), 127);
            hitlvl = rms(MS(3), MS(15));
            mid = rms(MS(40), MS(60));
            after = rms(MS(230), MS(260));
            if (!b2) off_hit = hitlvl;
            else printf("    DUCK 100 %%, D.REL 50 (197 ms): the pad at the hit %.0f (DUCK 0: %.0f), 40-60 ms %.0f, 230-260 ms %.0f\n",
                        hitlvl, off_hit, mid, after);
            trk_note_off(&trk[0], kn);
            for (k3 = 0; k3 < 600u; k3++) mix_block(o, CTL);
        }
        ck("DUCK: the other track pulled down at the hit, still well down 50 ms later (the pump), back after D.REL",
           hitlvl < off_hit * 0.1 && mid < off_hit * 0.25 && after > off_hit * 0.9);
        trk[0].p[P_E13] = 64;
        hit(MS(300), MS(20), 127);
        half = rms(MS(3), MS(15));
        trk_note_off(&trk[0], kn);
        { uint32_t k3; for (k3 = 0; k3 < 600u; k3++) mix_block(o, CTL); }
        printf("    DUCK 64: the pad at the hit %.1f dB\n", 20 * log10(half / off_hit));
        ck("  DUCK 64: about -12 dB at the hit (the depth's curve; measured over a few periods)", 20 * log10(half / off_hit) < -6 && 20 * log10(half / off_hit) > -16);
        trk_note_off(&trk[1], 57);
        quiet();
    }

    printf(bad_k ? "kick tests FAILED\n" : "kick tests passed\n");
    return bad_k != 0;
}
