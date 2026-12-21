/* SPDX-License-Identifier: AGPL-3.0-or-later (a port of RIFT's STRATA; used in DIGGATONI with the author's permission)
 * STRATA by de_patterning (RIFT firmware for the Digitone II, De-Pattern/DN2-Rift, src/dnfw/strata/live.py): a cluster
 * of twelve partials that act on each other: SCAN through eight materials, MRPH/FLOW, COHE, SEED, BLUR, EROD.
 * SYN1 MATTER: SCAN SIZE DENS MASS COHE TURB EROD LEV; SYN2 SPECTRAL: MRPH BLUR TUNE SHFT FORM WARP BED RING;
 * SYN3 TIME: BRTH DETH SPRD FLOW SETL SEED DRV VELS. Operation for operation in float32 (tests/rift_strata_test). */
#pragma once
#include <cstdint>

namespace rift
{
namespace strata
{
constexpr int BLOCK = 32;
constexpr int N = 12;
const char *ctlName(int i);   /* 24 controls */
int ctlDefault(int i);
const char *matName(int knob);

class Voice
{
  public:
    explicit Voice(int slot = 0) : rng(0x2545F491u + (uint32_t)slot) {}
    void block(const int *k, float note, bool trig, int vel, float *out);

  private:
    void noteOn(int seedK, int vel);
    bool on = false;
    float ph[N] = {}, sp[N] = {}, amp[N] = {}, walk[N] = {}, lvl[N] = {}, off[N] = {}, mr[4][N] = {}, birth[N] = {};
    int cpl[N] = {};
    float ap[8] = {};
    float t = 0, flow = 0, se = 1, vel = 1;
    uint32_t rng, eseed = 0;
};
}
}
