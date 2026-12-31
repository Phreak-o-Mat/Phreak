# Phreak – Handbuch

Firmware für den M-VAVE FM-1 · Deutsch · Stand Dezember 2026

Phreak ist eine eigene Firmware für den M-VAVE FM-1, gebaut für Dub Techno und harten Techno: Stabs, Dub-Chords und
Kicks. Sie ist ein Fork von [Felucca](https://github.com/hugelton/Felucca) von Leo Kuroshita (Hügelton Instruments)
und behält alles, was Felucca kann. Dieses Handbuch beschreibt alle Funktionen, die von Felucca und die neuen von
Phreak. Abschnitte mit **Phreak** sind neu in Phreak.

Wenig Zeit? Der englische [Quick Start](quickstart_en.md) und der [Spickzettel](cheatsheet_en.pdf) neben dem Gerät
reichen für den Anfang.

Die Bezeichnungen auf dem Gerät (Tasten, Seiten, Parameter) sind englisch und stehen hier genau so, wie sie auf dem
Display erscheinen.

---

## Inhalt

1. [Was Phreak neu mitbringt](#1-was-phreak-neu-mitbringt)
2. [Installieren und Aktualisieren](#2-installieren-und-aktualisieren)
3. [Das Bedienfeld](#3-das-bedienfeld)
4. [Grundprinzip: Spuren, Seiten, Layer](#4-grundprinzip-spuren-seiten-layer)
5. [HOME, MIXER und CLOCK](#5-home-mixer-und-clock)
6. [Sounds: PRESETS, EDIT-Layer, Favoriten](#6-sounds-presets-edit-layer-favoriten)
7. [Die Engines](#7-die-engines)
8. [Hüllkurve (ENV)](#8-hüllkurve-env)
9. [LFOs und Modulationsmatrix (LFO)](#9-lfos-und-modulationsmatrix-lfo)
10. [Stimme, Filterseite, Aftertouch (EDIT)](#10-stimme-filterseite-aftertouch-edit)
11. [Skala und Akkorde (SCL)](#11-skala-und-akkorde-scl)
12. [Arpeggiator (ARP)](#12-arpeggiator-arp)
13. [Sequencer (SEQ)](#13-sequencer-seq)
14. [CHORD GEN](#14-chord-gen)
15. [Effekte (FX und GLO)](#15-effekte-fx-und-glo)
16. [Die Schnell-Layer](#16-die-schnell-layer)
17. [Speichern: Sounds, Projekte, Undo (SAVE)](#17-speichern-sounds-projekte-undo-save)
18. [MIDI](#18-midi)
19. [Das Menü](#19-das-menü)
20. [Tipps für Dub Techno](#20-tipps-für-dub-techno)
21. [Fehlersuche](#21-fehlersuche)
22. [Credits und Lizenz](#22-credits-und-lizenz)

---

## 1. Was Phreak neu mitbringt

| Funktion | Wo | Kurz |
|---|---|---|
| **Elf Spuren** | ALGORITHM | Acht Drum-Spuren (D1–D8) und drei Synth-Spuren (S1–S3) |
| **RACK**, das Drum-Rack | D1–D8 | 23 Machines, 112 Sounds, fünf trockene Kits und eigene; Filter, Hüllkurve und Mix je Drum-Spur |
| **LENGTH** und **Locks** je Drum-Spur | SEQ | Eigene Länge, Teilung, Verschiebung und Wahrscheinlichkeit; Parameter-Locks auf jeder Seite |
| **STAB**-Engine | EDIT | Phasenmodulation, Wavefolder, Ringmodulation, Drive und resonantes Filter mit eigener Hüllkurve: Stabs und Dub-Chords |
| **CMPLX**-Engine | EDIT | Roher Komplex-Oszillator (drei Oszillatoren, Fold, Ring) mit optionalem Filter |
| **METAL**-Engine | EDIT | Glocken, Gongs, Schienen: FM mit krummem Verhältnis und Ringmodulation, lange Ausklänge |
| **ACID**-Engine und **LINE** | EDIT, SEQ TOOLS | Einstimmiger Acid-Bass mit Akzent und Slide; E4 würfelt Basslinien in der Tonart der Spur |
| **PH-20**-Engine | EDIT | Monosynth nach dem klassischen Zwei-Filter-Aufbau: zwei Oszillatoren, Hochpass und Tiefpass hintereinander mit singender Resonanz |
| **PH-3**-Engine | EDIT | Drei Oszillatoren: drei Töne, oder gestapelt auf einem (Unisono, Oktave, Quinte, Ring, Swarm) |
| **KICK**-Engine | EDIT | Resonator-Kick mit Pitch-Hüllkurve, Sättigung, Dynamikstufe und Sidechain (DUCK) |
| **Voice-Filter** | EDIT 3 / EDIT 4 bei STAB, CMPLX und METAL | LP24, LP12, LP6, BP, HP mit eigener AD-R-Hüllkurve |
| **Drei LFOs** | LFO | LFO 2 und LFO 3 neben LFO 1, jeweils mit Sync, Trigger, One-Shot, Fade und Stufen; LFO 2 und 3 auch als Hüllkurven (MODE ENV) |
| **Akkorde mit sechs Tönen** | SCL > CHORD | Chord Keys mit bis zu sechs Tönen (Nonen, Undezimen, 6/9, maj7#11) |
| **CHORD 2: DTUNE** | SCL > CHORD 2 | Verstimmt die Akkordtöne gegeneinander |
| **Turbo** | OCT− halten + KNOB 1–4 | Der ganze Regelweg in 16 Rasten |
| **CHORD GEN** | SEQ > CHORD GEN 1–3 | Akkord-Sequencer auf jeder Synth-Spur: Dichte, Déjà-vu, Lock, Voice Leading |
| **Dub Delay** | GLO > DLY 2 | Ping-Pong, Lowcut und Sättigung im Feedback, Band-Leiern, Feedback bis zur Eigenschwingung |
| **Größerer Hall** | GLO > REVERB / REVERB 2 | LEVEL bis 2×, Pre-Delay, MOD, FREEZE |
| **DUCK** | KICK > EDIT 4, auf einer D-Spur MORE 3 | Die Kick drückt alle anderen Spuren und die Effekt-Returns |
| **Stimmenpriorität** | – | Eine losgelassene Drum-Stimme wird nicht mehr zuerst gestohlen (der Kick-Ausklang bleibt) |
| **MIDI CC rein und raus** | – | Feste CC-Belegung für fast alles; Regler und Mutes senden ihre CC ([MIDI_CC.md](../MIDI_CC.md)) |
| **Startanimation** | – | Jede Taste überspringt sie; MENU > DISPLAY > ANIM OFF zeigt nur das Standbild |

---

## 2. Installieren und Aktualisieren

**Vorher sichern.** Firmware installierst du auf eigenes Risiko. Teste den FM-1 vor der ersten Installation mit der
Original-Firmware und sichere deine Projekte und Sounds (die Web-App von Felucca kann ein komplettes Backup).

### Was du brauchst

- Den FM-1, ein USB-C-**Daten**kabel, einen Rechner
- Das Phreak-Paket `build/phreak_<Version>.fwsc` (z. B. `phreak_0.9.169.fwsc`; `felucca.fwsc` daneben ist dieselbe Datei), aus dem Quellcode gebaut wie in
  [BUILDING.md](../BUILDING.md) beschrieben:

```
cd ~/Phreak && git pull && ./build.sh
```

### Installieren

Entweder über die Kommandozeile (braucht `pip3 install mido python-rtmidi`):

```
python3 tools/fm1_install.py build/phreak_*.fwsc
python3 tools/fm1_install.py --info          # welche Firmware auf dem angeschlossenen FM-1 läuft
```

oder mit einer lokalen Kopie des Web-Installers, geöffnet in Chrome oder Edge:

```
python3 web/make_site.py build/phreak_*.fwsc dev /tmp/phreak-site
cd /tmp/phreak-site && python3 -m http.server 8000
# http://localhost:8000/webapp/installer/ öffnen
```

Der Installer bietet auch den Weg zurück zur Original-Firmware (V15 oder V16; die Originaldatei wählst du selbst
aus).

### Neuere FM-1-Geräte

Manche neuere FM-1 haben einen anderen Flash-Chip (UC25HQ80). Phreak übernimmt die Unterstützung dafür von Felucca
(ab 1.8.2).

### Wenn der FM-1 nicht mehr startet

Zur Rettung brauchst du den FM-1 Transporter (ein Seeed XIAO RP2040 an den USB-Leitungen des FM-1), der den Flash
direkt liest und schreibt.

### Einschalten

**Phreak** zeigt beim Einschalten eine kurze Animation (1,9 s): Das Logo fliegt herein, ein Lichtring, ein
Glanzstreifen, dann die Version. Jede Taste überspringt sie. Mit MENU > DISPLAY > ANIM auf OFF oder nach einem
Absturz erscheint nur das Standbild. Die letzte Sitzung (Musik, Sounds, Einstellungen) kommt automatisch zurück,
außer MENU > SYSTEM > RESTORE LAST steht auf OFF.
Beim allerersten Start (noch keine gesicherte Sitzung, also direkt nach der Installation) ist ein **Startsong** geladen:
PLAY drücken. Er ist ein ganz normaler Song, du kannst ihn ändern, löschen (CLEAR ALL) oder speichern. **Phreak 2**

---

## 3. Das Bedienfeld

![Die Bedienelemente des FM-1](controls.jpg)

### Regler

| Regler | Funktion |
|---|---|
| **MASTER** | Lautstärke |
| **SELECT** | Tempo (BPM). Mit MENU > CONTROL > BPM LOCK ON nur bei gehaltenem GLO. MENU > CONTROL > SELECT macht daraus wahlweise PAGE (blättert die Seiten), MODW (Modwheel) oder VEL (Anschlagstärke der Tasten) |
| **ALGORITHM** | Wählt die Spur D1–D8, S1–S3, auf jeder Seite |
| **PRESETS** | Der Sound der Spur (auf HOME und SAVE > PRESETS); auf anderen Seiten bewegt er Cursor und Listen |
| **KNOB 1–4** | Die vier Spalten der angezeigten Seite |

### Seitentasten

**FX, SCL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ.** Ein Tippen öffnet die Seite der Taste, nochmal Tippen die
nächste Seite derselben Taste. Gehalten öffnen die meisten einen Schnell-Layer (Abschnitt 16).

### Transport

| Taste | Funktion |
|---|---|
| **PLAY** | Start / Stopp aller vier Spuren (leuchtet grün beim Abspielen). GLO halten + PLAY: von vorne starten, ohne zu stoppen |
| **REC** | Schaltet die gewählte Spur auf Aufnahme, auf jeder Seite; im Stopp startet es auch die Wiedergabe (nicht auf SEQ > STEP: dort schaltet es die Step-Aufnahme scharf) |

### Oktave

| Taste | Funktion |
|---|---|
| **OCT−** / **OCT+** | Oktave runter / hoch. Auf Aktionsseiten, in Dialogen und im Menü: OCT− zurück / abbrechen, OCT+ ausführen |
| **OCT− + OCT+** | Oktave zurücksetzen |
| **OCT− halten + KNOB 1–4** | **Turbo** (Phreak 2): der ganze Regelweg in 16 Rasten, also etwa 8 Schritte pro Raste; lange Listen (FREQ der KICK) springen um 3, kurze Listen gehen Eintrag für Eintrag. Geht auf jeder Seite, auch mit gehaltenem Step (Lock). Die Oktave bleibt dabei, wie sie war |

### Tasten

Die 27 Tasten spielen die gewählte Spur von F3 bis G5. Nur F3–C5 messen den Druck (Aftertouch). Auf SEQ > STEP geben
sie Noten ein; auf einer Drum-Spur sind sie ein Step-Raster.

---

## 4. Grundprinzip: Spuren, Seiten, Layer

### Elf Spuren

Phreak hat acht Drum-Spuren, **D1–D8** (das Drum-Rack), und drei Synth-Spuren, **S1–S3**. Jede Synth-Spur hat ihre eigene
Engine, ihren Sound, ihre Sequenz (bis 64 Steps), Effekt-Sends, LFOs, Arpeggiator und CHORD GEN; jede Drum-Spur hat ihre
eigene Machine, Filter, Hüllkurve, Mix und Länge. **ALGORITHM** wählt die Spur, die du siehst und spielst. Intern sind die
acht Drum-Spuren ein Teil: Wo im Menü, bei MIDI, in den Layern GLO und FX oder in diesem Handbuch **T1–T4** steht, ist T1
das ganze Schlagzeug, T2–T4 sind S1–S3. Alle Spuren
teilen sich **12 Stimmen**; bei dicken Akkorden auf mehreren Spuren werden die ältesten Noten übernommen.

### Seiten und Familien

Jede Seitentaste hat eine Familie von Seiten. Tippst du auf eine andere Taste, öffnet sich deren zuletzt gezeigte
Seite; tippst du dieselbe Taste nochmal, kommt die nächste. Der Seitentitel steht oben, die vier Spalten sind KNOB 1–4.

| Taste | Seiten (nochmal tippen: nächste) |
|---|---|
| **HOME** | HOME → MIXER → CLOCK |
| **FX** | FX (Sends) → SLICER → INSERT → INSERT 2 |
| **SCL** | SCL → CHORD → CHORD 2 |
| **ENV** | ENV → ENV DEST |
| **LFO** | LFO 1 → LFO 1 B → LFO 1 C → LFO 1 FIX → LFO 2 → … → LFO 3 C → MOD |
| **EDIT** | EDIT 1 → EDIT 2 (→ EDIT 3 → EDIT 4 bei STAB, CMPLX, KICK) → Engine-Seiten (FILTER, LANES, OPERATOR …) → VOICE → VOICE 2 → VOICE 3 |
| **GLO** | DLY → DLY 2 → REVERB → REVERB 2 → CHORUS |
| **SAVE** | USER → PRESETS → PHRASES → PROJECT → TOOLS |
| **ARP** | ARP → ARP 2 |
| **SEQ** | STEP → (D-Spur: LENGTH) → DETAIL → AUTOMATION → CHORD GEN → CHORD GEN 2 → CHORD GEN 3 |

Seiten, die zur Engine nicht passen, werden übersprungen (FILTER nur bei ANALOG, LANES nur bei Kits, OPERATOR nur bei
FM6, EDIT 3/4 nur bei Engines mit mehr als acht Parametern, CHORD GEN nicht bei Kits).

### Aktionsseiten

Auf SAVE > USER, PHRASES, PROJECT, TOOLS und SEQ > AUTOMATION **wählen** die Regler etwas aus (nach rechts drehen
wählt eine Aktion, nach links verwirft sie), **OCT+** führt aus, **OCT−** bricht ab bzw. geht zu HOME.

### Schnell-Layer (Taste halten)

Hältst du **FX, GLO, SCL, EDIT, SEQ** oder **REC**, werden die Tasten und KNOB 1–4 zu Kurzbefehlen; das Display zeigt
eine Übersicht (Abschnitt 16).

- **Tippen** (schnell loslassen, sonst nichts berührt): die Seite der Taste.
- **Halten**: die Übersicht; loslassen tut nichts.
- **Halten + Taste / Regler**: der Kurzbefehl.
- **Doppelt tippen**: Der Layer bleibt offen, ohne zu halten; einmal Tippen auf seine Taste schließt ihn.
- In SET-Layern macht **OCT−** rückgängig, was der Layer seit dem Öffnen geändert hat.

MENU > CONTROL > HOLD stellt ein, wie lange „halten“ dauert.

### Undo

**SAVE halten** macht das letzte Laden (Sound, Pattern, Projekt) oder Sequenz-Tool rückgängig; nochmal halten stellt
es wieder her.

### LFO halten: Änderungen auf Zeit

Halte **LFO** und drehe Regler auf HOME, den Sound-Seiten, den FX-Seiten oder dem MIXER: Die Werte ändern sich wie
gewohnt und springen beim Loslassen von LFO zurück. **OCT+**, solange LFO noch gehalten ist, behält die Änderungen.
Ideal für Filterfahrten und Throws.

### HELP

MENU > SYSTEM > HELP ON zeigt unten auf dem Display zu jeder Seite und jedem Layer einen kurzen Tastenhinweis.

---

## 5. HOME, MIXER und CLOCK

### HOME

Die Startseite: gewählte Spur, ihr Sound, Transport und eine Ansicht (MENU > DISPLAY > HOME: SOUND, TRACKS oder
LEVELS). **PRESETS** wechselt den Sound der Spur. **KNOB 1–4** sind die vier Hauptparameter der Engine (bei HOME
LEVELS die Lautstärken von T1–T4):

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

**Die elf Spuren.** **D1–D8** sind die acht Lanes des RACK, **S1–S3** die Spuren 2–4. (Nur ein altes Projekt ohne RACK
auf Spur 1 zeigt vier Spuren, T1–T4.) ALGORITHM geht durch alle elf (die Seite bleibt), das Kästchen oben links
zeigt D1…D8 / S1…S3. Auf einer D-Spur heißen die EDIT-Seiten SOUND (MCHN, TUNE, DECAY, TONE), MORE (die vier Regler
der Machine; KICK hat alle Regler der KICK-Engine: SOUND MCHN FREQ DEPTH P.DEC, MORE RESO PUNCH CHAR RIPPLE, MORE 2
CLICK DYN BASS GAIN, MORE 3 VEL TRACK DUCK D.REL), **ENV** zeigt auf einer D-Spur die Lautstärke-Hüllkurve dieses
Sounds (ATK 0–1 s, HOLD 0–2 s, DEC 10 ms–3 s; DEC ganz rechts = kein eigenes Abklingen), FILTER (TYPE wie bei STAB, CUTOFF, RESO, ENV: wie weit jeder Schlag den Filter öffnet) und MIX (LEVEL,
PAN, DLY, REV – je Spur; die Grafik zeigt alle acht im Panorama und ihre Sends). Schwarze Taste 1–8 spielt D1–D8 und
wählt sie, 9–11 springen (stumm) auf S1–S3; FX wirkt auf einer D-Spur **nur auf den gewählten Drum-Sound**: DST, CHO,
DLY und REV (DLY und REV sind dieselben wie auf MIX); die Seiten LANES und VOICE gibt es auf einer D-Spur nicht; auf D1–D8 blättert PRESETS durch die Sounds der Machines, OCT− halten + PRESETS durch die Kits (Kapitel 6),
S1–S3 können kein RACK, DRUM oder TDRUM laden (KICK bleibt); eine gespielte Taste wählt ihre Lane. **GLO halten + schwarze Taste 1–11** schaltet D1–D8 / S1–S3 stumm
und wieder an (rastet; die Taste leuchtet, solange die Spur spielt); GLO + C4 hebt alle Mutes auf. **HOME** zeigt die acht Drums als Pads (Kürzel, Dn, Punkt =
spielt, stumm = rot umrandet) und S1–S3 als Kacheln (Engine, Sound, CHD = CHORD GEN an). **MIXER** zeigt elf schmale
Kanäle (LEVEL als Fader, PAN als Punkt, M = stumm); auf einer D-Spur stellen KNOB 1–4 LEVEL, PAN, REV und MUTE dieser
Spur. Unten zeigt eine
**Mute-Leiste** die elf Spuren: stumm = rot umrandet, die gewählte gefüllt (beim Step-Editieren stehen dort die Steps).

**Die Bild-Ansichten (statt Oszilloskop).** HOME SOUND zeigt den Sound der Spur groß: Engine, Kategorie, Name, daneben
ein Pegelmeter und darunter drei Karten – AMP (die Hüllkurve), FILTER (die Filterkurve) und die vier FX-Sends (DST, CHO,
DLY, REV). Auch die Seiten ohne eigene Grafik zeigen jetzt, was gerade wichtig ist: EDIT 3 FILTER und ANALOGs FILTER die
Filterkurve (Typ, Cutoff, Resonanzspitze; dünn: wohin die Hüllkurve den Cutoff schiebt), eine RACK-Spur die acht Lanes
als Pads (Maschine, Lautstärke als Linie, gewählte Lane hell, stummgeschaltete gedimmt) mit dem Decay der gewählten Lane,
DLY / DLY 2 die Echos über zwei Takte (FDBK, bei PING / WIDE / RAND links und rechts), REVERB den Hall-Verlauf (PRE,
SIZE, DAMP, FREEZE), CHORUS die zwei Stimmen. MENU > LARGE zeigt auf HOME den Namen und die Hüllkurve.

**HOME halten** öffnet das MENÜ.

### MIXER (HOME auf HOME tippen)

KNOB 1 LEVEL, KNOB 2 PAN, KNOB 3 Hall-Send, KNOB 4 MUTE der gewählten Spur; ALGORITHM wählt die Spur.

### CLOCK (HOME nochmal tippen)

| Regler | Parameter | Bereich |
|---|---|---|
| 1 | BPM | 40–240 |
| 2 | SWING | 0–100 % |
| 3 | CLK | INT (intern), USB, TRS (externe MIDI-Clock) |

TUNE (Gesamtstimmung ±50 Cent) liegt in MENU > AUDIO.

---

## 6. Sounds: PRESETS, EDIT-Layer, Favoriten

### Sound wechseln

- Auf **HOME**: **PRESETS** drehen.
- **SAVE > PRESETS** (SAVE zweimal tippen): der Browser. KNOB 1 der Sound, KNOB 2 die Engine, KNOB 3 markiert einen
  Favoriten, KNOB 4 die Liste (ALL, FAV, BASS, LEAD, PAD, PLUCK, KEYS, DRUM, FX, OTHER).
- **EDIT halten** (der EDIT-Layer): Die weißen Tasten wählen eine Engine, in der Reihenfolge von PRESETS: F3 RACK,
  G3 STAB, A3 CMPLX, B3 METAL, C4 ACID, D4 PH-20, E4 PH-3, F4 ANALOG, G4 LOFI, A4 KICK, B4 TDRUM, C5 DRUM, D5 NOISE, dann E5 INIT, F5 CLEAN INIT. FM6 und PHASE
  gibt es in Phreak nicht mehr zur Auswahl (alte Projekte spielen sie noch).
  KNOB 1 ENG, KNOB 2 die Sound-Nummer, KNOB 3 FAV. Auf einer DRUM-/TDRUM-Spur schalten die schwarzen Tasten die Lanes des Kits
  stumm.

**Auf einer D-Spur (RACK) Phreak 2:**

- **PRESETS** lädt einen Sound nur in die gewählte Drum-Spur: eine Liste über alle Machines (erst die Sounds der eigenen
  Machine, dann die der nächsten). MIX (LEVEL, PAN, DLY, REV), LENGTH, Locks und Mutes bleiben; FILTER und ENV der Spur
  gehen auf „aus“, damit der Sound so klingt, wie er gebaut ist.
- **OCT− halten + PRESETS** lädt ein ganzes **Kit**, auf jeder Seite, auch von S1–S3 aus. Die Oktave bleibt dabei stehen.
- **SAVE > PRESETS**: KNOB 1 der Sound, KNOB 2 die Machine, KNOB 4 das Kit (solange du drehst oder OCT− hältst, zeigt die
  Liste die Kits).
- **Eigene Kits:** SAVE > USER auf einer D-Spur speichert alle acht Drum-Spuren mit ihren Reglern. Sie stehen hinter den
  Werk-Kits in der Kit-Liste und lassen sich nur auf D1–D8 laden. Kits, die mit v0.9.189 oder älter gespeichert wurden,
  enthalten die acht Spuren nicht.

Ein Soundwechsel behält die Steps der Spur. **SAVE halten** macht ihn rückgängig (auch ein Kit, mit allen acht Spuren).

### Werks-Sounds der Phreak-Engines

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

### Eigene Sounds

Siehe Abschnitt 17 (SAVE > USER: 48 Plätze).

---

## 7. Die Engines

Die Parameter jeder Engine liegen auf EDIT 1 und EDIT 2 (bei STAB, CMPLX und KICK auch EDIT 3 und EDIT 4). Bereiche
sind 0–127, wenn nicht anders angegeben; ± heißt bipolar (−64 … +63).

### ANALOG – virtuell-analog

| Seite | Parameter |
|---|---|
| EDIT 1 (OSC) | WAVE (SAW, SQR, TRI, SIN, PWM, SYNC, SUB), DTN (Verstimmung in Cent), MIX, NOIS |
| EDIT 2 (FLT) | CUT, RES, DRV (Drive), KTR (Keytracking) |
| FILTER | TYPE (LP, BP, HP), CUT, RES, KTR |

### FM6 – FM mit sechs Operatoren

| Seite | Parameter |
|---|---|
| EDIT 1 (OPS) | ALG (Algorithmus), FB (Feedback ±7), MLVL (Modulator-Pegel ±), MRAT (Modulator-Verhältnis ±16) |
| EDIT 2 (PATCH) | MEG (Modulator-Hüllkurve ±), VMOD (Anschlag ±7), DTUN, SLOT (der Patch) |
| OPERATOR / OP ENV / OPERATOR 2 | KNOB 1 der Operator, KNOB 2–4 seine Werte (Coarse, Fine, Level / Hüllkurvenstufen / Mode, Detune, Velocity) |

### PHASE – Phase Distortion

| Seite | Parameter |
|---|---|
| EDIT 1 (PHS) | WAVE, WAVE2 (SAW, SQR, PLS, DSIN, SPLS, RSAW, RTRI, RTRP), DCW, ENV |
| EDIT 2 (LINE) | DTN, LINE (MIX, RING), SUB, FOLD |

### LOFI – Chip-Sounds

| Seite | Parameter |
|---|---|
| EDIT 1 (CHIP) | CHIP (4BIT, 4B/2, 8BIT, 1BIT, STEP), WAVE (PLS, TRI, SAW, NOIS, WRAM), DUTY, CRSH |
| EDIT 2 (MOTN) | SWP (Sweep), VIB, ARP (OFF, OCT, MAJ, MIN), TONE |
| EDIT 3 (FILTER) **Phreak** | TYPE (OFF, LP24, LP12, LP6, BP, HP), CUTOFF, RESO, DRIVE: das Multimode-Filter von STAB |
| EDIT 4 (F.ENV) **Phreak** | ENV, ATK, DEC, REL: seine Hüllkurve; die LOFI-Presets haben TYPE OFF |

### NOISE – Rauschen und Texturen

| Seite | Parameter |
|---|---|
| EDIT 1 (SRC) | MODE (ANLG, DUST, LFSR, META), COLR, FREQ, RES |
| EDIT 2 (MOVE) | TRK, DENS, DRFT, CRSH |

### DRUM – Drumkit (8 Lanes)

| Seite | Parameter |
|---|---|
| EDIT 1 (KIT) | KIT, TUNE, TONE, DECY |
| EDIT 2 (HIT) | SNAP, ACC (Akzent), KICK (PUNCH, ROUND), DRV |
| LANES / LANES 2 | Pegel von KICK, SNARE, CLAP, HATCL / HATOP, TOM, RIM, BELL |

### TDRUM – Techno-Kit

| Seite | Parameter |
|---|---|
| EDIT 1 (KICK) | BD TUN (±), BD DEC, BD ATK, BD DRV |
| EDIT 2 (SD HAT) | SD SNP, CH DEC, OH DEC, HT TON |
| LANES / LANES 2 | Lane-Pegel |

### STAB – Stabs und Dub-Chords **Phreak**

Ein Sinus-Träger, phasenmoduliert von einem zweiten Sinus, mit schneller Index-Hüllkurve für den Biss am Anfang,
danach Fold, Ringmodulation und Drive, dann das Voice-Filter.

| Seite | Regler | Parameter | Funktion |
|---|---|---|---|
| EDIT 1 (PM) | 1 | RATIO | Modulator-Verhältnis 0,5 … 9,5 (die hohen, unharmonischen klingen metallisch) |
| | 2 | INDEX | Grund-Modulationstiefe |
| | 3 | IENV | Wie viel die Index-Hüllkurve beim Anschlag dazugibt (mit Velocity skaliert) |
| | 4 | IDEC | Wie schnell die Index-Hüllkurve abfällt (5–600 ms) |
| EDIT 2 (TONE) | 1 | FOLD | Wavefolder (0: sanfte Sättigung) |
| | 2 | RING | Überblendung zu Träger × Modulator |
| | 3 | DRIVE | tanh-Drive bis 8× |
| | 4 | NOISE | Weißes Rauschen in der Stimme (vor DRIVE, durch Hüllkurve und Filter): Luft und Grit |
| EDIT 3 (FILTER) | 1–4 | TYPE, CUTOFF, RESO, DRIVE | Das Voice-Filter (siehe unten) |
| EDIT 4 (F.ENV) | 1–4 | ENV, ATK, DEC, REL | Wie weit seine Hüllkurve den Cutoff bewegt, und ihre Zeiten |

Das Filter von STAB arbeitet auf dem ganzen Akkord auf einmal: Die Töne eines Stabs werden gemeinsam gefiltert, und das
DRIVE des Filters sättigt den Akkord als einen Klang (der dreckigere Stab).

**Damit es nicht schräg klingt:** Die Tonhöhe von STAB bleibt immer genau auf der Note. INDEX, IENV und IDEC ändern nur,
welche Obertöne am lautesten sind, und das Ohr hört den lautesten oft als „Ton“. Faustregeln:
- RATIO **1, 2, 3, 4** bleiben am Grundton. **0.5, 1.5, 2.5, 3.5, 9.5** setzen den Grundton eine Oktave tiefer (noch in
  der Tonart). **5, 7** und hohes INDEX bringen den 7., 11. und 13. Oberton nach vorne: Die liegen zwischen den Tasten
  (metallisch, „schräg“).
- INDEX + IENV zusammen bis etwa zur Mitte: Darüber springt der lauteste Oberton hin und her.
- Bei Moll-Akkorden (MIN, MIN7, MIN9, MIN11) beißt sich der 5. Oberton (große Terz) mit der kleinen Terz des Akkords: Dort
  INDEX niedriger, FOLD sparsam, oder das Filter etwas zu.

### CMPLX – Komplex-Oszillator **Phreak**

Drei Oszillatoren pro Stimme, absichtlich roh (ohne Bandbegrenzung): MAIN (der Ton), RATIO (Ton × 1/4 … 8, auch
Brüche) und OCT (Ton × 1/2, 1, 2, 4).

| Seite | Regler | Parameter | Funktion |
|---|---|---|---|
| EDIT 1 (OSC) | 1 | RATIO | Verhältnis des RATIO-Oszillators |
| | 2 | OCT | Oktave des OCT-Oszillators |
| | 3 | INDEX ± | Links: RATIO moduliert MAIN, rechts: OCT, Mitte: keiner |
| | 4 | WAVE | Form der Modulatoren: Rechteck (0) – Sinus (64) – Sägezahn (127) |
| EDIT 2 (SHAPE) | 1 | FOLD ± | Links: Dreiecks-Fold (hart), rechts: Chebyshev-Morph (alle Obertöne) |
| | 2 | RING ± | Links: MAIN × RATIO, rechts: MAIN × OCT |
| | 3 | DETUNE ± | Rechts: bis +3 % auf die Modulatoren; links: bis +6 Hz (gleiche Schwebung in jeder Tonlage) |
| | 4 | PULSE | Überblendet MAIN zu einem Puls |
| EDIT 3 / 4 | | Voice-Filter | Wie STAB, aber ein Filter pro Stimme; in den Werks-Sounds aus |

ENV → FILTER der Hüllkurve, die LFOs und CUT der Matrix bewegen bei CMPLX den INDEX, nicht das Filter.

### METAL – Glocken, Gongs, Schienen **Phreak 2**

Die RACK-Machine METAL als Synth für S1–S3: FM mit krummem Frequenzverhältnis und Ringmodulation, mehrstimmig.

| Seite | Regler | Was |
|---|---|---|
| EDIT 1 | RATIO | Verhältnis des Modulators (0,7 … 7,3): der Charakter des Metalls |
| EDIT 1 | FM | Wie hell der Anschlag ist (folgt der Anschlagstärke) |
| EDIT 1 | RING | Ringmodulation: löst die Obertöne vom Grundton |
| EDIT 1 | F.DEC | Wie lange der helle Teil ausklingt (5 ms … 8 s) |
| EDIT 2 | BASE | Wie viel Metall danach stehen bleibt |
| EDIT 2 | BODY | Reiner Grundton darunter: mehr BODY = klarer gestimmt |
| EDIT 2 | DRIVE | Verzerrung |
| EDIT 2 | STRIKE | Kurzes Anschlaggeräusch |
| EDIT 3 / 4 | Filter | das Filter von STAB |

Wie lange ein Ton klingt, stellt **ENV** ein: DEC und REL etwa gleich hoch lassen ihn nach kurzem Antippen ausklingen
(100 ≈ 1,5 s, 110 ≈ 3 s, 120 ≈ 6 s). Die Presets spielen Einzeltöne; nur COLD DUB spielt einen MIN7-Akkord. Akkorde schaltest du mit
**CHRD** (SCL) oder CHORD GEN zu.

### ACID – Acid-Bass **Phreak 2**

Ein einstimmiger Bass-Synth für S1–S3: ein Oszillator durch ein Dioden-Ladder-Filter, dazu eine Hüllkurve und ein Akzent.

| Seite | Regler | Parameter | Wirkung |
|---|---|---|---|
| EDIT 1 (ACID) | 1 | WAVE | SAW oder SQR |
| | 2 | CUTOFF | Filter in Ruhe, 100 Hz … 4 kHz |
| | 3 | RESO | Resonanz, hoch gedreht zwitschert sie |
| | 4 | ENV | wie weit jede Note das Filter öffnet, bis 4,2 Oktaven |
| EDIT 2 (ACCENT) | 1 | DECAY | wie schnell es wieder zugeht |
| | 2 | ACC | was ein Akzent bewirkt: lauter, offener, kürzer; mehrere hintereinander schaukeln sich auf |
| | 3 | DRIVE | Pegel ins Filter, macht es satter und dreckiger |
| | 4 | SUB | Rechteck eine Oktave tiefer |

- **Akzent und Slide** setzt du je Step (SEQ > STEP, KNOB 4 FLAG: ACC, SLD, A+S). Ein Slide gleitet in den nächsten Step, dessen
  Hüllkurve nicht neu startet. Beim Spielen auf den Tasten oder über MIDI zählt eine Velocity über 100 als Akzent.
- ACID hat immer eine Stimme: POLY und UNISON auf VOICE spielen wie LEG.
- Richtig dreckig wird es mit **DIST** auf der FX-Seite, dubbig mit DLY.

### PH-20 – zwei Oszillatoren, zwei Filter **Phreak 2**

Ein Monosynth für S1–S3 nach dem Aufbau eines Halbmodularen der späten 70er: zwei Oszillatoren und Rauschen in einen Mixer,
dann Hochpass und Tiefpass hintereinander, je 12 dB, mit einer Resonanz (PEAK), die singt und ganz aufgedreht selbst
schwingt und knarzt. Gemacht für gummiartige, dreckige Bässe.

| Seite | Regler | Parameter | Wirkung |
|---|---|---|---|
| OSC 1 | 1 | WAVE | TRI, SAW, PLS oder NOISE |
| | 2 | PW | Pulsbreite (PLS), 50 % … 5 % |
| | 3 | SCALE | 32', 16', 8' oder 4' |
| | 4 | TUNE | ±50 Cent: verstimmt OSC 1 gegen OSC 2 |
| OSC 2 | 1 | WAVE | SAW, SQR, PLS (schmal) oder RING (OSC 1 mal OSC 2) |
| | 2 | PITCH | −12 … +12 Halbtöne |
| | 3 | SCALE | 16', 8', 4' oder 2' (PITCH −12 mit SQR: ein Sub-Oszillator) |
| | 4 | PORTA | Gleiten von Ton zu Ton, bis 1,5 s |
| MIXER | 1 | VCO 1 | sein Pegel |
| | 2 | VCO 2 | sein Pegel |
| | 3 | NOISE | weißes Rauschen |
| | 4 | DRIVE | wie hart sie den Tiefpass anfahren; die Pegel fahren ihn auch an |
| FILTER | 1 | HP | Cutoff des Hochpasses |
| | 2 | PEAK | seine Resonanz |
| | 3 | LP | Cutoff des Tiefpasses |
| | 4 | PEAK | seine Resonanz; ganz oben schwingt er selbst |

- Die Lautstärke macht die **ENV** der Spur. **ENV DEST FLT** bewegt den Tiefpass mit der Hüllkurve, ein LFO auf CUTOFF lässt
  ihn wabbeln, ein Akzent (Velocity über 110) öffnet ihn weiter. Der Hochpass bleibt, wo er eingestellt ist.
- **Einknicken der Tonhöhe** bei jedem Ton: ENV DEST PIT, oder ein LFO im Modus ONE auf PITCH.
- PH-20 hat immer eine Stimme: POLY und UNISON auf VOICE spielen wie LEG.

### PH-3 – drei Oszillatoren, POLY oder gestapelt **Phreak 2**

Nach dem Vorbild der kleinen dreistimmigen Keys-Synths: Drei Oszillatoren spielen drei Töne oder liegen gestapelt auf
einem. Eine Hüllkurve (die ENV der Spur) biegt die Tonhöhe und öffnet den Filter.

| Seite | Regler | Parameter | Wirkung |
|---|---|---|---|
| VOICE | 1 | MODE | POLY (drei Töne), UNISON, OCTAVE, FIFTH, UNI RNG, POLY RNG, SWARM |
| | 2 | DETUNE | wie weit der Stapel auseinanderliegt (bis ±30 Cent; SWARM ±40) |
| | 3 | PORTA | Gleiten, bis 1 s |
| | 4 | DRIFT | jeder Oszillator wandert langsam ein wenig |
| OSC | 1 | WAVE | SAW, SQR oder TRI |
| | 2 | PW | Pulsbreite des Rechtecks, 50 % … 10 % |
| | 3 | SUB | ein Rechteck eine Oktave tiefer |
| | 4 | EG INT | die Hüllkurve auf die Tonhöhe, ±2 Oktaven |
| FILTER | 1 | CUTOFF | Tiefpass, 12 dB |
| | 2 | PEAK | Resonanz |
| | 3 | EG INT | die Hüllkurve auf den Cutoff, in beide Richtungen |
| | 4 | DRIVE | wie hart die Oszillatoren den Filter anfahren |

- POLY und POLY RNG spielen bis zu drei Töne, jeder mit eigenem Filter; POLY RNG multipliziert jeden mit einem Rechteck
  eine Quinte höher. Die Stapel (UNISON, OCTAVE, FIFTH, UNI RNG, SWARM) spielen einen Ton auf drei Oszillatoren in einen
  Filter, wie LEG.
- SWARM ist der Hoover: drei weit verstimmte Sägezähne, einer eine Oktave tiefer; mit CHO und PORTA (Preset HOOVER).
- LFOs (auf PITCH oder CUTOFF), ENV DEST und die Matrix wirken wie bei jeder Engine; fürs Delay DLY.

### Das Voice-Filter (STAB, CMPLX) **Phreak**

| Parameter | Funktion |
|---|---|
| CUTOFF | Grenzfrequenz |
| RESO | Resonanz |
| ENV ± | Wie weit die Filterhüllkurve den Cutoff hoch oder runter fährt |
| DRIVE | tanh-Drive vor dem Filter (1×–8×) |
| ATK, DEC, REL | Filterhüllkurve: hoch in ATK, auf null in DEC (kein Sustain), REL nach dem Loslassen |
| TYPE | OFF, LP24, LP12, LP6 (ohne Resonanz), BP, HP |

### KICK – Resonator-Kick **Phreak**

Zwei schwingende Kerne (ein Hauptkern, der klingt, und ein gedämpfter Charakter-Kern), dazwischen ein Sättiger, ein
Click, danach eine Dynamikstufe. Vor allem Kicks, aber auch Booms, Toms, Subbass und FM-artige Töne. KICK nutzt im
Sequencer das **Drum-Raster**.

| Seite | Regler | Parameter | Funktion |
|---|---|---|---|
| EDIT 1 (KICK) | 1 | FREQ | Tonhöhe der Kick als Note, C0–B3 (G1 = 49 Hz) |
| | 2 | DEPTH | Höhe der Pitch-Hüllkurve: 0–5 Oktaven über FREQ |
| | 3 | P.DEC | Wie schnell die Tonhöhe fällt (2–1200 ms) |
| | 4 | RESO | Wie lange der Kern klingt (10 ms – 4 s); 127: hält, solange die Note gedrückt ist (Bass, Töne) |
| EDIT 2 (SHAPE) | 1 | PUNCH | Soft-Clipper zwischen den Kernen: warme Sättigung |
| | 2 | CHAR | Der Charakter-Kern: unter ~40 dunkler, bei ~40 ein Boost, darüber formt er den Anschlag |
| | 3 | RIPPLE | Der Hauptkern moduliert den Charakter-Kern: wechselnde Anschläge, FM, Toms, metallische Booms |
| | 4 | CLICK | Ein kurzer Rauschimpuls: der Schlägel |
| EDIT 3 (DYN) | 1 | DYN | Kompressor, trocken … voll komprimiert (0: aus) |
| | 2 | BASS | Hochpass im Detektor des Kompressors (20–530 Hz): Die Tiefen laufen unkomprimiert durch und treiben den Limiter |
| | 3 | GAIN | Make-up-Gain 1–8× (über dem Knie des Limiters verzerrt es) |
| | 4 | VEL | Wie stark die Velocity auch DEPTH und PUNCH ändert (0: nur die Lautstärke) |
| EDIT 4 (DUCK) | 1 | TRACK | Wie weit die gespielte Note FREQ verschiebt (0: jede Lane dieselbe Kick; 127: gestimmt, Toms oder Bass) |
| | 2 | DUCK | Sidechain: Jeder Schlag drückt alle anderen Spuren und die Delay- und Hall-Returns (0 aus … 127 bis Stille) |
| | 3 | D.REL | Wie lange sie zum Zurückkommen brauchen (50–1000 ms; erst unten gehalten, dann weich zurück) |

Die Kick klingt unabhängig von der Steplänge aus (ein kurzes Drum-Gate schneidet den Ausklang nicht ab). Die
ENV-Seite formt sie zusätzlich: **ATK** blendet den Anschlag ein (weichere Kicks), **DEC** fällt auf **SUS** (SUS 127 =
voller Ausklang wie bei den Werks-Sounds; niedriges SUS mit kurzem DEC ergibt eine kürzere, straffere Kick), **REL** ist
der Ausklang nach dem Loslassen (bei RESO 127 oder wenn kürzer als der Ausklang). Ein weicher Limiter am Ausgang ist
immer an.

Die KICK-Presets sind trocken (DLY, REV, DIST, CHO auf 0); nur RUMBLE bringt seinen Hall mit.

**Tipp:** Für eine tiefe, satte Kick mit TECHNO oder DUB anfangen, FREQ auf die Tonart deines Tracks stellen (etwa
F1–A1), DYN 80–100 und BASS 50–70. Hörst du die Kick auf kleinen Kopfhörern kaum, FREQ höher stellen.

---

## 8. Hüllkurve (ENV)

| Seite | Parameter |
|---|---|
| ENV | ATK, DEC, SUS, REL (die Lautstärke-Hüllkurve) |
| ENV DEST | FLT ± (Hüllkurve auf Filter / Klangfarbe der Engine), PIT ± (auf Tonhöhe), SHP ± (auf Shape der Engine), ESYNC (OFF/ON) |

Bei KICK formt die ADSR den eigenen Ausklang der Kick (siehe KICK).

---

## 9. LFOs und Modulationsmatrix (LFO)

### RACK – Drum-Rack, 8 Lanes **Phreak**

Ein Drum-Part mit 8 Lanes im Drum-Raster. Jede Lane hat ihre eigene **MACHINE** und eigene Werte. Nach dem Einschalten
ist Part 1 ein RACK (RACK KIT), dann STAB, CMPLX und ANALOG.

**Machines:** KICK (die Resonator-Kick von KICK), KICK2 (moderne Sinus-Kick mit Pitch-Sweep, Klick und Drive), 808,
SNARE, CLAP, TOM, HAT C, HAT O, CYM, BELL, RIM, CONGA, CLAVE. MCHN und der Sound-Browser zeigen alle nach Art sortiert: erst was
eine Kick macht (KICK, KICK2, KICK3, MORPH, FM BD, 808, TOM, FOLD), dann SNARE, SNAR2, M SNR, INDUS, CLAP, dann Hi-Hats und Rauschen (HAT C, HAT O, CYM,
CRUSH), dann RIM, METAL, BELL, CONGA, CLAVE, STRNG. Phreak 2 hat zehn weitere, TUNE geht dort ±24 Halbtöne:

| Machine | Was | Regler nach TUNE und DECAY |
|---|---|---|
| KICK3 | harte Techno-Kick: verzerrter Sinus, der oben stehen bleibt | SWEEP, P.DEC, DIST, HOLD (bis 400 ms), DUCK |
| SNAR2 | Snare mit Rauschfahne dahinter, ohne Hall-Effekt | TONE, SNAP, SPACE (Länge und Pegel der Fahne), BEND, DRIVE |
| METAL | FM und Ringmodulation: Amboss, Rohr, Gong | RATIO, FM, RING, F.DEC, DRIVE |
| STRNG | gezupfte Saite (Karplus-Strong), stimmt auf den Ton | TONE, PICK, BEND, BUZZ, DRIVE |
| CRUSH | Rauschen oder Rechteck, grob abgetastet | RATE, BITS, SWEEP, TONAL, CUT |
| FOLD | gefalteter Sinus: Bongos, Knurren, Laser | FOLD, F.DEC, SYMM, SWEEP, DRIVE |
| MORPH | Kick, deren Welle morpht: Sinus, Dreieck, Säge, Rechteck; W.ENV gibt dem Attack mehr davon | SWEEP, P.DEC, WAVE, W.ENV, CLICK |
| FM BD | FM-Kick aus zwei Operatoren, RATIO 1/2, 1, 3/2, 2, 3 | SWEEP, P.DEC, RATIO, FM, F.DEC |
| M SNR | metallische Snare: zwei Felle, vier schräge Rechtecke (COLOR ihre Höhe, RING ihr Nachklingen), Rauschen | BODY, METAL, COLOR, RING, SNAP |
| INDUS | Industrial-Snare: harter Schlag, angeschlagener Stahlträger (CLANK; C.ATK sein Attack, 0 hart bis 0,8 s; DECAY sein Ausklang bis 4 s), Rauschen (N.LEN 20 bis 600 ms, ganz links aus), hart geclippt | BODY, CLANK, N.LEN, C.ATK, DIRT |

Von STRNG klingen höchstens vier Saiten zugleich; eine fünfte löst die älteste ab. MORPH und FM BD mit DECAY ganz rechts
werden zum **Drone**: der Ton hält bis zum nächsten Schlag der Spur oder bis ihre Hüllkurve (ENV) ihn beendet.

**Welche Lane die Regler zeigen:** die ausgewählte Lane, wie im Raster (schwarze Tasten 1–8 in SEQ TOOLS oder auf dem
Raster). Spielst du auf einer RACK-Spur eine Taste, wird ihre Lane ausgewählt. Regler, MIDI-CC und Editor ändern immer
diese Lane.

| Seite | Regler | |
|---|---|---|
| EDIT 1 (LANE) | MACH, TUNE, DECAY, TONE | TUNE 64 = wie gebaut (±12 Halbtöne); bei KICK/KICK2 ist TONE der SWEEP |
| EDIT 2 (LANE 2) | je nach Machine | KICK: PUNCH, CHAR, CLICK, DUCK · KICK2: P.DEC, DRIVE, CLICK, DUCK · Drums: SNAP/SPRD/BEND/NOISE/STRIKE/GRIT, DRIVE, ACC |
| LANES / LANES 2 | LEVEL je Lane | wie bei DRUM |

- Jede Lane spielt einstimmig; alle 8 Lanes klingen gleichzeitig. HAT C würgt HAT O ab.
- **KICK** hat auch den Kompressor der KICK-Engine, je Lane einen eigenen: DYN, BASS, GAIN auf MORE 2. Der LEVEL der Lane kommt
  danach und ändert den Klang nicht.
- **DUCK** (KICK, KICK2, KICK3): drückt die anderen Parts bei jedem Schlag dieser Lane herunter (Rückkehr ~290 ms).
- Lane-Mutes: EDIT halten, schwarze Tasten 1–8 (wie bei DRUM).
- Kits: RACK KIT, DUB KIT, HARD KIT, STEEL KIT, CRUSH KIT – alle **trocken** (DLY, REV, DIST, CHO auf 0); Effekte drehst du selbst auf MIX und FX
  dazu. Ein Kit tauscht nur die Sounds: LEN, DIV und CHANCE der Lanes (SEQ > LENGTH) bleiben. Die Lanes werden in Projekten und in User-Presets gespeichert.

### Drei LFOs **Phreak (LFO 2 und LFO 3)**

Jeder LFO hat drei Seiten, LFO 1 eine vierte:

| Seite | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| LFO n | RATE | WAVE (SIN, TRI, SAW, SQR, S&H, SRND, EXP+, EXP−) | DEST | DEPTH ± |
| LFO n B | SYNC (OFF oder 4BAR … 1/32, punktiert, Triolen) | TRIG (NOTE, FREE, BAR) | MODE (LOOP, ONE; LFO 2 / 3 auch ENV) | PHS (Startphase) |
| LFO n C | FADE (Einblenden) | POL (BI, UNI) | STEP (OFF, 2 … 32: gestuft) | – |
| LFO 1 FIX | PIT ± | FLT ± | SHP ± | AMP |

**MODE ENV (LFO 2 und LFO 3, Phreak 2):** Der LFO wird zur zweiten (dritten) Hüllkurve. Seine Seiten werden zu
**ENV 2** (ATK, DEC, SUS, DEPTH) und **ENV 2 B** (DEST, MODE); LFO n C verschwindet. Jeder Anschlag der Spur startet
die Attack-Phase dort, wo die Hüllkurve gerade steht; sie steigt in ATK auf voll, fällt in DEC Richtung SUS und fällt,
wenn keine Taste mehr gehalten wird, im Tempo von DEC auf 0. DEST und DEPTH schicken sie wie beim LFO auf ein Ziel
(CUTOFF, PITCH, RESO, …), die Matrix nimmt sie als LFO2 / LFO3. Eine Hüllkurve pro Spur wie bei den LFOs, am besten für
monophone Parts. MODE zurück auf LOOP: wieder ein LFO, die Werte bleiben.

**Modulation sichtbar (Phreak 2):** Bewegt ein LFO (oder die Mod-Matrix, Aftertouch, beim CUTOFF auch LFO 1 FLT und ENV FLT)
einen Parameter, zeigt seine Reglerkarte unter dem Balken eine dünne Linie: den Bereich, den die Modulation gerade
überstreicht. Auf der FILTER-Seite bleibt die eingestellte Filterkurve blass stehen, die gespielte bewegt sich hell darüber.

**DEST:** OFF, PITCH, CUTOFF, RESO, F.ENV, F.DEC, DRIVE, A.DEC, PAN, LEVEL, SPREAD, DELAY, REVERB, KNOB1–KNOB4 (die
Parameter der HOME-Regler), RATE1–RATE3 (die Rate eines anderen LFOs). LFO 1 FIX: feste Tiefen auf Tonhöhe, Filter,
Shape und Lautstärke gleichzeitig.

### MOD (die Matrix)

Vier Slots. KNOB 1 der Slot, KNOB 2 SRC, KNOB 3 DST, KNOB 4 AMT ±.

- **Quellen:** OFF, LFO, ENV, VEL, KEY, RAND, MODW (Modwheel), AT (Aftertouch), EXPR, S&H, SLEW, LFO2, LFO3
- **Ziele:** PITCH, CUT, SHP, AMP, PAN, DIST, CHO, DLY, REV, RATE, VIB, E1–E8 (Engine-Parameter), DEPTH, VEL, TIME,
  SPRD, F.CUT, RESO, F.ENV, F.DEC, F.DRV, A.DEC, KNOB1–KNOB4, RATE2, RATE3

---

## 10. Stimme, Filterseite, Aftertouch (EDIT)

| Seite | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| VOICE | VCE (POLY, MONO, LEG, UNI) | GLD (Glide) | GLMOD (RATE, TIME) | PRIO (LAST, LOW, HIGH) |
| VOICE 2 | ALLOC (ROT, REUSE) | DTUNE (Unisono-Verstimmung) | PAN ± | MUTE |
| VOICE 3 | SPRD (Stereobreite) | AT (Aftertouch-Empfindlichkeit OFF, 1–10) | ATDST (Ziel, wie MOD) | ATAMT ± |

**SPRD (Stereobreite):** Nur bei VCE POLY und UNI. Die Stimmen starten abwechselnd links und rechts von PAN, im
Abstand PAN ± SPRD/2 (127 = hart links/rechts); bei UNI werden die verstimmten Stimmen so aufgefächert. 0 = alle
Stimmen auf PAN wie bisher. Ideal, um Akkorde und Stabs breit zu machen, ohne dass der Mono-Anteil leiser wird.

**Aftertouch (AT, ATDST, ATAMT):** Drückst du eine gehaltene Taste fester nach, wird das zur Modulationsquelle.
- **AT** schaltet die Druckmessung für diese Spur ein und stellt die Empfindlichkeit ein: 1 braucht viel Druck für den
  vollen Hub, 10 reagiert schon auf leichtes Nachdrücken. OFF = aus (spart auch die Messung).
- **ATDST** ist das Ziel, dieselbe Liste wie bei den MOD-Zielen (z. B. CUTOFF, PITCH, DRIVE …).
- **ATAMT** ist die Stärke ± (negativ = Druck senkt den Wert).

Nur die Tasten F3–C5 messen Druck. Schaltest du AT ohne Ziel ein, wird der Cutoff der Engine gewählt
(DRUM: DIST), Stärke +32. Externer Channel-Aftertouch per MIDI wirkt als Quelle AT in der MOD-Matrix.

**FILTER-Seite** (nur ANALOG): TYPE LP / BP / HP, CUT, RES, KTR.

---

## 11. Skala und Akkorde (SCL)

| Seite | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| SCL | ROOT (C … B) | SCL (Skala) | QNT | TRN (Transponieren ±24) |
| CHORD | CHRD (Akkord) | VOIC (Voicing) | – | – |
| CHORD 2 **Phreak** | DTUNE | – | – | – |

- **Skalen:** CHR, MAJ, MIN, DOR, MIX, PEN, MPEN, HARM, PHRY, LYD, LOC, MEL, BLUES, WHOLE, DIMHW, DIMWH
- **QNT:** OFF, SNAP (Tasten rasten auf die Skala), WHITE (die weißen Tasten spielen die Skala), SEQ (die Sequenz wird
  quantisiert), SEQ+T
- **Chord Keys (CHRD):** OFF, DIA3, DIA7 (leitereigene Dreiklänge / Septakkorde), MAJ, MIN, DOM7, MAJ7, MIN7, SUS4,
  POW sowie die sechstönigen Akkorde von **Phreak**: DIA9, DIA11, MIN9, MIN11, MAJ9, DOM9, 6/9, M7#11. Eine Taste
  spielt den ganzen Akkord.
- **VOIC:** CLOSE, OPEN, INV1, INV2, +OCT
- **DTUNE (Phreak):** verstimmt die Akkordtöne gegeneinander (im POLY-Modus): breite, schwebende Dub-Chords. Wirkt bei
  Chord Keys, CHORD GEN und gespielten Akkorden.

**SCL halten** (der SCL-Layer): Jede Taste setzt den ROOT; KNOB 1–4 ROOT, SCL, CHRD, VOIC. MENU > CONTROL > SCALE
LEDS ON lässt die Skala auf den Tasten leuchten.

---

## 12. Arpeggiator (ARP)

| Seite | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| ARP | MODE | RATE (1/4 … 4BAR, Triolen) | OCT (1–4) | GATE |
| ARP 2 | SWG (Swing) | PROB (Wahrscheinlichkeit) | HOLD (OFF/ON) | ORD (Reihenfolge NOTE, PLAY) |

**Modi:** OFF, UP, DN, UPDN, RND, ORD, REPEAT, DNUP, UP+8, CONV, DIVG, PINKY, THUMB, WALK, CHORD. Die ARP-Taste blinkt
im Takt, solange der Arpeggiator läuft.

---

## 13. Sequencer (SEQ)

Jede Spur hat ihre eigene Sequenz mit bis zu **64 Steps**. Ein Step enthält bis zu sechs Noten (einen Akkord) bzw. die
Schläge einer Drum-Spur, dazu Velocity, Akzent, Slide, Chance, Ratchet und Nudge.

### Pattern-Einstellungen (SEQ halten)

Bei gehaltenem SEQ sind KNOB 1–4 **LEN** (1–64 Steps), **DIV** (1/4, 1/8, 1/16, 1/32, 8T, 16T, 1/2, 1/1, 2BAR,
4BAR), **SWING** und **GATE** der gewählten Spur.

### SEQ > STEP: melodische Spuren (Piano Roll)

| Regler | Funktion |
|---|---|
| KNOB 1 (oder PRESETS) | STEP: der Cursor |
| KNOB 2 | NOTE des Cursor-Steps |
| KNOB 3 | LEN (wie viele Steps die Note dauert, Bindungen) oder TIME (NOTE, TIE, REST) |
| KNOB 4 | FLAG: –, ACC (Akzent), SLD (Slide), A+S |

- **EDIT** tippen: löscht den Cursor-Step und geht weiter.
- Im Stopp leuchten die Tasten der Noten im Cursor-Step.
- MENU > CONTROL > STEP PREVIEW ON: Der Step, auf dem der Cursor landet, erklingt einmal.

### SEQ > STEP: Drum-Spuren (DRUM, TDRUM, KICK): das Raster

| Bedienung | Funktion |
|---|---|
| Weiße Tasten | Die 16 Steps der angezeigten Seite: Tippen schaltet die gewählte Lane |
| Schwarze Tasten 1–8 | Wählen die Lane (und spielen sie) |
| Schwarze Taste 9 halten | ACC: Die weißen Tasten schalten Akzente |
| Schwarze Tasten 10 / 11 | Seite runter / hoch (Steps 1–16, 17–32 …) |
| KNOB 1–4 | STEP, LANE, HIT, ACC des Cursor-Steps |

Bei **KICK** schlägt jede Lane die Kick an; mit TRACK hochgedreht sind die Lanes gestimmt (Toms).

### Aufnehmen

- **Step-Aufnahme:** Auf SEQ > STEP (Piano Roll) bei gestopptem Transport **REC** tippen. Die gleichzeitig gedrückten
  Tasten werden zum Cursor-Step; lässt du alle los, geht es einen Step weiter. Mit Chord Keys schreibt eine Taste
  ihren Akkord. MENU > CONTROL > CHORD ENTRY ADD: Jede Taste fügt ihre Noten dem Cursor-Step hinzu (oder nimmt sie
  heraus), der Cursor bewegt sich nur mit KNOB 1 / PRESETS. **SEQ halten + REC** schaltet die Step-Aufnahme auch
  während der Wiedergabe ein.
- **Live-Aufnahme:** **REC** auf einer anderen Seite tippen; die Wiedergabe startet (mit Click und Vorzähler aus dem
  REC-Layer). Was du spielst, landet in der gewählten Spur; Reglerbewegungen werden als Automation aufgenommen.

### Parameter-Locks

Auf SEQ > STEP einen **Step halten** (Raster: seine weiße Taste, auch mehrere; Piano Roll: die Notentasten des Steps,
der gerade eingegeben wird) und **KNOB 1–4 drehen**: Der Step bekommt einen Lock des Parameters, den dieser Regler auf
der zuletzt gezeigten Sound-Seite bedient (die vier von HOME, ENV, LFO, FX, EDIT …). Gelockte Werte erscheinen hell.
**EDIT** tippen, während du hältst, löscht die Locks der gehaltenen Steps.

**Auf einer D-Spur (RACK) Phreak 2:** Der Lock gilt nur für die gewählte Drum-Spur. Erst die Seite zeigen, deren Regler du
locken willst (SOUND, MORE, MORE 2, MORE 3, FILTER, MIX, FX, ENV), dann SEQ > STEP, weiße Taste halten, KNOB 1–4 drehen. Alle
Werte gehen, auch MCHN (eine andere Machine für einen Schlag).

- Ein gelockter Schlag klingt so aus, wie er angeschlagen wurde; erst der nächste Schlag der Spur hat wieder die eigenen Werte.
- Ein Lock gehört zu seinem Schlag: Er wandert bei SHIFT, REVERSE und DOUBLE mit und verschwindet, wenn du den Schlag löschst.
- Im Raster hat ein Schlag mit Locks einen dunklen Kern. **EDIT** bei gehaltenem Step löscht nur die Locks der gewählten Spur.
- **REC** beim Spielen: Drehst du einen Regler der Drum-Spur, bekommt jeder Schlag den Wert, mit dem er erklang. Lässt du den
  Regler knapp eine Sekunde ruhen, hat der Sound wieder seinen eigenen Wert.
- SEQ > AUTOMATION zeigt die Locks der gewählten Drum-Spur: KNOB 2 Step, 3 Parameter, 4 Wert, EDIT löscht. PLAY OFF schaltet
  sie mit der Automation aus.
- Platz ist für 256 Locks auf den Drum-Spuren, zusätzlich zu den 128 Einträgen aller Spuren. Sie stehen im Projekt.

**Nudge:** Steps halten und **PRESETS** drehen: Sie verschieben sich um 1/16 Step (−8 … +7). Sie wirken nur mit
QUANTIZE OFF (SEQ > AUTOMATION).

### SEQ > LENGTH: eigene Länge je Drum-Spur **Phreak 2**

Auf einer D-Spur (RACK), SEQ noch einmal tippen. Die acht Drum-Spuren stehen untereinander, jede so lang, wie sie spielt;
rechts ihre Länge (hell: eine eigene, dunkel: die des Patterns), in jeder Zeile ihr eigener Laufpunkt.

| Regler | Funktion |
|---|---|
| KNOB 1 | **LEN** der gewählten Drum-Spur, 1–64 Steps |
| KNOB 2 | **DIV** der Drum-Spur (z. B. 8T gegen 1/16) |
| KNOB 3 | **SHIFT**: ihre Schläge rücken einen Step später / früher, im Kreis (SAVE halten = Undo) |
| KNOB 4 | **CHANCE** der ganzen Drum-Spur, 0–100 % |

- Die Tasten wie im Raster: weiße Tasten setzen Schläge, schwarze 1–8 wählen die Drum-Spur, 9 = ACC, 10 / 11 = Seite;
  PRESETS bewegt den Cursor. Angezeigt werden 32 Steps, auf den Seiten 3 und 4 die Steps 33–64.
- Beispiel: KICK 16, HAT C 12, RIM 7: Kick und Hat treffen sich alle 48 Steps wieder auf der Eins.
- Stehen LEN oder DIV wieder auf dem Wert des Patterns (SEQ halten: LEN, DIV), läuft die Drum-Spur wieder mit ihm mit, auch wenn du
  ihn dort änderst.
- Beim Drehen im laufenden Betrieb steht die Spur sofort dort, wo sie seit PLAY stünde. SWING, GATE, RATCH, NUDGE und
  Bedingungen gelten wie sonst (1:2 … zählt die eigenen Durchläufe der Spur).
- STEP, DETAIL, EUCLID, die Lane-Tools, die Live-Aufnahme und die Parameter-Locks der Drum-Spur arbeiten in ihrer
  eigenen Länge. Locks auf den LFOs (Werte der ganzen Spur) laufen auf den Steps des Patterns.
- Gespeichert im Projekt. Eine geladene PHRASE setzt alle Drum-Spuren auf die Pattern-Länge zurück.

### SEQ > DETAIL

Für den Cursor-Step: KNOB 1 **CHANCE** (0–100 %, danach die Bedingungen 1:2 … 4:4, FILL, !FILL), KNOB 2 **RATCH**
(×1–×4), KNOB 3 **NUDGE**, KNOB 4 **VEL** (1–127). Im Raster bearbeitest du mit mehreren gehaltenen weißen Tasten
alle gleichzeitig.

**FILL / !FILL:** Der Step spielt nur, solange FILL gehalten wird (GLO halten + E4), bzw. nur, solange es nicht
gehalten wird.

### SEQ > AUTOMATION

Die Automation der gewählten Spur als Liste:

| Zeile | Was sie ist |
|---|---|
| PLAY | Automation ON / OFF (KNOB 4); OCT+ CLEAR löscht Locks und Events |
| QUANTIZE | ON: jeder Step auf seinem Anfang; OFF: Nudges spielen |
| LOCK / AUTO | Ein Eintrag: Step, Parameter, Wert. Ein Lock klingt nur auf seinem Step; ein Automations-Event hält seinen Wert bis zum nächsten |
| STEP | CHANCE, RATCH, NUDGE eines Steps, wo nicht auf Standard |
| VEL | Velocity eines Steps (sichtbar nach + ADD VEL > SHOW) |
| + ADD | Fügt einen Lock, eine Chance, einen Ratchet, einen Nudge hinzu |

KNOB 1 die Zeile, KNOB 2 der Step, KNOB 3 der Parameter, KNOB 4 der Wert. OCT+ auf einem Eintrag wechselt LOCK ↔
AUTO; EDIT löscht ihn. Die vier Spuren teilen sich 128 Einträge.

### SEQ TOOLS (SEQ halten, weiße Tasten)

| Taste | Tool | Taste | Tool |
|---|---|---|---|
| F3 | CLEAR | G4 | CLEAR Lane (Drum); melodische Spur: CHORDS < **Phreak** |
| G3 | REVERSE | A4 | REVERSE Lane; melodische Spur: CHORDS > **Phreak** |
| A3 | SHIFT < | B4 | FILL Lane |
| B3 | SHIFT > | C5 | RANDOM Lane |
| C4 | RANDOM | D5 | DOUBLE (LEN × 2) |
| D4 | COOK (leicht verändert) | E5 | HALF |
| E4 | BEAT (Drum); melodische Spur: LINE **Phreak 2** | | |
| F4 | EUCLID: KNOB 1–3 HITS, STEPS, ROTATE; OCT+ übernimmt, OCT− bricht ab | | |

**LINE (E4 auf S1–S3):** würfelt eine Basslinie in LEN Steps, in der Tonart der Spur (ROOT, SCL; ohne Skala Moll-Pentatonik).
Jedes weitere E4 wirft die nächste. Die Regler formen die Linie, ohne neu zu würfeln: KNOB 1 **DENS** (wie viele Steps spielen),
KNOB 2 **SLIDE**, KNOB 3 **ACC** (Akzente), KNOB 4 **RANGE** (wie oft sie den Grundton verlässt, samt Oktaven). OCT+ behält sie,
OCT− holt die alten Steps zurück; SEQ loslassen behält sie auch. Danach sind es normale Steps zum Bearbeiten. Gedacht für ACID,
geht aber auf jeder Synth-Spur.

Auf Drum-Spuren wählen die schwarzen Tasten 1–8 die Lane. Jedes Tool ist ein Undo-Schritt (SAVE halten); OCT− stellt
die Spur so wieder her, wie sie beim Öffnen des Layers war.

**CHORDS < >** (Phreak, nur melodische Spuren): dreht die Schleife des CHORD GEN (ihre ersten LEN Slots) um einen
Schritt, wie SHIFT die Steps: **>** einen Schritt später (der letzte Akkord kommt zuerst), **<** einen früher. Die Steps
der Spur bleiben unverändert; zurück geht es mit der anderen Taste.

### SAVE > PHRASES

Werks-Patterns: KNOB 1 wählt eines, OCT+ lädt es in die gewählte Spur.

---

## 14. CHORD GEN **Phreak**

Jede melodische Spur hat einen Akkord-Sequencer, der selbstständig Akkorde aus der Skala der Spur spielt: eine Schleife
aus bis zu 16 Slots, jeder mit drei Zufalls-„Würfeln“ (Auslöser, Tonhöhe, Akzent). Bei jedem RATE-Takt spielt der
nächste Slot. Nicht bei Kits.

| Seite | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| CHORD GEN | GEN (OFF/ON) | RATE (1/16, 1/8, 1/4, 1/2, 1/1, 2BAR, 4BAR) | DENS | DJVU |
| CHORD GEN 2 | SPRD | BIAS | LEN (1–16) | ROOT |
| CHORD GEN 3 | OCT (−2 … +2) | SEQ (FREE, LOCK) | VLEAD (OFF/ON) | JIT |

| Parameter | Funktion |
|---|---|
| DENS | Wie viele Slots erklingen (mehr Dichte: mehr derselben Slots) |
| DJVU | Déjà-vu: wie sehr die Schleife bleibt (100 %: wiederholt sich fast; wenig: neue Akkorde) |
| SPRD | Wie weit die Akkorde von BIAS wegwandern |
| BIAS | Die Mitte: 0 Grundton … 127 die Oktave |
| LEN | Länge der Schleife in Slots |
| ROOT, OCT | Grundton und seine Oktave |
| SEQ | FREE: Slots werden nach DJVU neu gewürfelt; LOCK: Die Schleife bleibt |
| VLEAD | Voice Leading: die Umkehrung, die am nächsten am vorigen Akkord liegt (weiche Wechsel) |
| JIT | Akkorde zufällig bis zu einem halben Takt-Tick später (lockeres Timing). SWING der Spur (und der globale) gilt wie beim Sequencer: Akkorde auf den ungeraden 16teln kommen genauso spät wie die geswingten Steps |

**Auf jeder CHORD-GEN-Seite:** **OCT+** = ROLL (alle Slots neu würfeln und sperren), **OCT−** = LOCK / FREE.
**ROTATE:** In SEQ TOOLS mit G4 / A4 (CHORDS < >, siehe dort) oder auf der CHORD-GEN-Seite: OCT− halten und OCT+ drücken verschiebt die Schleife (die ersten LEN Slots) um einen Schritt nach hinten:
Der letzte Akkord kommt zuerst. OCT+ halten und OCT− drücken verschiebt sie einen Schritt nach vorne. Mehrmals drücken,
während du die erste Taste hältst, verschiebt weiter. LOCK und die Oktave bleiben, wie sie sind.

Der Akkordtyp kommt aus SCL > CHORD (CHRD; OFF = Dreiklang der Skala) und VOIC. Ein Slot mit Akzent spielt mit
Velocity 127. DENS, SPRD und BIAS formen eine gesperrte Schleife um, ohne sie zu verlieren: Drehst du sie zurück, ist
die Schleife wieder da.

**Typisches Dub-Chord-Setup:** STAB-Sound DUB CHRD, SCL MIN, CHRD MIN9, CHORD GEN ON, RATE 1/4, DENS ~40 %, DJVU hoch,
VLEAD ON, CHORD 2 DTUNE ~30, Delay-Send hoch, DLY 2 PING.

---

## 15. Effekte (FX und GLO)

### Pro Spur (FX)

| Seite | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| FX | DST (Verzerrung der Spur, ein Regler: Drive, Klang und Pegel zusammen) | CHO (Chorus-Send) | DLY (Delay-Send) | REV (Hall-Send) |
| SLICER | SLCR (OFF, GATE, STUT) | PAT (1–16) | RATE (1/8 … 32T) | DEPTH |
| INSERT | INSRT (OFF, SOFT, HARD, FOLD, FUZZ, CRUSH, PHASR, FLANG, CHOR) | INS A | INS B | INS C |
| INSERT 2 | MIX (Dry / Wet) | – | – | – |

Für eine Verzerrung mit eigenen Einstellungen nimm INSERT: SOFT, HARD, FUZZ oder FOLD mit INS A DRIVE, INS B TONE,
INS C LEVEL und INSERT 2 MIX.

### Global (GLO)

| Seite | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| DLY | TIME (1/4 … 4BAR, punktiert, Triolen) | FDBK (0–120) | COLR | MIX |
| DLY 2 **Phreak** | MODE (MONO, PING, WIDE, RAND) | LOCUT | SAT | WOW |
| REVERB | TYPE (ROOM, ROOM2 **Phreak**, PLATE **Phreak**, HALL, SHIMR **Phreak**) | SIZE | DAMP | LEVEL **Phreak** |
| REVERB 2 **Phreak** | PRE | MOD | FREEZE (OFF/ON) | – |
| CHORUS | CRT (Rate) | CDP (Tiefe) | – | – |

**Dub Delay (Phreak):**
- **PING** springt links / rechts. **WIDE** springt auch abwechselnd, aber jedes Echo unterschiedlich weit außen (wandert). **RAND** setzt jedes Echo an eine zufällige Stelle im Stereobild.
- **LOCUT** macht jede Wiederholung dünner.
- **SAT** sättigt das Feedback.
- **WOW** lässt das Band leiern.
- **FDBK über 100** schaukelt sich auf (Eigenschwingung); mit SAT bleibt es musikalisch.

**Hall-Erweiterungen (Phreak):**
- **LEVEL** stellt den Hall-Return ein (64 = wie bisher, 127 ≈ doppelt).
- **PRE** verzögert den Hall um bis zu ~90 ms.
- **MOD** bestimmt, wie stark die HALL- und PLATE-Fahne schwebt; bei SHIMR (Shimmer), wie viel Oktave in der Rückkopplung
  mitläuft.
- **PLATE** (Phreak, auf dem Platz von SPRING: ältere Projekte mit SPRING laden PLATE) ist ein dichter, heller
  Plattenhall in Stereo, ideal für Stabs und Snares. **SHIMR** (Shimmer) ist derselbe Plattenhall mit einer Oktave nach oben
  in der Rückkopplung: aufsteigende, schimmernde Flächen.
- **ROOM2** (Phreak) ist ein kleiner, warmer Raum: frühe Reflexionen in Stereo (SIZE zieht sie auseinander), danach eine
  kurze, dichte Fahne (0,2 bis etwa 1,4 s). Anders als das alte ROOM klingelt und flattert er nicht. ROOM bleibt, wie es war.
- **FREEZE** hält die Fahne endlos und lässt nichts Neues hinein, sodass du darüber spielen kannst.

HALL erreicht etwa 4 s bei SIZE 90 und 9 s bei 127, PLATE etwa 1,7 s bei SIZE 90 und 4,5 s bei 127.

### DUCK (Sidechain) **Phreak**

Auf einer KICK-Spur, EDIT 4: DUCK und D.REL. Jede Kick drückt alle anderen Spuren und die Delay- und Hall-Returns.
Für das klassische pumpende Pad mit DUCK 40–70 und D.REL 50–70 anfangen (D.REL 64: ~290 ms, etwa ein Schlag bei 128 BPM).

### FX halten: Performance-Effekte

Solange **FX** gehalten wird, halten die weißen Tasten Effekte auf der Summe, und die schwarzen Tasten 1–4 schalten
T1–T4 stumm, solange sie gedrückt sind:

| Taste | Effekt | Taste | Effekt |
|---|---|---|---|
| F3 | REPEAT 1/8 | G4 | OCT UP (Harmonizer) |
| G3 | REPEAT 1/16 | A4 | OCT DN |
| A3 | REPEAT 1/32 | B4 | FLANGER |
| B3 | REVERSE | C5 | PHASER |
| C4 | LPF | D5 | REV THROW (alle Hall-Sends voll) |
| D4 | HPF | E5 | ECHO THROW (alle Delay-Sends voll, mehr Feedback) |
| E4 | TAPE STOP | F5, G5 | (frei) |
| F4 | FREEZE | | |

**KNOB 1–4 bei gehaltenem FX:** FILTER, CRUSH, THROW (das trockene Signal in Delay und Hall), DEPTH (Pegel der
Effekte; bei OCT UP / DN das Shimmer).

**Effekte zuweisen:** FX halten, eine weiße Taste halten, PRESETS drehen: Die Taste blättert durch die Effekte; EDIT
stellt den Standard wieder her. MENU > CONTROL > FX LATCH ON: Ein Tastendruck schaltet den Effekt ein, der nächste
aus; FX + OCT− schaltet alle aus.

---

## 16. Die Schnell-Layer

### GLO halten

| Bedienung | Funktion |
|---|---|
| Schwarze Tasten 1–11 | Mute D1–D8, S1–S3 (rastet; leuchtet = spielt) |
| F3, G3, A3, B3 | Solo alle Drums, S1, S2, S3, solange gehalten |
| C4 | Alle Mutes aus |
| D4 | MIDI LEARN an / aus |
| E4 | FILL, solange gehalten |
| F4 | TAP-Tempo |
| KNOB 1–4 | Lautstärke alle Drums, S1, S2, S3 |
| PLAY | Von vorne starten |
| SELECT | Tempo (auch mit BPM LOCK) |

### SCL halten

Jede Taste setzt den Grundton; KNOB 1–4 ROOT, SCL, CHRD, VOIC.

### EDIT halten

F3 RACK · G3 STAB · A3 CMPLX · B3 METAL · C4 ACID · D4 PH-20 · E4 PH-3 · F4 ANALOG · G4 LOFI · A4 KICK · B4 TDRUM · C5 DRUM · D5 NOISE · E5 INIT · F5 CLEAN INIT;
KNOB 1 ENG, KNOB 2 Sound-Nummer, KNOB 3 FAV. D1–D8 laden nur RACK; RACK, TDRUM und DRUM laden nicht auf S1–S3.
Schwarze Tasten (auf einer Drum-Spur): Lane-Mutes.

### SEQ halten

SEQ TOOLS (Abschnitt 13); KNOB 1–4 LEN, DIV, SWING, GATE.

### REC halten

| Taste / Regler | Einstellung |
|---|---|
| F3 | CLEAR: Steps und Automation der gewählten Spur löschen (ein Undo-Schritt) |
| G3 / KNOB 1 | CLICK (OFF, REC, ON) |
| A3 / KNOB 2 | COUNT-IN (OFF, 1 BAR, 2 BARS) |
| B3 / KNOB 3 | CLICK LEVEL (LOW, MID, HIGH) |

### FX halten

Performance-Effekte (Abschnitt 15).

### LFO halten

Änderungen auf Zeit (Abschnitt 4).

---

## 17. Speichern: Sounds, Projekte, Undo (SAVE)

### SAVE > USER: eigene Sounds (48 Plätze)

KNOB 1 der Platz, KNOB 2 LOAD, KNOB 3 ERASE, KNOB 4 SAVE (nach rechts drehen wählt aus), **OCT+** führt aus. **EDIT**
tippen benennt um. **Schnellspeichern** von jeder Seite aus: SAVE, OCT+, OCT+.

### SAVE > PROJECT: acht Projekte (A–H)

KNOB 1 der Platz, KNOB 2 ERASE, KNOB 3 LOAD, KNOB 4 SAVE, **OCT+** führt aus, EDIT benennt um. Ein Projekt enthält
alle vier Spuren: Sounds, Sequenzen, Automation, CHORD GEN, Effekte, Tempo. Phreak speichert Projekte in einem eigenen
Format (nicht dasselbe wie bei Felucca).

### SAVE > TOOLS

KNOB 1 CLEAR (die Sequenz der gewählten Spur), KNOB 2 INIT (einmal rechts) oder CLEAN INIT (zweimal rechts) des
Sounds; OCT+ führt aus.

### Automatisches Speichern

Die Sitzung wird automatisch gesichert und kommt beim Einschalten zurück (MENU > SYSTEM > RESTORE LAST). MENU >
SYSTEM > CLEAR ALL startet ein neues Projekt; gespeicherte Projekte, Sounds und Einstellungen bleiben.

### Undo

**SAVE halten:** das letzte Laden oder Sequenz-Tool rückgängig machen (nochmal: wiederherstellen).

---

## 18. MIDI

### Anschlüsse

USB (class compliant, auch USB-Audio: Der FM-1 erscheint als Stereo-Eingang mit 44,1 kHz) und der 3,5-mm-TRS-MIDI-
Eingang (DIN-auf-TRS-Adapter, Typ A / B prüfen).

### Kanäle und Routing

- MENU > MIDI > **MIDI IN:** CH1-4 (Kanäle 1–4 → T1–T4; Kanäle 5–16 werden ignoriert), SEL (jeder Kanal spielt die
  gewählte Spur), CH5-8, CH9-12, CH13-16, TRACK (jede Spur auf eigenem Kanal: T1–T4 CHANNEL).
- AUTO SELECT: Eingehende Noten wählen ihre Spur. SCREEN WAKE: MIDI weckt das Display.
- Die Tasten des Geräts gehen über MIDI auf dem Kanal der Spur raus.
- **Clock:** HOME > CLOCK > CLK USB oder TRS folgt externer MIDI-Clock.
- **Program Change** lädt einen Sound auf die Spur dieses Kanals.
- CC1 (Modwheel), CC64 (Sustain), Pitchbend, Channel Aftertouch, CC120 / 121 / 123 werden verstanden.

### MIDI-CC-Belegung **Phreak**

Phreak empfängt **und sendet** eine feste CC-Belegung: Drehst du einen Regler am FM-1, geht seine CC raus, und das
MIDI-Learn deines Controllers erkennt sie mit einer Drehung. Die komplette Liste steht in
[MIDI_CC.md](../MIDI_CC.md). Die wichtigsten:

| Was | CC (auf dem Kanal der Spur) |
|---|---|
| EDIT 1–16 der Engine | 16–31 |
| Cutoff / Resonanz | 74 / 71 |
| Mute | 13 (≥ 64 stumm; wird bei jeder Mute-Änderung gesendet) |
| Lautstärke / Panorama | 7 / 10 |
| Attack / Decay / Sustain / Release | 73 / 75 / 70 / 72 |
| LFO 1–3 Rate / Tiefe | 76 / 77, 78 / 79, 102 / 103 |
| Sends DIST / CHORUS / DELAY / REVERB | 12 / 93 / 94 / 91 |
| CHORD GEN | 106–118 (115 ROLL) |
| Delay, Hall, Chorus (global) | 80–90, 3, 9, 14, 15, 92, 95 |

### MIDI LEARN

**GLO halten + D4** schaltet Learn ein. Regler drehen (sein Parameter ist gewählt), am Controller eine CC senden:
zugewiesen. Nächster Regler … OCT− löscht die CC des gewählten Parameters; OCT+ (oder GLO + D4) beendet. Eingelernte
CCs haben Vorrang vor der festen Belegung. MENU > MIDI > LEARN CLEAR löscht alle.

---

## 19. Das Menü

**HOME halten** öffnet das Menü; **ALGORITHM** wechselt den Reiter, **PRESETS** die Zeile, **OCT− / OCT+** den Wert;
HOME schließt.

| Reiter | Zeilen |
|---|---|
| DISPLAY | COLOR (Farbpalette), STYLE (FLAT, LINE), LARGE, ANIM (ON, OFF, IDLE), LEDS, SCREEN OFF, SCOPE (OUT, MIX), HOME (SOUND, TRACKS, LEVELS) |
| CONTROL | HOLD (Layer-Haltezeit), KNOB ACCEL, FX LATCH, BPM LOCK, SCALE LEDS, STEP PREVIEW, CHORD ENTRY (HOLD, ADD), SELECT (BPM, PAGE, MODW, VEL) |
| AUDIO | SPEAKER EQ (FLAT, LOWCUT, BASS+), USB LEVEL (MASTER, FIXED), CLICK, CLICK LEVEL, COUNT-IN, TUNE |
| MIDI | MIDI IN, T1–T4 CHANNEL, AUTO SELECT, SCREEN WAKE, LEARN CLEAR |
| SYSTEM | USB SERIAL, RESTORE LAST, HELP, 2ND CORE (ab Werk ON; OFF: nur ein Kern), CLEAR ALL, CALIBRATION, INFO, ABOUT |

Jede Spur hat ihre eigene Farbe (D1..D8 von Rot bis Cyan, S1..S3 Blau, Violett, Pink): Die Farbe der gewählten Spur zeigen das Spur-Badge, der gerade gedrehte Regler, der Cursor und die laufenden Punkte; die Kacheln in der Leiste und die klingenden Kacheln auf HOME zeigen jeweils ihre eigene. Auf MONO (Schwarz-Weiß) bleibt die Akzentfarbe der Palette. Die ENV-Seiten (Synth und Drums) zeigen einen Punkt, der beim Spielen über die Hüllkurve läuft.

**INFO** zeigt die Firmware-Version (v0.9.<Build-Nummer>: Die Nummer steigt mit jeder Änderung), die USB-Verbindung,
die CPU-Last und AUDIO: wie lange der letzte Audio-Block zum Rechnen brauchte und der längste bisher (in µs, von 2902
pro Block). Im Browser-Emulator stehen dort „EMU“: Seine Uhr ist simuliert, er kann die Rechenzeit des Chips nicht messen.

**ABOUT** zeigt die Version, einen QR-Code zum Phreak-Repository und, mit PRESETS weitergeblättert, alle Credits.

---

## 20. Tipps für Dub Techno

- **Klassischer Chord-Stab:** STAB > DUB CHRD, CHRD MIN7 oder MIN9, kurze ENV (DEC niedrig, SUS 0), Delay-Send hoch,
  DLY TIME 1/8D, FDBK 70–90, DLY 2 PING, LOCUT 40, SAT 30, REVERB HALL mit PRE 30.
- **Bewegung:** LFO 2 langsam (SYNC 4BAR) auf CUTOFF, LFO 3 als S&H leicht auf F.ENV.
- **Throws:** FX halten + E5 (ECHO THROW) am Taktende; oder LFO halten, Delay-Send hochdrehen, loslassen.
- **Pumpen:** KICK mit DUCK 50, D.REL 50, Pads und Akkorde auf den anderen Spuren.
- **Endlose Flächen:** REVERB 2 FREEZE ON auf einem Akkord, dann darüber spielen.
- **Delay in Eigenschwingung:** FDBK 110–120 mit SAT 40–60 und etwas WOW; zurücknehmen, bevor es zu laut wird.

---

## 21. Fehlersuche

| Problem | Was tun |
|---|---|
| Kicks kaum hörbar | FREQ zu tief für Kopfhörer / Lautsprecher: FREQ höher (ab G1); MENU > AUDIO > SPEAKER EQ |
| Kick-Ausklang abgeschnitten | Zu viele Stimmen belegt (12 gemeinsam): weniger Akkordtöne auf anderen Spuren |
| Regler tun auf einer Seite nichts | Aktionsseite: Die Regler wählen aus, OCT+ führt aus |
| Tasten spielen nichts | Ein Layer ist offen (durch Doppeltippen gesperrt): seine Taste tippen |
| Kein Ton über MIDI | MENU > MIDI > MIDI IN: Kanal-Routing prüfen |
| Controller lernt einen Regler nicht | Den Regler am FM-1 drehen, während der Controller im Learn-Modus ist (Phreak sendet die CC) |
| Aufnahme startet nicht | REC auf SEQ > STEP schaltet die Step-Aufnahme scharf; auf anderen Seiten nimmt es live auf |
| Das Display bleibt nach einer Installation schwarz | Eine Minute warten, dann den FM-1 aus- und wieder einschalten |
| FM-1 startet auch danach nicht | Noch einmal installieren, falls der Installer ihn noch findet (ein abgebrochenes Update geht weiter); sonst Rettung mit dem FM-1 Transporter oder mit „Unbrick“ im FM1 Buddy |

---

## 22. Credits und Lizenz

Phreak © 2026 Phreak-o-Mat, basierend auf Felucca © 2026 Leo Kuroshita, Hügelton Instruments. Freie Software unter
GPL-3.0-only; die Engines von Phreak (STAB, CMPLX, KICK, das Voice-Filter) stehen unter MIT. Alle Credits in
[CREDITS.md](../CREDITS.md) und [LICENSING.md](../LICENSING.md), auf dem Gerät unter MENU > SYSTEM > ABOUT.

Phreak ist ein unabhängiges Projekt, nicht von Hügelton Instruments oder M-VAVE gemacht, unterstützt oder empfohlen.
M-VAVE und FM-1 sind Marken ihrer jeweiligen Inhaber.
