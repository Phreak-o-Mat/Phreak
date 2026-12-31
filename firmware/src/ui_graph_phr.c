/* SPDX-License-Identifier: GPL-3.0-or-later */
/* (Phreak, 0.9.168) The panel's pictures in place of the oscilloscope (ui_graph.c draw_graph):
 *   SOUND    HOME and the pages without a picture of their own: the sound on the track, big (its name, its engine, its
 *            category), under it three cards: AMP (the ADSR), FILTER (its response: STAB's filter, ANALOG's, or none)
 *            and FX (the four sends), and a level meter of the output on the right
 *   FILTER   EDIT 3 FILTER (STAB, CMPLX, LOFI) and ANALOG's FILTER page: the response over 20 Hz .. 20 kHz, the
 *            resonance's peak at CUTOFF, the slope by TYPE; the envelope's reach dim above it
 *   RACK     a RACK track's EDIT and LANES pages: the eight lanes as pads (the machine, LEVEL as the pad's fill, a lit
 *            dot while it sounds, muted dim), the selected lane outlined and named with its decay's shape
 *   DELAY    DLY, DLY 2: the echoes over two bars (FDBK each, PING / WIDE / RAND left and right), TIME and MODE
 *   REVERB   REVERB, REVERB 2: PRE's gap, the tail's decay (SIZE) and brightness (DAMP), TYPE; FREEZE: held flat
 *   CHORUS   CHORUS: the two voices' delay swing (RATE, DEPTH)
 * The look as ui_graph.c's: curves THEME 2 px, guides RAISE, captions MID / DIM, the one active thing ACCENT. All on
 * cv_oy 0 (the panel's 0 .. 121). */
#if FELUCCA_STAB
static void sound_name(const track_t *t, char *b);   /* (ui_draw.c) */

#define GP_H 120                                     /* (H_GRAPH - 2) */

/* a small rounded card with a caption (MID) at its top left */
static void gp_card(int32_t x, int32_t y, int32_t w, int32_t h, const char *cap)
{
    cv_rrect(x, y, w, h, 4, T_RAISE, T_SURF);
    if (cap)
        cv_text_on(x + 5, y + 2, &AF_S, cap, T_MID, T_RAISE);
}

/* the ADSR in a box (x, y, w, h): attack linear, decay and release exponential, as graph_adsr */
static void gp_adsr(const track_t *t, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    int32_t a = 2 + t->p[P_ATK] * (w / 5) / 127, d = 3 + t->p[P_DEC] * (w / 5) / 127, r = 3 + t->p[P_REL] * (w / 4) / 127;
    int32_t sus = t->p[P_SUS] * 1000 / 127, top = y, bot = y + h, x1 = x + a, x3 = x + w - r, i, px, py, e = 32768;
#define GY(l) (bot - (l) * (bot - top) / 1000)
    cv_line_t(x, bot, x1, top, c, 2);
    px = x1, py = top;
    for (i = 1; i <= d; i++) {
        e = (e * (32768 - 150733 / d)) >> 15;
        cv_line_t(px, py, x1 + i, GY(sus + ((1000 - sus) * e >> 15)), c, 2);
        px = x1 + i, py = GY(sus + ((1000 - sus) * e >> 15));
    }
    cv_line_t(px, py, x3, GY(sus), c, 2);
    px = x3, py = GY(sus), e = 32768;
    for (i = 1; i <= r; i++) {
        e = (e * (32768 - 150733 / r)) >> 15;
        cv_line_t(px, py, x3 + i, GY(sus * e >> 15), c, 2);
        px = x3 + i, py = GY(sus * e >> 15);
    }
#undef GY
}

/* a filter's response, in dB (x 16) at oct octaves (x 64) from its cutoff: TYPE's slope (LP24 -24, LP12 -12, LP6 -6
 * dB an octave; HP the mirror; BP both sides at -12), the resonance's peak (up to +18 dB) narrowing as it grows */
static int32_t gp_resp(uint32_t type, int32_t oct, int32_t reso)
{
    int32_t pk = reso * 18 * 16 / 127, w = 64 - reso * 40 / 127, d = oct, db, bump;
    int32_t ad = d < 0 ? -d : d;
    bump = ad < 2 * w ? pk * (2 * w - ad) * (2 * w - ad) / (4 * w * w) : 0;   /* (a smooth hump at the cutoff) */
    switch (type) {
    case 1: db = d > 0 ? -24 * 16 * d / 64 : 0; break;               /* LP24 */
    case 2: db = d > 0 ? -12 * 16 * d / 64 : 0; break;               /* LP12 */
    case 3: db = d > 0 ? -6 * 16 * d / 64 : 0; bump /= 3; break;     /* LP6: hardly a peak */
    case 4: db = -12 * 16 * ad / 64; break;                          /* BP */
    case 5: db = d < 0 ? -12 * 16 * ad / 64 : 0; break;              /* HP */
    default: return 0;
    }
    return db + bump;
}
/* the response curve in a box: 20 Hz .. 20 kHz (10 octaves) across, +18 .. -36 dB down; the cutoff at cut (0..127 ->
 * the 10 octaves); a dim second curve where the envelope reaches (env: -64..63, 0 none) */
