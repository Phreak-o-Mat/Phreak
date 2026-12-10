/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* What is left of Felucca's song chain (song_chain.c) in Phreak, which has no songs: the sequencer's forward
 * declarations that lived there. */
#define ND_NONE 0u                      /* track_t nd_late / nd_early: nothing latched (seq_tick; else its seq_pos + 1) */
static void seq_release(track_t *t);
static void seq_stop(void);
static uint32_t div_samples(uint32_t div);
static uint32_t step_samples(const track_t *t, uint32_t period, uint32_t idx);

/* a track parameter a playing song sets from its slots (the editor and the pages leave it alone meanwhile) */
static const step_t *seq_steps(const track_t *t) { return t->step; }   /* (a song played another slot's steps) */
static void motion_restore(track_t *t);
