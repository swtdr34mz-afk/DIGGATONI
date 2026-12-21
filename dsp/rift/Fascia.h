/* SPDX-License-Identifier: AGPL-3.0-or-later (a port of RIFT's FASCIA; used in DIGGATONI with the author's permission)
 * FASCIA by de_patterning (RIFT firmware for the Digitone II, De-Pattern/DN2-Rift), ported to C++ for DIGGATONI.
 *
 * The port follows RIFT's float32 DSP-order contract (src/dnfw/fascia/live.py) operation for operation: every
 * value is a float, every expression rounds once per operation in the order written, sums over modes run in mode
 * order, the approximations (exp2, sin/cos polynomials, the sine table, recip/rsqrt seeds, the tanh rational) are
 * RIFT's. Built without FMA contraction it renders the same samples as the Python contract (tests/rift_fascia).
 *
 * Two exciters (STRIKE, BLOW, BOW, DUST, PULSE, TZFM) drive two modal bodies (16 modes each, near-degenerate twins on
 * the eight that matter most) that interact (XMOD, COUP, FDBK, BUZZ); after them a click, ring modulation, a
 * frequency shifter, a formant, WATR, a folder, CHAR, the LPG's VCA and a soft knee. It runs at 48 kHz in blocks
 * of 32 samples; the 32 controls are the four SYN pages' knobs as integers 0..127. */
#pragma once
#include <cstdint>

namespace rift
{
namespace fascia
{
constexpr int BLOCK = 32;
constexpr int MODES = 16;
constexpr int TWINS = 8;
constexpr int MAXM = MODES + TWINS;
constexpr int NCTL = 32;
constexpr double RATE = 48000.0;

const char *ctlName(int i);   /* the 32 controls, page by page (TYPA .. VARY) */
int ctlDefault(int i);        /* RIFT's init values, 0..127 */
const char *ctlText(int i, int v);   /* a choice control's option ("STRIKE" ...), nullptr for a plain one */

struct XS {
    uint32_t s = 1;
    explicit XS(uint32_t seed = 1);
    uint32_t next();
    float bi();
    float u01();
    float gauss();
};

/* a block's controls (live.block_controls) */
struct BC {
    float hard = 0, uhard = 0, tilt = 0, geomE = 0, invT60 = 0, matl = 0, pos = 0, bend = 0, ubend = 0, chirp = 0, lpg = 0,
          ulpg = 0, coup = 0, fdbk = 0, buzz = 0, morph = 0, ga = 0, gb = 0, dec = 0, udust = 0, utz = 0, side = 0;
    int xmod = 0, DUST = 0, ring = 0, shift = 64, form = 0, watr = 0, fold = 0, chr = 0, LPG = 0, TUNE = 64;
};

struct Body {
    int kind = 0, n = 0;
    float L[MAXM], aj[MAXM], offs[MAXM], mult[MAXM], nfull = 0;
    float y[MAXM], d[MAXM], drift[MAXM], amp[MAXM], b[MAXM], phi[MAXM], m[MAXM], k[MAXM];
    float og[MAXM], ogPrev[MAXM], s2[MAXM], sw[MAXM], ps2[MAXM], psw[MAXM];
    bool hasOg = false, hasOgPrev = false, rampOg = false, hasS2 = false, hasPrev = false;
    float spatial = 1, bias = 0, dsig = 0, peak = 1e-9f, level = 1;

    void init(int kind, float f0, XS &rng, float vary, int twins, const float *strike);
    void coeffs(XS &rng, float f0b, float geomE, float invT60, float matl, float loss, float pos, float tilt, float mexp);
    void run(const float *x, float *out);
    template <class Force> void runDriven(Force &&force, const float *x, float *out);
    void flush();
    float energy() const;
    void retune();
    void scaleY(float s);
    bool ok() const;

  private:
    void out(float Y[][BLOCK], float *o);
    void done(const float *o);
};

struct Smear {
    float ca = 0, s[4] = {0, 0, 0, 0};
    void init(float a);
    float operator()(float x);
};

struct TZ {
    float mph = 0, cph = 0, ei = 1, eo = 1, ci = 0, fm = 0, d6 = 0, ki = 0, ko = 0;
    void setup(float f0, float ratio, float depth, float tau);
    float operator()();
};

struct Gen {
    int kind = 0, k = 0, pn = 2;
    XS rng;
    float vel = 1, width = 0, pinv = 0, en = 1, ph = 0, pe = 1, ep = 1, f0 = 0;
    bool hasBurst = false;
    TZ burst, tz;
    Smear grain;
    const BC *c = nullptr;
    float kn = 0, cn = 0, pd = 0, kd = 0, ga = 0, inc0 = 0, dinc = 0, kep = 0;
    void init(int kind, const int *q, float f0, float vel, uint32_t seed);
    float operator()();

