/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Persistent storage on the SPI NOR.
 *
 * Every object has two copies, A and B, of one or more 4 KB sectors each (Phreak: up to ST_NSEC_MAX). A save goes to
 * the copy that is not the current one: erase its sectors (the one holding the commit record first, so a cut there
 * leaves that copy invalid), program the payload pages (from offset 256 of the copy, running on into its further
 * sectors), then the 32-byte header at offset 0 LAST. The header is the commit record (magic, seq, length, payload
 * CRC, header CRC); on load the valid copy with the newest seq wins (including wrap), so a write torn at any point
 * leaves the previous copy in charge.
 *
 * Payloads larger than one sector are never held whole here: the CRC is computed in 256-byte pages (st_page), a
 * load reads straight into its destination and a save programs straight from its source through st_page (the driver
 * wants RAM sources). st_buf stays as a one-sector scratch for the FM6 voice bank (fm6_vbank.c).
 *
 * Flash access goes through three hooks (also used by the host test):
 *   st_read(off, dst, n)   st_erase(off)   st_prog(off, src, n)
 */
#define ST_MAGIC 0x554C4546u                   /* "FELU" */
#define ST_SECTOR 4096u
#define ST_PAYLOAD_OFF 256u
#define ST_PAYLOAD_MAX (ST_SECTOR - ST_PAYLOAD_OFF)   /* a one-sector object's payload (st_buf's size) */

/* Phreak's flash map (2026-12, docs: "Phreak – Plan für das neue Speicherformat"). Everything lives in
 * 0x97000..0xDFFFF, below the stock firmware's update area (0xE0000..): a return to the stock firmware finds it as
 * it left it. Only the FM6 voice bank stays at 0xE7000 (fm6_vbank.c, unchanged).
 *   0x97000..0xC6FFF  projects: 8 slots x 2 copies x 3 sectors (12 KB a copy)
 *   0xC7000..0xCCFFF  the autosave: 2 copies x 3 sectors
 *   0xCD000..0xDAFFF  the user presets: 14 sectors (today: two banks, 1 sector a copy, in the first four)
 *   0xDB000..0xDCFFF  settings: 2 copies x 1 sector
 *   0xDD000..0xDEFFF  the user presets' FM6 patches (up_fm6.c): 2 copies x 1 sector
 *   0xDF000           spare
 * The voice bank is staged in the autosave's older copy, its first sector (fm6_vbank.c). */
#define ST_PROJ_SLOTS 8u                       /* reserved; the projects in use: project.c */
#define ST_PROJ_NSEC 3u
#define ST_NSEC_MAX 3u
#define ST_PROJ_BASE 0x97000u
#define ST_AUTO_BASE (ST_PROJ_BASE + ST_PROJ_SLOTS * 2u * ST_PROJ_NSEC * ST_SECTOR)   /* 0xC7000 */
#define ST_UP_BASE (ST_AUTO_BASE + 2u * ST_PROJ_NSEC * ST_SECTOR)                     /* 0xCD000 */
#define ST_UP_NSEC_ALL 14u
#define ST_SET_BASE (ST_UP_BASE + ST_UP_NSEC_ALL * ST_SECTOR)                        /* 0xDB000 */
#define ST_UPFM6_BASE (ST_SET_BASE + 2u * ST_SECTOR)                                 /* 0xDD000 */
#define ST_DATA_END 0xE0000u
_Static_assert(ST_UPFM6_BASE + 2u * ST_SECTOR <= ST_DATA_END, "Phreak's objects stay below the stock update area");

enum { OBJ_SETTINGS, OBJ_PROJECT0, OBJ_UPRESET0 = OBJ_PROJECT0 + ST_PROJ_SLOTS, OBJ_UPFM6 = OBJ_UPRESET0 + 2,
       OBJ_AUTOSAVE, OBJ_COUNT };
