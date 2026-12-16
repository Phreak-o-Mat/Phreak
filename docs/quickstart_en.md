# Phreak – Quick start

Firmware for the M-VAVE FM-1 · English

Ten minutes from power-on to a dub techno loop. The full reference is in the [manual](manual_en.md); keep the
[cheat sheet](cheatsheet_en.pdf) next to the FM-1.

---

## 1. Install

Back up your FM-1 first. Build the package and install it (details in the [manual](manual_en.md), section 2):

```
cd ~/Phreak && git pull && ./build.sh
python3 tools/fm1_install.py build/phreak_*.fwsc
```

If the screen stays black once the installer is done, switch the FM-1 off and on again. At power-on the Phreak logo flies in; any button skips it.

## 2. Find your way around

| Control | Does |
|---|---|
| **ALGORITHM** | Selects the track: drums **D1–D8**, synths **S1–S3** |
| **PRESETS** | Changes the track's sound (on HOME). With **OCT−** held: the whole drum kit |
| **KNOB 1–4** | The four columns of the page shown. With **OCT−** held: turbo |
| **SELECT** | Tempo |
| **Page buttons** | Tap: the button's page, tap again: the next one. Hold: a quick layer with shortcuts |
| **OCT− / OCT+** | Octave; on action pages back / do it |
| **SAVE held** | Undo the last load |
| **HOME held** | Menu |

## 3. Drums on D1–D8

A new FM-1 session starts with RACK KIT on the drums and STAB, CMPLX and ANALOG on S1–S3 (MENU > SYSTEM > CLEAR ALL brings
you back there).

1. ALGORITHM to **D1** (the kick). Want another kit? Hold **OCT−** and turn **PRESETS**.
2. Tap **SEQ** (until the STEP page): the drum grid. Tap the white keys **F3, C4, G4, D5**: four on the floor.
3. Press **PLAY**.
4. Black key 4 selects **D4** (the closed hat): tap **A3, E4, B4, F5** for the offbeat.
5. Tap **SEQ** again (**LENGTH**): KNOB 1 (LEN) to **12** and the hat runs against the kick.
6. Another sound for one drum: HOME, turn **PRESETS**. Kick too quiet on headphones? On D1 tap **EDIT** (SOUND), **KNOB 2
   (FREQ)** up a few notes.

The kits are dry on purpose: add DLY and REV per drum on EDIT > MIX.

## 4. Dub chords on S1

1. ALGORITHM to **S1**. HOME, turn **PRESETS** to **DUB CHRD** (engine STAB).
2. Tap **SCL**: KNOB 2 **MIN**. Tap **SCL** again (CHORD): KNOB 1 **MIN9**. Now one key plays a minor-9 chord.
3. Tap **SCL** again (CHORD 2): **DTUNE** to about 30 for wide, beating chords.
4. Let the chords play themselves: tap **SEQ** until **CHORD GEN**: KNOB 1 **ON**, KNOB 2 RATE **1/4**, KNOB 3
   DENS about **40 %**. **OCT+** rolls a new chord loop and locks it.
5. Tap **SEQ** again twice (CHORD GEN 3): **VLEAD ON** for smooth changes.

## 5. Space: delay and reverb

1. On S1 tap **FX**: KNOB 3 DLY send up (~80), KNOB 4 REV send (~50).
2. Tap **GLO** (DLY): TIME **1/8D**, FDBK **80**.
3. Tap **GLO** (DLY 2): MODE **PING**, LOCUT **40**, SAT **30**, WOW a little.
4. Tap **GLO** (REVERB): TYPE **HALL**, SIZE **100**. Tap **GLO** (REVERB 2): PRE **30**.

## 6. Pump

Go to D1 (KICK), tap **EDIT** until **MORE 3**: KNOB 3 DUCK **50**, KNOB 4 D.REL **50**. Each kick pulls the chords and the effect
tails down.

## 7. Perform

- **FX held + E5:** echo throw (every delay send full while held).
- **FX held + B3:** reverse; **F3–A3:** repeat 1/8, 1/16, 1/32.
- **LFO held + any knob:** change it for a moment; let go, it snaps back (OCT+ keeps it).
- **GLO held + black keys 1–11:** mute D1–D8, S1–S3; **F3–B3:** solo all drums, S1, S2, S3 while held.
- **OCT− held + KNOB 1–4:** turbo, a knob's whole range in 16 clicks.
- **REVERB 2 > FREEZE ON:** hold the tail forever, play over it.

## 8. Record your own notes

- **Step by step (S1–S3):** tap SEQ (STEP), with the transport stopped tap **REC**, play notes one step at a time.
- **Live:** tap **REC** on HOME: playback starts, play along; knob moves are recorded too.
- **Parameter lock:** show the page you want to lock, then on SEQ > STEP hold a step and turn a knob.

## 9. Save

- **Project:** tap SAVE until **PROJECT**, KNOB 1 the slot (A–H), turn **KNOB 4 (SAVE)** right, **OCT+**.
- **Sound:** SAVE (USER), KNOB 1 the slot, KNOB 4 right, OCT+ (quick: SAVE, OCT+, OCT+). On a drum track it saves the whole kit.
- The session also saves itself and comes back at power-on.

## 10. A MIDI controller

Phreak sends a CC for every knob you turn, so a controller learns it in one turn: put the controller in learn mode,
turn the FM-1's knob. The most useful CCs on each track's channel (drums = 1, S1–S3 = 2–4):

| CC | What |
|---|---|
| 74 / 71 | Cutoff / resonance |
| 13 | Mute |
| 16–19 | The selected drum track's SOUND page; on S1–S3 the engine's EDIT 1 |
| 7 / 10 | Level / pan |

Full list: [MIDI_CC.md](../MIDI_CC.md).
