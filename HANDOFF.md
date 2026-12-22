# HANDOFF - DIGGATONI (in the spirit of the Digitone II)

## 22.12.2026: unabhängige Prüfung (Branch `standard-check`)
- Neu: `DG_STANDARDTEST=1 DiggatoniShot x.png` prüft das echte Plugin (Start = INIT, Projekt-Rückkehr, Stille, CPU, Fenster, Gesten, Tooltips). Läuft in der CI (Job `standard`) zusammen mit MANUALTEST und KITTEST.
- Behoben: Rechtsklick in SOUND, Automations-Gesten, ALGO-Anzeige FM DRUM, SONG-Tooltip, Tooltips für Transport/Pfeile/Steps, Speicher im Audio-Thread, ?/Ko-fi mittig, Panel-Bild unter Windows.
- Der SONG-Text steht auch im Manual (Homepage) noch vertauscht: dort ändern, sonst kommt er beim nächsten `tips.py` zurück.
- Entschieden 22.12.: FUNC leuchtet nur, wenn an; Aufdrucke umbenannt (Mono/Poly, Compressor, Track Volume, MIDI Info); Sticker bleibt an der Display-Ecke, nie auf dem Display (Schnitt am Rahmen in `makeBackground`).
- Manual-Bilder und -Texte auf der Homepage beim Release nachziehen.
- Nächster Schritt: Freigabe, main mit PR #5 hineinmischen, dann `hold` vom PR nehmen.

## 22.12.2026: Bugs bei der Wiedergabe (nach 1.1)
- Sequencer: Blöcke schließen nahtlos an (`Engine::process`: eigene Uhr `clock`, folgt dem Host weich; vorher doppelte/fehlende Trigs an Blockgrenzen). Test mit vier Host-Arten.
- MONO-Klick weg (Ausklang der übernommenen Stimme), CPU etwa halbiert (`Voice::Memo`, Filter-Koeffizient alle 8 Samples).
- 1.3: DAW-Loop, die mitten im Puffer umspringt, spielte Schritt 1 doppelt (Uhr läuft jetzt modulo Loop weiter).
- Prüfungen vor jedem Release: `DG_MANUALTEST=1 DiggatoniShot x.png` (Handbuch, 363 Punkte), `DG_KITTEST=1`, `tools/soak.cpp` (Zufall, mit ASan).
- Neu: Trig-Conditions/Retrig je Step (TRIG-Seite bei gehaltenem Step, SEQ-Rechtsklick), CC 74, Rampen auf allen Pegeln, PAN live.
- Verdacht: HERZRASEN und ENDEGELÄNDE haben dieselbe Block-Rechnung im Sequencer (noch nicht geprüft).


## Stand 21.12.2026 spätabends: FM TONE neu (nur diese Maschine)
- `dsp/FmTone.h` neu geschrieben nach dem gemessenen Verhalten des DN2. Vergleich mit dem echten DSP-Code: 34 Einstellungen, im Mittel 0,4 dB Terzabstand (Ausnahme: hohes FDBK = Rauschen). Vergleich mit der C0PYC4T-Aufnahme: 24 Zufallsklänge 2,1 dB (vorher 23,5); gleiche Einstellung 3,9 dB, der DN2 gegen sich selbst 4,4 dB (freie Phasen).
- WICHTIG für die anderen Maschinen: Die CCs der Aufnahme sind Rohwerte (HARM und OFFSET: Mitte 63, nicht 64; Ratios: Listenplatz, geklemmt). `tools/dn2/export.py` rechnet das jetzt richtig.
- Anschlag und Lautstärke aller vier Maschinen nach der Aufnahme eingestellt.
- Akkorde kratzten: Ausgangsschutz (Limiter) schaut jetzt 1,5 ms voraus (Latenz gemeldet), 6 dB mehr Luft. SEQ-Ansicht: Vierergruppen farbig/grau.
- Offen: FM DRUM, SWARMER, WAVETONE auf dieselbe Weise, einzeln, erst nach Freigabe. Release freigegeben am 21.12.2026 (1.1).


## Stand (21.12.2026, morgens)

