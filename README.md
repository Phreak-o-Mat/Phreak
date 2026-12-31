# Phreak

[![License: GPL-3.0-only](https://img.shields.io/badge/license-GPL--3.0--only-blue.svg)](LICENSE)

Phreak turns the **M-VAVE FM-1** into a dub techno and techno machine: an eight-track drum rack plus three synth tracks,
with stabs, dub chords, kicks and a delay to drown them in.

![Phreak's screens: HOME, SEQ > LENGTH, the sound browser, MIXER, METAL's filter, CHORD GEN](docs/screens.png)

It is a fork of [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (Hügelton Instruments), with much of its
own on top. Phreak is in **beta** (v0.9.x): back up your projects before an update.

## What it does

- **Eleven tracks:** eight drum tracks (D1–D8) and three synth tracks (S1–S3), 12 voices
- **DRUM RACK:** 23 machines (kicks, morphing and FM kicks, metallic and industrial snares, 808, snares, hats, cymbal, metal, plucked string, noise, folded sine …), 112 sounds,
  five dry kits and your own. Every drum track has its own filter, envelope, level, pan, delay and reverb send
- **Polymeter and locks:** every drum track has its own length, clock division, shift and chance, and its own parameter
  locks on every page
- **Synth engines:** STAB (stabs and dub chords), CMPLX (a raw complex oscillator), METAL (bells, gongs, rails), ACID (a bass
  line synth with accent, slide and a line generator), PH-20 (two oscillators, high-pass and low-pass in a row), PH-3 (three oscillators, poly or stacked), plus
  ANALOG, LOFI and NOISE; STAB, CMPLX and METAL share a multimode filter with its own envelope
- **KICK:** a resonator kick with pitch envelope, saturation, compressor and sidechain DUCK, in the rack or on a synth track
- **CHORD GEN:** a chord sequencer on every synth track (density, déjà vu, lock, voice leading), chords of up to six notes
- **Dub effects:** delay with ping-pong, low cut, saturation, wow and runaway feedback, echo throw; reverb with pre-delay,
  modulation and freeze
- **Three LFOs** and a modulation matrix on every synth track
- **Hands on:** OCT− held + KNOB 1–4 turns a value at turbo speed, quick layers behind the page buttons
- **MIDI CC in and out** for nearly every parameter: turn a knob and your controller learns it ([MIDI_CC.md](MIDI_CC.md))

Phreak is an independent project. It is not made, endorsed or supported by Hügelton Instruments, the Felucca
project or M-VAVE. Please report Phreak problems here, not to Felucca.

## Documentation

- [Quick start](docs/quickstart_en.md) (English)
- [Manual](docs/manual_en.md) (English) · [Handbuch](docs/manual_de.md) (Deutsch)
- [Cheat sheet](docs/cheatsheet_en.md) ([printable PDF](docs/cheatsheet_en.pdf))
- [MIDI CC map](MIDI_CC.md)
- [Building from source](BUILDING.md)

## Install

You need an FM-1, a USB-C **data** cable and a Phreak package (`phreak_<version>.fwsc`): build it yourself
([BUILDING.md](BUILDING.md)) or take it from the [releases](https://github.com/Phreak-o-Mat/Phreak/releases), once the first one is out.

1. Back up your projects and sounds. Installing firmware is at your own risk.
2. Install the package, for example with `python3 tools/fm1_install.py phreak_<version>.fwsc`
   (needs `pip3 install mido python-rtmidi`).
3. If the screen stays black once the installer is done, switch the FM-1 off and on again.
4. To go back, install the official V15 or V16 file the same way.

Phreak's package identity is `FM-1_9999`. Projects are stored in Phreak's own format; Felucca does not read them.

**Flash chips:** newer FM-1 units have a different flash chip. Phreak saves on both the old (`856014`) and the new one
(`B36014`); it is developed on a unit with the new one and has not been tried on an older unit yet. MENU > SYSTEM > ABOUT
shows which one you have.

## Credits and licence

Phreak is free software under [GPL-3.0-only](LICENSE), like Felucca. Phreak's own engines and tests are under the
MIT licence; Felucca's engines and hardware layer keep their own licences. See [CREDITS.md](CREDITS.md) and
[LICENSING.md](LICENSING.md).

- Phreak: Copyright (C) 2026 Phreak-o-Mat
- Felucca: Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments

"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments. M-VAVE and FM-1 are trademarks of their
respective owners. They are named here only to say what Phreak is based on and what it runs on.