static void gp_filter(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t type, int32_t cut, int32_t reso, int32_t env,
                      uint16_t c)
{
    int32_t pass, i, px = 0, py = 0;
    int32_t z = y + h * 18 / 54;                         /* the 0 dB line */
    uint16_t fb[4];
    if (c != T_DIM) {                                    /* (0.9.223) the pass band filled (not the dim set curve) */
        int32_t xc = x + clamp(cut, 0, 127) * w / 127;
        cv_fill_bands(fb);
        for (i = 0; i < w; i++) {
            int32_t oct = (x + i - xc) * 640 / w, db = type ? gp_resp(type, oct, reso) : 0;
            cv_fill_col(x + i, clamp(z - db * h / (54 * 16), y, y + h), y + h, y, y + h, fb, 0);
        }
    }
    cv_rect(x, z, w, 1, T_LINE);
    for (pass = env ? 0 : 1; pass < 2; pass++) {
        int32_t cc = clamp(cut + (pass ? 0 : env * 2), 0, 127), xc = x + cc * w / 127;
        for (i = 0; i < w; i++) {
            int32_t oct = (x + i - xc) * 640 / w;        /* (x 64: 10 octaves across) */
            int32_t db = type ? gp_resp(type, oct, reso) : 0, yy = clamp(z - db * h / (54 * 16), y, y + h);
            if (i)
                cv_line_t(px, py, x + i, yy, pass ? c : T_DIM, pass ? 2 : 1);
            px = x + i, py = yy;
        }
    }
}
/* the track's filter, if it has one (STAB's: its TYPE; ANALOG's: always), else 0 */
static int gp_filter_of(const track_t *t, uint32_t *type, int32_t *cut, int32_t *reso, int32_t *env)
{
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    if (t->eng_req % NENGINES == ENGI_RACK) {            /* (Phreak 2) the selected lane's (P_E8..P_E11) */
        *type = (uint32_t)clamp(t->p[P_E8], 0, VF_NTYPE - 1);
        *cut = t->p[P_E9], *reso = t->p[P_E10], *env = t->p[P_E11];
        return 1;
    }
    if (e->edit[15].names == N_VF_TYPE) {                /* STAB, CMPLX, LOFI (vfilt.c) */
        *type = (uint32_t)clamp(t->p[VF_TYPE], 0, VF_NTYPE - 1);
        *cut = t->p[VF_CUT], *reso = t->p[VF_RESO], *env = t->p[VF_ENVAMT];
        return 1;
    }
    if (t->eng_req % NENGINES == ENGI_PH3) {             /* (Phreak 2) PH-3: a low-pass, CUTOFF PEAK EG INT on E8..E10 */
        *type = 2u;
        *cut = t->p[P_E8], *reso = t->p[P_E9], *env = t->p[P_E10];
        return 1;
    }
    if (t->eng_req % NENGINES == 0u) {                   /* ANALOG: TYPE LP / BP / HP, CUT RES on E4 E5 */
        static const uint8_t AT[3] = {2, 4, 5};
        *type = AT[clamp(t->p[P_FTYPE], 0, 2)];
        *cut = t->p[P_E4], *reso = t->p[P_E5], *env = 0;
        return 1;
    }
    return 0;
}

/* the output's level: the oscilloscope's last 256 samples' peak, 0..32767 */
static int32_t gp_level(void)
{
    uint32_t i, w = scope_w;
    int32_t m = 0;
    for (i = 0; i < 256u; i++) {
        int32_t v = scope_buf[(w - 1u - i) & (SCOPE_N - 1u)];
        v = v < 0 ? -v : v;
        m = v > m ? v : m;
    }
    return m;
}

/* SOUND: what plays on the track */
static void graph_sound(const track_t *t, uint16_t c)
{
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    static const char *const CATN[] = {"", "BASS", "LEAD", "PAD", "PLUCK", "KEYS", "DRUM", "FX", "OTHER"};
    char nm[20], b[24];
    uint32_t type, i, cat = user_of(t) < UP_SLOTS ? 0u : preset_cat(t->eng_req % NENGINES, t->preset);
    int32_t cut, reso, env, lv, lh;
    sound_name(t, nm);
    if (!nm[0])
        str_cpy(nm, e->name, sizeof nm);
    /* the head: TRACK n, the engine and the category; the name big */
    str_cpy(b, "T", sizeof b);
    fmt_int(b + 1, (int32_t)(t - trk) + 1);
    cv_rrect(PANEL_X0, 6, 22, 16, 4, c, T_SURF);
    cv_text_on(PANEL_X0 + (22 - text_w(&AF_S, b)) / 2, 8, &AF_S, b, T_INK, c);
    cv_text(PANEL_X0 + 28, 8, &AF_S, e->name, T_MID);
    if (cat && cat < NELEM(CATN))
        cv_text_r(214, 8, &AF_S, CATN[cat], T_DIM, T_SURF);
    if (user_of(t) < UP_SLOTS)
        cv_text_r(214, 8, &AF_S, "USER", T_ACCENT, T_SURF);
    cv_text_fit(PANEL_X0, 26, text_w(&AF_L, nm) <= 200 ? &AF_L : &AF_M, nm, T_TEXT, T_SURF, 200);
    /* the level: a meter at the right edge */
    lv = gp_level();
    lh = lv * 52 / 32767;
    cv_rrect(220, 6, 8, 54, 3, T_RAISE, T_SURF);
    if (lh > 2)
        cv_rrect(221, 59 - lh, 6, lh, 2, lv > 30000 ? T_WARN : c, T_RAISE);
    /* three cards: AMP, FILTER, FX */
    gp_card(PANEL_X0, 64, 70, 54, "AMP");
    if (e->oneshot)
        cv_text_on(PANEL_X0 + 12, 90, &AF_S, "HITS", T_DIM, T_RAISE);
    else
        gp_adsr(t, PANEL_X0 + 6, 82, 58, 30, c);
    gp_card(PANEL_X0 + 75, 64, 70, 54, "FILTER");
    if (gp_filter_of(t, &type, &cut, &reso, &env) && type)
        gp_filter(PANEL_X0 + 80, 80, 60, 34, type, cut, reso, env, c);
    else
        cv_text_on(PANEL_X0 + 87, 90, &AF_S, type ? "-" : "OFF", T_DIM, T_RAISE);
    gp_card(PANEL_X0 + 150, 64, 70, 54, 0);           /* FX: the four sends */
    for (i = 0; i < 4u; i++) {                            /* the sends: DST CHO DLY REV, a bar each */
        static const char *const FN[4] = {"DST", "CHO", "DLY", "REV"};
        int32_t v = clamp(t->p[P_DIST + i], 0, 127), bw = v * 34 / 127, y = 66 + (int32_t)i * 13;
        cv_text_on(PANEL_X0 + 155, y, &AF_S, FN[i], v ? T_MID : T_DIM, T_RAISE);
        cv_rrect(PANEL_X0 + 180, y + 4, 34, 5, 2, T_SURF, T_RAISE);
        if (bw > 2)
            cv_rrect(PANEL_X0 + 180, y + 4, bw, 5, 2, c, T_SURF);
    }
}

