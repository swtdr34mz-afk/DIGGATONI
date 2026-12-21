/* SPDX-License-Identifier: AGPL-3.0-or-later (a port of RIFT's ORGAN; used in DIGGATONI with the author's permission)
 * ORGAN by de_patterning (RIFT firmware for the Digitone II, De-Pattern/DN2-Rift, src/dnfw/organ/live.py; its pipes
 * from Ravel's rv_organ.h), ported to C++ for DIGGATONI operation for operation in float32 (tests/rift_organ_test).
 *
 * A pipe organ: five stops (FLUTE .. TRUMPET), seven ranks and a celeste, speech, chiff, wind, tremulant; page 3 the
 * percussion, key click, mixture and rotor; page 4 the jet's breath, the voice break and the edge. 48 kHz, blocks
 * of 32; the 32 controls are the SYN pages' knobs, 0..127 (STOP: its option of 5). */
#pragma once
#include <cstdint>

namespace rift
{
namespace organ
{
constexpr int SUB = 32;

const char *ctlName(int i);
int ctlDefault(int i);
const char *stopName(int knob);

struct SVF {
    float ic1 = 0, ic2 = 0, g = 0, k = 0, a1 = 0, a2 = 0, a3 = 0;
    void set(float hz, float q);
    float tickBp(float x);
};

struct Organ {
    float ph[8], dly[8], cents[8];
    float t = 0, chiff = 0, airLp = 0, wind = 0, windV = 0, tremPh = 0;
    SVF ch, ed;
    uint32_t ns = 0, kns = 0, jns = 0, rng = 0;
    float pe = 0, pph = 0, kc = 0, kprev = 0, rph = 0, rhz = 0, rlp = 0, celG = 0, rs = 0;
    float mph[2] = {0, 0};
    float pvel = 1;
    float jv1 = 0, jv2 = 0, bk = 0, hph = 0, blp = 0, lflp = 1, j = 0, press = 0, dep = 0, tot = 0;
    void init(uint32_t rng);
    void note(const float *e, float vel);
    void render(const float *e, float f, float *out);
    void post(float *y, const float *e, float f);
};

class Voice
{
  public:
    explicit Voice(int slot = 0) : slot(slot) {}
    /* a block: the knobs (0..127), a trig with its note and velocity (0..127) */
    void block(const int *knobs, bool trig, float note, int vel, float *out);
    void clear() { on = pending = fading = false; hasOrg = false; }

  private:
    void check(float *y);
    int slot;
    bool on = false, pending = false, fading = false, hasOrg = false;
    float pnote = 0, pvel = 1, f = 0;
    Organ org;
};
}
}