  private:
    void setup();
};

struct Exciter {
    int kind = 0, t = 0, nEnd = 1, am = 0, nPress = 0;
    float vel = 1, atk = 0;
    bool driven = false, isDone = false, hasLag = false, latched = false, hasPress = false;
    XS *rng = nullptr;
    Gen gen, lag;
    float cS = 0, fm = 0, fm2 = 0;
    int accStart[2] = {0, 0};
    float acc[2][3];
    float oq = 1, hold = 1, sph = 0, grit = 0, breath = 0;
    float press[BLOCK], drive[BLOCK];
    float latchF0 = 0;
    BC latchC;

    void init(int kind, const int *q, float f0, float vel, XS &rng, uint32_t seed);
    void genBlock(const BC &c, float f0, float *out);
    bool forceOn(float g) const { return driven && hasPress && !(g < 1e-4f); }
    float force(const BC &c, float g, int j, float v) const;

  private:
    void runDriven(const BC &c, int k0);
};

struct Click {
    int kind = 0, k = 0, n = 3, len = 0;
    float level = 0, ninv = 0, gain = 0, inc = 0, ke = 0, prev = 0, kp = 0, pe = 1, ph = 0, e = 1;
    XS *rng = nullptr;
    void init(int kind, float hard, float level, XS &rng);
    bool done() const { return k >= len; }
    void block(float *out);

  private:
    float hann(int j) const;
};

struct SVF {
    int n = 1;
    float ic1[6], ic2[6], a1[6], a2[6], a3[6], kk = 1;
    void reset(int n);
    void set(const float *fc, float q);
    void tick(const float *x, float *v1, float *v2);
    void flush();
};

struct Shifter {
    float in1 = 0, in2 = 0, ay1[4], ay2[4], by1[4], by2[4], iprev = 0, ph = 0;
    void reset();
    float tick(float x, float inc);
    void flush();
};

struct Water {
    SVF lp1, lp2, an, car;
    float e[6], es[6], ss = 0, sw = 0, g = 0, amt = 0;
    bool hasG = false, hasAmt = false, hasKey = false, use[6];
    float keyF0 = 0, keyAmt = 0;
    void reset();
    void set(float f0, float l2f0, float amt);
    void block(const float *z, float amt, float *out);
    void flush();
};

class Voice
{
  public:
    explicit Voice(uint32_t seed = 1, int twins = TWINS) : seed(seed), twins(twins) {}
    bool idle() const { return !on && !pending; }
    void rest() { on = false; pending = false; fading = false; }
    void noteOff() { off = true; }
    void noteOn(float note, float vel);
    /* one block of 32 samples at 48 kHz with this block's 32 controls (0..127) */
    void block(const int *controls, float *out);
    int faults = 0;

  private:
    void strike(const int *q);
    void runBlock(const int *q, float *out);
    void post(float *z, const float *ra, const float *rb, const BC &c, float f0, float l2f0);
    void stage(int st, const float *z, const float *ra, const float *rb, float f0, float l2f0, float par, const float *g,
               bool ramp, float p0, float *w);

    uint32_t seed;
    int twins;
    bool on = false, pending = false, fading = false, sat = false, off = false;
    float pNote = 0, pVel = 1, note = 0, vel = 1, rg = 1, vary = 0, bratio = 1;
    XS rng;
    Body a, b;
    bool hasB = false;
    Exciter ea, eb;
    Click clk;
    bool hasClk = false;
    int t = 0, blocks = 0;
    float cenv = 1, lenv = 1, menv = 1, venv = 1, obPrev[BLOCK], rattle = 0, dcX = 0, dcY = 0, lim = 0, ringPh = 0;
    float lv[7], par[7], morph = 0;
    bool hasLv[7], hasPar[7];
    bool hasPitch = false;
    float pitchL2 = 0, pitchG = 0;
    bool hasShift = false, hasForm = false, hasWater = false, hasFormWet = false, hasFormV = false;
    Shifter shift;
    SVF form;
    int formV = 0;
    float formWet = 0, formW0 = 0;
    Water water;
};
}
}