/* MENU > LARGE's strip on HOME: the sound's name, its engine and a small ADSR */
static void graph_sound_strip(const track_t *t, uint16_t c)
{
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    char nm[20];
    sound_name(t, nm);
    if (!nm[0])
        str_cpy(nm, e->name, sizeof nm);
    cv_text(PANEL_X0 + 2, 4, &AF_S, e->name, T_MID);
    cv_text_fit(PANEL_X0 + 2, 20, text_w(&AF_L, nm) <= 140 ? &AF_L : &AF_M, nm, T_TEXT, T_SURF, 140);
    if (!e->oneshot)
        gp_adsr(t, 162, 10, 62, 38, c);
}

/* (0.9.216) the parameter that is track t's filter CUTOFF (where gp_filter_of finds one: vfilt.c's, ANALOG's), else P_COUNT */
static uint32_t gp_cut_id(const track_t *t)
{
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    if (t->eng_req % NENGINES == ENGI_RACK)
        return P_COUNT;
    if (e->edit[15].names == N_VF_TYPE)
        return VF_CUT;
    if (t->eng_req % NENGINES == ENGI_PH20)              /* (its LOWPASS: the one the modulation moves) */
        return P_E14;
    if (t->eng_req % NENGINES == ENGI_PH3)
        return P_E8;
    return t->eng_req % NENGINES == 0u ? P_E4 : P_COUNT;
}
/* (0.9.216) parameter id of track t as the modulation plays it now (mod.c mod_show_*): *v the value, 1 when the
 * modulation moves it (an LFO's DEST, the matrix, AFTERTOUCH; the CUTOFF also by the voices' LFO 1 FLT, ENV FLT) */
static int mod_live(const track_t *t, uint32_t id, int32_t *v)
{
    uint32_t k = (uint32_t)(t - trk) % NPART, j, n = mod_show_n[k];
    int32_t live = t->p[id];
    int on = 0;
    for (j = 0; j < n && j < NMSLOT_LFO; j++)
        if (mod_show_id[k][j] == id) {
            live = mod_show_v[k][j];
            on = 1;
            break;
        }
    if (mod_show_cut_on[k] && id == gp_cut_id(t)) {
        for (j = 0; j < NVOICE && !t->v[j].active; j++)
            ;
        if (j < NVOICE) {                                 /* (a voice sounds: its offset is now's) */
            live += mod_show_cut[k] >> 8;
            on = 1;
        }
    }
    *v = live;
    return on;
}

/* FILTER: the response, big (0.9.216: where the modulation moves CUTOFF, the set curve dim and the played one over it) */
static void graph_filter(const track_t *t, uint16_t c)
{
    uint32_t type = 0;
    int32_t cut = 0, reso = 0, env = 0, i;
    char b[32];
    int32_t live;
    gp_filter_of(t, &type, &cut, &reso, &env);
    for (i = 1; i < 10; i++)                             /* the octaves: faint guides */
        cv_rect(PANEL_X0 + i * PANEL_W / 10, 24, 1, 86, T_GRID);
    if (type && gp_cut_id(t) < P_COUNT && mod_live(t, gp_cut_id(t), &live) && clamp(live, 0, 127) != cut) {
        gp_filter(PANEL_X0, 24, PANEL_W, 86, type, cut, reso, env, T_DIM);
        gp_filter(PANEL_X0, 24, PANEL_W, 86, type, clamp(live, 0, 127), reso, env, c);
    } else if (type)
        gp_filter(PANEL_X0, 24, PANEL_W, 86, type, cut, reso, env, c);
    else
        cv_text(PANEL_X0 + 80, 60, &AF_M, "FILTER OFF", T_DIM);
    cv_text(PANEL_X0, 4, &AF_S, N_VF_TYPE[type < VF_NTYPE ? type : 0], type ? c : T_DIM);
    str_cpy(b, "CUT ", sizeof b);
    fmt_int(b + str_len(b), cut);
    str_cpy(b + str_len(b), "  RES ", 7);
    fmt_int(b + str_len(b), reso);
    cv_text_r(228, 4, &AF_S, b, T_TEXT, T_SURF);
    cv_text(PANEL_X0, 108, &AF_S, "20", T_DIM);
    cv_text_r(228, 108, &AF_S, "20K", T_DIM, T_SURF);
}

/* RACK: the lanes as pads */
static void graph_rack(const track_t *t, uint16_t c)
{
    uint32_t ti = rack_ti(t), sel = rack_sel[rack_ti(t)] % NLANE, l, mute = drum_mute[ti % NPART];
    char b[24];
    for (l = 0; l < NLANE; l++) {
        const uint8_t *ln = rack_lane[ti][l];
        int32_t x = PANEL_X0 + (int32_t)(l % 4u) * 55, y = 4 + (int32_t)(l / 4u) * 40, lv = clamp(t->p[P_LN0 + l], 0, 127);
        int32_t lw = lv * 30 / 127;
        int mu = (mute >> l) & 1u;
        uint16_t fill = mu ? T_RAISE : l == sel ? c : T_RAISE, ink = l == sel && !mu ? T_INK : mu ? T_DIM : T_TEXT;
        cv_rrect(x, y, 51, 36, 5, fill, T_SURF);
        if (!mu && lw > 0)                               /* LEVEL: a line along the pad's foot */
            cv_rect(x + 5, y + 31, lw, 2, l == sel ? T_INK : c);
        cv_text_on(x + 5, y + 3, &AF_M, RACK_ABBR[rack_m(ln)], ink, l == sel && !mu ? c : T_RAISE);
        b[0] = (char)('1' + l), b[1] = 0;
        cv_text_r(x + 47, y + 21, &AF_S, b, l == sel && !mu ? T_INK : T_DIM, l == sel && !mu ? c : T_RAISE);
    }
    {   /* the selected lane: its name and its decay's shape */
        const uint8_t *ln = rack_lane[ti][sel];
        int32_t d = 8 + ln[2] * 90 / 127, i, px = 120, py = 92, e = 32768;
        str_cpy(b, "LANE ", sizeof b);
        fmt_int(b + 5, (int32_t)sel + 1);
        cv_text(PANEL_X0, 88, &AF_S, b, T_MID);
        cv_text(PANEL_X0, 101, &AF_M, N_RACK_M[rack_m(ln)], T_TEXT);
        cv_rect(120, 116, 108, 1, T_RAISE);
        for (i = 1; i <= 108; i++) {
            int32_t yy;
            e = i <= d ? (e * (32768 - 150733 / d)) >> 15 : 0;
            yy = 116 - (e * 24 >> 15);
            cv_line_t(px, py, 120 + i, yy, c, 2);
            px = 120 + i, py = yy;
            if (!e)
                break;
        }
    }
}

