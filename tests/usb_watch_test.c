/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Phreak-o-Mat */
/* usb_watch.h on a model of the controller's EP1 OUT: one packet in the FIFO, NAK while it is there, the "received" bit set
 * once per packet and cleared by reading INTRRX1. A host sends 13-packet answers (a 512-byte read of the update, 808 bytes);
 * the bit of some packets gets lost. Without the watch the first loss stops MIDI IN for good (as on the FM-1, 2026-12-16);
 * with it every packet arrives, in order. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#pragma GCC diagnostic ignored "-Wint-to-pointer-cast"
#pragma GCC diagnostic ignored "-Wunused-variable"
static volatile uint32_t fm1_ms;
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
#define HALF_FRAMES 128
#define FELUCCA_OTA 1
#define FELUCCA_LOADER 1                                 /* (the update loader's build of usb.c: SysEx only, no back-pressure) */
#define FELUCCA_CDC 0
#define FELUCCA_USB_PID 0x0002
#include "fm1_usb.h"
static struct { uint8_t fifo[64]; uint32_t n, index, data; int full, irq; uint32_t lose_every, seen, lost; } hw;
static uint8_t *hw_rxbuf;
static void hw_rd(uint32_t r);
static void hw_wr(uint32_t r, uint32_t v);
#define fm1_usb_sie_on() 4u
#define fm1_usb_sie_done() 1u
#define fm1_usb_sie_data() hw.data
#define fm1_usb_sie_rd_start(r) hw_rd(r)
#define fm1_usb_sie_wr_start(r, v) hw_wr(r, v)
#define fm1_usb_sof_take() 1u
#define fm1_usb_rx_sync() ((void)0)
#define fm1_usb_ep_rxbuf(ep, p) ((void)((ep) == 1 ? (hw_rxbuf = (uint8_t *)(p)) : 0))
#define fm1_usb_ep_txbuf(ep, p) ((void)(p))
#define fm1_usb_ep0_buf(p) ((void)(p))
#define fm1_usb_ep0_send(p, n) ((void)(p), (void)(n))
#define fm1_usb_ep_send(ep, p, n) ((void)(p), (void)(n))
#define fm1_usb_ep_enable(m) ((void)(m))
#define fm1_usb_attach(p) ((void)(p))
#define fm1_usb_reset() ((void)0)
#define fm1_usb_off() ((void)0)
static uint32_t got_bytes, bad;
#include "../firmware/bsp/chip/usb.c"
#include "../firmware/src/usb_watch.h"
static uint32_t ota_now_ms(void) { return fm1_ms; }
static void ota_idle(void) {}

static void hw_rd(uint32_t r)
{
    hw.data = 0;
    if (r == S_INTRRX1) {
        hw.data = hw.irq ? 2u : 0u;
        hw.irq = 0;
    } else if (r == S_RXCSR1 && hw.index == 1u)
        hw.data = hw.full ? 1u : 0u;
    else if (r == S_RXCOUNT1 && hw.index == 1u)
        hw.data = hw.n;
}
static void hw_wr(uint32_t r, uint32_t v)
{
    if (r == S_INDEX)
        hw.index = v;
    else if (r == S_RXCSR1 && hw.index == 1u && (v & 0x10u))
        hw.full = 0;                                     /* (taken: the next one is ACKed) */
}
static int host_send(const uint8_t *p, uint32_t n)       /* 1 ACK, 0 NAK */
{
    if (hw.full)
        return 0;
    memcpy(hw_rxbuf, p, n);
    hw.n = n;
    hw.full = 1;
    hw.irq = 1;
    if (hw.lose_every && ++hw.seen % hw.lose_every == 0) {
        hw.irq = 0;                                      /* the bit that nobody saw */
        hw.lost++;
    }
    return 1;
}

static uint32_t run(int watch, uint32_t lose_every, uint32_t packets, uint32_t *worst)
{
    uint8_t pkt[64] = {0};
    uint32_t sent = 0, polls = 0, wait = 0, i;
    memset(&hw, 0, sizeof hw);
    memset((void *)&usb, 0, sizeof usb);
    usb.up = usb.config = 1;
    ep1_config();
    hw.full = hw.irq = 0;
    hw.lose_every = lose_every;
    *worst = 0;
    for (i = 0; i < 64u; i += 4u)
        pkt[i] = 0x0F, pkt[i + 1] = 0xFE;                /* (active sensing: one byte, kept out of SysEx) */
    for (; polls < 400000u && usb.rx_pkts < packets; polls++) {
        if (sent < packets) {
            if (host_send(pkt, 64))
                sent++, wait = 0;
            else if (++wait > *worst)
                *worst = wait;
        }
        if (watch)
            usb_rx_watch();
        usb_poll();
    }
    return usb.rx_pkts;
}

static int check(const char *what, int ok)
{
    printf("usb watch: %-70s %s\n", what, ok ? "ok" : "FAIL");
    return !ok;
}

int main(void)
{
    uint32_t w, n;
    int fail = 0;
    n = run(0, 0, 13u * 1000u, &w);
    fail += check("no bit lost: every packet arrives, with or without it", n == 13000u && run(1, 0, 13000u, &w) == 13000u);
    n = run(0, 8, 13u, &w);
    fail += check("the 8th packet's bit lost, no watch: stuck after 7 (what the FM-1 did)", n == 7u);
    n = run(1, 8, 13u * 1000u, &w);
    fail += check("every 8th bit lost, with it: all 13000 packets arrive", n == 13000u && hw.lost > 1000u);
    fail += check("  .. and none waits longer than 8 polls (4 ms)", w <= 8u);
    n = run(1, 1, 2000u, &w);
    fail += check("every bit lost: still all of them", n == 2000u);
    memset((void *)&usb, 0, sizeof usb);
    for (n = 0; n < 100u; n++)
        usb_rx_watch();
    fail += check("not configured: it does nothing", !usb.rx_pend);
    return fail;
}
