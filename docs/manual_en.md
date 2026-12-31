# Phreak – Manual

Firmware for the M-VAVE FM-1 · English · as of December 2026

Phreak is custom firmware for the M-VAVE FM-1, built for dub techno and aggressive techno: stabs, dub chords and
kicks. It is a fork of [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (Hügelton Instruments) and
keeps what Felucca does. This manual covers everything, Felucca's functions and Phreak's additions alike. Sections
marked **Phreak** are new in Phreak.

Short on time? Read the [Quick start](quickstart_en.md) and keep the [cheat sheet](cheatsheet_en.pdf) next to the FM-1.

---

## Contents

1. [What Phreak adds](#1-what-phreak-adds)
2. [Installing and updating](#2-installing-and-updating)
3. [The panel](#3-the-panel)
4. [Basic ideas: tracks, pages, layers](#4-basic-ideas-tracks-pages-layers)
5. [HOME, MIXER and CLOCK](#5-home-mixer-and-clock)
6. [Sounds: PRESETS, the EDIT layer, favourites](#6-sounds-presets-the-edit-layer-favourites)
7. [The engines](#7-the-engines)
8. [Envelope (ENV)](#8-envelope-env)
9. [LFOs and the modulation matrix (LFO)](#9-lfos-and-the-modulation-matrix-lfo)
10. [Voice, filter page, aftertouch (EDIT)](#10-voice-filter-page-aftertouch-edit)
11. [Scale and chords (SCL)](#11-scale-and-chords-scl)
12. [Arpeggiator (ARP)](#12-arpeggiator-arp)
13. [Sequencer (SEQ)](#13-sequencer-seq)
14. [CHORD GEN](#14-chord-gen)
15. [Effects (FX and GLO)](#15-effects-fx-and-glo)
16. [The quick layers](#16-the-quick-layers)
17. [Saving: sounds, projects, undo (SAVE)](#17-saving-sounds-projects-undo-save)
18. [MIDI](#18-midi)
19. [The menu](#19-the-menu)
20. [Tips for dub techno](#20-tips-for-dub-techno)
21. [Troubleshooting](#21-troubleshooting)
22. [Credits and licence](#22-credits-and-licence)

---

## 1. What Phreak adds

| Feature | Where | In short |
|---|---|---|
| **Eleven tracks** | ALGORITHM | Eight drum tracks (D1–D8) and three synth tracks (S1–S3) |
| **RACK**, the drum rack | D1–D8 | 23 machines, 112 sounds, five dry kits and your own; filter, envelope and mix per drum track |
| **LENGTH** and **locks** per drum track | SEQ | A length, clock division, shift and chance of its own; parameter locks on every page |
| **STAB** engine | EDIT | Phase modulation, wavefolder, ring modulation, drive and a resonant filter with its own envelope: stabs and dub chords |
| **CMPLX** engine | EDIT | A raw complex oscillator (three oscillators, fold, ring) with an optional filter |
| **METAL** engine | EDIT | Bells, gongs and rails: FM at a crooked ratio and ring modulation, long decays |
| **ACID** engine and **LINE** | EDIT, SEQ TOOLS | An acid bass of one voice with accent and slide; E4 throws bass lines in the track's key |
| **PH-20** engine | EDIT | A mono synth after the classic two-filter layout: two oscillators, high-pass and low-pass in a row with singing peaks |
| **PH-3** engine | EDIT | Three oscillators: three notes, or stacked on one (unison, octave, fifth, ring, swarm) |
| **KICK** engine | EDIT | A resonator kick with pitch envelope, saturation, a dynamics stage and a sidechain (DUCK) |
| **Voice filter** | EDIT 3 / EDIT 4 of STAB, CMPLX and METAL | LP24, LP12, LP6, BP, HP with its own AD-R envelope |
| **Three LFOs** | LFO | LFO 2 and LFO 3 next to LFO 1, each with sync, trigger, one-shot, fade and steps; LFO 2 and 3 also as envelopes (MODE ENV) |
| **Six-note chords** | SCL > CHORD | Chord keys with up to six notes (9ths, 11ths, 6/9, maj7#11) |
| **CHORD 2: DTUNE** | SCL > CHORD 2 | Detunes the chord tones against each other |
| **Turbo** | OCT− held + KNOB 1–4 | A knob's whole range in 16 detents |
| **CHORD GEN** | SEQ > CHORD GEN 1–3 | A chord sequencer on every synth track: density, déjà vu, lock, voice leading |
| **Dub delay** | GLO > DLY 2 | Ping-pong, low cut and saturation in the feedback, tape wow, runaway feedback |
| **Bigger reverb** | GLO > REVERB / REVERB 2 | LEVEL up to 2×, PRE-delay, MOD, FREEZE |
| **DUCK** | KICK > EDIT 4, on a D track MORE 3 | The kick pulls all other tracks and the effect returns down |
| **Voice priority** | – | A released drum voice is no longer the first to be stolen (the kick's tail is not cut) |
| **MIDI CC in and out** | – | A fixed CC map for almost everything; knobs and mutes send their CC ([MIDI_CC.md](../MIDI_CC.md)) |
| **Power-on animation** | – | Skipped by any button; MENU > DISPLAY > ANIM OFF shows a still picture |

---

## 2. Installing and updating

**Back up first.** Installing firmware is at your own risk. Before the first install, try the FM-1 with its
official firmware and back up your projects and sounds (Felucca's web app has a full backup).

### What you need

- The FM-1, a USB-C **data** cable, a computer
- The Phreak package `build/phreak_<version>.fwsc` (e.g. `phreak_0.9.169.fwsc`; `felucca.fwsc` beside it is the same file), built from source as described in
  [BUILDING.md](../BUILDING.md):

```
cd ~/Phreak && git pull && ./build.sh
```

### Installing

Either from the command line (needs `pip3 install mido python-rtmidi`):

```
python3 tools/fm1_install.py build/phreak_*.fwsc
python3 tools/fm1_install.py --info          # which firmware the connected FM-1 runs
```

or with a local copy of the web installer, opened in Chrome or Edge:

```
python3 web/make_site.py build/phreak_*.fwsc dev /tmp/phreak-site
cd /tmp/phreak-site && python3 -m http.server 8000
# open http://localhost:8000/webapp/installer/
```

The installer also offers a way back to the official firmware (V15 or V16; you choose the official file yourself).

### Newer FM-1 units

Some newer FM-1 units have a different flash chip (UC25HQ80). Phreak saves on both, the old (`856014`) and the new
(`B36014`); MENU > SYSTEM > ABOUT shows which one yours has.

### If the FM-1 no longer starts

Recovery needs the FM-1 Transporter (a Seeed XIAO RP2040 on the FM-1's USB lines), which reads and writes the flash
directly.

### Power-on

**Phreak** shows a short animation at power-on (1.9 s): the logo flies in, a ring of light, a shine, then the version.
Any button skips it. With MENU > DISPLAY > ANIM set to OFF, or after a crash, you get the still picture only. The
last session (music, sounds, settings) comes back automatically unless MENU > SYSTEM > RESTORE LAST is OFF.
At the very first start (no saved session yet, right after installing) a **power-on song** is loaded: press PLAY.
It is an ordinary song: change it, clear it (CLEAR ALL) or save it. **Phreak 2**

---

## 3. The panel

![The FM-1's controls](controls.jpg)

### Knobs

| Knob | What it does |
|---|---|
| **MASTER** | Volume |
| **SELECT** | Tempo (BPM). MENU > CONTROL > BPM LOCK ON: only with GLO held. MENU > CONTROL > SELECT can make it PAGE (steps through the pages), MODW (mod wheel) or VEL (key velocity) instead |
| **ALGORITHM** | Selects the track D1–D8, S1–S3, on every page |
| **PRESETS** | The track's sound (on HOME and SAVE > PRESETS); on other pages it moves cursors and lists |
| **KNOB 1–4** | The four columns of the page shown |

### Page buttons

**FX, SCL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ.** A tap opens the button's page; another tap opens the next
page of the same button. Held, most of them open a quick layer (section 16).

### Transport

| Button | What it does |
|---|---|
| **PLAY** | Start / stop all tracks (lit green while playing). GLO held + PLAY: restart from the top without stopping |
| **REC** | Arms the selected track for recording, on every page; while stopped it starts playback too (not on SEQ > STEP: there it arms step recording) |

### Octave

| Button | What it does |
|---|---|
| **OCT−** / **OCT+** | Octave down / up. On action pages, in dialogs and in the menu: OCT− back / cancel, OCT+ do it |
| **OCT− + OCT+** | Octave reset |
| **OCT− held + KNOB 1–4** | **Turbo** (Phreak 2): a knob's whole range in 16 detents, about 8 steps a detent; long lists (KICK's FREQ) jump by 3, short ones go entry by entry. On every page, with a step held (lock) too. The octave stays as it was |

### Keys

The 27 keys play the selected track from F3 to G5. Only F3–C5 sense pressure (aftertouch). On SEQ > STEP they
enter notes; on a drum track they are a step grid.

---

## 4. Basic ideas: tracks, pages, layers

### Eleven tracks

Phreak has eight drum tracks, **D1–D8** (the drum rack), and three synth tracks, **S1–S3**. Each synth track has its own
engine, sound, sequence (up to 64 steps), effects sends, LFOs, arpeggiator and CHORD GEN; each drum track has its own
machine, filter, envelope, mix and length. **ALGORITHM** selects the track you see and play. Inside, the eight drum tracks
are one part: where the menu, MIDI, the GLO and FX layers or this manual say **T1–T4**, T1 is all the drums and T2–T4 are
S1–S3. All tracks share **12 voices**; with
heavy chords on several tracks, voices are taken from the oldest notes.

### Pages and families

Every page button has a family of pages. A tap on another button opens that button's page shown last; a tap on the
same button opens its next page. The page title is at the top; the four columns are KNOB 1–4.

| Button | Pages (tap again for the next) |
|---|---|
| **HOME** | HOME → MIXER → CLOCK |
| **FX** | FX (sends) → SLICER → INSERT → INSERT 2 |
| **SCL** | SCL → CHORD → CHORD 2 |
| **ENV** | ENV → ENV DEST |
| **LFO** | LFO 1 → LFO 1 B → LFO 1 C → LFO 1 FIX → LFO 2 → … → LFO 3 C → MOD |
| **EDIT** | EDIT 1 → EDIT 2 (→ EDIT 3 → EDIT 4 for STAB, CMPLX, KICK) → engine pages (FILTER, LANES, OPERATOR …) → VOICE → VOICE 2 → VOICE 3 |
| **GLO** | DLY → DLY 2 → REVERB → REVERB 2 → CHORUS |
| **SAVE** | USER → PRESETS → PHRASES → PROJECT → TOOLS |
| **ARP** | ARP → ARP 2 |
| **SEQ** | STEP → (D track: LENGTH) → DETAIL → AUTOMATION → CHORD GEN → CHORD GEN 2 → CHORD GEN 3 |

Pages that do not apply to the engine are skipped (FILTER only for ANALOG, LANES only for kits, OPERATOR only for FM6,
EDIT 3 / 4 only for engines with more than eight parameters, CHORD GEN not on kits).

### Action pages

On SAVE > USER, PHRASES, PROJECT, TOOLS and SEQ > AUTOMATION the knobs **pick** something (turn right to pick an
action, left to drop it), **OCT+** does it and **OCT−** cancels or goes HOME.

### Quick layers (hold a button)

Holding **FX, GLO, SCL, EDIT, SEQ** or **REC** turns the keys and KNOB 1–4 into shortcuts; the screen shows a map
(section 16).

- **Tap** (let go quickly, nothing else touched): the button's page.
- **Hold**: the map; let go, nothing happens.
- **Hold + key / knob**: the shortcut.
- **Double tap**: the layer stays open without holding; a tap of its button closes it.
- In SET layers **OCT−** undoes what the layer changed since it opened.

MENU > CONTROL > HOLD sets how long "hold" is.

### Undo

**SAVE held** undoes the last load (sound, pattern, project) or sequence tool; hold it again to redo.

### LFO held: momentary changes

Hold **LFO** and turn knobs on HOME, the sound pages, the FX pages or MIXER: the values change as usual and jump back
when you let go of LFO. **OCT+** while LFO is still held keeps the changes. Ideal for filter sweeps and throws.

### HELP

MENU > SYSTEM > HELP ON shows a short key hint for every page and layer at the bottom of the screen.

---

## 5. HOME, MIXER and CLOCK

### HOME

The start page: the selected track, its sound, the transport and a view (MENU > DISPLAY > HOME: SOUND, TRACKS or
LEVELS). **PRESETS** changes the track's sound. **KNOB 1–4** are the engine's four main parameters (with HOME LEVELS
the levels of T1–T4):

| Engine | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| ANALOG | CUT | RES | ATK | REL |
| FM6 | MLVL | MRAT | MEG | SLOT |
| PHASE | DCW | ENV | DTN | REL |
| LOFI | WAVE | DUTY | CRSH | REL |
| NOISE | FREQ | RES | COLR | REL |
| DRUM | TUNE | TONE | DECY | SNAP |
| **STAB** | INDEX | IENV | FOLD | CUTOFF |
| **CMPLX** | INDEX | WAVE | FOLD | RING |
| **METAL** | RATIO | FM | RING | CUTOFF |
| **ACID** | CUTOFF | RESO | ENV | DECAY |
| **PH-20** | LP | PEAK | DRIVE | HP |
| **PH-3** | CUTOFF | PEAK | EG INT | DETUNE |
| TDRUM | BD DEC | BD ATK | CH DEC | OH DEC |
| **KICK** | FREQ | DEPTH | RESO | PUNCH |

**The eleven tracks.** **D1–D8** are the RACK's eight lanes, **S1–S3** tracks 2–4. (Only an old project without a RACK
on track 1 shows four tracks, T1–T4.) ALGORITHM steps through all eleven (the page stays), the badge top left shows
D1…D8 / S1…S3. On a D track the EDIT pages are SOUND (MCHN, TUNE, DECAY, TONE), MORE (the machine's four; KICK has
all of the KICK engine: SOUND MCHN FREQ DEPTH P.DEC, MORE RESO PUNCH CHAR RIPPLE, MORE 2 CLICK DYN BASS GAIN, MORE 3 VEL
TRACK DUCK D.REL), **ENV** on a D track is that sound's level envelope (ATK 0–1 s, HOLD 0–2 s, DEC 10 ms–3 s; DEC at
the top: no decay of its own), FILTER
(TYPE as STAB's, CUTOFF, RESO, ENV: how far each hit opens it) and MIX (LEVEL, PAN, DLY, REV, per track; the picture
shows all eight on the panorama and their sends). Black key 1–8 plays D1–D8 and selects it, 9–11 jump (silently) to S1–S3; FX on a D track is **the selected
drum sound's alone**: DST, CHO, DLY and REV (DLY and REV are MIX's); a D track has no LANES or VOICE pages; on D1–D8 PRESETS steps through the machines' sounds, OCT− held + PRESETS through the kits (chapter 6), S1–S3 cannot load RACK,
DRUM or TDRUM (KICK stays); a key played selects its
lane. **Hold GLO + black key 1–11** to mute / unmute D1–D8 / S1–S3 (latched; the key is lit while
the track sounds); GLO + C4 clears all mutes. **HOME** shows the eight drums as pads (short name, Dn, a dot
while sounding, muted framed red) and S1–S3 as tiles (engine, sound, CHD = CHORD GEN on). **MIXER** shows eleven narrow
channels (LEVEL as a fader, PAN as a dot, M = muted); on a D track KNOB 1–4 set that track's LEVEL, PAN, REV and MUTE.
A **mute strip** at the bottom shows the eleven: muted framed red, the
selected one filled (while editing steps the steps show there).

**The pictures (in place of the oscilloscope).** HOME SOUND shows the track's sound big: engine, category, name, a
level meter beside it and three cards under it – AMP (the envelope), FILTER (the response) and the four FX sends (DST,
CHO, DLY, REV). The pages without a chart of their own show what matters there: EDIT 3 FILTER and ANALOG's FILTER the
response (type, cutoff, the resonance peak; thin: where the envelope takes the cutoff), a RACK track its eight lanes as
pads (machine, level as a line, the selected lane lit, muted ones dim) with the selected lane's decay, DLY / DLY 2 the
echoes over two bars (FDBK; PING / WIDE / RAND left and right), REVERB the tail (PRE, SIZE, DAMP, FREEZE), CHORUS its two
voices. MENU > LARGE shows the name and the envelope on HOME.

**HOME held** opens the MENU.

### MIXER (HOME tapped on HOME)

KNOB 1 LEVEL, KNOB 2 PAN, KNOB 3 REVERB send, KNOB 4 MUTE of the selected track; ALGORITHM picks the track.

### CLOCK (HOME tapped again)

| Knob | Parameter | Range |
|---|---|---|
| 1 | BPM | 40–240 |
| 2 | SWING | 0–100 % |
| 3 | CLK | INT (internal), USB, TRS (external MIDI clock) |

TUNE (master tuning ±50 cents) is in MENU > AUDIO.

---

## 6. Sounds: PRESETS, the EDIT layer, favourites

### Changing the sound

- On **HOME**: turn **PRESETS**.
- **SAVE > PRESETS** (SAVE tapped twice): the browser. KNOB 1 the sound, KNOB 2 the engine, KNOB 3 marks a favourite,
  KNOB 4 the list (ALL, FAV, BASS, LEAD, PAD, PLUCK, KEYS, DRUM, FX, OTHER).
- **EDIT held** (the EDIT layer): the white keys pick an engine, in the PRESETS order: F3 RACK, G3 STAB, A3 CMPLX,
  B3 METAL, C4 ACID, D4 PH-20, E4 PH-3, F4 ANALOG, G4 LOFI, A4 KICK, B4 TDRUM, C5 DRUM, D5 NOISE, then E5 INIT, F5 CLEAN INIT (Phreak no longer offers FM6 and PHASE;
  old projects still play them). KNOB 1 ENG, KNOB 2
  the sound number, KNOB 3 FAV. On a DRUM / TDRUM track the black keys mute the kit's lanes.

**On a D track (RACK) Phreak 2:**

- **PRESETS** loads a sound into the selected drum track alone: one list over every machine (its own machine's sounds
  first, then the next one's). MIX (LEVEL, PAN, DLY, REV), LENGTH, locks and mutes stay; the track's FILTER and ENV go off,
  so the sound plays as designed.
- **OCT− held + PRESETS** loads a whole **kit**, on every page, from S1–S3 too. The octave stays as it was.
- **SAVE > PRESETS**: KNOB 1 the sound, KNOB 2 the machine, KNOB 4 the kit (while it turns, or OCT− is held, the list shows
  the kits).
- **Your own kits:** SAVE > USER on a D track stores all eight drum tracks with their knobs. They follow the factory kits in
  the kit list and load on D1–D8 only. Kits saved with v0.9.189 or older do not hold the eight tracks.

A sound change keeps the track's steps. **SAVE held** undoes it (a kit too, with all eight tracks).

### Factory sounds of Phreak's engines

| Engine | Sounds |
|---|---|
| STAB | PHREAK, FACHWERK, DUB CHRD, METAL, KAPUTT |
| CMPLX | RAW FM, SQR BASS, WEST FOLD, CHEBY, RING BELL, DETUNE |
| METAL | COLD DUB, ANVIL, RAIL STAB, GLASS, GONG PAD, PIPE PLUCK, TUBE BASS, SCRAP |
| ACID | ACID LINE, ACID DUB, SQUELCH, RUBBER, DEEP SUB, DIRTY ACID, SCREAM, HOLLOW |
| PH-20 | FLAT BASS, RUBBER, FUZZ, WAH, KNARZ, NASAL, SCREAM, SUB GROWL |
| PH-3 | KEYS POLY, UNISON LEAD, OCTAVE BASS, FIFTH STAB, RING BELL, POLY RING, HOOVER, ZAP |
| KICK | BOOM, PUNCH, SUB, CLUB, DRIVE, TECHNO, RUMBLE, DUB |
| TDRUM | TECHNO, HARD, DUB, TIGHT |

### Your own sounds

See section 17 (SAVE > USER: 48 slots).

---

## 7. The engines

Each engine's parameters are on EDIT 1 and EDIT 2 (STAB, CMPLX and KICK also EDIT 3 and EDIT 4). Ranges are 0–127
unless stated; ± means bipolar (−64 … +63).

### ANALOG – virtual analog

| Page | Parameters |
|---|---|
| EDIT 1 (OSC) | WAVE (SAW, SQR, TRI, SIN, PWM, SYNC, SUB), DTN (detune in cents), MIX, NOIS |
| EDIT 2 (FLT) | CUT, RES, DRV (drive), KTR (key tracking) |
| FILTER | TYPE (LP, BP, HP), CUT, RES, KTR |

### FM6 – six-operator FM

| Page | Parameters |
|---|---|
| EDIT 1 (OPS) | ALG (algorithm), FB (feedback ±7), MLVL (modulator level ±), MRAT (modulator ratio ±16) |
| EDIT 2 (PATCH) | MEG (modulator envelope ±), VMOD (velocity ±7), DTUN, SLOT (the patch) |
| OPERATOR / OP ENV / OPERATOR 2 | KNOB 1 the operator, KNOB 2–4 its values (coarse, fine, level / envelope stages / mode, detune, velocity) |

### PHASE – phase distortion

| Page | Parameters |
|---|---|
| EDIT 1 (PHS) | WAVE, WAVE2 (SAW, SQR, PLS, DSIN, SPLS, RSAW, RTRI, RTRP), DCW, ENV |
| EDIT 2 (LINE) | DTN, LINE (MIX, RING), SUB, FOLD |

### LOFI – chip sounds

| Page | Parameters |
|---|---|
| EDIT 1 (CHIP) | CHIP (4BIT, 4B/2, 8BIT, 1BIT, STEP), WAVE (PLS, TRI, SAW, NOIS, WRAM), DUTY, CRSH |
| EDIT 2 (MOTN) | SWP (sweep), VIB, ARP (OFF, OCT, MAJ, MIN), TONE |
| EDIT 3 (FILTER) **Phreak** | TYPE (OFF, LP24, LP12, LP6, BP, HP), CUTOFF, RESO, DRIVE: STAB's multimode filter |
| EDIT 4 (F.ENV) **Phreak** | ENV, ATK, DEC, REL: its envelope; the LOFI presets have TYPE OFF |

### NOISE – noise and texture

| Page | Parameters |
|---|---|
| EDIT 1 (SRC) | MODE (ANLG, DUST, LFSR, META), COLR, FREQ, RES |
| EDIT 2 (MOVE) | TRK, DENS, DRFT, CRSH |

### DRUM – drum kit (8 lanes)

| Page | Parameters |
|---|---|
| EDIT 1 (KIT) | KIT, TUNE, TONE, DECY |
| EDIT 2 (HIT) | SNAP, ACC (accent), KICK (PUNCH, ROUND), DRV |
| LANES / LANES 2 | Level of KICK, SNARE, CLAP, HATCL / HATOP, TOM, RIM, BELL |

### TDRUM – techno kit

| Page | Parameters |
|---|---|
| EDIT 1 (KICK) | BD TUN (±), BD DEC, BD ATK, BD DRV |
| EDIT 2 (SD HAT) | SD SNP, CH DEC, OH DEC, HT TON |
| LANES / LANES 2 | Lane levels |

### STAB – stabs and dub chords **Phreak**

A sine carrier phase-modulated by a second sine, with a fast index envelope for the bite at the start, then fold,
ring modulation and drive, then the voice filter.

| Page | Knob | Parameter | What it does |
|---|---|---|---|
| EDIT 1 (PM) | 1 | RATIO | Modulator ratio 0.5 … 9.5 (the high, unharmonic ones ring like metal) |
| | 2 | INDEX | Base modulation depth |
| | 3 | IENV | How much the index envelope adds at the hit (scaled by velocity) |
| | 4 | IDEC | How fast the index envelope falls (5–600 ms) |
| EDIT 2 (TONE) | 1 | FOLD | Wavefolder (0: soft saturation) |
| | 2 | RING | Crossfade to carrier × modulator |
| | 3 | DRIVE | tanh drive up to 8× |
| | 4 | NOISE | White noise in the voice (before DRIVE, through the envelope and filter): air and grit |
| EDIT 3 (FILTER) | 1–4 | TYPE, CUTOFF, RESO, DRIVE | The voice filter (below) |
| EDIT 4 (F.ENV) | 1–4 | ENV, ATK, DEC, REL | How far its envelope moves the cutoff, and its times |

STAB's filter works on the whole chord at once: the notes of a stab sweep together and the filter's DRIVE saturates
the chord as one sound (the dirtier stab).

**Keeping it in key:** STAB's pitch always stays exactly on the note. INDEX, IENV and IDEC only change which overtones
are loudest, and the ear often hears the loudest one as "the note". Rules of thumb:
- RATIO **1, 2, 3, 4** stay on the root. **0.5, 1.5, 2.5, 3.5, 9.5** put the root an octave lower (still in key). **5, 7**
  and a high INDEX bring the 7th, 11th and 13th overtones forward: these lie between the keys (metallic, "off").
- INDEX + IENV together up to about half way: above that the loudest overtone jumps around.
- On minor chords (MIN, MIN7, MIN9, MIN11) the 5th overtone (a major third) clashes with the chord's minor third: there
  use less INDEX, little FOLD, or close the filter a little.

### CMPLX – complex oscillator **Phreak**

Three oscillators per voice, raw on purpose (no band-limiting): MAIN (the note), RATIO (note × 1/4 … 8, also
fractions) and OCT (note × 1/2, 1, 2, 4).

| Page | Knob | Parameter | What it does |
|---|---|---|---|
| EDIT 1 (OSC) | 1 | RATIO | The RATIO oscillator's ratio |
| | 2 | OCT | The OCT oscillator's octave |
| | 3 | INDEX ± | Left: RATIO modulates MAIN, right: OCT does, middle: none |
| | 4 | WAVE | Modulators' shape: square (0) – sine (64) – saw (127) |
| EDIT 2 (SHAPE) | 1 | FOLD ± | Left: triangle fold (hard), right: Chebyshev morph (all harmonics) |
| | 2 | RING ± | Left: MAIN × RATIO, right: MAIN × OCT |
| | 3 | DETUNE ± | Right: up to +3 % on the modulators; left: up to +6 Hz (the same beating at every pitch) |
| | 4 | PULSE | Crossfades MAIN to a pulse |
| EDIT 3 / 4 | | Voice filter | As STAB, but one filter per voice; OFF in the factory sounds |

The envelope's ENV → FILTER, the LFOs and the matrix's CUT move INDEX on CMPLX, not the filter.

### METAL – bells, gongs, rails **Phreak 2**

RACK's METAL machine as a synth for S1–S3: FM at a crooked frequency ratio and ring modulation, polyphonic.

| Page | Knob | What |
|---|---|---|
| EDIT 1 | RATIO | The modulator's ratio (0.7 … 7.3): the metal's character |
| EDIT 1 | FM | How bright the strike is (follows velocity) |
| EDIT 1 | RING | Ring modulation: pulls the partials off the note |
| EDIT 1 | F.DEC | How long the bright part rings (5 ms … 8 s) |
| EDIT 2 | BASE | How much metal stays after it |
| EDIT 2 | BODY | The plain note under it: more BODY = clearer pitch |
| EDIT 2 | DRIVE | Distortion |
| EDIT 2 | STRIKE | A short burst of noise at the start |
| EDIT 3 / 4 | Filter | STAB's filter |

**ENV** sets how long a note rings: DEC and REL about equal let it ring on after a short tap (100 ≈ 1.5 s, 110 ≈ 3 s,
120 ≈ 6 s). The presets play single notes, only COLD DUB plays a MIN7 chord. Add chords with **CHRD** (SCL) or CHORD GEN.

### ACID – the acid bass **Phreak 2**

A bass synth of one voice for S1–S3: one oscillator through a diode ladder filter, an envelope and an accent.

| Page | Knob | Parameter | What it does |
|---|---|---|---|
| EDIT 1 (ACID) | 1 | WAVE | SAW or SQR |
| | 2 | CUTOFF | the filter at rest, 100 Hz … 4 kHz |
| | 3 | RESO | resonance; high up it chirps |
| | 4 | ENV | how far each note opens the filter, up to 4.2 octaves |
| EDIT 2 (ACCENT) | 1 | DECAY | how fast it closes again |
| | 2 | ACC | what an accent does: louder, wider open, shorter; several in a row build up |
| | 3 | DRIVE | the level into the filter: fatter and dirtier |
| | 4 | SUB | a square an octave below |

- **Accents and slides** are set per step (SEQ > STEP, KNOB 4 FLAG: ACC, SLD, A+S). A slide glides into the next step, whose
  envelope does not start again. On the keys or over MIDI a velocity above 100 is an accent.
- ACID always has one voice: POLY and UNISON on VOICE play as LEG.
- For real dirt add **DIST** on the FX page, for dub DLY.

### PH-20 – two oscillators, two filters **Phreak 2**

A mono synth for S1–S3 after the layout of a late-70s semi-modular: two oscillators and noise into a mixer, then a
high-pass and a low-pass in a row, each 12 dB with a PEAK that sings and, all the way up, oscillates and gnarls. Made for
rubbery, dirty basses.

| Page | Knob | Parameter | What it does |
|---|---|---|---|
| OSC 1 | 1 | WAVE | TRI, SAW, PLS or NOISE |
| | 2 | PW | the pulse's width (PLS), 50 % … 5 % |
| | 3 | SCALE | 32', 16', 8' or 4' |
| | 4 | TUNE | ±50 cents: detunes OSC 1 against OSC 2 |
| OSC 2 | 1 | WAVE | SAW, SQR, PLS (narrow) or RING (OSC 1 times OSC 2) |
| | 2 | PITCH | −12 … +12 semitones |
| | 3 | SCALE | 16', 8', 4' or 2' (PITCH −12 with SQR: a sub oscillator) |
| | 4 | PORTA | glide from note to note, up to 1.5 s |
| MIXER | 1 | VCO 1 | its level |
| | 2 | VCO 2 | its level |
| | 3 | NOISE | white noise |
| | 4 | DRIVE | how hard they hit the low-pass; the levels drive it too |
| FILTER | 1 | HP | the high-pass's cutoff |
| | 2 | PEAK | its resonance |
| | 3 | LP | the low-pass's cutoff |
| | 4 | PEAK | its resonance; at the top it oscillates |

- The amplitude is the track's **ENV**. **ENV DEST FLT** moves the low-pass with the envelope, an LFO on CUTOFF wobbles it,
  an accent (velocity over 110) opens it further. The high-pass stays where it is set.
- A **bend into each note**: ENV DEST PIT, or an LFO in ONE mode on PITCH.
- PH-20 always has one voice: POLY and UNISON on VOICE play as LEG.

### PH-3 – three oscillators, POLY or stacked **Phreak 2**

After the small three-voice keys synths: three oscillators play three notes, or stack on one note. One envelope (the
track's ENV) bends the pitch and opens the filter.

| Page | Knob | Parameter | What it does |
|---|---|---|---|
| VOICE | 1 | MODE | POLY (three notes), UNISON, OCTAVE, FIFTH, UNI RNG, POLY RNG, SWARM |
| | 2 | DETUNE | the stack's spread (up to ±30 cents; SWARM ±40) |
| | 3 | PORTA | glide, up to 1 s |
| | 4 | DRIFT | each oscillator wanders a little, slowly |
| OSC | 1 | WAVE | SAW, SQR or TRI |
| | 2 | PW | the square's width, 50 % … 10 % |
| | 3 | SUB | a square an octave down |
| | 4 | EG INT | the envelope on the pitch, ±2 octaves |
| FILTER | 1 | CUTOFF | low-pass, 12 dB |
| | 2 | PEAK | resonance |
| | 3 | EG INT | the envelope on the cutoff, either way |
| | 4 | DRIVE | how hard the oscillators hit the filter |

- POLY and POLY RNG play up to three notes, each with its own filter; POLY RNG multiplies each with a square a fifth
  above. The stacks (UNISON, OCTAVE, FIFTH, UNI RNG, SWARM) play one note on three oscillators into one filter, as LEG.
- SWARM is the hoover: three saws wide apart, one an octave down; with CHO and PORTA (the HOOVER preset).
- The LFOs (on PITCH or CUTOFF), ENV DEST and the matrix work as on every engine; for the delay, DLY.

### The voice filter (STAB, CMPLX) **Phreak**

| Parameter | What it does |
|---|---|
| CUTOFF | Cutoff frequency |
| RESO | Resonance |
| ENV ± | How far the filter envelope sweeps the cutoff, up or down |
| DRIVE | tanh drive before the filter (1×–8×) |
| ATK, DEC, REL | Filter envelope: up in ATK, down to zero in DEC (no sustain), REL after the key is let go |
| TYPE | OFF, LP24, LP12, LP6 (no resonance), BP, HP |

### KICK – resonator kick **Phreak**

Two resonating cores (a main core that rings and a damped character core), a saturator between them, a click, then a
dynamics stage. Kicks first, but also booms, toms, sub bass and FM-like tones. KICK uses the **drum grid** in the
sequencer.

| Page | Knob | Parameter | What it does |
|---|---|---|---|
| EDIT 1 (KICK) | 1 | FREQ | The kick's pitch as a note, C0–B3 (G1 = 49 Hz) |
| | 2 | DEPTH | Pitch envelope height: 0–5 octaves above FREQ |
| | 3 | P.DEC | How fast the pitch falls (2–1200 ms) |
| | 4 | RESO | How long the core rings (10 ms – 4 s); 127: it sustains while the note is held (bass, tones) |
| EDIT 2 (SHAPE) | 1 | PUNCH | Soft clipper between the cores: warm saturation |
| | 2 | CHAR | The character core: below ~40 darker, at ~40 a boost, above it shapes the attack |
| | 3 | RIPPLE | The main core modulates the character core: varied attacks, FM, toms, metallic booms |
| | 4 | CLICK | A short noise burst: the beater |
| EDIT 3 (DYN) | 1 | DYN | Compressor, dry … fully compressed (0: off) |
| | 2 | BASS | High-pass in the compressor's detector (20–530 Hz): the lows pass uncompressed and drive the limiter |
| | 3 | GAIN | Make-up gain 1–8× (past the limiter's knee it distorts) |
| | 4 | VEL | How much velocity changes DEPTH and PUNCH too (0: only the level) |
| EDIT 4 (DUCK) | 1 | TRACK | How far the played note moves FREQ (0: every lane the same kick; 127: in tune, toms or a bass) |
| | 2 | DUCK | Sidechain: each hit pulls every other track and the delay and reverb returns down (0 off … 127 to silence) |
| | 3 | D.REL | How long they take to come back (50–1000 ms; held down first, then easing back) |

The kick rings independently of the step's length (a short drum gate does not cut the tail). The ENV page shapes it
on top: **ATK** fades the hit in (softer kicks), **DEC** falls to **SUS** (SUS 127 = the full ring, as in the factory
sounds; lower SUS with a short DEC gives a shorter, tighter kick), **REL** is the fall after the key (with RESO 127,
or when shorter than the ring). A soft limiter on the output is always on.

The KICK presets are dry (DLY, REV, DIST, CHO at 0); only RUMBLE brings its reverb.

**Tip:** for a deep, solid kick start with TECHNO or DUB, set FREQ to the key of your track (around F1–A1), DYN 80–100
and BASS 50–70. If the kick is hard to hear on small headphones, raise FREQ.

---

## 8. Envelope (ENV)

| Page | Parameters |
|---|---|
| ENV | ATK, DEC, SUS, REL (the amplitude envelope) |
| ENV DEST | FLT ± (envelope to filter / engine tone), PIT ± (to pitch), SHP ± (to the engine's shape), ESYNC (OFF/ON) |

On KICK the ADSR shapes the kick's own ring (see KICK).

---

## 9. LFOs and the modulation matrix (LFO)

### RACK – drum rack, 8 lanes **Phreak**

A drum part of 8 lanes on the drum grid. Each lane has its own **MACHINE** and its own values. At power-on part 1 is a
RACK (RACK KIT), then STAB, CMPLX and ANALOG.

**Machines:** KICK (KICK's resonator kick), KICK2 (a modern sine kick with pitch sweep, click and drive), 808, SNARE,
CLAP, TOM, HAT C, HAT O, CYM, BELL, RIM, CONGA, CLAVE. MCHN and the sound browser show them by kind: what makes a kick
(KICK, KICK2, KICK3, MORPH, FM BD, 808, TOM, FOLD), then SNARE, SNAR2, M SNR, INDUS, CLAP, then hats and noise (HAT C, HAT O, CYM, CRUSH), then RIM,
METAL, BELL, CONGA, CLAVE, STRNG. Phreak 2 adds ten, their TUNE goes ±24 semitones:

| Machine | What | Knobs after TUNE and DECAY |
|---|---|---|
| KICK3 | a hard techno kick: a distorted sine held at the top | SWEEP, P.DEC, DIST, HOLD (up to 400 ms), DUCK |
| SNAR2 | a snare with a tail of noise behind it, no reverb effect | TONE, SNAP, SPACE (the tail's length and level), BEND, DRIVE |
| METAL | FM and ring modulation: anvil, pipe, gong | RATIO, FM, RING, F.DEC, DRIVE |
| STRNG | a plucked string (Karplus-Strong), in tune | TONE, PICK, BEND, BUZZ, DRIVE |
| CRUSH | noise or a square, coarsely sampled | RATE, BITS, SWEEP, TONAL, CUT |
| FOLD | a folded sine: bongos, growls, lasers | FOLD, F.DEC, SYMM, SWEEP, DRIVE |
| MORPH | a kick whose wave morphs: sine, triangle, saw, square; W.ENV gives the attack more of it | SWEEP, P.DEC, WAVE, W.ENV, CLICK |
| FM BD | a two-operator FM kick, RATIO 1/2, 1, 3/2, 2, 3 | SWEEP, P.DEC, RATIO, FM, F.DEC |
| M SNR | a metallic snare: two skins, four uneven squares (COLOR their pitch, RING how long they ring), noise | BODY, METAL, COLOR, RING, SNAP |
| INDUS | an industrial snare: a hard thud, a struck steel beam (CLANK; C.ATK its attack, 0 hard up to 0.8 s; DECAY its ring, up to 4 s), noise (N.LEN 20 to 600 ms, all the way left: off), clipped hard | BODY, CLANK, N.LEN, C.ATK, DIRT |

At most four STRNG strings ring at once; a fifth takes the oldest one's place. MORPH and FM BD with DECAY all the way
right become a **drone**: the tone holds till the lane's next hit or till its envelope (ENV) ends it.

**Which lane the knobs show:** the selected lane, as on the grid (black keys 1–8 in SEQ TOOLS or on the grid). Playing a
key on a RACK track selects its lane. Knobs, MIDI CC and the editor always move that lane.

| Page | Knobs | |
|---|---|---|
| EDIT 1 (LANE) | MACH, TUNE, DECAY, TONE | TUNE 64 = as designed (±12 semitones); on KICK/KICK2 TONE is the SWEEP |
| EDIT 2 (LANE 2) | per machine | KICK: PUNCH, CHAR, CLICK, DUCK · KICK2: P.DEC, DRIVE, CLICK, DUCK · drums: SNAP/SPRD/BEND/NOISE/STRIKE/GRIT, DRIVE, ACC |
| LANES / LANES 2 | LEVEL per lane | as DRUM |

- Each lane plays one voice; all 8 lanes ring together. HAT C chokes HAT O.
- **KICK** has the KICK engine's compressor too, one per lane: DYN, BASS, GAIN on MORE 2. The lane's LEVEL comes after it
  and does not change the sound.
- **DUCK** (KICK, KICK2, KICK3): pulls the other parts down at each hit of that lane (back in ~290 ms).
- Lane mutes: hold EDIT, black keys 1–8 (as DRUM).
- Kits: RACK KIT, DUB KIT, HARD KIT, STEEL KIT, CRUSH KIT, all **dry** (DLY, REV, DIST, CHO at 0); add effects yourself on MIX and FX. A kit
  changes the sounds only: the lanes' LEN, DIV and CHANCE (SEQ > LENGTH) stay. The lanes are saved in projects and in user presets.

### Three LFOs **Phreak (LFO 2 and LFO 3)**

Each LFO has three pages, LFO 1 a fourth:

| Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| LFO n | RATE | WAVE (SIN, TRI, SAW, SQR, S&H, SRND, EXP+, EXP−) | DEST | DEPTH ± |
| LFO n B | SYNC (OFF or 4BAR … 1/32, dotted, triplets) | TRIG (NOTE, FREE, BAR) | MODE (LOOP, ONE; LFO 2 / 3 also ENV) | PHS (start phase) |
| LFO n C | FADE (fade-in) | POL (BI, UNI) | STEP (OFF, 2 … 32: stepped) | – |
| LFO 1 FIX | PIT ± | FLT ± | SHP ± | AMP |

**MODE ENV (LFO 2 and LFO 3, Phreak 2):** the LFO becomes a second (third) envelope. Its pages turn into **ENV 2**
(ATK, DEC, SUS, DEPTH) and **ENV 2 B** (DEST, MODE); LFO n C disappears. Each note-on of the track starts the attack
from where the envelope is; it rises to full in ATK, falls towards SUS in DEC and, when no key is held, falls to 0 at
DEC's pace. DEST and DEPTH send it like the LFO (CUTOFF, PITCH, RESO, …), the matrix takes it as LFO2 / LFO3. One
envelope per track, as the LFOs, so it suits mono parts best. MODE back to LOOP: an LFO again, the values kept.

**Modulation you can see (Phreak 2):** when an LFO (or the mod matrix, aftertouch; for CUTOFF also LFO 1 FLT and ENV
FLT) moves a parameter, its knob card shows a thin line under the gauge: the range the modulation is sweeping. On the
FILTER page the curve as set stays dim and the one being played moves over it, bright.

**DEST:** OFF, PITCH, CUTOFF, RESO, F.ENV, F.DEC, DRIVE, A.DEC, PAN, LEVEL, SPREAD, DELAY, REVERB, KNOB1–KNOB4 (the
HOME knobs' parameters), RATE1–RATE3 (another LFO's rate). LFO 1 FIX: fixed depths to pitch, filter, shape and
amplitude at the same time.

### MOD (the matrix)

Four slots. KNOB 1 the slot, KNOB 2 SRC, KNOB 3 DST, KNOB 4 AMT ±.

- **Sources:** OFF, LFO, ENV, VEL, KEY, RAND, MODW (mod wheel), AT (aftertouch), EXPR, S&H, SLEW, LFO2, LFO3
- **Destinations:** PITCH, CUT, SHP, AMP, PAN, DIST, CHO, DLY, REV, RATE, VIB, E1–E8 (engine parameters), DEPTH, VEL,
  TIME, SPRD, F.CUT, RESO, F.ENV, F.DEC, F.DRV, A.DEC, KNOB1–KNOB4, RATE2, RATE3

---

## 10. Voice, filter page, aftertouch (EDIT)

| Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| VOICE | VCE (POLY, MONO, LEG, UNI) | GLD (glide) | GLMOD (RATE, TIME) | PRIO (LAST, LOW, HIGH) |
| VOICE 2 | ALLOC (ROT, REUSE) | DTUNE (unison detune) | PAN ± | MUTE |
| VOICE 3 | SPRD (stereo spread) | AT (aftertouch sensitivity OFF, 1–10) | ATDST (destination, as MOD) | ATAMT ± |

**SPRD (stereo spread):** POLY and UNI only. The voices start left and right of PAN in turn, at PAN ± SPRD/2
(127 = hard left/right); in UNI the detuned voices fan out this way. 0 = every voice on PAN as before. Widens chords
and stabs without lowering the mono sum.

**Aftertouch (AT, ATDST, ATAMT):** pressing a held key harder becomes a modulation source.
- **AT** turns pressure sensing on for this track and sets its sensitivity: 1 needs a firm press for the full range,
  10 answers a light lean. OFF = off (no sensing either).
- **ATDST** is the destination, the same list as the MOD destinations (CUTOFF, PITCH, DRIVE …).
- **ATAMT** is the amount ± (negative: pressure lowers the value).

Only keys F3–C5 sense pressure. Switching AT on with no destination picks the engine's cutoff (DRUM: DIST) with +32.
External channel aftertouch over MIDI acts as the source AT in the MOD matrix.

**FILTER page** (ANALOG only): TYPE LP / BP / HP, CUT, RES, KTR.

---

## 11. Scale and chords (SCL)

| Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| SCL | ROOT (C … B) | SCL (scale) | QNT | TRN (transpose ±24) |
| CHORD | CHRD (chord) | VOIC (voicing) | – | – |
| CHORD 2 **Phreak** | DTUNE | – | – | – |

- **Scales:** CHR, MAJ, MIN, DOR, MIX, PEN, MPEN, HARM, PHRY, LYD, LOC, MEL, BLUES, WHOLE, DIMHW, DIMWH
- **QNT:** OFF, SNAP (keys snap to the scale), WHITE (the white keys play the scale), SEQ (the sequence is
  quantized), SEQ+T
- **Chord keys (CHRD):** OFF, DIA3, DIA7 (diatonic triads / sevenths of the scale), MAJ, MIN, DOM7, MAJ7, MIN7, SUS4,
  POW, and **Phreak's** six-note chords DIA9, DIA11, MIN9, MIN11, MAJ9, DOM9, 6/9, M7#11. One key plays the whole
  chord.
- **VOIC:** CLOSE, OPEN, INV1, INV2, +OCT
- **DTUNE (Phreak):** detunes the chord tones against each other (in POLY mode): wide, beating dub chords. Works with
  chord keys, CHORD GEN and played chords alike.

**SCL held** (the SCL layer): any key sets the ROOT; KNOB 1–4 ROOT, SCL, CHRD, VOIC. MENU > CONTROL > SCALE LEDS ON
lights the scale on the keys.

---

## 12. Arpeggiator (ARP)

| Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| ARP | MODE | RATE (1/4 … 4BAR, triplets) | OCT (1–4) | GATE |
| ARP 2 | SWG (swing) | PROB (probability) | HOLD (OFF/ON) | ORD (NOTE, PLAY order) |

**Modes:** OFF, UP, DN, UPDN, RND, ORD, REPEAT, DNUP, UP+8, CONV, DIVG, PINKY, THUMB, WALK, CHORD. The ARP button
flashes on the beat while the arpeggiator runs.

---

## 13. Sequencer (SEQ)

Every track has its own sequence of up to **64 steps**. A step holds up to six notes (a chord), or a drum track's
hits, plus velocity, accent, slide, chance, ratchet and nudge.

### Pattern settings (SEQ held)

Holding SEQ, KNOB 1–4 are **LEN** (1–64 steps), **DIV** (1/4, 1/8, 1/16, 1/32, 8T, 16T, 1/2, 1/1, 2BAR, 4BAR),
**SWING** and **GATE** of the selected track.

### SEQ > STEP: melodic tracks (the piano roll)

| Knob | What it does |
|---|---|
| KNOB 1 (or PRESETS) | STEP: the cursor |
| KNOB 2 | NOTE of the cursor step |
| KNOB 3 | LEN (how many steps the note lasts, ties) or TIME (NOTE, TIE, REST) |
| KNOB 4 | FLAG: –, ACC (accent), SLD (slide), A+S |

- **EDIT** tapped: clears the cursor step and moves on.
- While stopped the keys light up where the cursor step's notes are.
- MENU > CONTROL > STEP PREVIEW ON: the step the cursor lands on sounds once.

### SEQ > STEP: drum tracks (DRUM, TDRUM, KICK): the grid

| Control | What it does |
|---|---|
| White keys | The 16 steps of the page shown: a tap toggles the selected lane |
| Black keys 1–8 | Select the lane (and play it) |
| Black key 9 held | ACC: the white keys toggle accents |
| Black keys 10 / 11 | Page down / up (steps 1–16, 17–32 …) |
| KNOB 1–4 | STEP, LANE, HIT, ACC of the cursor step |

On **KICK** every lane strikes the kick; with TRACK up the lanes are tuned (toms).

### Recording

- **Step recording:** on SEQ > STEP (piano roll) with the transport stopped, tap **REC**. The keys pressed together
  become the cursor step; letting go of all keys moves on one step. With chord keys on, a key writes its chord.
  MENU > CONTROL > CHORD ENTRY ADD: each key adds its notes to the cursor step (or removes them) and the cursor moves
  only by KNOB 1 / PRESETS. **SEQ held + REC** switches step recording on while playing.
- **Live recording:** tap **REC** on any other page; playback starts (with the click and count-in set in the REC
  layer). What you play is recorded into the selected track; knob moves are recorded as automation.

### Parameter locks

On SEQ > STEP, **hold a step** (grid: its white key, several at once; roll: the note keys of the step being entered)
and **turn KNOB 1–4**: the step gets a lock of the parameter that knob edits on the sound page shown last (HOME's
four, ENV, LFO, FX, EDIT …). Locked values show bright. **EDIT** tapped while holding clears the held steps' locks.

**On a D track (RACK) Phreak 2:** a lock is the selected drum track's alone. Show the page whose knobs you want to lock first
(SOUND, MORE, MORE 2, MORE 3, FILTER, MIX, ENV), then SEQ > STEP, hold a white key and turn KNOB 1–4. Every value can be
locked, MCHN too (another machine for one hit).

- A locked hit rings out as it was struck; the track's next hit has its own values again.
- A lock belongs to its hit: it moves along with SHIFT, REVERSE and DOUBLE and goes when you delete the hit.
- On the grid a hit with locks has a dark core. **EDIT** with a step held clears the selected track's locks only.
- **REC** while playing: turn a knob of the drum track and each hit keeps the value it sounded with. Leave the knob alone for
  just under a second and the sound has its own value back.
- SEQ > AUTOMATION lists the selected drum track's locks: KNOB 2 step, 3 parameter, 4 value, EDIT deletes. PLAY OFF
  switches them off with the automation.
- There is room for 256 locks on the drum tracks, besides the 128 records of all tracks. They are saved in the project.

**Nudge:** hold steps and turn **PRESETS**: they move by 1/16 of a step (−8 … +7). They play only with QUANTIZE OFF
(SEQ > AUTOMATION).

### SEQ > LENGTH: a length of its own per drum track **Phreak 2**

On a D track (RACK), tap SEQ again. The eight drum tracks stand below each other, each as long as it plays; its length at
the right (bright: its own, dim: the pattern's), its own playhead in each row.

| Knob | Function |
|---|---|
| KNOB 1 | **LEN** of the selected drum track, 1–64 steps |
| KNOB 2 | its **DIV** (8T against 1/16, say) |
| KNOB 3 | **SHIFT**: its hits a step later / earlier, round (hold SAVE: undo) |
| KNOB 4 | **CHANCE** of the whole drum track, 0–100 % |

- The keys as on the grid: white keys set hits, black 1–8 pick the drum track, 9 = ACC, 10 / 11 = page; PRESETS moves the
  cursor. 32 steps are shown, on pages 3 and 4 steps 33–64.
- Example: KICK 16, HAT C 12, RIM 7: kick and hat meet on the one again every 48 steps.
- With LEN or DIV back at the pattern's value (hold SEQ: LEN, DIV) the drum track runs with the pattern again, also when you
  change it there.
- Turned while playing, the track is at once where it would be since PLAY. SWING, GATE, RATCH, NUDGE and conditions
  apply as ever (1:2 … counts the track's own loops).
- STEP, DETAIL, EUCLID, the lane tools, live recording and the drum track's parameter locks work in its own length. Locks
  of the LFOs (the whole track's) run on the pattern's steps.
- Saved in the project. Loading a PHRASE puts every drum track back to the pattern's length.

### SEQ > DETAIL

The cursor step's KNOB 1 **CHANCE** (0–100 %, then the conditions 1:2 … 4:4, FILL, !FILL), KNOB 2 **RATCH** (×1–×4),
KNOB 3 **NUDGE**, KNOB 4 **VEL** (1–127). On the grid, holding several white keys edits them all.

**FILL / !FILL:** the step plays only while FILL is held (GLO held + E4), or only while it is not.

### SEQ > AUTOMATION

The selected track's automation as a list:

| Row | What it is |
|---|---|
| PLAY | Automation ON / OFF (KNOB 4); OCT+ CLEAR deletes locks and events |
| QUANTIZE | ON: every step on its start; OFF: nudges play |
| LOCK / AUTO | A record: step, parameter, value. A lock sounds on its step only; an automation event holds its value until the next one |
| STEP | A step's CHANCE, RATCH, NUDGE where not at default |
| VEL | A step's velocity (shown after + ADD VEL > SHOW) |
| + ADD | Adds a lock, a chance, a ratchet, a nudge |

KNOB 1 the row, KNOB 2 the step, KNOB 3 the parameter, KNOB 4 the value. OCT+ on a record switches LOCK ↔ AUTO;
EDIT deletes it. The four tracks share 128 records.

### SEQ TOOLS (SEQ held, white keys)

| Key | Tool | Key | Tool |
|---|---|---|---|
| F3 | CLEAR | G4 | CLEAR lane (drum); melodic track: CHORDS < **Phreak** |
| G3 | REVERSE | A4 | REVERSE lane; melodic track: CHORDS > **Phreak** |
| A3 | SHIFT < | B4 | FILL lane |
| B3 | SHIFT > | C5 | RANDOM lane |
| C4 | RANDOM | D5 | DOUBLE (LEN × 2) |
| D4 | COOK (a little changed) | E5 | HALF |
| E4 | BEAT (drum); melodic track: LINE **Phreak 2** | | |
| F4 | EUCLID: KNOB 1–3 HITS, STEPS, ROTATE; OCT+ applies, OCT− cancels | | |

**LINE (E4 on S1–S3):** throws a bass line into LEN steps, in the track's key (ROOT, SCL; without a scale the minor pentatonic).
E4 again throws the next one. The knobs shape the line without throwing it again: KNOB 1 **DENS** (how many steps play), KNOB 2
**SLIDE**, KNOB 3 **ACC** (accents), KNOB 4 **RANGE** (how often it leaves the root, octaves too). OCT+ keeps it, OCT− brings the
old steps back; letting SEQ go keeps it too. After that they are plain steps to edit. Made for ACID, it works on every synth track.

On drum tracks the black keys 1–8 pick the lane. Each tool is one undo (SAVE held); OCT− puts back the track as the
layer opened.

**CHORDS < >** (Phreak, melodic tracks only): rotates the CHORD GEN loop (its first LEN slots) by one step, as SHIFT
does the steps: **>** one step later (the last chord comes first), **<** one earlier. The track's steps stay as they are;
the other key takes it back.

### SAVE > PHRASES

Factory patterns: KNOB 1 picks one, OCT+ loads it into the selected track.

---

## 14. CHORD GEN **Phreak**

Every melodic track has a chord sequencer that plays chords from the track's scale by itself: a loop of up to 16
slots, each with three random "dice" (trigger, pitch, accent). On every RATE tick the next slot plays. Not on kits.

| Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| CHORD GEN | GEN (OFF/ON) | RATE (1/16, 1/8, 1/4, 1/2, 1/1, 2BAR, 4BAR) | DENS | DJVU |
| CHORD GEN 2 | SPRD | BIAS | LEN (1–16) | ROOT |
| CHORD GEN 3 | OCT (−2 … +2) | SEQ (FREE, LOCK) | VLEAD (OFF/ON) | JIT |

| Parameter | What it does |
|---|---|
| DENS | How many slots sound (more density: more of the same slots) |
| DJVU | Déjà vu: how much the loop stays (100 %: it nearly repeats; low: new chords) |
| SPRD | How far the chords wander from BIAS |
| BIAS | The middle: 0 tonic … 127 the octave |
| LEN | The loop's length in slots |
| ROOT, OCT | The tonic and its octave |
| SEQ | FREE: slots are thrown again by DJVU; LOCK: the loop stays |
| VLEAD | Voice leading: the inversion closest to the chord before (smooth changes) |
| JIT | Chords up to half a tick late, at random (loose timing). The track's SWING (and the global one) applies as in the sequencer: chords on the odd 16ths come as late as the swung steps |

**On any CHORD GEN page:** **OCT+** = ROLL (throw all slots again and lock), **OCT−** = LOCK / FREE.
**ROTATE:** in SEQ TOOLS with G4 / A4 (CHORDS < >, see there) or on a CHORD GEN page: hold OCT− and press OCT+ to shift the loop (its first LEN slots) one step later: the last chord comes first.
Hold OCT+ and press OCT− to shift it one step earlier. Press again while holding to keep shifting. LOCK and the octave
stay as they are.

The chord type comes from SCL > CHORD (CHRD; OFF = the scale's triad) and VOIC. A slot's accent die gives velocity
127. DENS, SPRD and BIAS reshape a locked loop without losing it: turn them back and the loop comes back.

**Typical dub chord setup:** STAB sound DUB CHRD, SCL MIN, CHRD MIN9, CHORD GEN ON, RATE 1/4, DENS ~40 %, DJVU high,
VLEAD ON, CHORD 2 DTUNE ~30, delay send up, DLY 2 PING.

---

## 15. Effects (FX and GLO)

### Per track (FX)

| Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| FX | DST (the track's distortion, one knob: drive, tone and level together) | CHO (chorus send) | DLY (delay send) | REV (reverb send) |
| SLICER | SLCR (OFF, GATE, STUT) | PAT (1–16) | RATE (1/8 … 32T) | DEPTH |
| INSERT | INSRT (OFF, SOFT, HARD, FOLD, FUZZ, CRUSH, PHASR, FLANG, CHOR) | INS A | INS B | INS C |
| INSERT 2 | MIX (dry / wet) | – | – | – |

For a distortion with its own settings use INSERT: SOFT, HARD, FUZZ or FOLD with INS A DRIVE, INS B TONE, INS C
LEVEL and INSERT 2 MIX.

### Global (GLO)

| Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| DLY | TIME (1/4 … 4BAR, dotted, triplets) | FDBK (0–120) | COLR | MIX |
| DLY 2 **Phreak** | MODE (MONO, PING, WIDE, RAND) | LOCUT | SAT | WOW |
| REVERB | TYPE (ROOM, ROOM2 **Phreak**, PLATE **Phreak**, HALL, SHIMR **Phreak**) | SIZE | DAMP | LEVEL **Phreak** |
| REVERB 2 **Phreak** | PRE | MOD | FREEZE (OFF/ON) | – |
| CHORUS | CRT (rate) | CDP (depth) | – | – |

**Dub delay (Phreak):**
- **PING** bounces left / right. **WIDE** alternates too, but each echo at a different width (it wanders). **RAND** puts each echo somewhere new in the stereo field.
- **LOCUT** thins each repeat.
- **SAT** saturates the feedback.
- **WOW** adds tape pitch drift.
- **FDBK above 100** runs away (self-oscillation); with SAT up it stays musical.

**Reverb additions (Phreak):**
- **LEVEL** sets the reverb return (64 = as before, 127 ≈ double).
- **PRE** delays the reverb by up to ~90 ms.
- **MOD** sets how much the HALL and PLATE tails drift; on SHIMR (shimmer) it sets how much of the octave-up goes round.
- **PLATE** (Phreak, in SPRING's place: older projects with SPRING load PLATE) is a dense, bright plate reverb in
  stereo, ideal for stabs and snares. **SHIMR** (shimmer) is the same plate with an octave-up in its feedback: rising,
  shimmering washes.
- **ROOM2** (Phreak) is a small, warm room: stereo early reflections (SIZE spreads them), then a short, dense tail
  (0.2 to about 1.4 s). Unlike the old ROOM it doesn't ring or flutter. ROOM stays as it was.
- **FREEZE** holds the tail forever and lets nothing new in, so you can play over it.

HALL reaches about 4 s at SIZE 90 and 9 s at 127; PLATE about 1.7 s at SIZE 90 and 4.5 s at 127.

### DUCK (sidechain) **Phreak**

On a KICK track, EDIT 4: DUCK and D.REL. Each kick pulls every other track and the delay and reverb returns down.
Start with DUCK 40–70, D.REL 50–70 for the classic pumping pad (D.REL 64: ~290 ms, about a beat at 128 BPM).

### FX held: performance effects

While **FX** is held, the white keys hold effects on the master and the black keys 1–4 mute T1–T4 while held:

| Key | Effect | Key | Effect |
|---|---|---|---|
| F3 | REPEAT 1/8 | G4 | OCT UP (harmonizer) |
| G3 | REPEAT 1/16 | A4 | OCT DN |
| A3 | REPEAT 1/32 | B4 | FLANGER |
| B3 | REVERSE | C5 | PHASER |
| C4 | LPF | D5 | REV THROW (all reverb sends full) |
| D4 | HPF | E5 | ECHO THROW (all delay sends full, more feedback) |
| E4 | TAPE STOP | F5, G5 | (free) |
| F4 | FREEZE | | |

**KNOB 1–4 with FX held:** FILTER, CRUSH, THROW (the dry mix into the delay and reverb), DEPTH (the effects' level;
with OCT UP / DN the shimmer).

**Assigning effects:** hold FX, hold a white key, turn PRESETS: the key steps through the effects; EDIT puts the
default back. MENU > CONTROL > FX LATCH ON: a key press turns its effect on, the next off; FX + OCT− turns all off.

---

## 16. The quick layers

### GLO held

| Control | What it does |
|---|---|
| Black keys 1–11 | Mute D1–D8, S1–S3 (latched; lit = playing) |
| F3, G3, A3, B3 | Solo all drums, S1, S2, S3 while held |
| C4 | Unmute all |
| D4 | MIDI LEARN on / off |
| E4 | FILL while held |
| F4 | TAP tempo |
| KNOB 1–4 | Level of all drums, S1, S2, S3 |
| PLAY | Restart from the top |
| SELECT | Tempo (also with BPM LOCK) |

### SCL held

Any key sets the root; KNOB 1–4 ROOT, SCL, CHRD, VOIC.

### EDIT held

F3 RACK · G3 STAB · A3 CMPLX · B3 METAL · C4 ACID · D4 PH-20 · E4 PH-3 · F4 ANALOG · G4 LOFI · A4 KICK · B4 TDRUM · C5 DRUM · D5 NOISE · E5 INIT · F5 CLEAN INIT;
KNOB 1 ENG, KNOB 2 sound number, KNOB 3 FAV. D1–D8 load RACK only; RACK, TDRUM and DRUM do not load on S1–S3.
Black keys (a drum track): lane mutes.

### SEQ held

SEQ TOOLS (section 13); KNOB 1–4 LEN, DIV, SWING, GATE.

### REC held

| Key / knob | Setting |
|---|---|
| F3 | CLEAR the selected track's steps and automation (one undo) |
| G3 / KNOB 1 | CLICK (OFF, REC, ON) |
| A3 / KNOB 2 | COUNT-IN (OFF, 1 BAR, 2 BARS) |
| B3 / KNOB 3 | CLICK LEVEL (LOW, MID, HIGH) |

### FX held

Performance effects (section 15).

### LFO held

Momentary knob changes (section 4).

---

## 17. Saving: sounds, projects, undo (SAVE)

### SAVE > USER: your sounds (48 slots)

KNOB 1 the slot, KNOB 2 LOAD, KNOB 3 ERASE, KNOB 4 SAVE (turn right to pick), **OCT+** does it. **EDIT** tapped
renames. **Quick save** from any page: SAVE, OCT+, OCT+.

### SAVE > PROJECT: eight projects (A–H)

KNOB 1 the slot, KNOB 2 ERASE, KNOB 3 LOAD, KNOB 4 SAVE, **OCT+** does it, EDIT renames. A project holds all four
tracks: sounds, sequences, automation, CHORD GEN, effects, tempo. Phreak uses its own project format (it is not
 the same as Felucca's).

### SAVE > TOOLS

KNOB 1 CLEAR (the selected track's sequence), KNOB 2 INIT (right once) or CLEAN INIT (right twice) of the sound;
OCT+ does it.

### Autosave

The session is saved automatically and comes back at power-on (MENU > SYSTEM > RESTORE LAST). MENU > SYSTEM >
CLEAR ALL starts a new project; stored projects, sounds and settings stay.

### Undo

**SAVE held:** undo the last load or sequence tool (again: redo).

---

## 18. MIDI

### Connections

USB (class compliant, also USB audio: the FM-1 appears as a 44.1 kHz stereo input) and the 3.5 mm TRS MIDI input (a
DIN-to-TRS adapter, check type A / B).

### Channels and routing

- MENU > MIDI > **MIDI IN:** CH1-4 (channels 1–4 → T1–T4; channels 5–16 ignored), SEL (any channel plays the selected
  track), CH5-8, CH9-12, CH13-16, TRACK (each track on its own channel: T1–T4 CHANNEL).
- AUTO SELECT: incoming notes select their track. SCREEN WAKE: MIDI wakes the screen.
- The panel's keys go out over MIDI on the track's channel.
- **Clock:** HOME > CLOCK > CLK USB or TRS follows external MIDI clock.
- **Program Change** loads a sound on the track of that channel.
- CC1 (mod wheel), CC64 (sustain), pitch bend, channel aftertouch, CC120 / 121 / 123 are understood.

### MIDI CC map **Phreak**

Phreak receives **and sends** a fixed CC map: turn a knob on the FM-1 and its CC goes out, so a controller's MIDI
learn picks it up with one turn. The full list is in [MIDI_CC.md](../MIDI_CC.md). The most important:

| What | CC (on the track's channel) |
|---|---|
| EDIT 1–16 of the engine | 16–31 |
| Cutoff / resonance | 74 / 71 |
| Mute | 13 (≥ 64 muted; sent on every mute change) |
| Level / pan | 7 / 10 |
| Attack / decay / sustain / release | 73 / 75 / 70 / 72 |
| LFO 1–3 rate / depth | 76 / 77, 78 / 79, 102 / 103 |
| Sends DIST / CHORUS / DELAY / REVERB | 12 / 93 / 94 / 91 |
| CHORD GEN | 106–118 (115 ROLL) |
| Delay, reverb, chorus (global) | 80–90, 3, 9, 14, 15, 92, 95 |

### MIDI LEARN

**GLO held + D4** switches learn on. Turn a knob (its parameter is picked), send a CC from the controller: assigned.
Next knob … OCT− clears the picked parameter's CC; OCT+ (or GLO + D4) finishes. Learned CCs take priority over the
map. MENU > MIDI > LEARN CLEAR deletes all.

---

## 19. The menu

**HOME held** opens the menu; **ALGORITHM** changes the tab, **PRESETS** the row, **OCT− / OCT+** the value; HOME
closes.

| Tab | Rows |
|---|---|
| DISPLAY | COLOR (palette), STYLE (FLAT, LINE), LARGE, ANIM (ON, OFF, IDLE), LEDS, SCREEN OFF, SCOPE (OUT, MIX), HOME (SOUND, TRACKS, LEVELS) |
| CONTROL | HOLD (layer time), KNOB ACCEL, FX LATCH, BPM LOCK, SCALE LEDS, STEP PREVIEW, CHORD ENTRY (HOLD, ADD), SELECT (BPM, PAGE, MODW, VEL) |
| AUDIO | SPEAKER EQ (FLAT, LOWCUT, BASS+), USB LEVEL (MASTER, FIXED), CLICK, CLICK LEVEL, COUNT-IN, TUNE |
| MIDI | MIDI IN, T1–T4 CHANNEL, AUTO SELECT, SCREEN WAKE, LEARN CLEAR |
| SYSTEM | USB SERIAL, RESTORE LAST, HELP, 2ND CORE (ON by default; OFF: one core), CLEAR ALL, CALIBRATION, INFO, ABOUT |

Each track has its own colour (D1..D8 from red round to cyan, S1..S3 blue, violet, pink): the selected track's colour marks the track badge, the knob just turned, the cursor and the moving dots; the strip's tiles and HOME's sounding tiles show their own. On MONO (black and white) the palette's accent stays. The ENV pages (synth and drum) show a dot running along the envelope while the note sounds.

**INFO** shows the firmware version (v0.9.<build number>: the number rises with every change), the USB link, the
CPU load and AUDIO: how long the last audio block took to render and the longest so far (in µs, of 2902 per block). The browser emulator shows "EMU" there: its clock is simulated, it cannot measure the chip's render time.

**ABOUT** shows the version, a QR code to the Phreak repository and, scrolled with PRESETS, all credits.

---

## 20. Tips for dub techno

- **Classic chord stab:** STAB > DUB CHRD, CHRD MIN7 or MIN9, a short ENV (DEC low, SUS 0), DLY send high, DLY TIME
  1/8D, FDBK 70–90, DLY 2 PING, LOCUT 40, SAT 30, REVERB HALL with PRE 30.
- **Movement:** LFO 2 slow (SYNC 4BAR) on CUTOFF, LFO 3 S&H on F.ENV small.
- **Throws:** FX held + E5 (ECHO THROW) at the end of a bar; or LFO held + turn the delay send up, let go.
- **Pumping:** KICK with DUCK 50, D.REL 50, pads and chords on the other tracks.
- **Endless washes:** REVERB 2 FREEZE ON on a chord, then play over it.
- **Self-oscillating delay:** FDBK 110–120 with SAT 40–60 and WOW a little; take it back before it gets too loud.

---

## 21. Troubleshooting

| Problem | What to do |
|---|---|
| Kicks hardly audible | FREQ too low for your headphones / speaker: raise FREQ (start G1); MENU > AUDIO > SPEAKER EQ |
| Kick tail cut | Too many voices in use (12 shared): fewer chord notes on other tracks |
| Knobs do nothing on a page | Action page: the knobs pick, OCT+ does it |
| Keys play nothing | A layer is open (locked by a double tap): tap its button |
| No sound from MIDI | MENU > MIDI > MIDI IN: channel routing |
| The controller does not learn a knob | Turn the knob on the FM-1 while the controller is in learn mode (Phreak sends the CC) |
| Recording does not start | REC on SEQ > STEP arms step recording; on other pages it records live |
| The screen stays black after an install | Wait a minute, then switch the FM-1 off and on again |
| FM-1 still does not start after an install | Install again if the installer still finds it (an interrupted update goes on); otherwise recovery with the FM-1 Transporter or FM1 Buddy's Unbrick |

---

## 22. Credits and licence

Phreak © 2026 Phreak-o-Mat, based on Felucca © 2026 Leo Kuroshita, Hügelton Instruments. Free software under
GPL-3.0-only; Phreak's engines (STAB, CMPLX, METAL, KICK, RACK, the voice filter) are MIT, ACID, PH-20 and PH-3 are GPL-3.0-or-later. Full credits in
[CREDITS.md](../CREDITS.md) and [LICENSING.md](../LICENSING.md), on the device in MENU > SYSTEM > ABOUT.

Phreak is an independent project, not made, endorsed or supported by Hügelton Instruments or M-VAVE. M-VAVE and FM-1
are trademarks of their respective owners.
