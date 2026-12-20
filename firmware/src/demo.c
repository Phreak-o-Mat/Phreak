/* SPDX-License-Identifier: GPL-3.0-or-later */
/* (Phreak 2) the power-on song: a project Christian made on the FM-1 (slot B of his backup, tools/demo_song.py
 * writes demo_song.h). It is loaded at the first start, when there is no autosave yet (a fresh install): PLAY plays
 * it. With an autosave the last session comes back as before (autosave_boot); RESTORE LAST OFF, a crash restart and
 * the host tests (no flash) start empty. It is the ordinary song: edited, cleared or saved like any other. */
#if FELUCCA_STAB
#include "demo_song.h"
static int demo_load(void)                       /* 0 loaded */
{
    if (!proj_import(&proj_scratch, DEMO_SONG, (int)sizeof DEMO_SONG) || !proj_engines_ok(&proj_scratch))
        return 1;
    proj_bound(&proj_scratch);
    return project_restore_runtime(&proj_scratch);
}
#endif
