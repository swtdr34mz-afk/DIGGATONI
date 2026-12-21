/* SPDX-License-Identifier: AGPL-3.0-or-later (a port of RIFT's CONTOUR; used in DIGGATONI with the author's permission)
 * CONTOUR by de_patterning (De-Pattern/DN2-Rift, src/dnfw/contour/live.py), operation for operation in float32, with
 * RIFT's current settings (CENTRED, RESCUE, RESCUE_RANGE, RESCUE_PERIOD on). Built without FMA contraction. */
#if defined(__clang__)
#pragma clang fp contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#endif
#include "Contour.h"
#include "RiftMath.h"
#include <cmath>

namespace rift
{
namespace contour
{
using namespace rmath;
namespace
{
enum { TUNE, RATIO, SIZX, SIZY, CNTX, CNTY, ROT, DRFT, SURF, MORPH, WARP, FOLD, FM, FDBK, GRIT, LEV };
const char *const NAMES[16] = {"TUNE", "RATIO", "SIZX", "SIZY", "CNTX", "CNTY", "ROT", "DRFT",
                               "SURF", "MORPH", "WARP", "FOLD", "FM", "FDBK", "GRIT", "LEV"};
const int DEF[16] = {64, 40, 90, 90, 64, 64, 0, 0, 0, 0, 0, 0, 0, 0, 0, 100};
const char *const SURFS[8] = {"SINE", "FOLD", "CHEB", "FM", "RING", "EDGE", "CHAOS", "BITS"};
const float DT = ODT;
const float RATIOS[16] = {F(0.25), F(1.0 / 3), F(0.5), F(2.0 / 3), F(0.75), F(1.0), F(1.0025), F(1.25), F(4.0 / 3), F(1.5),
                          F(2.0), F(2.5), F(3.0), F(4.0), F(5.0), F(7.0)};
const float INV127 = F(1.0) / F(127.0), INV64 = F(1.0) / F(64.0), HALF = F(0.5), QUART = F(0.25), DC_R = F(0.995);
const float ID_DRIFT = F(0.13) * DT;
const float THIRD = F(1.0) / F(3.0);
const float IXREF = F(247.5) * DT;
const float INV_IXREF = F(1.0) / IXREF;
const float FDBK_SLOPE = F(64 - 7) / F(120.0);
const float ZM_K = F(0.125);
const float RESCUE_RANGE_TOL = F(1.0 / 1024.0);
const float AM_RESCUE = IXREF * ZM_K;

inline float frac(float x) { return x - std::floor(x); }
float fdbkValue(int knob)
{
    float kf = F(knob);
    if (kf > F(6 + 0.5)) kf = F(7.0) + (kf - F(7.0)) * FDBK_SLOPE;
    return kf;
}
float surface(int s, float x, float y)
{
    switch (s) {
    case 0: return sinTurns(x * HALF) * sinTurns(y * HALF + QUART);
    case 1: {
        const float t = frac((x + y) * F(0.75) + QUART);
        return F(4.0) * std::fabs(t - HALF) - F(1.0);
    }
    case 2: {
        const float x2 = x * x, t3 = x * (F(4.0) * x2 - F(3.0)), t2 = F(2.0) * (y * y) - F(1.0);
        return (t3 * t2) * F(0.8);
    }
    case 3: return sinTurns(x * HALF + F(0.35) * sinTurns(y * F(1.5)));
    case 4: {
        const float xo = x + F(0.35);
        return sinTurns((xo * xo + (y * y) * F(0.6)) * F(1.5));
    }
    case 5: {
        const float a = (sinTurns(x * HALF) * F(4.0)) * sinTurns(y * QUART + QUART);
        return a * recip(F(1.0) + std::fabs(a));
    }
    case 6: return sinTurns((x * y) * F(2.0) + x * F(0.75));
    default: {
        const float tx = x * F(4.0) + HALF, xq = (tx - frac(tx)) * QUART;
        const float ty = y * F(3.0) + HALF, yq = (ty - frac(ty)) * THIRD;
        return sinTurns(xq * HALF) * sinTurns(yq * HALF + QUART);
    }
    }
}
}

const char *ctlName(int i) { return NAMES[i]; }
int ctlDefault(int i) { return DEF[i]; }
const char *surfName(int knob) { return SURFS[(int)std::trunc(F(std::clamp(knob, 0, 127)) * F(0.0625)) & 7]; }

void Voice::noteOn()
{
    on = true;
    px = py = z = hold = gc = dcx = dcy = 0.0f;
    zm = st = 0.0f;
    rs = false;
    zlo = zhi = 0.0f;
}

void Voice::block(const int *k, float note, bool trig, float *out)
{
    if (trig) noteOn();
    for (int i = 0; i < BLOCK; ++i) out[i] = 0.0f;
    if (!on) return;
    float q[16];
    for (int c = 0; c < 16; ++c) q[c] = F(k[c]) * INV127;
    const float hz = noteHz(note + (F(k[TUNE]) - F(64.0)) * F(0.375));
    const float ix = hz * DT;
    const float iy = ix * RATIOS[std::min(k[RATIO] >> 3, 15)];
    const float sx = q[SIZX], sy = q[SIZY];
    const float cx = (F(k[CNTX]) - F(64.0)) * INV64, cy = (F(k[CNTY]) - F(64.0)) * INV64;
    const float ca = sinTurns(q[ROT] * HALF + QUART), sa = sinTurns(q[ROT] * HALF);
    const float drft = (q[DRFT] * q[DRFT]) * F(0.6);
    const int s0 = (int)std::trunc(F(k[SURF]) * F(0.0625)), s1 = (s0 + 1) & 7;
    const float mo = q[MORPH], warp = q[WARP] * F(0.8), fold = q[FOLD] * F(3.0), fold1 = F(1.0) + fold, fm = q[FM] * F(1.5);
    float fb = (fdbkValue(k[FDBK]) * INV127) * F(0.25);
    const float grit = F(k[GRIT] >> 3);
    const float lev = q[LEV] * F(0.8);
    const bool hi = ix > IXREF || rs;
    const bool watch = !hi && fb > F(0.0);
    const float mi = std::min(std::min(ix, iy), F(1.0 / 512.0));
    const float am = !rs ? ix * ZM_K : AM_RESCUE;
    if (fb > F(0.0) && ix > IXREF) fb = fb * (ix * INV_IXREF);
    float zz = z;
    for (int i = 0; i < BLOCK; ++i) {
        const float fz = hi ? z - zm : z;
        px = frac(px + (ix + fb * fz));
        py = frac(py + (iy + fb * fz));
        pd = frac(pd + ID_DRIFT);
        const float dr = drft > F(0.0) ? drft * sinTurns(pd) : F(0.0);
        const float uy = sinTurns((py + QUART) + dr);
        const float ux = sinTurns((px + fm * uy) + dr);
        const float x0 = sx * ux, y0 = sy * uy;
        float x = (x0 * ca - y0 * sa) + cx;
        const float y = (x0 * sa + y0 * ca) + cy;
        x = x + warp * (y * y);
        zz = surface(s0, x, y);
        if (mo > F(0.0)) {
            const float zb = surface(s1, x, y);
            zz = zz + mo * (zb - zz);
        }
        if (fold > F(0.0)) zz = sinTurns((zz * fold1) * QUART);
        if (watch) {
            zlo = std::min(zlo, zz);
            zhi = std::max(zhi, zz);
            if (zhi - zlo < RESCUE_RANGE_TOL)
                st = st + F(1.0);
            else {
                st = 0.0f;
                zlo = zz;
                zhi = zz;
            }
            if (st * mi >= F(1.0) && !rs) {
                rs = true;
                zm = zz;
            }
        }
        z = zz;
        if (hi) zm = zm + am * (zz - zm);
        if (gc > F(0.0))
            gc = gc - F(1.0);
        else {
            hold = zz;
            gc = grit;
        }
        const float yy = (hold - dcx) + DC_R * dcy;
        dcx = hold;
        dcy = yy;
        out[i] = yy * lev;
    }
}
}
}