/* (Phreak 2) a D track's MIX: the eight lanes on the panorama (the selected one filled), under it their DLY and REV
 * sends side by side */
static void graph_rack_mix(const track_t *t, uint16_t c)
{
    uint32_t ti = rack_ti(t), sel = rack_sel[ti] % NLANE, l, row;
    int32_t x0 = 22, x1 = 216, y = 50;
    cv_rect(x0, y, x1 - x0, 1, T_RAISE);
    cv_rect((x0 + x1) / 2, y - 4, 1, 9, T_RAISE);
    cv_text(PANEL_X0, y - 4, &AF_S, "L", T_DIM);
    cv_text_r(228, y - 4, &AF_S, "R", T_DIM, T_SURF);
    for (l = 0; l < NLANE; l++) {                        /* each lane's chip in its place, a line to its PAN */
        const uint8_t *ln = rack_lane[ti][l];
        int32_t px = (x0 + x1) / 2 + ((int32_t)ln[RK_PAN] - 64) * (x1 - x0) / 128, cx = 26 + (int32_t)l * 25;
        uint16_t f = l == sel ? c : T_RAISE;
        cv_line_t(cx + 9, 19, px, y - 1, l == sel ? c : T_DIM, 1);
        cv_rrect(px - 1, y - 2, 3, 5, 1, l == sel ? c : T_MID, T_SURF);
        cv_rrect(cx, 6, 19, 13, 3, f, T_SURF);
        cv_text_in(cx, 6 + CAP_IN(S, 13), 19, &AF_S, RACK_ABBR[rack_m(ln)], l == sel ? T_INK : T_TEXT, f);
    }
    for (row = 0; row < 2u; row++) {                     /* DLY, REV */
        int32_t yb = 62 + (int32_t)row * 26;
        cv_text(PANEL_X0, yb + 5, &AF_S, row ? "REV" : "DLY", T_MID);
        for (l = 0; l < NLANE; l++) {
            int32_t bx = 44 + (int32_t)l * 23, v = rack_lane[ti][l][row ? RK_REV : RK_DLY], h = v * 18 / 127;
            cv_rrect(bx, yb, 18, 21, 3, T_RAISE, T_SURF);
            if (h > 1)
                cv_rrect(bx + 2, yb + 19 - h, 14, h, 2, l == sel ? c : T_MID, T_RAISE);
        }
    }
}

/* (Phreak 2) what sounds: bit v of D1..D8 (a lane's voice playing), S1..S3 (a part's voice) */
static uint32_t vt_sounding(void)
{
    uint32_t m = 0, v, i;
    const drum_lane_t *K = rack_lanes_of(&trk[0]);
    for (v = 0; K && v < NLANE; v++)
        if (K[v].owner && K[v].owner <= NVOICE && trk[0].v[K[v].owner - 1u].active && !vt_muted(v))
            m |= 1u << v;
    for (v = 1; v < NTRK; v++)
        for (i = 0; i < NVOICE; i++)
            if (trk[v].v[i].active && !trk[v].p[P_MUTE]) {
                m |= 1u << (NLANE + v - 1u);
                break;
            }
    return m;
}
/* (Phreak 2) HOME with eleven tracks: D1..D8 as pads (their machine's short name, Dn, a dot while it sounds; muted:
 * framed REC, MUTE), S1..S3 as tiles (Sn and the engine, the sound's name, CHD with CHORD GEN on); the selected
 * one filled. 0.9.223: a sounding one lights up whole (its fill half ACCENT; the selected one brighter), no dot */
static void graph_home_vt(uint16_t c)
{
    uint32_t v, cur = vt_cur(), snd = vt_sounding();
    char b[20], lb[3];
    for (v = 0; v < VT_N; v++) {
        int32_t x, y, w, h;
        int mu = vt_muted(v), sel = v == cur;
        int lit = (int)((snd >> v) & 1u) && !mu;
        uint16_t f = sel ? c : mu ? T_SURF : T_RAISE, ink = sel ? T_INK : mu ? T_DIM : T_TEXT;
        if (lit)                                                 /* (0.9.223) sounding: the tile lights up */
            f = sel ? ux_mix_rgb(c, vt_hue(v), 50) : ux_mix_rgb(f, vt_hue(v), 60);   /* (in its track's colour) */
        if (v < NLANE)
            x = PANEL_X0 - 4 + (int32_t)(v % 4u) * 57, y = 4 + (int32_t)(v / 4u) * 34, w = 54, h = 30;
        else
            x = PANEL_X0 - 4 + (int32_t)(v - NLANE) * 76, y = 74, w = 72, h = 42;
        cv_rrect(x, y, w, h, 5, f, T_SURF);
        if (mu)
            cv_frame(x, y, w, h, T_REC);
        else if (!lit)
            cv_rect(x + 3, y + h - 2, w - 22, 2, vt_hue(v));  /* (0.9.223) its colour: a line along the bottom, clear of the D label */
        vt_label(v, lb);
        if (v < NLANE) {
            cv_text_on(x + 5, y + 3, &AF_M, vt_abbr(v), ink, f);
            cv_text_r(x + w - 4, y + 17, &AF_S, mu ? "MUTE" : lb, mu ? T_REC : sel ? T_INK : lit ? ux_mix_rgb(f, 0xFFFFu, 55) : T_DIM, f);
        } else {
            const track_t *t = &trk[v - NLANE + 1u];
            str_cpy(b, lb, sizeof b);
            str_cpy(b + 2, " ", 2);
            str_cpy(b + 3, ENGINES[t->eng_req % NENGINES]->name, sizeof b - 3);
            cv_text_on(x + 5, y + 3, &AF_S, b, sel ? T_INK : lit ? ux_mix_rgb(f, 0xFFFFu, 60) : T_MID, f);
            sound_name(t, b);
            cv_text_fit(x + 5, y + 17, &AF_S, b, ink, f, w - 10);
            if (mu)
                cv_text_r(x + w - 4, y + h - 13, &AF_S, "MUTE", T_REC, f);
            else if (cg_set[(v - NLANE + 1u) % NTRK][CG_ON])
                cv_text_r(x + w - 4, y + h - 13, &AF_S, "CHD", sel ? T_INK : lit ? ux_mix_rgb(f, 0xFFFFu, 70) : vt_hue(v), f);
        }
        if (((snd >> v) & 1u) && !lit && !mu)                    /* sounding (muted: none): a dot */
            cv_rrect(x + 6, y + h - 7, 4, 4, 2, sel ? T_INK : T_ACCENT, f);
    }
}