- Repo swtdr34mz-afk/DIGGATONI (vorher TONIDUFERZ, GitHub leitet um).
- `main`: nur Workflows (build, automerge, auto-release mit 0.0.0-Schutz), VERSION 0.0.0, CHANGES.md, FUNDING.yml.
  Plugin-Code: `DgTn`, auval `aumu DgTn Swtd`, Artefakte `Diggatoni_artefacts` (CMake-Target muss `Diggatoni` heißen).
- Branch `engine`: Klang-Engine ohne JUCE (`dsp/Voice.h/.cpp`), Demo-Render `tools/render_voice.cpp`
  (`g++ -O2 -std=c++17 dsp/Voice.cpp tools/render_voice.cpp -o rv && ./rv out/` - 13 Patches, prüft NaN/Pegel/Ausklingen).
  - Maschinen: FM TONE (4 Operatoren, 8 eigene Algorithmen mit X/Y + MIX, Ratio-Listen, HARM, DTUN, FDBK, A/B-Hüllkurven,
    Delay/Trig/Phase-Reset, Offsets, Keytrack), FM DRUM (Body mit Sweep, A/B-Modulatoren, Fold, Noise mit Base-Width,
    Grain, Ring-Mod, 4 Transienten), WAVETONE (2 Oszillatoren, 4 Tables, PD, Ring/Ring fixed/Sync, Drift, Noise
    Grain/Tuned/S&H), SWARMER (Main + 6er-Schwarm, ANIM, Noise-Mod).
  - Filter-Maschinen: MULTI-MODE, LOWPASS 4, LEGACY LP/HP, COMB-, COMB+, EQ; Filter-ADSR mit Delay, Keytrack, Base-Width
    pre/post; Amp AHD/ADSR; Overdrive, SRR, Bit-Reduktion je pre/post; Pan, Vol.
  - Knöpfe: SYN-Seiten 1-4 = Index 0..31 (Belegung wie das Handbuch, Anhang A), danach `VoiceParam`.
- C0PYC4T PR #51: Gerät ELEKTRON DIGITONE II + MACHINE SCAN (DEEP SCAN). Der DN2 wird aufgenommen (NORMAL ~2 Std).
  CC-Karte aus dem Handbuch Anhang C; Seite-3/4-Belegung mit 7 Knöpfen geraten (A..G in Handbuch-Reihenfolge).

## Stand (21.12.2026, Gerüst)
- Branch `engine`, Entwurfs-PR (geht nicht raus, solange Entwurf): Plugin-Hülle steht und baut.
  - `dsp/Params.*`: 16 Spuren x NTP (SYN 32, Voice-Knöpfe in VoiceParam-Reihenfolge, Sends, 3 LFOs, MACH/FMACH/POLY/Trig-Defaults/PORT) + Globals (Delay, Reverb, Chorus, Kompressor, Overdrive, Swing, Tempo, Accent, Volume).
  - `dsp/Engine.*`: Stimmen-Pool 64, POLY-Spur bis 16 (MONO/POLY, Portamento-Glide), Sequencer aus HERZRASEN (Bedingungen, Locks, trigless Locks, Retrigs, Micro, Slides, Swing, Speed), 16 Patterns, Pattern-Text, LFOs (FREE/TRIG/HOLD/ONE/HALF, Fade), Chorus -> Delay -> Reverb, Kompressor, Master-OD, Gehörschutz (-3 dBFS, DC, NaN).
  - `src/`: Processor (Host-Parameter mit Anzeigetext, MIDI-Kanal n = Spur n, Host-Transport oder eigenes PLAY, State mit Patterns, Maschinenwechsel setzt SYN auf INIT) + vorläufige Testseite (PLAY, Spuren, 16 Steps, Maschine).
  - Tests: `tests/engine_tests.cpp` (38 Checks), `tools/render_demo.cpp` (16 Takte Groove), `tools/render_voice.cpp`.
  - Lokal bauen: JUCE 8.0.15 nach /tmp/juce, `cmake -S . -B build -G Ninja -DDG_JUCE_DIR=/tmp/juce -DDG_LOCAL_TEST=ON` (braucht libxrandr/xinerama/xcursor/asound-dev).

