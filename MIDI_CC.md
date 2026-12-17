# Phreak – MIDI CC map

Phreak receives **and sends** these CCs (firmware/src/midi_control.c). Turn a knob on the FM-1 and the matching
CC goes out over USB MIDI, so a controller's MIDI learn picks it up with one turn.

- **Track parameters** (EDIT, LFOs, CHORD GEN …): on the **track's MIDI channel** (MENU > MIDI). When they are
  sent, they go out on the same channel.
- **Global effects** (delay, reverb, chorus): received on **every channel that MENU > MIDI > MIDI IN listens to**
  (with the default CH1-4: channels 1–4). They are sent on the selected track's channel.
- Values 0..127 are scaled onto the parameter's range. For on/off and switch parameters, 0..127 is split evenly
  across the positions.
- A CC you assign yourself with MIDI LEARN takes priority over this map.
- A CC that came in is not echoed back, and the same value is not sent twice.

## Quick map: the essentials

Each track listens and sends on its own channel (default: track 1–4 on channel 1–4).

| What | CC (on the track's channel) |
|---|---|
| Cutoff of every track | 74 (resonance 71) |
| Mute of every track | 13 |
| KICK: FREQ, DEPTH, P.DEC, RESO, PUNCH, CHAR, RIPPLE, CLICK | 16–23 |
| KICK: DYN, BASS, GAIN, VEL, TRACK, DUCK, D.REL | 24–30 |
| Level / pan of every track | 7 / 10 |

## Track: standard map (from Felucca)

| CC | Parameter |
|---:|---|
| 5 | GLIDE |
| 7 | LEVEL |
| 10 | PAN |
| 71 | Resonance of the engine (ANALOG RES, NOISE RES, STAB/CMPLX RESO, KICK RESO) |
| 72 | RELEASE |
| 73 | ATTACK |
| 74 | Cutoff/tone of the engine (ANALOG CUT, PHASE DCW, LOFI TONE, DRUM TONE, NOISE FREQ, FM6 MLVL, STAB CUTOFF, CMPLX INDEX, KICK CHAR) |
| 75 | DECAY |
| 91 | REVERB send |
| 93 | CHORUS send |
| 94 | DELAY send |

## Track: Phreak additions

| CC | Parameter |
|---:|---|
| 12 | DIST send |
| 13 | **MUTE** (≥ 64 muted; sent whenever a mute changes: mixer, GLO, scenes) |
| 16–31 | **EDIT 1–16** of the track's engine (see below) |
| 70 | SUSTAIN |
| 76 / 77 | LFO 1 RATE / DEPTH |
| 78 / 79 | LFO 2 RATE / DEPTH |
| 102 / 103 | LFO 3 RATE / DEPTH |
| 104 | DETUNE |
| 105 | SPREAD |
| 119 | CHRD (chord type) |

### CHORD GEN (of the track)

| CC | Parameter |
|---:|---|
| 106 | GEN on/off |
| 107 | RATE |
| 108 | DENSITY |
| 109 | DEJA VU |
| 110 | SPREAD |
| 111 | BIAS |
| 112 | LENGTH |
| 113 | OCTAVE |
| 114 | LOCK |
| 115 | ROLL (value ≥ 64 rolls a new sequence) |
| 116 | DTUNE (CHORD 2: detune per chord tone) |
| 117 | VOICE LEADING |
| 118 | JITTER |

### EDIT 1–16 (CC16–31) per engine

| CC | 16 | 17 | 18 | 19 | 20 | 21 | 22 | 23 | 24 | 25 | 26 | 27 | 28 | 29 | 30 | 31 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| ANALOG | WAVE | DTN | MIX | NOIS | CUT | RES | DRV | KTR | | | | | | | | |
| PHASE | WAVE | WAVE2 | DCW | ENV | DTN | LINE | SUB | FOLD | | | | | | | | |
| LOFI | CHIP | WAVE | DUTY | CRSH | SWP | VIB | ARP | TONE | | | | | | | | |
| DRUM | KIT | TUNE | TONE | DECY | SNAP | ACC | KICK | DRV | | | | | | | | |
| NOISE | MODE | COLR | FREQ | RES | TRK | DENS | DRFT | CRSH | | | | | | | | |
| FM6 | ALG | FB | MLVL | MRAT | MEG | VMOD | DTUN | SLOT | | | | | | | | |
| STAB | RATIO | INDEX | IENV | IDEC | FOLD | RING | DRIVE | – | CUTOFF | RESO | ENV | DRIVE | ATK | DEC | REL | TYPE |
| CMPLX | RATIO | OCT | INDEX | WAVE | FOLD | RING | DETUNE | PULSE | CUTOFF | RESO | ENV | DRIVE | ATK | DEC | REL | TYPE |
| TDRUM | BD TUN | BD DEC | BD ATK | BD DRV | SD SNP | CH DEC | OH DEC | HT TON | | | | | | | | |
| KICK | FREQ | DEPTH | P.DEC | RESO | PUNCH | CHAR | RIPPLE | CLICK | DYN | BASS | GAIN | VEL | TRACK | DUCK | D.REL | |

### RACK: the selected drum track (D1–D8)

CC16–31 and CC40–50 always reach the same values, whichever page is open. The knobs send them too. CC12, 93, 94 and 91 (DIST,
CHORUS, DELAY, REVERB) are the selected drum sound's too.

| CC | 16 | 17 | 18 | 19 | 20 | 21 | 22 | 23 | 24 | 25 | 26 | 27 | 28 | 29 | 30 | 31 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| KICK | MCHN | FREQ | DEPTH | P.DEC | RESO | PUNCH | CHAR | RIPPLE | TYPE | CUTOFF | RESO | ENV | LEVEL | PAN | DLY | REV |
| others | MCHN | TUNE | DECAY | TONE | X1 | X2 | X3 | X4 | TYPE | CUTOFF | RESO | ENV | LEVEL | PAN | DLY | REV |

| CC | 40 | 41 | 42 | 43 | 44 | 45 | 46 | 47 | 48 | 49 | 50 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| KICK | CLICK | DYN | BASS | GAIN | VEL | TRACK | DUCK | D.REL | ENV ATK | ENV HOLD | ENV DEC |
| others | | | | | | | | | ENV ATK | ENV HOLD | ENV DEC |

## Global effects (every channel MIDI IN listens to)

| CC | Parameter |
|---:|---|
| 80 | DELAY TIME |
| 81 | DELAY FDBK |
| 82 | DELAY COLOR |
| 83 | DELAY MIX |
| 84 | DLY 2 MODE (MONO / PING / WIDE / RAND) |
| 85 | DLY 2 LOCUT |
| 86 | DLY 2 SAT |
| 87 | DLY 2 WOW |
| 88 | REVERB TYPE (ROOM / ROOM2 / PLATE / HALL / SHIMR) |
| 89 | REVERB SIZE |
| 90 | REVERB DAMP |
| 3 | REVERB LEVEL |
| 9 | REVERB 2 PRE (pre-delay 0–90 ms) |
| 14 | REVERB 2 MOD (HALL, PLATE: drift; SHIMR: the octave's share) |
| 15 | REVERB 2 FREEZE (≥ 64 on) |
| 92 | CHORUS RATE |
| 95 | CHORUS DEPTH |

Also: CC1 mod wheel, CC64 sustain pedal, CC120/121/123 (all sound off / reset / all notes off), RPN pitch-bend range.
