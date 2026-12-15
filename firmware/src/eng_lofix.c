/* SPDX-License-Identifier: GPL-3.0-or-later */
/* (Phreak) LOFI with a filter: Felucca-Engines' LOFI (engines/src/eng_lofi.c, its CHIP and MOTN pages as they are)
 * plus STAB's part filter (vfilt.c) on EDIT 3 FILTER (CUTOFF RESO ENV DRIVE) and EDIT 4 F.ENV (ATK DEC REL TYPE):
 * multimode LP24 LP12 LP6 BP HP with resonance and drive, over the part's sum (stab_post). LOFI's sounds keep TYPE
 * OFF (their 8 values; the filter's 8 load as 0): they play as before, bit for bit. Its engine index stays LOFI's (3). */
static void lofix_note_on(track_t *t, voice_t *v)
{
    stab_part_t *sp = stab_part_of(t);
    if (sp)                                              /* the part's filter envelope: from the start */
        sp->env = t->p[VF_ATK] ? 0 : VF_ENV1 | VF_DONE;
    lofi_note_on(t, v);
}
static void lofix_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    stab_part_t *sp = stab_part_of(t);
    lofi_render(t, v, out, n, m);
    if (sp && m->cutoff > sp->cut)                       /* (CUTOFF's modulation: the voices' largest, as STAB) */
        sp->cut = m->cutoff;
}
static const engine_t ENG_LOFIX = {
    .name = "LOFI",
    .page_title = {"CHIP", "MOTN", "FILTER", "F.ENV"},
    .edit = {
        {"CHIP", F_ENUM, 0, 4, 0, N_CHIP, 0},
        {"WAVE", F_ENUM, 0, 4, 0, N_RWAVE, 0},
        {"DUTY", F_INT, 0, 127, 64, 0, 0},
        {"CRSH", F_PCT, 0, 127, 0, 0, 0},
        {"SWP", F_PCT, 0, 127, 0, 0, 0},
        {"VIB", F_PCT, 0, 127, 0, 0, 0},
        {"ARP", F_ENUM, 0, 3, 0, N_RARP, 0},
        {"TONE", F_PCT, 0, 127, 127, 0, 0},
        VF_EDITS(VF_OFF, 80, 30),
    },
    .presets = LOFI_PRESETS,
    .npresets = NELEM(LOFI_PRESETS),
    .note_on = lofix_note_on,
    .render = lofix_render,
    .block = stab_block,
    .post = stab_post,
    .mem = sizeof(stab_part_t),
    .knob = {P_E1, P_E2, P_E3, P_REL},
    .keep = 0x11,
    .amp = lofi_amp,
    .desc = lofi_desc,
};