/* (Phreak 2) a D track's ENV: its level over time (rack_amp_env) from the hit, the attack, the hold, the decay to -60 dB;
 * DEC 127: no decay of its own, the machine's (a dim line on); ATK HOLD DEC in ms top right */
/* (0.9.223) samples since the selected lane's hit while it sounds, else all ones */
static uint32_t rk_env_now(const track_t *t)
{
    uint32_t ti = rack_ti(t), sel = rack_sel[ti] % NLANE;
    const drum_lane_t *K = rack_lanes_of(t);
    if (!K || !K[sel].owner || K[sel].owner > NVOICE || !t->v[K[sel].owner - 1u].active)
        return 0xFFFFFFFFu;
    return rk_at[ti % NTRK][sel];
}
static void graph_rack_env(const track_t *t, uint16_t c)
{
    uint32_t ti = rack_ti(t), sel = rack_sel[ti] % NLANE, a, h, d, as, hs, ds, span, x;
    const uint8_t *l = rack_lane[ti][sel];
    int32_t top = 24, bot = 112, px = 0, py = bot;
    char b[32];
    a = l[RK_ATK], h = l[RK_HOLD], d = l[RK_ADEC];
    as = a * a * 4410u / 16129u * 10u, hs = h * h * 8820u / 16129u * 10u;
    ds = d >= 127u ? 0u : 441u + d * d * 132300u / 16129u;
    span = as + hs + (ds ? ds : 22050u);
    span = span < 8820u ? 8820u : span;
    cv_rect(PANEL_X0, bot + 1, PANEL_W, 1, T_RAISE);
    for (x = 0; x < (uint32_t)PANEL_W; x++) {
        uint32_t tt = (uint32_t)((uint64_t)x * span / PANEL_W);
        int32_t g = rack_amp_env(l, tt), y = bot - g * (bot - top) / 32767;
        if (x)
            cv_line_t(PANEL_X0 + (int32_t)x - 1, py, PANEL_X0 + (int32_t)x, y, d >= 127u && tt > as + hs ? T_DIM : c, 2);
        px = (int32_t)x, py = y;
    }
    (void)px;
    {                                                    /* (0.9.223) the lane sounding: a dot where its hit is now */
        uint32_t at = rk_env_now(t);
        if (at != 0xFFFFFFFFu && at < span) {
            int32_t ex = PANEL_X0 + (int32_t)((uint64_t)at * PANEL_W / span), ey = bot - rack_amp_env(l, at) * (bot - top) / 32767;
            cv_rect(ex, ey + 4, 1, bot - ey - 3 > 0 ? bot - ey - 3 : 0, T_MID);
            cv_rrect(ex - 3, ey - 3, 7, 7, 3, T_ACCENT, T_SURF);
        }
    }
    cv_text(PANEL_X0, 4, &AF_S, N_RACK_M[rack_m(l)], T_MID);
    str_cpy(b, "ATK ", sizeof b);
    fmt_int(b + str_len(b), (int32_t)(as / 44u));
    str_cpy(b + str_len(b), " HLD ", 6);
    fmt_int(b + str_len(b), (int32_t)(hs / 44u));
    str_cpy(b + str_len(b), d >= 127u ? " DEC -" : " DEC ", 7);
    if (d < 127u)
        fmt_int(b + str_len(b), (int32_t)(ds / 44u));
    cv_text_r(228, 4, &AF_S, b, T_TEXT, T_SURF);
}

