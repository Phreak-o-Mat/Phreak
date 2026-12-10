/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Host test of firmware/src/storage.c against a simulated NOR flash:
 * erase -> 0xFF, program can only clear bits, page writes must not wrap. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define __attribute__(x)   /* (the sources' .pool sections: no Mach-O section names) */

static uint8_t nor[0x100000];
static int fail_after = -1;            /* torn-write injection: stop after N programs */
static int fail_bytes = -1;            /* power loss after any programmed byte */
static int erase_error, write_protected, erase_after = -1;   /* (erase_after: an erase cut after N erases) */
static uint32_t io_calls;

static int st_read(uint32_t off, void *dst, uint32_t n) { io_calls++; memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off)
{
    io_calls++;
    if (erase_error) return -8;
    if (erase_after == 0) return -8;
    if (erase_after > 0) erase_after--;
    if (!write_protected) memset(nor + off, 0xFF, 4096);
    return 0;
}
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    uint32_t i;
    io_calls++;
    if (fail_after == 0)
        return -9;
    if (fail_after > 0)
        fail_after--;
    if ((off & 0xFFu) + n > 256u) {
        printf("page wrap at %#x\n", off);
        exit(1);
    }
    for (i = 0; i < n; i++) {
        if (fail_bytes == 0) return -9;
        if (fail_bytes > 0) fail_bytes--;
        if (!write_protected) nor[off + i] &= s[i];
    }
    return 0;
}
#include "../firmware/src/storage.c"

