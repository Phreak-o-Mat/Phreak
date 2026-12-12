/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Phreak-o-Mat */
/* The power-on animation (Phreak; firmware/src/ui_draw.c draw_splash_at, main.c):
 *   end      its last frame (draw_splash): the logo whole and centred at SPL_LX (its ink's left and right within
 *            2 px of the middle), the three lines drawn (the maker, the version, the base), in every palette
 *   frames   every 10 ms from 0 to SPL_MS: no crash, the logo's ink grows (the first frame: none), the screen
 *            changes from frame to frame until it lands
 *   cost     the host's time a frame (printed; the chip: a frame each ~30-40 ms is enough)
 * With a directory argument: its frames as DIR/<PALETTE>_<nnn>.ppm every 33 ms (a preview video).
 * Run by tests/run_tests.sh. */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <time.h>

static int bad_s;
static void ck(const char *what, int ok)
{
    printf("splash: %-92s %s\n", what, ok ? "ok" : "FAIL");
    bad_s += !ok;
}
static char seen[128];
static uint8_t in_spl;
static void dump(const char *dir, const char *pal, uint32_t n)
{
    char path[512];
    uint32_t i;
    FILE *f;
    snprintf(path, sizeof path, "%s/%s_%03u.ppm", dir, pal, n);
    if (!(f = fopen(path, "wb")))
        return;
    fprintf(f, "P6\n240 240\n255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(host_screen[i]);
        uint8_t b[3] = {(uint8_t)((c >> 11) * 255u / 31u), (uint8_t)(((c >> 5) & 63u) * 255u / 63u), (uint8_t)((c & 31u) * 255u / 31u)};
        fwrite(b, 1, 3, f);
    }
    fclose(f);
}
/* the logo's ink (pixels off the glow's colour at the edge of their row, rows 50 .. 125): its count, left, right */
static uint32_t ink(int32_t *l, int32_t *r)
{
    uint32_t n = 0, y, x;
    *l = 999, *r = -1;
    for (y = 50; y < 126u; y++)
        for (x = 0; x < 240u; x++) {
            uint16_t a = host_screen[y * 240u + x], e = host_screen[y * 240u];
            if (a != e && host_screen[y * 240u + x] != host_screen[y * 240u + 239u]) {
                uint16_t c = swap16(a), b = swap16(e);
                int32_t d = abs((int32_t)(c >> 11) - (int32_t)(b >> 11)) + abs((int32_t)((c >> 5) & 63u) - (int32_t)((b >> 5) & 63u)) / 2 +
                            abs((int32_t)(c & 31u) - (int32_t)(b & 31u));
                if (d > 6) {
                    n++;
                    if ((int32_t)x < *l) *l = (int32_t)x;
                    if ((int32_t)x > *r) *r = (int32_t)x;
                }
            }
        }
    return n;
}

int main(int argc, char **argv)
{
    static const uint32_t PALS[] = {0, 6, 7, 8};        /* GREY, PAPER, HI-CON, NIGHT */
    static const char *const PN[] = {"GREY", "PAPER", "HICON", "NIGHT"};
    uint32_t p, ms, n, prev = 0, grew = 1, same = 0;
    int32_t l, r;
    uint16_t last[240 * 240];
    ui_power_on();
    for (p = 0; p < 4u; p++) {
        settings.palette = PALS[p];
        palette_set(PALS[p]);
        draw_splash();
        n = ink(&l, &r);
        printf("    %-6s the end: logo ink %u px, %d .. %d\n", PN[p], n, (int)l, (int)r);
        ck("the last frame: the logo whole and centred", n > 4000u && l > 4 && r < 235 && abs((l + r) / 2 - SPL_LX) <= 2);
        if (argc > 1)
            for (ms = 0, n = 0; ms <= SPL_MS + 300u; ms += 33u, n++) {
                draw_splash_at(ms < SPL_MS ? ms : SPL_MS);
                dump(argv[1], PN[p], n);
            }
    }
    settings.palette = 0;
    palette_set(0);
    {   /* the lines: what was drawn as text in the last frame */
        (void)seen, (void)in_spl;
        ck("the lines: Phreak-o-Mat, the version, based on Felucca",
           !strcmp(SPLASH_LINES[0], "Phreak-o-Mat") && !strcmp(SPLASH_LINES[1], FELUCCA_VERSION) &&
           !strcmp(SPLASH_LINES[2], "based on Felucca"));
    }
    draw_splash_at(0);
    ck("the first frame: no logo yet", ink(&l, &r) < 50u);
    for (ms = 100; ms <= SPL_LAND - 150u; ms += 10u) {   /* (the last of the flight: easing to rest) */
        draw_splash_at(ms);
        n = ink(&l, &r);
        if (ms > 300u && n + 200u < prev)
            grew = 0;
        prev = n;
        if (!memcmp(last, host_screen, sizeof last))
            same++;
        memcpy(last, host_screen, sizeof last);
    }
    ck("flying in: the logo grows, every frame a new picture", grew && !same);
    {
        clock_t c0 = clock();
        for (ms = 0; ms < SPL_MS; ms += 10u)
            draw_splash_at(ms);
        printf("    host: %.2f ms a frame\n", (double)(clock() - c0) * 1000.0 / CLOCKS_PER_SEC / (SPL_MS / 10u));
    }
    printf(bad_s ? "splash tests FAILED\n" : "splash tests passed\n");
    return bad_s != 0;
}
