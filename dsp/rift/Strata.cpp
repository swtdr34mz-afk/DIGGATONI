/* SPDX-License-Identifier: AGPL-3.0-or-later (a port of RIFT's STRATA; used in DIGGATONI with the author's permission)
 * STRATA by de_patterning (De-Pattern/DN2-Rift, src/dnfw/strata/live.py), operation for operation in float32.
 * Built without FMA contraction. */
#if defined(__clang__)
#pragma clang fp contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#endif
#include "Strata.h"
#include "RiftMath.h"
#include "StrataTables.h"
#include <cmath>

namespace rift
{
namespace strata
{
using namespace rmath;
namespace
{
enum { SCAN, SIZE, DENS, MASS, COHE, TURB, EROD, LEV, MRPH, BLUR, TUNE, SHFT, FORM, WARP, BED, RING,
       BRTH, DETH, SPRD, FLOW, SETL, SEED, DRV, VELS };
const char *const NAMES[24] = {"SCAN", "SIZE", "DENS", "MASS", "COHE", "TURB", "EROD", "LEV",
                               "MRPH", "BLUR", "TUNE", "SHFT", "FORM", "WARP", "BED", "RING",
                               "BRTH", "DETH", "SPRD", "FLOW", "SETL", "SEED", "DRV", "VELS"};
const int DEF[24] = {0, 64, 80, 70, 0, 10, 0, 100, 0, 0, 64, 64, 64, 64, 0, 0, 8, 127, 10, 0, 64, 0, 0, 64};
const char *const MATS[8] = {"HARM", "STRING", "GLASS", "BAR", "PLATE", "BELL", "ODD", "CLUSTER"};
constexpr int NMAT = 8;
const float DT = ODT;
const float INV127 = F(1.0) / F(127.0), INV63 = F(1.0) / F(63.0), HALF = F(0.5);
const float BDT = F(BLOCK) * DT;
const float INC_MAX = F(0.45), WALK_K = F(0.995), WALK_STEP = F(0.02), MRPH_DEPTH = F(0.08);
const uint32_t SEED_MUL = 0x9E3779B1u, ERO_MUL = 0x85EBCA6Bu;
const float INV_BLOCK = F(1.0) / F(BLOCK);
const float END_LEVEL = F(1.0 / 16777216.0);
const float OUT_GAIN = F(1.0) / F(1.1);
float KF[N];
struct Init {
    Init()
    {
        for (int k = 0; k < N; ++k) KF[k] = F(k);
    }
} init_;
inline float u01(uint32_t &st)
{
    st = oxs32(st);
    return F((double)(st >> 8)) * F(1.0 / 16777216.0);
}
inline float bip(int v)
{
    const float b = (F(v) - F(64.0)) * INV63;
    return b > F(-1.0) ? b : F(-1.0);
}
}

const char *ctlName(int i) { return NAMES[i]; }
int ctlDefault(int i) { return DEF[i]; }
const char *matName(int knob)
{
    const float pos = (F(std::clamp(knob, 0, 127)) * INV127) * F(NMAT - 1);
    const float fr = pos - F(std::min((int)pos, NMAT - 2));
    const int i = std::min((int)pos, NMAT - 2);
    return MATS[fr >= F(0.5) ? i + 1 : i];
}

void Voice::noteOn(int seedK, int vl)
{
    on = true;
    uint32_t st = 0x2545F491u + (uint32_t)seedK * SEED_MUL;
    for (int k = 0; k < N; ++k) off[k] = oxsBi(st);
    for (int m = 0; m < 4; ++m)
        for (int k = 0; k < N; ++k) mr[m][k] = oxsBi(st);
    for (int k = 0; k < N; ++k) {
        const int c = k + 1 + (int)(u01(st) * F(N - 1));
        cpl[k] = c >= N ? c - N : c;
    }
    for (int k = 0; k < N; ++k) birth[k] = (oxsBi(st) + F(1.0)) * HALF;
    birth[0] = 0.0f;
    eseed = st;
    for (int k = 0; k < N; ++k) ph[k] = sp[k] = amp[k] = walk[k] = 0.0f, lvl[k] = 1.0f;
    for (float &a : ap) a = 0.0f;
    t = 0.0f, flow = 0.0f, se = 1.0f;
    vel = F(std::clamp(vl, 0, 127)) * INV127;
}

void Voice::block(const int *k, float note, bool trig, int vl, float *out)
{
    if (trig) noteOn(k[SEED], vl);
    for (int i = 0; i < BLOCK; ++i) out[i] = 0.0f;
    if (!on) return;
    float q[24];
    for (int c = 0; c < 24; ++c) q[c] = F(k[c]) * INV127;
    const float pos = q[SCAN] * F(NMAT - 1);
    const int i0 = std::min((int)pos, NMAT - 2), i1 = i0 + 1;
    const float fr = pos - F(i0);
    const float spread = HALF + q[SIZE] * F(1.1);
    const float tilt = MAT_TILT[i0] + (MAT_TILT[i1] - MAT_TILT[i0]) * fr;
    const bool moving = k[MRPH] > 0 || k[FLOW] > 0;
    if (k[FLOW] > 0) {
        const float rate = (oexp2f(q[FLOW] * F(6.0)) - F(1.0)) * F(0.05);
        flow = flow + rate * BDT;
        if (flow >= F(4.0)) flow = flow - F(4.0);
    }
    float mp = q[MRPH] * F(3.0) + flow;
    if (mp >= F(4.0)) mp = mp - F(4.0);
    const int ma = (int)mp, mb = (ma + 1) & 3;
    const float mg = mp - F(ma);
    const float w = bip(k[WARP]);
    const float turb = q[TURB] * q[TURB];
    const float setl = bip(k[SETL]);
    float scat = turb;
    if (setl < F(0.0))
        scat = turb + (F(0.0) - setl) * (F(0.6) * se);
    else if (setl > F(0.0))
        scat = turb + setl * (F(0.6) * (F(1.0) - se));
    const float f0 = noteHz(note + bip(k[TUNE]) * F(24.0));
    const float shift = bip(k[SHFT]) * F(300.0);
    float inc[N], lr2[N];
    for (int j = 0; j < N; ++j) {
        walk[j] = (walk[j] + oxsBi(rng) * WALK_STEP) * WALK_K;
        float lr = MAT_LR[i0][j] + (MAT_LR[i1][j] - MAT_LR[i0][j]) * fr;
        lr = lr * spread;
        if (j > 0) {
            if (moving) {
                const float stv = mr[ma][j] + (mr[mb][j] - mr[ma][j]) * mg;
                lr = lr + stv * MRPH_DEPTH;
            }
            if (w < F(0.0))
                lr = lr + (LOG2K[j] - lr) * (F(0.0) - w);
            else
                lr = lr + off[j] * (F(0.12) * w);
            lr = lr + (walk[j] * (F(0.06) * scat)) * (F(1.0) + KF[j] * (F(1.0) / F(6.0)));
        }
        lr2[j] = lr;
        float hz = f0 * oexp2f(lr);
        if (j > 0) hz = hz + shift;
        const float x = hz * DT;
        inc[j] = x < F(0.0) ? F(0.0) : x;
    }
    const float vb = ((vel - HALF) * bip(k[VELS])) * F(2.0);
    float mass = (F(2.2) - F(2.4) * q[MASS]) - vb;
    if (mass < F(-0.5)) mass = F(-0.5);
    const float dens = F(1.0) + q[DENS] * F(N - 1);
    const float fo = F(1.5) + bip(k[FORM]) * F(1.5);
    const float fw = std::fabs(bip(k[FORM])) * F(0.8);
    const float atk = F(0.002) + F(3.0) * (q[BRTH] * q[BRTH]);
    const float iatk = recip(atk);
    const bool held = k[DETH] >= 127;
    const float t60s = F(0.08) * oexp2f(q[DETH] * F(8.2288));
    const float sprd = (q[SPRD] * q[SPRD]) * F(3.0);
    const float ero = q[EROD];
    int cell = 0;
    if (k[EROD] > 0) cell = (int)(t * (F(4.0) + F(60.0) * ero)) & 63;
    const float thr = ero * F(0.85);
    float target[N];
    for (int j = 0; j < N; ++j) {
        float a = oexp2f((F(0.0) - mass) * LOG2K[j]);
        const float d = dens - KF[j];
        if (d < F(1.0)) a = d > F(0.0) ? a * d : F(0.0);
        if (fw > F(0.0)) {
            const float dd = lr2[j] - fo;
            const float bump = oexp2f(F(-2.885) * (dd * dd));
            a = a * ((F(1.0) - fw) + (fw * F(2.5)) * bump);
        }
        if (inc[j] >= INC_MAX) a = 0.0f, inc[j] = INC_MAX;
        const float te = t - birth[j] * sprd;
        float e;
        if (te < F(0.0))
            e = 0.0f;
        else {
            const float rise = te * iatk;
            e = rise > F(1.0) ? F(1.0) : rise;
            if (!held && te > atk) {
                const float life = t60s * recip(F(1.0) + (KF[j] * tilt) * F(0.35));
                lvl[j] = lvl[j] * ddT60(life * INV_BLOCK);
            }
            e = e * lvl[j];
        }
        a = a * e;
        if (k[EROD] > 0 && j > 0) {
            const uint32_t hv = oxs32(eseed ^ ((uint32_t)cell * SEED_MUL) ^ ((uint32_t)j * ERO_MUL));
            const float uu = F((double)(hv >> 8)) * F(1.0 / 16777216.0);
            if (uu <= thr) a = 0.0f;
        }
        target[j] = a;
    }
    float amax = 0.0f;
    for (int j = 0; j < N; ++j) amax = target[j] > amax ? target[j] : amax;
    if (!held && t > sprd + atk && amax < END_LEVEL) {
        on = false;
        return;
    }
    const float ia = amax >= END_LEVEL ? recip(amax) : F(0.0);
    float rel[N], da[N], asum = 0.0f;
    for (int j = 0; j < N; ++j) rel[j] = target[cpl[j]] * ia;
    for (int j = 0; j < N; ++j) asum = asum + target[j];
    for (int j = 0; j < N; ++j) da[j] = (target[j] - amp[j]) * INV_BLOCK;
    const float cohe = ((q[COHE] * q[COHE]) * F(2.2)) * F(0.159);
    const float ring = q[RING], rdry = F(1.0) - ring, rwet = ring * F(1.6);
    const float bed = q[BED] * q[BED];
    const float blur = q[BLUR] * F(0.85);
    const float c[4] = {blur * F(0.8), blur * F(-0.3), blur * F(0.8), blur * F(-0.5)};
    const float bdry = F(1.0) - blur * F(0.6), bwet = blur * F(0.9);
    const float lev = q[LEV] * F(0.7);
    const float drv = q[DRV], gdr = F(1.0) + F(8.0) * drv, dnorm = F(0.8) * recip(ddSat(gdr));
    for (int i = 0; i < BLOCK; ++i) {
        float y = 0.0f, nw[N];
        for (int j = 0; j < N; ++j) {
            ph[j] = wrap1(ph[j] + inc[j]);
            amp[j] = amp[j] + da[j];
            float s = cohe > F(0.0) ? sinTurns(ph[j] + (cohe * sp[cpl[j]]) * rel[j]) : sinTurns(ph[j]);
            nw[j] = s;
            if (ring > F(0.0)) s = s * rdry + (s * rwet) * sp[(j + 1) % N];
            y = y + s * amp[j];
        }
        if (bed > F(0.0)) {
            const float nz = oxsBi(rng);
            y = y + (bed * nz) * ((F(1.5) * nw[0]) * amp[0] + (F(0.15) * asum) * nw[1]);
        }
        for (int j = 0; j < N; ++j) sp[j] = nw[j];
        if (blur > F(0.0)) {
            float x = y;
            for (int a_ = 0; a_ < 4; ++a_) {
                const float yv = ((F(0.0) - c[a_] * x) + ap[2 * a_]) + c[a_] * ap[2 * a_ + 1];
                ap[2 * a_] = x;
                ap[2 * a_ + 1] = yv;
                x = yv;
            }
            y = y * bdry + x * bwet;
        }
        y = y * lev;
        if (drv > F(0.0)) y = ddSat(y * gdr) * dnorm;
        out[i] = ddSat(y * F(1.1)) * OUT_GAIN;
    }
    t = t + BDT;
    if (setl != F(0.0)) {
        const float tau = F(0.3) + F(2.0) * std::fabs(setl);
        se = se * ddT60((tau * F(0.14476)) * INV_BLOCK);
    }
}
}
}