#define OBJ_FM6VB 32u                          /* the voice bank's commit records (fm6_vbank.c; >= OBJ_COUNT: st_load
                                                * never takes one, no object here takes its sectors) */

typedef struct {
    uint32_t magic;
    uint16_t type, slot;
    uint32_t seq, len, crc, rsv[2];
    uint32_t hcrc;
} st_hdr_t;
_Static_assert(sizeof(st_hdr_t) == 32u, "storage commit record layout");

static int st_read(uint32_t off, void *dst, uint32_t n);
static int st_erase(uint32_t off);
static int st_prog(uint32_t off, const void *src, uint32_t n);

static uint32_t st_crc32_add(uint32_t c, const void *p, uint32_t n)   /* zlib CRC-32, 4 bits per step; running:
                                                                         * from 0xFFFFFFFF, the CRC is ~c */
{
    static const uint32_t T[16] = {
        0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
        0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu};
    const uint8_t *b = p;
    while (n--) {
        c ^= *b++;
        c = (c >> 4) ^ T[c & 15u];
        c = (c >> 4) ^ T[c & 15u];
    }
    return c;
}
static uint32_t st_crc32(const void *p, uint32_t n) { return ~st_crc32_add(0xFFFFFFFFu, p, n); }

/* the sectors of one copy of obj (0: no such object) */
static uint32_t st_nsec(uint32_t obj)
{
    if (obj >= OBJ_COUNT)
        return 0;
    return (obj >= OBJ_PROJECT0 && obj < OBJ_PROJECT0 + ST_PROJ_SLOTS) || obj == OBJ_AUTOSAVE ? ST_PROJ_NSEC : 1u;
}
/* the largest payload obj takes */
static uint32_t st_max(uint32_t obj) { return st_nsec(obj) * ST_SECTOR - ST_PAYLOAD_OFF; }

static uint32_t st_sector(uint32_t obj, uint32_t copy)  /* flash offset of copy A (0) / B (1): its first sector */
{
    uint32_t n = st_nsec(obj) * ST_SECTOR;
    copy &= 1u;
    if (obj == OBJ_SETTINGS)
        return ST_SET_BASE + copy * ST_SECTOR;
    if (obj == OBJ_UPFM6)
        return ST_UPFM6_BASE + copy * ST_SECTOR;
    if (obj == OBJ_AUTOSAVE)
        return ST_AUTO_BASE + copy * n;
    if (obj >= OBJ_UPRESET0)
        return ST_UP_BASE + ((obj - OBJ_UPRESET0) * 2u + copy) * ST_SECTOR;
    return ST_PROJ_BASE + ((obj - OBJ_PROJECT0) * 2u + copy) * n;
}

static uint8_t st_buf[ST_PAYLOAD_MAX] __attribute__((aligned(4), section(".pool")));   /* (main loop only) */
static uint8_t st_page[256] __attribute__((aligned(4), section(".pool")));             /* CRC / program pages */

static int st_head(uint32_t obj, uint32_t copy, st_hdr_t *h)   /* commit record valid: 0 */
{
    if (obj >= OBJ_COUNT || copy > 1u)
        return -1;
    if (st_read(st_sector(obj, copy), h, sizeof *h))
        return -1;
    if (h->magic != ST_MAGIC || h->type != obj || h->slot != copy || h->len > st_max(obj) ||
        h->hcrc != st_crc32(h, sizeof *h - 4u))
        return -1;
    return 0;
}

/* the CRC of len bytes of flash from off, read a page at a time; -1 on a read error */
static int st_crc_flash(uint32_t off, uint32_t len, uint32_t *crc)
{
    uint32_t c = 0xFFFFFFFFu, i;
    for (i = 0; i < len; i += sizeof st_page) {
        uint32_t n = len - i > sizeof st_page ? sizeof st_page : len - i;
        if (st_read(off + i, st_page, n))
            return -1;
        c = st_crc32_add(c, st_page, n);
    }
    *crc = ~c;
    return 0;
}

