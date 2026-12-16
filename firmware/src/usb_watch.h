/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Phreak-o-Mat */
/* MIDI IN over USB never stops for good. bsp/chip/usb.c looks at EP1 OUT only after the controller's "packet received"
 * bit, and reading the register clears that bit: one missed (a read that timed out, an arrival while it is read) leaves
 * the packet in the FIFO, the controller answers NAK to every further one, and no new bit ever comes. Seen as installs
 * that stopped partway, in the app and in the update loader (2026-12-16, FM1 Buddy's logs: 512 of an answer's 808 bytes
 * taken, then none). Called before every usb_poll (2 kHz): each 4 ms it has EP1 looked at anyway, three register
 * accesses; the packet waited, nothing is lost. After usb.c */
#pragma once
static void usb_rx_watch(void)
{
    static uint8_t n;
    if (++n < 8u)
        return;
    n = 0;
    if (usb.config)
        usb.rx_pend = 1;
}