static int check(const char *what, int ok)
{
    printf("%-46s %s\n", what, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}

int main(void)
{
    char a[600], b[600], got[600];
    int bad = 0, n;
    memset(nor, 0xFF, sizeof nor);
    memset(a, 'A', sizeof a);
    memset(b, 'B', sizeof b);
    bad += check("empty flash loads nothing", st_load(OBJ_PROJECT0, got, sizeof got) < 0);
    bad += check("save A", st_save(OBJ_PROJECT0, a, sizeof a) == 0);
    n = st_load(OBJ_PROJECT0, got, sizeof got);
    bad += check("load returns A", n == (int)sizeof a && !memcmp(got, a, sizeof a));
    bad += check("save B", st_save(OBJ_PROJECT0, b, sizeof b) == 0);
    n = st_load(OBJ_PROJECT0, got, sizeof got);
    bad += check("load returns B (newer seq)", n == (int)sizeof b && !memcmp(got, b, sizeof b));
    fail_after = 1;                                  /* payload page 1 written, the rest torn */
    st_save(OBJ_PROJECT0, a, sizeof a);
    fail_after = -1;
    n = st_load(OBJ_PROJECT0, got, sizeof got);
    bad += check("torn save keeps B", n == (int)sizeof b && !memcmp(got, b, sizeof b));
    fail_after = 3;                                  /* all payload pages, header torn */
    st_save(OBJ_PROJECT0, a, sizeof a);
    fail_after = -1;
    n = st_load(OBJ_PROJECT0, got, sizeof got);
    bad += check("header not written keeps B", n == (int)sizeof b && !memcmp(got, b, sizeof b));
    bad += check("save A again", st_save(OBJ_PROJECT0, a, sizeof a) == 0);
    n = st_load(OBJ_PROJECT0, got, sizeof got);
    bad += check("load returns A", n == (int)sizeof a && !memcmp(got, a, sizeof a));
    nor[st_sector(OBJ_PROJECT0, 0) + ST_PAYLOAD_OFF + 10] ^= 0x01;   /* bit rot in one copy */
    nor[st_sector(OBJ_PROJECT0, 1) + ST_PAYLOAD_OFF + 10] ^= 0x01;
    n = st_load(OBJ_PROJECT0, got, sizeof got);
    bad += check("both copies corrupt -> nothing", n < 0);
    bad += check("other objects untouched", st_load(OBJ_PROJECT0 + 1, got, sizeof got) < 0);
    bad += check("settings save/load",
                 st_save(OBJ_SETTINGS, "hello", 5) == 0 && st_load(OBJ_SETTINGS, got, 5) == 5 && !memcmp(got, "hello", 5));
    bad += check("CRC-32 is zlib's (check value 0xCBF43926)", st_crc32("123456789", 9) == 0xCBF43926u);
    memset(nor, 0xFF, sizeof nor);
    st_save(OBJ_PROJECT0 + 2, a, sizeof a);
    st_save(OBJ_PROJECT0 + 2, b, sizeof b);              /* B is newer, in the other copy */
    {
        st_hdr_t h;
        int cur = st_current(OBJ_PROJECT0 + 2, &h);
        nor[st_sector(OBJ_PROJECT0 + 2, (uint32_t)cur) + ST_PAYLOAD_OFF + 300] ^= 0x10;   /* rot in the newer copy */
    }
    n = st_load(OBJ_PROJECT0 + 2, got, sizeof got);
    bad += check("newer copy rotten -> the older one loads", n == (int)sizeof a && !memcmp(got, a, sizeof a));
    bad += check("save over the rotten copy", st_save(OBJ_PROJECT0 + 2, b, sizeof b) == 0);
    n = st_load(OBJ_PROJECT0 + 2, got, sizeof got);
    bad += check("... loads the new data", n == (int)sizeof b && !memcmp(got, b, sizeof b));
    nor[st_sector(OBJ_PROJECT0 + 2, 0) + 8] ^= 0x01;    /* both headers broken */
    nor[st_sector(OBJ_PROJECT0 + 2, 1) + 8] ^= 0x01;
    bad += check("both headers broken -> nothing", st_load(OBJ_PROJECT0 + 2, got, sizeof got) < 0);
    {   /* Phreak's flash map (storage.c): every copy inside 0x97000..0xDFFFF, no two overlapping */
        uint32_t o, c, o2, c2, ok = 1;
        for (o = 0; o < OBJ_COUNT; o++)
            for (c = 0; c < 2u; c++) {
                uint32_t lo = st_sector(o, c), hi = lo + st_nsec(o) * ST_SECTOR;
                ok &= lo >= 0x97000u && hi <= 0xE0000u && !(lo & 0xFFFu);
                for (o2 = 0; o2 < OBJ_COUNT; o2++)
                    for (c2 = 0; c2 < 2u; c2++) {
                        uint32_t lo2 = st_sector(o2, c2), hi2 = lo2 + st_nsec(o2) * ST_SECTOR;
                        if ((o2 != o || c2 != c) && lo < hi2 && lo2 < hi) ok = 0;
                    }
            }
        bad += check("flash map: all inside 0x97000..0xDFFFF, no overlaps", ok);
        bad += check("flash map: 8 projects and the autosave at 12 KB a copy, 2 preset banks at 16 KB, settings at 0xDD000",
                     st_nsec(OBJ_PROJECT0 + 7) == 3u && st_nsec(OBJ_AUTOSAVE) == 3u && st_max(OBJ_PROJECT0) == 12032u &&
                     st_sector(OBJ_PROJECT0, 0) == 0x97000u && st_sector(OBJ_AUTOSAVE, 0) == 0xC7000u &&
                     st_nsec(OBJ_UPRESET0 + 1) == 4u && st_max(OBJ_UPRESET0) == 16128u &&
                     st_sector(OBJ_UPRESET0, 0) == 0xCD000u && st_sector(OBJ_UPRESET0 + 1, 1) == 0xD9000u &&
                     st_sector(OBJ_SETTINGS, 0) == 0xDD000u && st_sector(OBJ_SETTINGS, 1) == 0xDE000u);
    }
    {   /* a multi-sector object: 12 KB, written and read across its three sectors; a save touches no other object */
        static uint8_t big[12032], big2[12032], back[12032], snap[0x100000];
        uint32_t i, cut, base;
        int ok = 1;
        memset(nor, 0xFF, sizeof nor);
        for (i = 0; i < sizeof big; i++) { big[i] = (uint8_t)(i * 7u + (i >> 8)); big2[i] = (uint8_t)~big[i]; }
        ok &= st_save(OBJ_PROJECT0 + 5, big, sizeof big) == 0 && st_load(OBJ_PROJECT0 + 5, back, sizeof back) == (int)sizeof big &&
              !memcmp(back, big, sizeof big);
        bad += check("a 12 KB project over three sectors", ok);
        memcpy(snap, nor, sizeof nor);
        ok = st_save(OBJ_PROJECT0 + 5, big2, sizeof big2) == 0;
        base = st_sector(OBJ_PROJECT0 + 5, 1);
        for (i = 0; i < sizeof nor; i++)
            if (nor[i] != snap[i] && (i < base || i >= base + 3u * ST_SECTOR)) ok = 0;
        bad += check("its save writes only its other copy's three sectors", ok &&
                     st_load(OBJ_PROJECT0 + 5, back, sizeof back) == (int)sizeof big2 && !memcmp(back, big2, sizeof big2));
        bad += check("a payload past 12 KB is refused", st_save(OBJ_PROJECT0 + 5, big, sizeof big + 1u) < 0 &&
                     st_save(OBJ_SETTINGS, big, ST_PAYLOAD_MAX + 1u) < 0);
        /* power cut after every program and in every erase: the last committed copy always loads */
        memcpy(snap, nor, sizeof nor);
        for (cut = 0; cut < 60u; cut++) {
            memcpy(nor, snap, sizeof nor);
            fail_after = (int)cut;
            st_save(OBJ_PROJECT0 + 5, big, sizeof big);
            fail_after = -1;
            i = (uint32_t)st_load(OBJ_PROJECT0 + 5, back, sizeof back);
            ok &= (i == sizeof big2 && !memcmp(back, big2, sizeof big2)) || (i == sizeof big && !memcmp(back, big, sizeof big));
            ok &= cut >= 48u || (i == sizeof big2 && !memcmp(back, big2, sizeof big2));   /* (47 pages + header: not committed) */
        }
        for (cut = 0; cut < 3u; cut++) {                   /* an erase that dies part way: old copy still in charge */
            memcpy(nor, snap, sizeof nor);
            erase_after = (int)cut;
            ok &= st_save(OBJ_PROJECT0 + 5, big, sizeof big) != 0;
            erase_after = -1;
            ok &= st_load(OBJ_PROJECT0 + 5, back, sizeof back) == (int)sizeof big2 && !memcmp(back, big2, sizeof big2);
        }
        bad += check("12 KB save cut after any program or erase: the old copy wins until committed", ok);
        memcpy(nor, snap, sizeof nor);
        nor[st_sector(OBJ_PROJECT0 + 5, 1) + 2u * ST_SECTOR + 100u] ^= 0x04;   /* rot in the third sector */
        bad += check("rot in a further sector of the newer copy: the older one loads",
                     st_load(OBJ_PROJECT0 + 5, back, sizeof back) == (int)sizeof big && !memcmp(back, big, sizeof big));
    }
    {
        uint8_t copies[2 * ST_SECTOR];
        uint32_t off = st_sector(OBJ_PROJECT0, 0), cut;
        int ok = 1;
        memset(nor, 0xFF, sizeof nor);
        st_save(OBJ_PROJECT0, a, sizeof a);
        st_save(OBJ_PROJECT0, b, sizeof b);
        memcpy(copies, nor + off, sizeof copies);
        for (cut = 0; cut < sizeof a + sizeof(st_hdr_t); cut++) {
            memcpy(nor + off, copies, sizeof copies);
            fail_bytes = (int)cut;
            ok &= st_save(OBJ_PROJECT0, a, sizeof a) != 0;
            fail_bytes = -1;
            ok &= st_load(OBJ_PROJECT0, got, sizeof got) == (int)sizeof b && !memcmp(got, b, sizeof b);
        }
        bad += check("every payload/header byte cut keeps old data", ok);
        erase_error = 1;
        ok = st_save(OBJ_PROJECT0, a, sizeof a) != 0;
        erase_error = 0;
        bad += check("erase failure keeps old data", ok && st_load(OBJ_PROJECT0, got, sizeof got) == (int)sizeof b &&
                                                      !memcmp(got, b, sizeof b));
        write_protected = 1;
        ok = st_save(OBJ_PROJECT0, a, sizeof a) != 0;
        write_protected = 0;
        bad += check("write protection is a save error", ok && st_load(OBJ_PROJECT0, got, sizeof got) == (int)sizeof b &&
                                                            !memcmp(got, b, sizeof b));
    }
    {
        st_hdr_t h;
        uint32_t copy;
        for (copy = 0; copy < 2u; copy++) {
            uint32_t off = st_sector(OBJ_PROJECT0, copy);
            memcpy(&h, nor + off, sizeof h);
            h.seq = 0xFFFFFFFEu + copy;
            h.hcrc = st_crc32(&h, sizeof h - 4u);
            memcpy(nor + off, &h, sizeof h);
        }
        bad += check("save sequence wraps", st_save(OBJ_PROJECT0, a, sizeof a) == 0);
        n = st_load(OBJ_PROJECT0, got, sizeof got);
        bad += check("wrapped sequence loads new data", n == (int)sizeof a && !memcmp(got, a, sizeof a));
        bad += check("save after sequence wrap", st_save(OBJ_PROJECT0, b, sizeof b) == 0 &&
                                                st_load(OBJ_PROJECT0, got, sizeof got) == (int)sizeof b &&
                                                !memcmp(got, b, sizeof b));
    }
    {
        uint32_t calls = io_calls;
        bad += check("invalid object load does no flash access", st_load(OBJ_COUNT, got, sizeof got) < 0 && io_calls == calls);
        bad += check("invalid object save does no flash access", st_save(OBJ_COUNT, a, sizeof a) < 0 && io_calls == calls);
        bad += check("wrapped object rejected", st_save(0xFFFFFFFFu, a, sizeof a) < 0 && io_calls == calls);
        memset(got, 'X', sizeof got);
        bad += check("small destination rejects whole object", st_load(OBJ_PROJECT0, got, sizeof got - 1u) < 0 && got[0] == 'X');
        bad += check("oversized save rejected", st_save(OBJ_PROJECT0, a, st_max(OBJ_PROJECT0) + 1u) < 0);
    }
    printf("%s\n", bad ? "STORAGE TEST FAILED" : "storage test passed");
    return bad != 0;
}