/* DELAY: the echoes over two bars */
static void graph_delay(uint16_t c)
{
    uint32_t bs = beat_samples(), dl = delay_samples(), mode = (uint32_t)song.g[G_DMODE], k;
    int32_t fb = song.g[G_DFDBK], a = 32767, x, mid = 62;
    char b[32];
    cv_rect(PANEL_X0, mid, PANEL_W, 1, T_RAISE);
    for (k = 1; k < 8u; k++)                             /* the beats */
        cv_rect(PANEL_X0 + (int32_t)k * PANEL_W / 8, 24, 1, 76, k % 4u ? T_GRID : T_RAISE);
    cv_rrect(PANEL_X0 - 1, 24, 4, 76, 2, T_TEXT, T_SURF);   /* the hit */
    for (k = 1; k < 64u; k++) {
        int32_t h, side = 0;
        x = PANEL_X0 + (int32_t)((uint64_t)dl * k * (uint32_t)PANEL_W / (8u * bs));
        if (x >= PANEL_X0 + PANEL_W)
            break;
        a = (int32_t)((int64_t)a * clamp(fb * 32767 / 100, 0, 36000) >> 15);
        if (k == 1u)
            a = 32767;
        h = a * 36 / 32767;
        if (h < 1)
            break;
        if (mode == 1u)                                  /* PING: left, right, .. */
            side = k & 1u ? -1 : 1;
        else if (mode == 2u)                             /* WIDE: by turns, each its width */
            side = k & 1u ? -1 : 1;
        else if (mode == 3u)                             /* RAND */
            side = (int32_t)((k * 2654435761u) >> 30) - 2 + ((k * 2654435761u) >> 31 ? 1 : 0);
        if (!side)
            cv_rrect(x - 2, mid - h, 4, 2 * h, 2, c, T_SURF);
        else
            cv_rrect(x - 2, side < 0 ? mid - h : mid, 4, h, 2, side < 0 ? c : T_ACCENT, T_SURF);
    }
    str_cpy(b, N_DTIME[clamp(song.g[G_DTIME], 0, 12)], sizeof b);
    str_cpy(b + str_len(b), "  FDBK ", 8);
    fmt_int(b + str_len(b), fb);
    cv_text(PANEL_X0, 4, &AF_S, b, T_TEXT);
    cv_text_r(228, 4, &AF_S, N_DMODE[clamp(song.g[G_DMODE], 0, 3)], mode ? c : T_DIM, T_SURF);
    if (mode) {
        cv_text_r(228, 26, &AF_S, "L", T_DIM, T_SURF);
        cv_text_r(228, 86, &AF_S, "R", T_DIM, T_SURF);
    }
}

/* REVERB: PRE's gap, then the tail */
static void graph_reverb(uint16_t c)
{
    int32_t sz = song.g[G_RSIZE], dm = song.g[G_RDAMP], pre = song.g[G_RPRE] * 30 / 127, frz = song.g[G_RFRZ] != 0;
    int32_t len = 40 + sz * 170 / 127, x0 = PANEL_X0 + 6 + pre, i, top = 30, bot = 108, e = 32768, px = x0, py = top;
    char b[32];
    cv_rect(PANEL_X0, bot, PANEL_W, 1, T_RAISE);
    cv_rrect(PANEL_X0, top, 3, bot - top, 1, T_TEXT, T_SURF);   /* the sound */
    for (i = 0; x0 + i < 228; i++) {                     /* the tail: its decay, filled dim, its outline bright */
        int32_t y;
        if (!frz)
            e = i < 2 ? 32768 : (e * (32768 - 150733 / len)) >> 15;
        y = bot - (e * (bot - top) >> 15);
        if (y < bot - 1)
            cv_rect(x0 + i, y, 1, bot - y, T_TINT);
        if (i)
            cv_line_t(px, py, x0 + i, y, c, 2);
        px = x0 + i, py = y;
        if (!frz && e < 200)
            break;
    }
    str_cpy(b, "PRE ", sizeof b);                        /* PRE and DAMP under it */
    fmt_int(b + 4, song.g[G_RPRE]);
    str_cpy(b + str_len(b), "  DAMP ", 8);
    fmt_int(b + str_len(b), dm);
    cv_text_r(228, 20, &AF_S, b, T_MID, T_SURF);
    str_cpy(b, N_RTYPE[clamp(song.g[G_RTYPE], 0, 4)], sizeof b);
    cv_text(PANEL_X0, 4, &AF_S, b, c);
    str_cpy(b, frz ? "FREEZE" : "SIZE ", sizeof b);
    if (!frz)
        fmt_int(b + str_len(b), sz);
    cv_text_r(228, 4, &AF_S, b, frz ? T_ACCENT : T_TEXT, T_SURF);
}

/* CHORUS: the two voices' delay swing */
static void graph_chorus(uint16_t c)
{
    int32_t r = 1 + song.g[G_CRATE] * 6 / 127, d = 4 + song.g[G_CDEPTH] * 30 / 127, i, p0 = 0, p1 = 0;
    for (i = 0; i < PANEL_W; i++) {
        uint32_t ph = (uint32_t)i * (uint32_t)r * (0xFFFFFFFFu / PANEL_W);
        int32_t y0 = 62 - (sine_i(ph) * d >> 15), y1 = 62 - (sine_i(ph + 0x80000000u) * d >> 15);
        if (i) {
            cv_line_t(PANEL_X0 + i - 1, p0, PANEL_X0 + i, y0, c, 2);
            cv_line_t(PANEL_X0 + i - 1, p1, PANEL_X0 + i, y1, T_ACCENT, 2);
        }
        p0 = y0, p1 = y1;
    }
    cv_text(PANEL_X0, 4, &AF_S, "CHORUS", T_MID);
}


/* (Phreak 2) PH-20's pages (eng_ph20.c). OSC 1 / OSC 2: the oscillator's wave, two cycles (OSC 2's at its SCALE and
 * PITCH against OSC 1's); MIXER: what goes into the filters, the levels and DRIVE in it; FILTER: the high-pass and the
 * low-pass as one band, the pass filled, the low-pass where the modulation has it now (the set one dim) */