static int st_body(uint32_t obj, uint32_t copy, const st_hdr_t *h)   /* the payload's CRC matches: 0 */
{
    uint32_t c;
    if (st_crc_flash(st_sector(obj, copy) + ST_PAYLOAD_OFF, h->len, &c) || c != h->crc)
        return -1;
    return 0;
}

/* the current copy: the newest valid sequence (A on a tie), -1 when neither is valid; *h gets its header. Headers
 * first, so only the winner's payload is checked */
static int st_current(uint32_t obj, st_hdr_t *h)
{
    st_hdr_t a, b;
    int va = st_head(obj, 0, &a) == 0, vb = st_head(obj, 1, &b) == 0;
    if (vb && (!va || (b.seq != a.seq && b.seq - a.seq < 0x80000000u))) {
        if (st_body(obj, 1, &b) == 0) {
            *h = b;
            return 1;
        }
        vb = 0;
    }
    if (va && st_body(obj, 0, &a) == 0) {
        *h = a;
        return 0;
    }
    if (vb && st_body(obj, 1, &b) == 0) {
        *h = b;
        return 1;
    }
    return -1;
}

/* load the whole object into dst; returns its length, or -1 if there is none or it does not fit (dst untouched) */
static int st_load(uint32_t obj, void *dst, uint32_t max)
{
    st_hdr_t h;
    int cur;
    if (obj >= OBJ_COUNT || (cur = st_current(obj, &h)) < 0 || h.len > max)
        return -1;
    if (st_read(st_sector(obj, (uint32_t)cur) + ST_PAYLOAD_OFF, dst, h.len) || st_crc32(dst, h.len) != h.crc)
        return -1;                                    /* (changed under us: not taken) */
    return (int)h.len;
}

/* save into copy `to` (0 A, 1 B; -1: the one that is not the current copy, as st_save) */
static int st_save_to(uint32_t obj, const void *src, uint32_t len, int to)
{
    uint32_t seq, base, off, k;
    int cur, rc;
    st_hdr_t h;
    if (obj >= OBJ_COUNT || len > st_max(obj) || to > 1)
        return -1;
    cur = st_current(obj, &h);
    seq = cur < 0 ? 0u : h.seq;
    if (to < 0)
        to = cur == 0 ? 1 : 0;                        /* write the other copy */
    base = st_sector(obj, (uint32_t)to);
    for (k = 0; k * ST_SECTOR < ST_PAYLOAD_OFF + len; k++)   /* the sectors the payload reaches, the commit record's
                                                              * first (the rest of the copy is never read) */
        if ((rc = st_erase(base + k * ST_SECTOR)) != 0)
            return rc;
    for (off = 0; off < len; off += sizeof st_page) {
        uint32_t n = len - off > sizeof st_page ? sizeof st_page : len - off;
        memcpy(st_page, (const uint8_t *)src + off, n);   /* the driver wants RAM sources */
        if ((rc = st_prog(base + ST_PAYLOAD_OFF + off, st_page, n)) != 0)
            return rc;
    }
    h.magic = ST_MAGIC;
    h.type = (uint16_t)obj;
    h.slot = (uint16_t)to;
    h.seq = seq + 1u;
    h.len = len;
    h.crc = st_crc32(src, len);
    h.rsv[0] = h.rsv[1] = 0xFFFFFFFFu;
    h.hcrc = st_crc32(&h, sizeof h - 4u);
    if ((rc = st_prog(base, &h, sizeof h)) != 0)       /* the commit record, last */
        return rc;
    {   /* read back: a write-protected or failing part must not report SAVED */
        st_hdr_t chk;
        uint32_t c = (uint32_t)to;
        if (st_head(obj, c, &chk) || memcmp(&chk, &h, sizeof h) || st_body(obj, c, &chk))
            return -7;
    }
    return 0;
}

static int st_save(uint32_t obj, const void *src, uint32_t len) { return st_save_to(obj, src, len, -1); }