## Stand (21.12.2026, Panel v5)
- Panel v5: Positionen und Größen aus einer geraden Draufsicht (788 x 650 px = 215 x 176 mm, L::P rechnet um), Beschriftung PRINT 1.75 wie am Gerät.
- Panel v4: alle Tasten im DN2-Raster (L::trigCol / L::col, linke Spalte gleich verteilt), Tastengrößen nach Hardware (Trig 82x92, klein 72x60, Transport 110x62), Icons statt Text (Pfeile, Keyboard, Perform, Arp, Note, +/-). FUNC in Tomatenorange (so gewählt).
- `src/ui/Panel.*`: DN2-Format 1290 x 1056 (= 215 x 176 mm), Positionen aus der Thomann-Draufsicht abgemessen (L::P(x,y) rechnet Fotopixel in Panel-Einheiten um), Tasten wie im DN2-Handbuch 3.1 (PRESET, SETUP, VOICE, TEMPO, NO, YES, TRK, PTN, SONG, KEYB, REC/PLAY/STOP, FUNC, Pfeile, PAGE, ARP, -/+, NOTE, LEVEL/DATA), HERZRASEN-Look (Teile aus HERZRASEN: Knob, Encoder, Key, StepKey, Display, Glas,
  Hintergrund; Render/Art unverändert kopiert), eine Leuchtfarbe Tomatenorange (GLOW 0xffff6a2c), Rigatoni im Glas.
  Seiten TRIG, SYN1-4, FLTR1-2, AMP, FX, LFO1-3, FUNC+FX: DELAY/REVERB/CHORUS, FUNC+MOD: COMP. TRK/MUTE/KEYB rasten ein,
  RTRG, FILL, Trig-Key klicken = Trig, Rechtsklick/lang = Lock-Step (Encoder schreiben Locks, Pfeile Note/Micro),
  FUNC+REC/PLAY/STOP = Copy/Clear/Paste Spur, FUNC+PAGE = Länge, PTN = nächstes Pattern, TAP.
