# Phreak – Quick start

Firmware for the M-VAVE FM-1 · English

Ten minutes from power-on to a dub techno loop. The full reference is in the [manual](manual_en.md); keep the
[cheat sheet](cheatsheet_en.pdf) next to the FM-1.

---

## 1. Install

Back up your FM-1 first. Build the package and install it (details in the manual, section 2):

```
cd ~/Phreak && git pull && ./build.sh
python3 tools/fm1_install.py build/felucca.fwsc
```

At power-on the Phreak logo flies in; any button skips it.

## 2. Find your way around

| Control | Does |
|---|---|
| **ALGORITHM** | Selects the track T1–T4 |
| **PRESETS** | Changes the track's sound (on HOME) |
| **KNOB 1–4** | The four columns of the page shown |
| **SELECT** | Tempo |
| **Page buttons** | Tap: the button's page, tap again: the next one. Hold: a quick layer with shortcuts |
| **OCT− / OCT+** | Octave; on action pages back / do it |
| **SAVE held** | Undo the last load |
| **HOME held** | Menu |

## 3. A kick on T1

1. ALGORITHM to **T1**.
2. Hold **EDIT**, turn **KNOB 1** to **KICK** and **KNOB 2** to **TECHNO**, let go.
3. Tap **SEQ** (until the STEP page): the drum grid. Tap the white keys **1, 5, 9, 13** (F3, C4, G4, D5): four on the floor.
4. Press **PLAY**.
5. Too quiet on headphones? HOME, **KNOB 1 (FREQ)** up a few notes.

## 4. Dub chords on T2

1. ALGORITHM to **T2**. Hold **EDIT**, KNOB 1 to **STAB**, KNOB 2 to **DUB CHRD**, let go.
2. Tap **SCL**: KNOB 2 **MIN**. Tap **SCL** again (CHORD): KNOB 1 **MIN9**. Now one key plays a minor-9 chord.
3. Tap **SCL** again (CHORD 2): **DTUNE** to about 30 for wide, beating chords.
4. Let the chords play themselves: tap **SEQ** until **CHORD GEN**: KNOB 1 **ON**, KNOB 2 RATE **1/4**, KNOB 3
   DENS about **40 %**. **OCT+** rolls a new chord loop and locks it.
5. Tap **SEQ** again twice (CHORD GEN 3): **VLEAD ON** for smooth changes.

## 5. Space: delay and reverb

1. On T2 tap **FX**: KNOB 3 DLY send up (~80), KNOB 4 REV send (~50).
2. Tap **GLO** (DLY): TIME **1/8D**, FDBK **80**.
3. Tap **GLO** (DLY 2): MODE **PING**, LOCUT **40**, SAT **30**, WOW a little.
4. Tap **GLO** (REVERB): TYPE **HALL**, SIZE **100**. Tap **GLO** (REVERB 2): PRE **30**.

## 6. Pump

Go to T1 (KICK), tap **EDIT** until the **DUCK** page (EDIT 4): DUCK **50**, D.REL **50**. Each kick pulls the chords and the effect
tails down.

## 7. Perform

- **FX held + E5:** echo throw (every delay send full while held).
- **FX held + B3:** reverse; **F3–A3:** repeat 1/8, 1/16, 1/32.
- **LFO held + any knob:** change it for a moment; let go, it snaps back (OCT+ keeps it).
- **GLO held + black keys 1–4:** mute T1–T4; **F3–B3:** solo while held.
- **REVERB 2 > FREEZE ON:** hold the tail forever, play over it.

## 8. Record your own notes

- **Step by step:** tap SEQ (STEP), with the transport stopped tap **REC**, play notes one step at a time.
- **Live:** tap **REC** on HOME: playback starts, play along; knob moves are recorded too.
- **Parameter lock:** on SEQ > STEP hold a step and turn a knob.

## 9. Save

- **Project:** tap SAVE until **PROJECT**, KNOB 1 the slot (A–H), turn **KNOB 4 (SAVE)** right, **OCT+**.
- **Sound:** SAVE (USER), KNOB 1 the slot, KNOB 4 right, OCT+ (quick: SAVE, OCT+, OCT+).
- The session also saves itself and comes back at power-on.

## 10. A MIDI controller

Phreak sends a CC for every knob you turn, so a controller learns it in one turn: put the controller in learn mode,
turn the FM-1's knob. The most useful CCs on each track's channel (T1–T4 = channels 1–4):

| CC | What |
|---|---|
| 74 / 71 | Cutoff / resonance |
| 13 | Mute |
| 16–30 | KICK: FREQ … D.REL (EDIT 1–15) |
| 7 / 10 | Level / pan |

Full list: [MIDI_CC.md](../MIDI_CC.md).
