/* SPDX-License-Identifier: GPL-3.0-only */
/* Phreak's settings ("PHS1", one storage.c object, OBJ_SETTINGS): the display and knob preferences, the panel's
 * calibration and favorites.c's favorites_t whole (the starred presets, the byte preferences prefs[], MIDI LEARN's
 * 64 entries). A settings object written by a later firmware may be longer: its first sizeof(persist_t) bytes are
 * read, as are those of a shorter (older Phreak) one, the rest taking 0, which every field reads as its default. Felucca's
 * settings (PER1..PER4, elsewhere in flash) are not read.
 * palette: UI_PAL_TAG + index. bold: the HOLD setting (panel.c hold_*); zoom: the LEDS setting (leds_*).
 * prefs[13] (Phreak): bit 0, 2ND CORE got its default ON (ui.c cpu2_default).
 * prefs[] (Felucca's factory[15], the same bytes): [28..31] CLICK / CLICK LEVEL / COUNT-IN, STYLE, MENU's flags (ui.c
 * PREF_*: append-only bits, 0 the default), the layers seen; [27] SCREEN OFF; [26] HOME; [25] LEDS INV; [24] MENU's
 * second flags (ui.c ui_prefs2); [14..23] the FX layer's key map (ui_layer.c fx_keys); [11] PRESETS > LIST's
 * category; [10] ANIM IDLE; [0..9], [12] CUSTOM, a palette of the user's (favorites.c ui_cpal) */
typedef struct {
    uint32_t magic, size;                        /* PERSIST_MAGIC, sizeof(persist_t) when written */
    uint32_t palette, lowcut, zoom, bold;
    panel_t panel;
    favorites_t favorites;
} persist_t;
#define PERSIST_MAGIC 0x31534850u                /* "PHS1" */
#define PERSIST_MIN (__builtin_offsetof(persist_t, favorites))   /* a shorter one is not settings */

/* n stored bytes at p -> the settings (normalized in place, p becomes a whole persist_t); 1 = read, 0 = not settings */
static int settings_import(persist_t *p, int n)
{
    uint32_t i;
    if (n < (int)PERSIST_MIN || p->magic != PERSIST_MAGIC)
        return 0;
    if ((uint32_t)n < sizeof *p)                 /* (an older Phreak's: what it lacks is 0, the defaults) */
        memset((uint8_t *)p + n, 0, sizeof *p - (uint32_t)n);
    p->size = sizeof *p;
    if (p->favorites.prefs[29] > 1u)             /* STYLE (ui.c ui_style): 2, the retired PIXEL = LINE; unknown = FLAT */
        p->favorites.prefs[29] = p->favorites.prefs[29] == 2u ? 1u : 0u;
    {   /* CLICK, CLICK LEVEL, COUNT-IN (ui.c ui_rec_prefs): two bits each, 3 is no value: the default (0) */
        uint32_t b = p->favorites.prefs[28], f;
        for (f = 0; f < 3u; f++)
            if (((b >> (2u * f)) & 3u) == 3u)
                b &= ~(3u << (2u * f));
        p->favorites.prefs[28] = (uint8_t)b;
    }
    if (p->favorites.prefs[27] > 7u)             /* SCREEN OFF (ui.c SCR_CODE): unknown = 0 */
        p->favorites.prefs[27] = 0;
    if (p->favorites.prefs[11] > 8u)             /* PRESETS LIST's category (ui.c ui_lcat, CAT_*): unknown = none */
        p->favorites.prefs[11] = 0;
    {   /* CUSTOM (favorites.c ui_cpal): [0..9] five RGB565 colours, [12] bit 0 stored, bit 1 in use, bit 2 the layout */
        uint8_t *f = p->favorites.prefs;
        f[12] &= 7u;
        if (!(f[12] & 1u)) {
            memset(f, 0, 10);
            f[12] = 0;
        }
    }
    p->favorites.filter = p->favorites.filter == 1u;
    for (i = 0; i < ML_N; i++) {                 /* MIDI LEARN: an entry of no CC that is learned, or of a track or a
                                                  * parameter this firmware does not have: empty */
        uint32_t e = p->favorites.learn[i];
        if (e && (!ml_free_cc(e & 127u) || ((e >> 7) & 3u) >= NTRK || ml_id(e >> 9) >= P_COUNT || (e >> 18)))
            p->favorites.learn[i] = 0;
    }
    p->palette = palette_to_stored(palette_from_stored(p->palette));
    settings.magic = SETTINGS_MAGIC;
    settings.palette = palette_from_stored(p->palette);
    settings.lowcut = p->lowcut;
    settings.zoom = p->zoom;
    settings_hold = (uint8_t)hold_from_stored(p->bold);
    settings_leds = (uint8_t)leds_from_stored(p->zoom);
    memcpy(&favorites, &p->favorites, sizeof favorites);
    if (p->panel.magic == PANEL_MAGIC) panel = p->panel;
    return 1;
}

/* Start with the last imported/saved object, including fields owned by a
 * feature absent from this build. No save-on-boot or extra flash writes. */
static void settings_export(persist_t *p)
{
    p->magic = PERSIST_MAGIC;
    p->size = sizeof *p;
    p->palette = palette_to_stored(settings.palette);
    p->lowcut = settings.lowcut;
    p->zoom = settings.zoom = leds_to_stored(settings.zoom, settings_leds);
    p->panel = panel;
    p->bold = hold_to_stored(p->bold, settings_hold);
    memcpy(&p->favorites, &favorites, sizeof favorites);
}
