/* SPDX-License-Identifier: AGPL-3.0-or-later (a port of RIFT's SILT; used in DIGGATONI with the author's permission)
 * SILT by de_patterning (RIFT firmware for the Digitone II, De-Pattern/DN2-Rift, src/dnfw/silt/live.py), ported to
 * C++ for DIGGATONI operation for operation in float32 (tests/rift_silt_test holds it to RIFT's contract, bit for bit).
 *
 * A bowed, scraped or struck material (FIBER: a bowed waveguide; SILT: a grain-fed membrane; SKIN: a nonlinear
 * waveguide; FLUID: a dispersive line with bubbles) played by a gesture (BOW, SCRAPE, STACC, TREMO, SPICC, LEGNO,
 * GLISS, FRACT, SWELL, QUAKE), with up to eight filaments around it (SOLO, MASS, MASS-8, SWARM), a body and a
 * formant. 48 kHz, blocks of 32; the 32 controls are the SYN pages' knobs, 0..127 (page 4: options). */
#pragma once
#include <cstdint>

namespace rift
{
namespace silt
{
constexpr int SUB = 32;
constexpr int NBR = 2048;
constexpr int NSEC = 8;
constexpr int NSL = 1024;
constexpr int NCTL = 32;

const char *ctlName(int i);
int ctlDefault(int i);              /* RIFT's init, as knob values 0..127 */
const char *ctlText(int i, int v);  /* page 4's option name for a knob value, nullptr for pages 1-3 */
int knobOption(int k, int n);

struct Rng {
    uint32_t s = 1;
    explicit Rng(uint32_t seed = 1) : s((seed | 1u)) {}
    float bi();
    float u();
};

class Voice
{
  public:
    explicit Voice(uint32_t seed = 0x2545F491u, float bpm = 120.0f) { reset(seed, bpm); }
    void reset(uint32_t seed, float bpm);   /* a fresh voice: every line and state zero */
    void setBpm(float b) { bpm = b; }
    /* a trig: P is the 32 knobs as the voice reads them (pages 1-3 0..127, page 4 option numbers) */
    void note(const float *P, float note, float vel);
    /* 32 samples; off: the note-off came in this block */
    void block(const float *P, float *out, bool off = false);
    bool resting() const { return rest; }

    /* the knobs (0..127) as the voice reads them */
    static void effOf(const int *knobs, float *P);

  private:
    void render(const float *P, float *out);
    uint32_t seed = 0;
    Rng rng{1}, rng2{1};
    float bpm = 120.0f;
    float br[NBR], nk[NBR];
    int wb = 0, wk = 0;
    float sb[NSEC][NSL];
    int sw[NSEC];
    float slp[NSEC], sbow[NSEC], soff[NSEC], sdrift[2 * NSEC], svph[NSEC], sdx[NSEC], sdy[NSEC], sdel[NSEC];
    int scnt[NSEC];
    float simp = 0;
    float body[4][2], md[6][2];
    float bubF[4], bubA[4], bubP[4], bubR[4];
    float wnd[16], skAp[8];
    float lp = 0, bow = 0, hp = 0, fm1 = 0, fm2 = 0, envE = 0, amp = 0, skDx = 0, skDy = 0, skEs = 0, skLp = 0, skE = 0,
          skS1 = 0, skS2 = 0, pA = 0, aval = 0, prevTgt = 0, loopT = 0, qph = 0, clHp = 0, clB = 0, moC = 0, h1 = 0,
          h2 = 0, h3 = 0, h4 = 0, hx1 = 0, hx2 = 0, hx3 = 0, hx4 = 0, fAx = 0, fAy = 0, gHold = 0, tNote = 0, partT = 0,
          burst = 0, strike = 0, sq = 0, vibPh = 0, vibEnv = 0, glAmt = 0;
    float loopPer = 1, f0 = 110, vel = 1;
    int pN = 0, pI = 0, gCnt = 0;
    int gate = 0;
    int L4[8] = {};
    bool rest = true;
};
}
}
