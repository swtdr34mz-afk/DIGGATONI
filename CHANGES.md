## Unreleased
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner the panel is only stretched, and drawn sharp again the moment you stop. <!-- no-announce -->

## 1.6
- Fix: the echo no longer chirps when its TIME is thrown from one end to the other, and the first echo after a program change is in tune at once. <!-- no-announce -->

## 1.5
- Fix: TAP and the tempo work while your DAW is stopped; while it plays, the DAW's tempo counts. <!-- no-announce -->
- The display's M and N are easier to read. <!-- no-announce -->

## 1.4
- Fixed: in the SOUND view a right click on a knob moved it instead of opening the DAW's menu (MIDI learn).
- Fixed: writing automation, a knob held still for a moment let go of its automation. It now stays held until you release the mouse.
- Fixed: FM DRUM's ALGO showed different numbers on the display and in the SOUND view. Both now read 1 to 4.
- Fixed: the SONG tooltip had its two functions swapped. REC, PLAY, STOP, the arrows and the steps have tooltips now.
- FUNC only lights up while it is on. Four prints on the panel now say what the control does: Mono/Poly, Compressor, Track Volume, MIDI Info.
- The sequencer no longer asks for memory while it plays.

## 1.3
- Fixed: with a loop in the DAW, step 1 played twice at some tempos and buffer sizes. <!-- no-announce -->

## 1.2
- Fixed: in many DAWs the sequencer played steps twice or skipped them, depending on tempo and buffer size. Every step now plays exactly once.
- Fixed: MONO tracks clicked when the next note came.
- About half the CPU load: full patterns with all sixteen tracks no longer crackle.
- Fixed: rare random clicks (or a crash) from the chorus and the delay.
- Fixed: steps while turning levels, chorus depth, compressor, reverb shelving, volume. PAN now moves notes that already sound, LFOs included.
- New: trig conditions and retrigs. Hold a step and open TRIG: NOTE, VEL, LEN, SLIDE, COND, RETRIG, its length and velocity, for that step alone. Also on a right click in the SEQ view.
- New: MIDI CC 74 moves the cutoff around its knob, on each track's channel.
- PAGE steps through the pages while it plays (held: FILL), + and - change a held step's note, TAP TEMPO works without FUNC, SYN skips empty pages, Shift + drag is fine too.

## 1.1
- FM TONE rebuilt from the ground up: algorithms, ratios, HARM, detune, feedback, envelopes, delays and key tracking follow the Digitone II's own curves, checked knob by knob. INIT is now the original's bare sine.
- Loud chords no longer crackle: more headroom and a smooth output guard.
- Velocity has the original's range on every machine, and the four stock machines sit at the original's levels against each other.
- FM DRUM: 48 transients instead of 4.
- Every track starts in POLY, with the original's INIT settings for amp and filter.
- New screen in the look of the original: pixel for pixel, with pictures for the knobs and envelopes drawn over the pages.
- SEQ view: the beats stand out - steps 1-4 and 9-12 in colour, 5-8 and 13-16 grey. Names are easier to read.

## 1.0
- First release: an FM groovebox in the spirit of the Digitone II – sixteen tracks, four machines (FM TONE, FM DRUM, WAVETONE, SWARMER) measured against the real one, six filter machines, three LFOs and an arpeggiator per track, the sequencer with trig conditions, parameter locks, retrigs, micro timing and slides, chains, song mode, live recording, delay, reverb, chorus and a compressor; INIT plus three SIGNATURE sounds, your own sounds in folders; kits: every pattern keeps its own sixteen sounds, PERFORM KIT keeps them across pattern changes, kits saved and loaded from the KIT menu. OS RIFT: the eight machines of RIFT by de_patterning, 32 voices a track.

