/* SPDX-License-Identifier: GPL-3.0-or-later */
/* (Phreak 2) The eleven tracks the player sees: D1..D8, the lanes of a RACK on track 1, and S1..S3, tracks 2..4. Inside
 * the four parts stay (the formats, the voices, the second core); a D track is track 1 with that lane selected (ui.lane,
 * eng_rack.c rack_ui_sync), an S track a part. With no RACK on track 1 the layout is Felucca's four tracks (vt_on 0).
 *   ALGORITHM   the next / previous of the eleven (the page stays)
 *   GLO + black key 1..11   mute D1..D8 (eng_drum.c drum_mute: the lane) and S1..S3 (P_MUTE), latched
 *   the header  "D1".."D8" / "S1".."S3" in the track's badge
 *   the footer  a mute strip of the eleven over the page's place (muted: dashed REC, the selected framed) */
#if FELUCCA_STAB
#define VT_N (NLANE + NTRK - 1u)                 /* 11 */
static int vt_on(void) { return trk[0].eng_req % NENGINES == ENGI_RACK; }
static uint32_t vt_cur(void)                     /* 0..7 D1..D8, 8..10 S1..S3 */
{
    return song.sel == 0u ? (uint32_t)(ui.lane % NLANE) : NLANE - 1u + song.sel % NTRK;
}
static void vt_select(uint32_t v)
{
    v %= VT_N;
    if (v < NLANE) {
        track_select(0);
        if (ui.lane != v) {
            ui.lane = (uint8_t)v;                /* (rack_ui_sync: its values on the knobs, this frame) */
            ui.hot_t = 0;
            ui.force = 1;
        }
    } else {
        track_select(v - NLANE + 1u);
    }
}
static void vt_step(int32_t dir)
{
    int32_t v = (int32_t)vt_cur() + (dir > 0 ? 1 : -1);
    vt_select((uint32_t)clamp(v, 0, (int32_t)VT_N - 1));
}
static void vt_label(uint32_t v, char *b)        /* "D1" / "S2" (b holds 3) */
{
    b[0] = v < NLANE ? 'D' : 'S';
    b[1] = (char)('1' + (v < NLANE ? v : v - NLANE));
    b[2] = 0;
}
static const char *vt_abbr(uint32_t v)           /* the strip's cell: the lane's machine (BD), else S1..S3 */
{
    static char s[3];
    if (v < NLANE)
        return rack_lane_abbr(&trk[0], v);
    vt_label(v, s);
    return s;
}
static int vt_muted(uint32_t v)
{
    return v < NLANE ? (int)((drum_mute[0] >> v) & 1u) : trk[(v - NLANE + 1u) % NTRK].p[P_MUTE] != 0;
}
static void vt_mute_toggle(uint32_t v)
{
    if (v < NLANE)
        drum_mute[0] ^= (uint8_t)(1u << v);
    else if (v < VT_N) {
        track_t *t = &trk[(v - NLANE + 1u) % NTRK];
        t->p[P_MUTE] = (int16_t)!t->p[P_MUTE];
    }
    ui.force = 1;
}
static void vt_poll(void)                        /* (the main loop) a black key 9..11 pressed on a D track */
{
    uint32_t j = vt_jump;
    if (j & 0x80u) {
        vt_jump = 0;
        if (vt_on())
            vt_select(j & 0x7Fu);
    }
}
static uint32_t vt_sig(void)                     /* what the header and the strip show */
{
    uint32_t h = vt_cur() * 131u + drum_mute[0] * 7u, i;
    for (i = 1; i < NTRK; i++)
        h = h * 3u + (trk[i].p[P_MUTE] != 0);
    for (i = 0; i < NLANE; i++)
        h = h * 31u + rack_lane[0][i][0];
    return h;
}
#else
static int vt_on(void) { return 0; }
#endif
