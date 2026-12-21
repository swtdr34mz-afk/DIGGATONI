/* SPDX-License-Identifier: AGPL-3.0-or-later (a port of RIFT's SPALL; used in DIGGATONI with the author's permission)
 * SPALL by de_patterning (De-Pattern/DN2-Rift, src/dnfw/spall/live.py), operation for operation in float32.
 * Built without FMA contraction. */
#if defined(__clang__)
#pragma clang fp contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#endif
#include "Spall.h"
#include "RiftMath.h"
#include <cmath>

namespace rift
{
namespace spall
{
using namespace rmath;
namespace
{
enum { TYPE, SIZE, DENS, GAP, EDGE, CLMP, MEM, LEV, TUNE, SPRD, ALG, FRQA, FRQB, RING, COUP, MIX };
const char *const NAMES[16] = {"TYPE", "SIZE", "DENS", "GAP", "EDGE", "CLMP", "MEM", "LEV",
                               "TUNE", "SPRD", "ALG", "FRQA", "FRQB", "RING", "COUP", "MIX"};
const int DEF[16] = {0, 40, 56, 40, 90, 30, 0, 100, 64, 30, 90, 60, 96, 60, 20, 80};
const char *const TYPES[4] = {"IMP", "DUST", "TONE", "CHIP"};
const char *const ALGS[3] = {"SUM", "RING", "SCAN"};
const float DT = ODT;
const float INV127 = F(1.0) / F(127.0), INV3 = F(1.0) / F(3.0), HALF = F(0.5);
const float OSC_MAX = F(0.45), CLUMP_RATE = F(16.0), RES_GAIN = F(0.25);
const float Q_W = F(3.14159265 / 700.0);
const float OUT_GAIN = F(0.9), TONE_GAIN = F(0.35);
float LOG2K[6];
struct Init {
    Init()
    {
        for (int k = 0; k < 6; ++k) LOG2K[k] = F(std::log2((double)(k + 1)));
    }
} init_;
inline int option(int k, int n) { return std::min((std::clamp(k, 0, 127) * n) >> 7, n - 1); }
inline float sgn(float x) { return x >= F(0.0) ? F(1.0) : F(-1.0); }
}

const char *ctlName(int i) { return NAMES[i]; }
int ctlDefault(int i) { return DEF[i]; }
const char *ctlText(int i, int v)
{
    if (i == TYPE) return TYPES[option(v, 4)];
    if (i == ALG) return ALGS[option(v, 3)];
    return nullptr;
}

void Res::set(float fc, float r)
{
    const float w = fc * DT;
    r = std::min(r, F(1.0) - Q_W * w);
    c = (F(2.0) * r) * sinTurns(w + F(0.25));
    r2 = r * r;
    g = sinTurns(w) * RES_GAIN;
}
float Res::operator()(float x)
{
    const float v = (x + c * a1) - r2 * a2;
    a2 = a1, a1 = v;
    return v * g;
}

float Voice::bi() { return oxsBi(rng); }
float Voice::u01() { return (bi() + F(1.0)) * HALF; }

void Voice::noteOn()
{
    on = true;
    seed = rng;
    clock = 0.0f;
    burst = ticks = 0.0f;
    scan = 0.0f;
    env = lp = 0.0f;
    ra.a1 = ra.a2 = rb.a1 = rb.a2 = 0.0f;
}

void Voice::event(float sizeK)
{
    env = u01() * HALF + HALF;
    ek = sizeK;
    age = 0.0f;
    osc = scan;
    const float s = scan + F(1.0);
    scan = s >= F(6.0) ? F(0.0) : s;
}

void Voice::block(const int *k, float note, bool trig, float *out)
{
    if (trig) noteOn();
    for (int i = 0; i < BLOCK; ++i) out[i] = 0.0f;
    if (!on) return;
    float q[16];
    for (int c = 0; c < 16; ++c) q[c] = F(k[c]) * INV127;
    const int ty = option(k[TYPE], 4), alg = option(k[ALG], 3);
    const float size = F(0.00005) * oexp2f(q[SIZE] * F(12.0));
    const float sizeK = ddDecay(size);
    const int dens = k[DENS];
    const float rate = F(0.25) * oexp2f(q[DENS] * F(11.0));
    const float ginc = rate * DT, binc = ginc * CLUMP_RATE;
    const float gap = q[GAP] * F(0.95);
    const float nclump = F(k[CLMP] >> 4), mem = F(k[MEM] >> 3);
    const float edge = oexp2f((q[EDGE] - F(1.0)) * F(8.0));
    const float hz = noteHz(note + (F(k[TUNE]) - F(64.0)) * F(0.375));
    const float base = hz * DT;
    const float ex = F(1.0) + q[SPRD] * F(1.5);
    float inc[6];
    for (int j = 0; j < 6; ++j) inc[j] = std::min(base * oexp2f(LOG2K[j] * ex), OSC_MAX);
    const float fa = F(30.0) * oexp2f(q[FRQA] * F(9.0)), fb = F(30.0) * oexp2f(q[FRQB] * F(9.0));
    const float ring = F(0.005) * oexp2f(q[RING] * F(10.0));
    const float r = ddT60(ring);
    ra.set(fa, r);
    rb.set(fb, r);
    const float coup = q[COUP] * F(0.9), mix = q[MIX], dry = F(1.0) - mix;
    const float lev = (q[LEV] * F(1.27)) * OUT_GAIN;
    if (trig) event(sizeK);
    for (int i = 0; i < BLOCK; ++i) {
        if (burst > F(0.0)) {
            clock = clock + binc;
            if (clock >= F(1.0)) {
                clock = clock - F(1.0);
                burst = burst - F(1.0);
                event(sizeK);
            }
        } else if (dens > 0) {
            clock = clock + ginc;
            if (clock >= F(1.0)) {
                clock = clock - F(1.0);
                if (mem > F(0.0)) {
                    ticks = ticks + F(1.0);
                    if (ticks >= mem) {
                        ticks = 0.0f;
                        rng = seed;
                    }
                }
                if (u01() >= gap) {
                    event(sizeK);
                    burst = nclump;
                }
            }
        }
        for (int j = 0; j < 6; ++j) ph[j] = wrap1(ph[j] + inc[j]);
        float x;
        if (ty == 0)
            x = age == F(0.0) ? env : F(0.0);
        else if (ty == 1)
            x = bi() * env;
        else {
            const int o = (int)osc, o1 = o < 5 ? o + 1 : 0;
            float s;
            if (ty == 3)
                s = sgn(sinTurns(ph[o])) * sgn(sinTurns(ph[o1]));
            else if (alg == 0) {
                s = 0.0f;
                for (int j = 0; j < 6; ++j) s = s + sinTurns(ph[j]);
                s = s * INV3;
            } else if (alg == 1)
                s = sinTurns(ph[o]) * sinTurns(ph[o1]);
            else
                s = sinTurns(ph[o]);
            x = (s * TONE_GAIN) * env;
        }
        env = env * ek;
        age = age + F(1.0);
        lp = lp + edge * (x - lp);
        const float ya = ra(lp);
        const float yb = rb(lp + coup * ya);
        const float y = dry * lp + mix * (ya + yb);
        out[i] = ddSat(y * lev) * OUT_GAIN;
    }
}
}
}
