# Phreak

[![License: GPL-3.0-only](https://img.shields.io/badge/license-GPL--3.0--only-blue.svg)](LICENSE)

Phreak is custom synthesizer firmware for the **M-VAVE FM-1**, built for dub techno and aggressive techno: stabs,
dub chords and kicks. It is a fork of [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita
(Hügelton Instruments) and keeps everything Felucca does, adding:

- **Engines:** STAB (stabs and dub chords), CMPLX (a raw complex oscillator), KICK (a resonator kick with its own
  dynamics stage and sidechain DUCK)
- **CHORD GEN:** a chord sequencer on every track (density, déjà vu, lock, voice leading, detune per chord tone)
- **Voice filter with its own envelope, three LFOs, chords of up to six notes**
- **Dub delay** (ping-pong, low cut, saturation, wow, runaway feedback, echo throw) and a **bigger reverb**
  (level, pre-delay, modulation, freeze)
- **MIDI CC in and out:** a fixed map for nearly every parameter; the knobs send their CC, so a controller learns
  them in one turn ([MIDI_CC.md](MIDI_CC.md))

Phreak is an independent project. It is not made, endorsed or supported by Hügelton Instruments, the Felucca
project or M-VAVE. Please report Phreak problems here, not to Felucca.

## Documentation

- [Quick start](docs/quickstart_en.md) (English)
- [Manual](docs/manual_en.md) (English) · [Handbuch](docs/manual_de.md) (Deutsch)
- [Cheat sheet](docs/cheatsheet_en.md) ([printable PDF](docs/cheatsheet_en.pdf))
- [MIDI CC map](MIDI_CC.md)
- [Building from source](BUILDING.md)

## Install

Build the firmware package (see [BUILDING.md](BUILDING.md)) and install it with the web installer in Chrome or
Edge. Back up your projects and presets first. Felucca's installer offers a way back to the official V15 or V16
firmware.

## Credits and licence

Phreak is free software under [GPL-3.0-only](LICENSE), like Felucca. Phreak's own engines and tests are under the
MIT licence; Felucca's engines and hardware layer keep their own licences. See [CREDITS.md](CREDITS.md) and
[LICENSING.md](LICENSING.md).

- Phreak: Copyright (C) 2026 Phreak-o-Mat
- Felucca: Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments

"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments. M-VAVE and FM-1 are trademarks of their
respective owners. They are named here only to say what Phreak is based on and what it runs on.
