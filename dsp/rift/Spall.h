/* SPDX-License-Identifier: AGPL-3.0-or-later (a port of RIFT's SPALL; used in DIGGATONI with the author's permission)
 * SPALL by de_patterning (RIFT firmware for the Digitone II, De-Pattern/DN2-Rift, src/dnfw/spall/live.py): sound from
 * tiny events (clicks, dust, tonal grains, logic chips) on a stochastic clock, rung through two resonators.
 * Page 1 PARTICLES: TYPE SIZE DENS GAP EDGE CLMP MEM LEV; page 2 SURFACE: TUNE SPRD ALG FRQA FRQB RING COUP MIX.
 * Operation for operation in float32 (tests/rift_spall_test, bit for bit). 48 kHz, blocks of 32. */
#pragma once
#include <cstdint>

namespace rift
{
namespace spall
{
constexpr int BLOCK = 32;
const char *ctlName(int i);   /* 16 controls */
int ctlDefault(int i);
const char *ctlText(int i, int v);

struct Res {
    float a1 = 0, a2 = 0, c = 0, r2 = 0, g = 0;
    void set(float fc, float r);
    float operator()(float x);
};

class Voice
{
  public:
    explicit Voice(int slot = 0) : rng(0x2545F491u + (uint32_t)slot), seed(rng) {}
    void block(const int *k, float note, bool trig, float *out);

  private:
    void noteOn();
    void event(float sizeK);
    float bi();
    float u01();
    bool on = false;
    uint32_t rng, seed;
    float ph[6] = {};
    Res ra, rb;
    float clock = 0, env = 0, lp = 0, burst = 0, ticks = 0, scan = 0, age = 0, osc = 0, ek = 0;
};
}
}
