/* SPDX-License-Identifier: AGPL-3.0-or-later (a port of RIFT's LIGATURE; used in DIGGATONI with the author's permission)
 * LIGATURE by de_patterning (RIFT firmware for the Digitone II, De-Pattern/DN2-Rift, src/dnfw/ligature/live.py),
 * ported to C++ for DIGGATONI operation for operation in float32 (tests/rift_ligature_test, bit for bit).
 *
 * One voice from twelve small blocks (WEFT's kernels: PHASE, WAVE, SLOPE, CYCLE, SLEW, filters, math, FOLD, logic,
 * HOLD, modal SKIN and BAR, SAT, RUNGLER, IMPULSE, CREASE, TICK, ENV, VCA, CDIV, DUST, CHAOS, CRUSH, LISSA) wired as
 * one of the factory patches. Page 1: PATCH, TUNE, FINE, LFO1, LFO2, VSNS, DRIV, LEVL; pages 2-4: two settings a
 * block, each an offset from the patch's own value (64: as the patch made it). 48 kHz, blocks of 32. */
#pragma once
#include <cstdint>

namespace rift
{
namespace ligature
{
constexpr int SUB = 32;
constexpr int NB = 12;
constexpr int NM = 6;
constexpr int NCTL = 32;

const char *ctlName(int i);
int ctlDefault(int i);
const char *patchName(int knob);   /* PATCH's patch for a knob value */
int numPatches();

struct Block {
    float ph = 0, y = 0, prev = 0, prevb = 0, s1 = 0, s2 = 0, hold = 0, g2 = 0, d2 = 0;
    int st = 0;
    float z[2 * NM] = {};
};

class Voice
{
  public:
    explicit Voice(uint32_t seed = 1) { init(seed); }
    void init(uint32_t seed);
    void setBpm(float b) { bpm = b; }
    void note(float note, float vel);
    void off() { gate = 0.0f; }
    void block(const int *knobs, float *out);
    bool isOn() const { return on; }

  private:
    void reset();
    void run(int ty, Block &S, float x1, float x2, const float *pa, float ka, const float *pb, float kb, bool ac, bool bc,
             const float *trg, float gatev, float hz, float *yo);
    uint32_t rng = 1, rng2 = 1;
    bool on = false, trig = false;
    float gate = 0, noteN = 60, vel = 1;
    int quiet = 0;
    float lfo[2] = {0, 0};
    Block blk[NB];
    float buf[NB][SUB];
    int lastPatch = -1;
    float bpm = 120, pos = 0, pinc = 0;
};
}
}