static int32_t ph20_wave(uint32_t w, uint32_t ph, uint32_t pw)   /* one sample of a wave at phase ph, +-32767 */
{
    int32_t s = (int32_t)(ph >> 16) - 32768;
    switch (w) {
    case 0:  return osc_tri(ph);
    case 1:  return s;
    case 2:  return ph < pw ? 30000 : -30000;
    default: return 0;
    }
}
static void graph_ph20(const track_t *t, uint32_t pi, uint16_t c)
{
    static const int8_t SC1[4] = {-24, -12, 0, 12}, SC2[4] = {-12, 0, 12, 24};
    static const char *const T1[] = {"TRI", "SAW", "PLS", "NOISE"}, *const T2[] = {"SAW", "SQR", "PLS", "RING"};
    const int16_t *p = t->p;
    int32_t top = 26, bot = 104, mid = (top + bot) / 2, amp = (bot - top) / 2 - 2, i, px = 0, py = 0;
    uint32_t w1 = (uint32_t)p[P_E0] & 3u, w2 = (uint32_t)p[P_E4] & 3u, pw = 0x80000000u - (uint32_t)p[P_E1] * 15218388u;
    int32_t semi = SC2[p[P_E6] & 3] - SC1[p[P_E2] & 3] + clamp(p[P_E5], -12, 12);
    uint32_t r2, seed = 0x2545F491u;
    char b[24];
    uint16_t fb[4];
    {   /* OSC 2's rate against OSC 1's: 2^(semi / 12), Q16 */
        int32_t o = semi >= 0 ? semi / 12 : -((-semi + 11) / 12), st = semi - o * 12;
        static const uint16_t ST[12] = {32768, 34716, 36781, 38968, 41285, 43740, 46341, 49097, 52016, 55109, 58386, 61858};
        r2 = (uint32_t)ST[st] << 1;
        r2 = o >= 0 ? r2 << o : r2 >> -o;
    }
    if (pi == 3u) {                                       /* FILTER */
        int32_t z = 24 + 86 * 18 / 54, live, hc = p[P_E12], lc = p[P_E14], pass;
        for (i = 1; i < 10; i++)
            cv_rect(PANEL_X0 + i * PANEL_W / 10, 24, 1, 86, T_GRID);
        if (!mod_live(t, P_E14, &live))
            live = lc;
        live = clamp(live, 0, 127);
        cv_fill_bands(fb);
        for (pass = live != lc ? 0 : 1; pass < 2; pass++) {
            int32_t l = pass ? live : lc;
            for (i = 0; i < PANEL_W; i++) {
                int32_t oh = (i - hc * PANEL_W / 127) * 640 / PANEL_W, ol = (i - l * PANEL_W / 127) * 640 / PANEL_W;
                int32_t db = gp_resp(5, oh, p[P_E13]) + gp_resp(2, ol, p[P_E15]), yy = clamp(z - db * 86 / (54 * 16), 24, 110);
                if (pass)
                    cv_fill_col(PANEL_X0 + i, yy, 110, 24, 110, fb, 0);
                if (i)
                    cv_line_t(px, py, PANEL_X0 + i, yy, pass ? c : T_DIM, pass ? 2 : 1);
                px = PANEL_X0 + i, py = yy;
            }
        }
        cv_rect(PANEL_X0, z, PANEL_W, 1, T_LINE);
        cv_text(PANEL_X0, 4, &AF_S, "HP > LP", c);
        str_cpy(b, "HP ", sizeof b);
        fmt_int(b + str_len(b), hc);
        str_cpy(b + str_len(b), "  LP ", 6);
        fmt_int(b + str_len(b), lc);
        cv_text_r(228, 4, &AF_S, b, T_TEXT, T_SURF);
        cv_text(PANEL_X0, 108, &AF_S, "20", T_DIM);
        cv_text_r(228, 108, &AF_S, "20K", T_DIM, T_SURF);
        return;
    }
    cv_rect(PANEL_X0, mid, PANEL_W, 1, T_LINE);
    cv_fill_bands(fb);
    for (i = 0; i < PANEL_W; i++) {                       /* two cycles of OSC 1 across */
        uint32_t ph1 = (uint32_t)i * (0xFFFFFFFFu / (uint32_t)PANEL_W) * 2u;
        uint32_t ph2 = (uint32_t)(((uint64_t)ph1 * r2) >> 16);
        int32_t a = ph20_wave(w1, ph1, pw), v, y;
        if (w1 == 3u) {
            seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
            a = (int32_t)(seed >> 16) - 32768;
        }
        int32_t bq = w2 == 3u ? (ph2 < 0x80000000u ? a : -a) : ph20_wave(w2 == 0u ? 1u : 2u, ph2, w2 == 1u ? 0x80000000u : 0x20000000u);
        if (pi == 0u)
            v = a;
        else if (pi == 1u)
            v = bq;
        else {                                            /* MIXER: the levels, NOISE, DRIVE (a tanh) */
            int32_t nz;
            seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
            nz = (int32_t)(seed >> 16) - 32768;
            v = (a * p[P_E8] + bq * p[P_E9] + nz * p[P_E10] * 200 / 256) >> 7;
            v = vf_tanh(clamp(v, -150000, 150000) * (16 + p[P_E11] * 112 / 127) >> 5);
        }
        y = mid - clamp(v, -32767, 32767) * amp / 32767;
        cv_fill_col(PANEL_X0 + i, y, mid, top, bot, fb, y > mid);
        if (i)
            cv_line_t(px, py, PANEL_X0 + i, y, c, 2);
        px = PANEL_X0 + i, py = y;
    }
    if (pi == 0u) {
        cv_text(PANEL_X0, 4, &AF_S, "VCO 1", T_MID);
        cv_text_r(228, 4, &AF_S, T1[w1], c, T_SURF);
    } else if (pi == 1u) {
        cv_text(PANEL_X0, 4, &AF_S, "VCO 2", T_MID);
        str_cpy(b, T2[w2], sizeof b);
        str_cpy(b + str_len(b), semi >= 0 ? "  +" : "  ", 4);
        fmt_int(b + str_len(b), semi);
        cv_text_r(228, 4, &AF_S, b, c, T_SURF);
    } else
        cv_text(PANEL_X0, 4, &AF_S, "INTO THE FILTERS", T_MID);
}


/* (Phreak 2) PH-3's VOICE and OSC pages (eng_ph3.c). VOICE: the three oscillators as three lines at their pitch against
 * the played note (a stack), or three voices side by side (POLY); OSC: two cycles of the wave with SUB in it, and how far
 * EG INT bends the pitch at the envelope's top */
