# HANDOFF - DIGGATONI (in the spirit of the Digitone II)

## Stand (21.12.2026, morgens)

- Repo heißt auf GitHub noch TONIDUFERZ (Umbenennen in DIGGATONI: Tom). Code, Workflows und Namen sind schon DIGGATONI.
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
- C0PYC4T PR #51: Gerät ELEKTRON DIGITONE II + MACHINE SCAN (DEEP SCAN). Tom nimmt seinen DN2 auf (NORMAL ~2 Std).
  CC-Karte aus dem Handbuch Anhang C; Seite-3/4-Belegung mit 7 Knöpfen geraten (A..G in Handbuch-Reihenfolge).

## Offene Punkte

1. Plugin-Hülle: Params (16 Spuren x SYN 32 + FLTR/AMP/FX + 3 LFOs), Stimmen-Pool 16, Sequencer aus HERZRASEN
   (`dsp/Engine.*`: Step/TrackSeq/Pattern, Bedingungen, P-Locks, Retrigs, Micro, Slides, Song) übernehmen, Send-FX
   (Delay, Reverb, Chorus) + Kompressor, Gehörschutz.
2. Panel: DN2-Layout im HERZRASEN-Look (Tom: "Infos für die GUI aus HERZRASEN holen"), Ansichten PANEL | SOUND | SEQ,
   Vorschau zuerst Tom zeigen. Ko-fi- und ?-Knopf, Section Zoom, Fenstergröße, Tooltips/Manual.
3. Nach Toms DN2-Aufnahmen: Engine abstimmen (Ratio-Listen, Algorithmen, Hüllkurven-Zeiten, HARM-Formen).
4. Danach: die beiden Firmwares von Kenny (DN2mod, RIFT) als Umschalter - erst die Original-Version fertig.
5. Release: erste Notiz mit `[major]` (wird 1.0), Homepage-Karte, Manual, SIGNATURE-Presets (3: Poly, Pad, Bass).

## Nächster Schritt
- Tom hört `DIGGATONI-engine-demo.wav` (im Chat geschickt) und sagt, was klanglich nicht passt; dann Punkt 1.