- Editor: Bar (Name, Hinweis, Ko-fi, SIZE A-/A+), Größe gespeichert (WindowSize, Ordner DIGGATONI), Section-Zoom-Driver (noch ohne Sektionen).
- `tools/snapshot.cpp` (-DDG_SNAPSHOT=ON): PNG + Überlappungs-Check.
- DN2-Aufnahme 21.12. (C0PYC4T 2.1, NORMAL+DEEP SCAN, profile.json auf dem Aufnahme-PC: Desktop\MY ELEKTRON DIGITONE II 2026-12-21 08-45). Vergleich: tools/dn2match.cpp (mit C0PYC4T-Analyse) + tools/dn2/*.py. Befund: DN2 nimmt gestufte Regler per CC als Index (RATIO C: CC 0..18 = 0.25..16, darüber Anschlag) – C0PYC4T hat Ratios als stufenlos gesendet, FM TONE lief dadurch fast immer mit C=16; Ratio-/Tune-/Wave-Regler müssen neu aufgenommen werden.
- Lichter: Farbmischung DEEP SEA (Türkis, Blau, Violett, Lime) mit Glitches, gewählt 21.12.
- Logo: gezeichneter Schriftzug mit Rigatoni im Stil des DN2-Handbuch-Covers (tools/logo.py -> res/logo.png, wie das MATRATZE-Logo), unter dem Display-Glas.
- SOUND-Ansicht (src/ui/Sound.*: alle Regler einer Spur, 16 Gruppen, Locks per Rechtsklick auf Step, Klick auf SYN-1-/FILTER-1-Titel = Maschine/Filter wählen) und SEQ-Ansicht (src/ui/Seq.*: 16 Spuren x 16 Steps, Velocity per Ziehen, Rechtsklick-Menüs, Mute, Seiten, Patterns) gebaut; Look in src/ui/Lcd.h; Ansicht wird gespeichert (uiView), Snapshot mit DG_VIEW=1/2.
- Fehlt noch vor Release: ?-Knopf + Tooltips + Manual,
  Presets (Init + 3 SIGNATURE) mit Dropdown, Section Zoom, Live-Rec, Song/Chain, Mac-Icon, Homepage-Karte.

## KIT-Modus (21.12.2026, abends)
- Jedes Pattern hat sein eigenes Kit (alle Track-Parameter + FX). Beim Patternwechsel wird das alte gemerkt, das neue geladen (processBlock-Ende, `kitVals`/`kitHas`), der Host bekommt die Werte über `kitToHost` im Timer.
- PERFORM KIT (FUNC+PRESET/KIT oder KIT-Menü): Sounds bleiben beim Patternwechsel; OLED zeigt ein blinkendes P statt ':'.
- KIT-Knopf oben: INIT KIT, eigene Kits (Documents/swtdr34mz/DIGGATONI/Kits, Unterordner = Kategorie, .dgkit), Speichern, Import, Ordner öffnen.
- Test: `DG_KITTEST=1 DiggatoniShot x.png` (Kit je Pattern, PERFORM, Speichern im Projekt).

## Offene Punkte

1. (erledigt bis auf Song-Modus, Chains, Live-Rec, Presets) Gerüst.
2. Panel: DN2-Layout im HERZRASEN-Look ("Infos für die GUI aus HERZRASEN holen"), Ansichten PANEL | SOUND | SEQ,
   Vorschau zuerst zeigen. Ko-fi- und ?-Knopf, Section Zoom, Fenstergröße, Tooltips/Manual.
3. Nach den DN2-Aufnahmen: Engine abstimmen (Ratio-Listen, Algorithmen, Hüllkurven-Zeiten, HARM-Formen).
4. Danach: die beiden Firmwares von de_patterning (DN2mod, RIFT) als Umschalter - erst die Original-Version fertig.
5. Release: erste Notiz mit `[major]` (wird 1.0), Homepage-Karte, Manual, SIGNATURE-Presets (3: Poly, Pad, Bass).

## Nächster Schritt
- Feedback zum Panel-Bild (DIGGATONI-panel-v5.png) einarbeiten, dann SOUND/SEQ-Ansicht, ?/Tooltips/Manual, Presets.

## DN2 firmware tables (21.12.2026)
- Tool: de_patterning's De-Pattern/DN2-Rift (`src/dnfw`: syx transport -> ELE3 container -> aPLib). Script idea: decode, `ele3.parse`, `section.unpack()`; the CLI itself needs Machinedrum files, use the modules directly. Firmware files never go into this repo, only derived numbers.
- OS 1.11 and 1.12: section 7 (SHARC DSP image, 836,956 B) byte-identical -> sound engine the same; RIFT builds on 1.11.
- Found at blob 0xa7ac (float32 LE): RATIO C 19 steps, RATIO A/B 36 steps -> now in dsp/Voice.cpp, test in engine_tests. RATIO B = B1:B2 pair (36x36, B2 wraps); its CC mapping still to confirm with the 2.2 recording.
- Many more float tables in the blob (wave data before 0xa7ac, curves after, filter coefficient sets 0x3b72c..0x5b3f0); to be assigned by comparing with the recording.

## RIFT (de_patterning's firmware) in DIGGATONI (21.12.2026)
- Permission: de_patterning said OK on Discord (21.12.2026) to port RIFT's engines into DIGGATONI with credit (GUI + manual + homepage). Ported files carry an AGPL notice plus "used with the author's permission".
- Global param OS (MASTER group in SOUND): STOCK | RIFT. RIFT shows the RIFT machines in the MACHINE menu (section "RIFT - by de_patterning").
- JUNCTION done (21.12.2026): dsp/rift/Junction.{h,cpp} + JunctionTables.h (live.CT etc.), 30 cases bit for bit incl. layers and retrig fade. Knob names are generic (O1..O4, E1..E8); TODO: show the TYPE's own names (junction::ctlName(type, i)) on the panel/SOUND view.
- CONTOUR, SPALL, STRATA done (21.12.2026): dsp/rift/{Contour,Spall,Strata}.{h,cpp} (+ StrataTables.h), 26/24/24 cases bit for bit; CONTOUR and SPALL use SYN pages 1-2 (16 knobs), STRATA pages 1-3.
- ORGAN done (21.12.2026): dsp/rift/Organ.{h,cpp} + OrganTables.h (Ravel pipes from organ/tables.json), 16 cases bit for bit incl. a steal; tests/rift_organ_test. STOP knob shows the stop.
- LIGATURE done (21.12.2026): dsp/rift/Ligature.{h,cpp}, the 13 factory patches (no user wiring table yet: WEFT editor would be a later UI job), 26 cases bit for bit, tests/rift_ligature_test. PATCH knob shows the patch name. TICK uses 120 BPM until the host tempo is wired in.
- SILT done (21.12.2026): dsp/rift/Silt.{h,cpp}, 64 cases bit for bit (every MAT x GEST + 24 random), tests/rift_silt_test; its 48 KB lines live in a unique_ptr made in Voice::prepare; LOOP uses 120 BPM until the host tempo is wired in.
- FASCIA done: dsp/rift/Fascia.{h,cpp} = live.py operation for operation (no FMA: -ffp-contract=off / pragma). tests/rift_fascia_test: 70 cases (30 audition + 40 random, half with moving controls) bit for bit vs RIFT (hashes in tests/rift_fascia_ref.h; regenerate with tools/rift/ref_fascia.py + ref_to_header.py, needs the DN2-Rift repo + numpy/scipy). In Voice: machine M_FASCIA, 48 kHz blocks read linearly at the host rate, level x1.4 (calibrate later).
- Not ported: CHORUS (an FX track: other tracks routed through the Monomachine chorus as a SHARC DSL program, mfx2.chorus + perc.dsl; needs track routing in the engine first). PLATEAU, CONTACT: pulled by de_patterning. Sample machines: need Machinedrum/DT2 ROMs.
- Next for RIFT: level match of the 8 machines against the stock ones (now rough factors in Voice::sourceTick), host tempo for SILT LOOP / LIGATURE TICK, JUNCTION's per-type knob names, then the GUI: de_patterning's credit and the water-drop sticker top right.
- GUI todo when RIFT is in: de_patterning's credit on the panel, and the water-drop sticker top right (an insider between the owner and de_patterning; draw our own vinyl-sticker drop, do not copy the emoji image).

## C0PYC4T 2.2 QUICK recording vs the engine (21.12.2026, 10-54 folder, 2409 steps)
- Pipeline: tools/dn2/export.py (profile -> steps.txt), /tmp/dn2match (g++ with -I c0pyc4t/core, all dsp + rift sources), tools/dn2/compare.py (DN2_PROFILE env).
- Levels (ours minus DN2, median): FM TONE +13.4, FM DRUM +9.9, WAVETONE +18.2, SWARMER +13.0 dB, spread only ~2 dB -> per-machine trims are reliable (do after the timbre fixes).
- Timbre is the big gap:
  - FM TONE far too dark (centroid 2.8 oct low): at LEV 64 the DN2 has harmonics to 12+ at -40 dB, ours stops at h3. Index scale (k^2*7) too low and/or the B branch too quiet in algo 0.
  - RATIO knobs: the DN2 does NOT take the CC as the step index (C 0..16 sounds the same). Centroid changes in ~16-CC plateaus; mapping still unclear. Spread mapping (STEPS={}) gives no better FM TONE match than index mapping -> the index scale dominates first.
  - WAVETONE: WAVE 1 sweep (table 0, PD 64) is a smooth morph; wave 0 already has h2 -15, h3 -24 (ours near sine, h2 -46). Measured spectra per WAVE value can build the table directly.
  - FM DRUM reference: DN2 nearly a sine (h2 -52), ours h2 dominant (+27 dB over h1).
  - SWARMER closest (harm dist 6.4 dB).
- RIFT research notes worth reading for stock tables: /tmp/rift/docs (w5-tables, waverider-*, sharc-voice-path, data-sections).

### First calibration pass (21.12.2026) - band distance to the DN2 (third-octave shape, dB; lower is better)
| machine | before | after |
|---|---|---|
| FM TONE | 8.0 (centroid -1.9 oct) | 6.4 (+0.6 oct) |
| WAVETONE | 5.3 | 2.2 |
| FM DRUM | 11.8 | 4.3 |
| SWARMER | 8.1 | 8.1 (untouched) |
Levels now within 0.1 dB of each other against the DN2 (FM TONE x0.35, WAVETONE x0.457, SWARMER x0.832, FM DRUM the reference).
- FM TONE: index = 14.9*LEV^3 (A), 34.6*LEV^3 (B); algo 1 (index 0): B1 heard directly (x2.32), LEV B only shapes it. Fitted with tools: /tmp/m2/fit.py style coordinate descent (DG_TUNE env, built with -DDG_TUNE). Other algorithms: same index curves, their direct/enveloped outputs NOT yet checked (only 8 ALGO steps in the recording).
- FM TONE ratios over CC: high-res parameters, the DN2 ignores most of their CC range (manual appendix C). At CC >= 3: C 1, A 1, B1 16, B2 16. export.py plays those and skips the ratio sweeps. SYN_DEF ratio A/B defaults fixed (were still on the old 24-step list).
- WAVETONE: PRIM from the measured WAVE sweep (dsp/Dn2Prim.h, tools/dn2/prim_table.py; 128 frames x 7 band-limited copies, built once in Voice::prepare). TUNE 1/2 +-60 semitones (64 = note). RING: osc 2 modulates osc 1 (heard on LEV 1). SYNC: osc 2 restarts osc 1. NOISE GRAIN: CHAR thins (0 full); level 4*LEV^3.2.
- FM DRUM: TUNE = semitones from the note (64 = note, +-60), shown as +n. Modulation index x0.3 and its decays x0.02 (the DN2's is a click). Open: A END > 0 on the DN2 leaves a steady partial near 2 kHz (A at ratio 16?), A RATIO is continuous on the DN2 (centroid 131 -> 1012 Hz over the CC range), FOLD.
- RIFT levels are still the old guesses relative to the stock machines (FM TONE got 9 dB quieter): needs a RIFT recording.
- Next: SWARMER (TUNE 100 % far off: DN2 a clean partial at 2 kHz, ours broadband), FM TONE other algorithms + HARM, FM DRUM A RATIO/END/FOLD, WAVETONE's broadband floor on the DN2 (-60 dB hiss/aliasing).

### RIFT levels and voices (21.12.2026)
- RIFT machines set level with the measured stock ones by loudness: tools/levelmatch.cpp (K-weighted, loudest 400 ms, defaults + 16 variations on 4 notes). Gains: FASCIA 4.1 (loudness says 6.4, held back so its loud sounds stay under 0 dB), SILT 1.72, LIGATURE 1.51, ORGAN 1.25, CONTOUR 0.74, SPALL 2.7 (loudness says 12.6, wide range), STRATA 0.53, JUNCTION 3.26. A RIFT recording from a DN2 would replace these.
- Voices: OS STOCK 16 a track / 64 in all (as before); OS RIFT 32 a track / 256 in all (NVOICE 256, Engine ~11 MB, on the heap). Tests in engine_tests. One voice costs 0.3..2 % of a core (SWARMER the dearest).
- de_patterning's engines carry his DN2 cost cuts in their DSP (e.g. FASCIA: TWINS = 8 of 16 modes). Lifting them changes the sound and leaves bit-exactness: only with de_patterning, as a separate "HQ" step.

### Before 1.0 (21.12.2026, afternoon)
- Done: pattern change at the pattern's end, chains (PTN + several trigs), SONG mode (SONG edit: trigs add rows, NO undo, YES / FUNC+SONG play), LIVE RECORDING (notes + knob moves of the selected track, micro timing, length), arpeggiator (ARP key: MODE SPD RNG N.LEN LEN, 16 offsets; not in the SOUND view - no room), sounds (INIT + 3 SIGNATURE, own .dgsnd in Documents/swtdr34mz/DIGGATONI/Presets, top bar < name > SAVE, import), welcome card, ? button + tooltips (src/TipsText.h from the manual: tools/manuals/tips.py diggatoni), README with RIFT + AGPL, dsp/rift/LICENSE-AGPL-3.0.
- Homepage: PR #244 on swtdr34mz-afk.github.io (branch diggatoni: card with the RIFT credit, manual, manuals index) - merge only once the 1.0 release has all platform files.
- Release: PR #1 ready + label mac; CHANGES has the [major] note (-> 1.0).
- Open after 1.0: SWARMER calibration, FM TONE algos 2-8 + HARM, FM DRUM A RATIO/END/FOLD, RIFT levels from a RIFT recording, host tempo for SILT LOOP / LIGATURE TICK, JUNCTION knob names, CHORUS (RIFT FX track), ARP in the SOUND view.

### Check before 1.0 (21.12.2026, after HERZRASEN's bug list)
- HERZRASEN's fixes checked here: amp decay/hold (DN2: HOLD only in AHD - right), counted gestures (knob wheel now gestureTouch), click on a key's edge (hitTest already), mutes saved (now with the track selected), save dialog closes, LFO destination text (unnamed SYN slots now "SYN2C"), static MSVC runtime, JUCE 8.0.15.
- Every printed FUNC function now does what is printed (KB Setup, Bank, Song Edit on FUNC+SONG, Perform key = the sound list / FUNC: save, Save Proj, Unison = VOICE, Quantize, Machine, Setup = filter machine, Sequencer = length/speed, Send FX, Mixer = compressor page, Save/Reload on YES/NO, Trig Mode on FUNC+up/down, uTime on FUNC+left/right).
- Dead-knob scan (/tmp/deadknobs.cpp: every SYN/FLTR/AMP/FX knob moved, every machine): only context-dependent ones (noise knobs at NOISE LEV 0, osc 2 at LEV 2 0, B knobs at B MOD 0, routings with their effect off).
- RIFT against de_patterning's repo (071ec70): page layouts = machines.PAGES (names shortened to 4-5 letters), defaults = machines.DEFAULTS (FASCIA's init fixed to the vibraphone), menu order = RIFT's MACHINE SEL (FASCIA ORGAN SILT LIGATURE CONTOUR SPALL STRATA, JUNCTION in its own section). DIGIDRUM is gone in RIFT (JUNCTION took its slot), PLATEAU/CONTACT pulled, CHORUS (FX) and the sample machines not here.
- Sounds: loading one keeps its SYN knobs (keepSyn: the machine-change reset no longer overwrites them).

## 21.12.2026 evening: init sounds against the maintainer's DN2 WAVs (uploads FM_TONE.wav, SW.wav, TRANS.wav)
- FM TONE init on the DN2 = bare sine (LEV A/B 0); algorithms rewritten from manual B.3 drawings; level x0.56.
- SWARMER init: MAIN saw, level x0.30; harmonic shape within ~2 dB of the DN2.
- Amp DEC/REL: tau = 14.5 ms * 165.5^((x-0.189)/0.811) (REL 24 = -60 dB in ~100 ms as recorded).
- Open: FM DRUM transients (TRANS.wav: ~31 hit types, ours has 4 synthetic); WAVETONE and FM DRUM init vs recordings.
- FM DRUM transients: dsp/Transient.h + generated dsp/Dn2Trans.h (tools/trans/analyze.py <TRANS.wav> <repo>, harness tools/trans/synth.cpp; mkdir /tmp/tr first). 31 stock (spectral dist ~1-4 dB, level exact) + 17 designs. TLEV linear, full = recorded level.

## Stand 21.12.2026 20:00 - DIGGATONI pausiert ("Dann lassen wir das")
- FM DRUM nach Gehör: nichts wie beim Original ausser TUNE; FDBK klingt komisch; GRAN (Seite 4) - nichts zu hören.
- Vor dem nächsten Anlauf: FM DRUM komplett gegen DN2-Aufnahmen kalibrieren (je Regler ein Sweep vom DN2 als WAV), nicht schätzen.
- Release v1.0 noch öffentlich (kommt auf Entwurf); Test-PR #2 bleibt auf hold.