static void graph_ph3(const track_t *t, uint32_t pi, uint16_t c)
{
    static const char *const MD[7] = {"POLY", "UNISON", "OCTAVE", "FIFTH", "UNI RING", "POLY RING", "SWARM"};
    static const int8_t OFS[7][3] = {{0, 0, 0}, {0, 0, 0}, {0, -12, 12}, {0, 7, -12}, {0, 0, 0}, {0, 0, 0}, {0, -12, 0}};
    const int16_t *p = t->p;
    uint32_t mode = (uint32_t)p[P_E0] % 7u, k;
    int32_t top = 26, bot = 104, mid = (top + bot) / 2, i, px = 0, py = 0;
    char b[24];
    uint16_t fb[4];
    if (pi == 0u) {
        cv_text(PANEL_X0, 4, &AF_S, MD[mode], c);
        if (mode == 0u || mode == 5u) {                   /* three voices, a note each */
            for (k = 0; k < 3u; k++) {
                int32_t x = PANEL_X0 + 6 + (int32_t)k * (PANEL_W - 12) / 3;
                cv_rrect(x, 40, (PANEL_W - 12) / 3 - 8, 50, 4, T_RAISE, T_SURF);
                cv_text(x + 6, 46, &AF_S, k == 0u ? "VOICE 1" : k == 1u ? "VOICE 2" : "VOICE 3", T_MID);
                cv_rect(x + 6, 74, (PANEL_W - 12) / 3 - 20, 3, c);
                if (mode == 5u)
                    cv_text(x + 6, 80, &AF_S, "x 5TH", T_DIM);
            }
            cv_text_r(228, 4, &AF_S, "3 NOTES", T_TEXT, T_SURF);
            return;
        }
        for (i = -24; i <= 24; i += 12)                   /* octaves */
            cv_rect(PANEL_X0, mid - i * (bot - top) / 52, PANEL_W, 1, i ? T_GRID : T_LINE);
        for (k = 0; k < 3u; k++) {
            int32_t o = OFS[mode][k], y;
            y = mid - o * (bot - top) / 52;
            if (mode == 1u || mode == 4u || mode == 6u)   /* apart by DETUNE (drawn larger) */
                y += (int32_t)(k == 1u ? -1 : k == 2u ? 1 : 0) * (2 + p[P_E1] / 16);
            cv_rrect(PANEL_X0 + 20 + (int32_t)k * 60, y - 2, 52, 5, 2, k ? ux_mix_rgb(c, T_SURF, 30) : c, T_SURF);
        }
        cv_text(PANEL_X0, 108, &AF_S, "-2 OCT", T_DIM);
        cv_text_r(228, 108, &AF_S, "+2 OCT", T_DIM, T_SURF);
        cv_text_r(228, 4, &AF_S, "ONE NOTE", T_TEXT, T_SURF);
        return;
    }
    cv_rect(PANEL_X0, mid, PANEL_W, 1, T_LINE);
    cv_fill_bands(fb);
    for (i = 0; i < PANEL_W; i++) {                       /* two cycles, SUB an octave down under them */
        uint32_t ph = (uint32_t)i * (0xFFFFFFFFu / (uint32_t)PANEL_W) * 2u, pw = 0x80000000u - (uint32_t)p[P_E5] * 13527440u;
        uint32_t w = (uint32_t)p[P_E4] % 3u;
        int32_t v = w == 0u ? (int32_t)(ph >> 16) - 32768 : w == 1u ? (ph < pw ? 30000 : -30000) : osc_tri(ph), y;
        v = (v * 3) >> 2;
        v += (i < PANEL_W / 2 ? 10000 : -10000) * p[P_E6] / 127;   /* SUB: one cycle across the two */
        y = mid - clamp(v, -32767, 32767) * ((bot - top) / 2 - 2) / 32767;
        cv_fill_col(PANEL_X0 + i, y, mid, top, bot, fb, y > mid);
        if (i)
            cv_line_t(px, py, PANEL_X0 + i, y, c, 2);
        px = PANEL_X0 + i, py = y;
    }
    cv_text(PANEL_X0, 4, &AF_S, (uint32_t)p[P_E4] % 3u == 0u ? "SAW" : (uint32_t)p[P_E4] % 3u == 1u ? "SQR" : "TRI", c);
    str_cpy(b, "EG INT ", sizeof b);
    fmt_int(b + str_len(b), p[P_E7] * 24 / 64);
    str_cpy(b + str_len(b), " ST", 4);
    cv_text_r(228, 4, &AF_S, b, T_TEXT, T_SURF);
}

/* which picture a page without one of its own gets */
static int gp_page_is(const page_t *pg, const char *t0) { return str_eq(pg->title, t0); }
static void graph_phreak(const page_t *pg, const track_t *t, uint16_t c)
{
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    const char *ti = pg->scope == SC_ENGINE && pg->id[0] >= P_E0 && pg->graph == GR_NONE ? e->page_title[(pg->id[0] - P_E0) / 4u % 4u] : 0;
    cv_oy = 0;
    if (pg->scope == SC_GLOBAL) {
        if (gp_page_is(pg, "DLY") || gp_page_is(pg, "DLY 2"))
            graph_delay(c);
        else if (gp_page_is(pg, "REVERB") || gp_page_is(pg, "REVERB 2"))
            graph_reverb(c);
        else if (gp_page_is(pg, "CHORUS"))
            graph_chorus(c);
        else
            graph_sound(t, c);
        return;
    }
    if (ti && t->eng_req == ENGI_PH3 && pg->id[0] < P_E8) {
        graph_ph3(t, (uint32_t)(pg->id[0] - P_E0) / 4u, c);
        return;
    }
    if (ti && t->eng_req == ENGI_PH20) {
        graph_ph20(t, (uint32_t)(pg->id[0] - P_E0) / 4u % 4u, c);
        return;
    }
    if ((ti && str_eq(ti, "FILTER")) || gp_page_is(pg, "FILTER")) {
        graph_filter(t, c);
        return;
    }
    if (t->eng_req == ENGI_RACK && ti && str_eq(ti, "MIX")) {
        graph_rack_mix(t, c);
        return;
    }
    if (t->eng_req == ENGI_RACK && (pg->scope == SC_ENGINE || (pg->id[0] >= P_LN0 && pg->id[0] <= P_LN7))) {
        graph_rack(t, c);
        return;
    }
    graph_sound(t, c);
}
#endif
