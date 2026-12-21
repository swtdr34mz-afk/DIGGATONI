/* SPDX-License-Identifier: AGPL-3.0-or-later (a port of RIFT's JUNCTION; used in DIGGATONI with the author's permission)
 * JUNCTION by de_patterning (RIFT firmware for the Digitone II, De-Pattern/DN2-Rift, src/dnfw/junction/live.py): drums
 * from a charge network a trig injects into: nodes hold charge, edges are reactive branches with threshold junctions
 * (hysteresis), DROP lets the branches' rates follow the stored energy; HAT, SNARE, CLAP and CYMBAL add a metal,
 * noise, hands or plunk layer. Page 1 TYPE TUNE PNCH DEC and the type's own four, page 2 the type's circuit, page 3
 * QNTY POL PULS SLEW MORPH LAYER MEM DIFF, page 4 TOPO INJ JUNC PICK PITCH RAIL QUAL BEHV.
 * Operation for operation in float32 (tests/rift_junction_test, bit for bit). 48 kHz, blocks of 32. */
#pragma once
#include <cstdint>

namespace rift
{
namespace junction
{
constexpr int SUB = 32, N_MAX = 8, E_MAX = 12, M_OSC = 6;
const char *ctlName(int type, int i);   /* the knob's name on this TYPE's pages */
int ctlDefault(int i);
const char *ctlText(int i, int v);      /* TYPE and page 4's choices */
int typeOf(int knob);

struct Hit {
    int ti = 0, E = 0, N = 0;
    int ea[E_MAX], eb[E_MAX];
    float rate[E_MAX], drop[E_MAX], damp[E_MAX], th[E_MAX], tl[E_MAX], tr[E_MAX], jit[E_MAX], pj[E_MAX];
    int diode[E_MAX];
    float sh[N_MAX], inj[N_MAX], pv[N_MAX];
    int ilen = 2, trans = 0;
    float wInj = 0, pf = 0, sat = 1, nSat = 1, bias = 0, mem = 0, gain = 1;
    bool hlf = false, metal = false, layer = false, mosc = false;
    int hold = 1, ns = 0, st[4] = {0, 0, 0, 0}, crush = 1, qn = M_OSC;
    float ha1 = 0, ha2 = 0, bb = 0, ba1 = 0, ba2 = 0, ng = 0, hw = 0, bw = 0, gb = 0;
    float menv0 = 1, fk = 0, sfin = 0, sg[4] = {0, 0, 0, 0};
    float mgs = 0, mgn = 0, mk = 0, minc[M_OSC] = {}, mph[M_OSC] = {};
    float slw = 0, msw = 0, dw = 0, rmx = 0, qa = 0, qg = 0;
    void make(const int *kn, float note, float vel);
};

class Voice
{
  public:
    explicit Voice(int slot = 0) : rng(0x2545F491u + (uint32_t)slot), mrng(0x6C8E9CF5u + (uint32_t)slot) {}
    void block(const int *kn, bool trig, float note, float vel, float *out);

  private:
    void trigger(const int *kn, float note, float vel);
    void coefs();
    uint32_t rng, mrng;
    bool on = false, fixc = false, mon = false, mnq = false;
    float v[N_MAX] = {}, j[E_MAX] = {};
    int cond[E_MAX] = {};
    float dcx = 0, dcy = 0;
    Hit h;
    int n = 0;
    float e0 = 0, cc[E_MAX] = {}, ss[E_MAX] = {};
    float mph[M_OSC] = {}, menv = 0, mf[8] = {}, fenv = 0, mz = 0, sly = 0, xl = 0, np[4] = {}, chx = 0;
    int si = 0, hc = 0, chc = 0;
};
}
}
