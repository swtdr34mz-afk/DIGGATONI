/* SPDX-License-Identifier: AGPL-3.0-or-later (a port of RIFT's ORGAN; used in DIGGATONI with the author's permission)
 * ORGAN by de_patterning (De-Pattern/DN2-Rift, src/dnfw/organ/live.py), operation for operation in float32.
 * Built without FMA contraction. */
#if defined(__clang__)
#pragma clang fp contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#endif
#include "Organ.h"
#include "OrganTables.h"
#include "RiftMath.h"
#include <cmath>

namespace rift
{
namespace organ
{
using namespace rmath;
namespace
{
const float DT = ODT;
const float NYQ = F(24000.0);
const float TWO_PI_O = F(6.28318530717958647692);
const float CHIFF_FLOOR = F(1e-30);
const float CEL_STEP = F(0.125), KC_COEF = F(0.9917013), KC_TIME = F(0.0125), ROT_SLEW = F(1.4);
const float J_CLIP = F(3.0), LFL_MIN = F(0.2), BOUND_K = F(0.9);
const float BOUND_R = F(1.0) - BOUND_K;
const float BOUND_IR = F(1.0) / BOUND_R;
const float BK_UP = F(0.15), BK_DOWN = F(0.03);
const float INV20 = F(1.0) / F(20.0), INV3 = F(1.0) / F(3.0);
const float INV127 = F(1.0 / 127.0);
const float FSF = F(48000.0);
constexpr int ORG_N = 256;
const float GAIN[5] = {F(1.0), F(1.05), F(1.5), F(2.4), F(2.4)};
const float RATIO[8] = {F(0.5), F(1.0), F(2.0), F(3.0), F(4.0), F(5.0), F(8.0), F(1.0)};
const int MCHR = 20, MTUN = 18;
const float TRIM = F(0.519);
const int LEGACY[16] = {64, 64, 0, 64, 64, 64, 64, 64, 64, 50, 50, 50, 50, 0, 0, 0};
const char *const NAMES[32] = {"STOP", "R16", "R8", "R4", "R223", "R2", "R135", "R1",
                               "CHIFF", "SPEECH", "SPREAD", "AIR", "WIND", "TREM", "TRATE", "CELESTE",
                               "PERC", "PDEC", "MTUN", "KCLK", "MCHR", "MIXT", "ROTR", "RSPD",
                               "BRTH", "TURB", "BREK", "BDEP", "PRES", "BLOM", "EDGE", "PVEL"};
const char *const STOPS[5] = {"FLUTE", "NACHTHORN", "PRINCIPAL", "GAMBA", "TRUMPET"};

inline uint32_t xs32(uint32_t s)
{
    uint32_t x = s ? s : 0x2545F491u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return x;
}
inline float xsBi(uint32_t &st)
{
    st = xs32(st);
    return F((double)(int32_t)st) * F(1.0 / 2147483648.0);
}
inline int clampi(int x, int lo, int hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float d127(float x) { return x / F(127.0); }   /* F(x) / F(127.0), as written: a float division */
inline float tabAt(const int8_t *t, int i0, int i1, float fr) { return F((double)t[i0]) + F((double)(t[i1] - t[i0])) * fr; }

void effOf(const int *knobs, float *e)
{
    for (int i = 0; i < 32; ++i) e[i] = F((double)knobs[i]);
    e[0] = F((double)std::min((knobs[0] * 5) >> 7, 4));
    bool legacy = true;
    for (int i = 0; i < 16; ++i) legacy = legacy && knobs[16 + i] == LEGACY[i];
    if (legacy)
        for (int i = 16; i < 32; ++i) e[i] = 0.0f;
}
}

const char *ctlName(int i) { return NAMES[i]; }
int ctlDefault(int i)
{
    /* RIFT's init (organ/machines.py DEFAULTS) */
    static const int D[32] = {38, 0, 110, 70, 0, 40, 0, 0, 40, 50, 40, 25, 30, 0, 60, 0,
                              0, 40, 0, 0, 0, 0, 0, 30, 0, 70, 0, 64, 0, 0, 0, 0};
    return D[i];
}
const char *stopName(int knob) { return STOPS[std::min((std::clamp(knob, 0, 127) * 5) >> 7, 4)]; }

void SVF::set(float hz, float q)
{
    hz = oclampf(hz, F(10.0), NYQ * F(0.9));
    g = tanf_((F(3.14159265) * hz) * DT);
    k = F(1.0) / (q < F(0.05) ? F(0.05) : q);
    a1 = recip(F(1.0) + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
}
float SVF::tickBp(float x)
{
    const float v3 = x - ic2;
    const float v1 = a1 * ic1 + a2 * v3;
    const float v2 = (ic2 + a2 * ic1) + a3 * v3;
    ic1 = F(2.0) * v1 - ic1;
    ic2 = F(2.0) * v2 - ic2;
    return v1;
}

void Organ::init(uint32_t r)
{
    for (int k = 0; k < 8; ++k) ph[k] = dly[k] = cents[k] = 0.0f;
    t = chiff = airLp = wind = windV = tremPh = 0.0f;
    ch = SVF(), ed = SVF();
    ns = kns = jns = 0;
    rng = r;
    pe = pph = kc = kprev = rph = rhz = rlp = celG = rs = 0.0f;
    mph[0] = mph[1] = 0.0f;
    pvel = 1.0f;
    jv1 = jv2 = bk = hph = blp = 0.0f;
    lflp = 1.0f;
    j = press = dep = tot = 0.0f;
}

void Organ::note(const float *e, float vel)
{
    const float spread = e[10] * (F(0.035) / F(127.0));
    const float wnd = e[12] * (F(4.0) / F(127.0));
    if (!ns) ns = rng | 1u;
    t = 0.0f;
    chiff = 1.0f;
    for (int k = 0; k < 8; ++k) {
        dly[k] = spread * (xsBi(ns) * F(0.5) + F(0.5));
        cents[k] = (wnd * F(0.5)) * xsBi(ns);
        ph[k] = xsBi(ns) * F(0.5) + F(0.5);
    }
    if (!kns) kns = (rng + 0x3C6EF372u) | 1u;
    if (!jns) jns = (rng + 0x7F4A7C15u) | 1u;
    hph = 0.0f;
    pe = kc = 1.0f;
    pph = kprev = 0.0f;
    mph[0] = mph[1] = 0.0f;
    celG = e[15] * (F(14.0) / F(127.0)) > F(0.01) ? F(1.0) : F(0.0);
    pvel = vel;
}

void Organ::render(const float *e, float f, float *out)
{
    const int n = SUB;
    const int stop = clampi((int)(e[0] + F(0.5)), 0, 4);
    const float speech = F(0.01) * oexp2f(e[9] * (F(3.9) / F(127.0)));
    const float dt = F(n) * DT;
    const float chf = e[8] * (F(1.0) / F(127.0));
    const float air = e[11] * (F(0.06) / F(127.0));
    const float wnd = e[12] * (F(1.0) / F(127.0));
    const float trem = e[13] * (F(1.0) / F(127.0));
    const float tremHz = F(3.0) * oexp2f(e[14] * (F(1.6) / F(127.0)));
    const float celeste = e[15] * (F(14.0) / F(127.0));
    float tt = 0.0f, onset = 0.0f;
    int idx[8], nr = 0;
    float lvl[8], inc[8], share[8];
    windV = windV + ((xsBi(ns) - windV) * dt) * F(3.0);
    wind = wind + ((windV - wind) * dt) * F(1.5);
    tremPh = tremPh + tremHz * dt;
    tremPh = tremPh - std::floor(tremPh);
    const float tr = trem * sinTurns(tremPh);
    const float wob = wind * wnd;
    if (celeste > F(0.01)) {
        if (celG < F(1.0)) {
            celG = celG + CEL_STEP;
            if (celG > F(1.0)) celG = F(1.0);
        }
    } else if (celG > F(0.0)) {
        celG = celG - CEL_STEP;
        if (celG < F(0.0)) celG = F(0.0);
    }
    const float rot = e[22] * (F(1.0) / F(127.0));
    float rotc = 0.0f;
    rs = 0.0f;
    if (rot > F(0.0)) {
        const float target = F(0.6) * oexp2f(e[23] * (F(3.55) / F(127.0)));
        if (rhz <= F(0.0))
            rhz = target;
        else
            rhz = rhz + ((target - rhz) * dt) * ROT_SLEW;
        rph = rph + rhz * dt;
        rph = rph - std::floor(rph);
        rs = sinTurns(rph);
        rotc = (rot * F(8.0)) * sinTurns(rph + F(0.25));
    }
    const float b = e[24] * (F(1.0) / F(127.0));
    const float brk = e[26] * (F(1.0) / F(127.0));
    const float edge = e[30] * (F(1.0) / F(127.0));
    float pr = e[28] * (F(1.0) / F(127.0)) + (e[31] * (F(1.0) / F(127.0))) * (pvel - F(0.5));
    pr = oclampf(pr, F(0.0), F(1.0));
    press = pr;
    j = 0.0f;
    if (b > F(0.0) || brk > F(0.0) || edge > F(0.0)) {
        const float fc = F(1.5) * oexp2f(e[25] * (F(5.3) / F(127.0)));
        float a = (fc * TWO_PI_O) * dt;
        if (a > F(1.0)) a = F(1.0);
        jv1 = jv1 + (xsBi(jns) - jv1) * a;
        jv2 = jv2 + (jv1 - jv2) * a;
        j = oclampf((jv2 * osqrtf(recip(a))) * F(3.5), -J_CLIP, J_CLIP);
    }
    rotc = rotc + ((b * F(50.0)) * j + pr * F(15.0));
    if (brk > F(0.0)) {
        const float tgt = oclampf(((j + pr * F(1.5)) - (F(2.2) - brk * F(2.4))) * F(2.0), F(0.0), F(1.0));
        bk = bk + (tgt - bk) * (tgt > bk ? BK_UP : BK_DOWN);
    } else
        bk = 0.0f;
    dep = bk * (F(0.35) + e[27] * (F(1.0) / F(127.0)));
    for (int k = 0; k < 8; ++k) {
        float lv;
        if (k < 7)
            lv = e[1 + k] * (F(1.0) / F(127.0));
        else
            lv = celG > F(0.0) ? (e[2] * (F(0.8) / F(127.0))) * celG : F(0.0);
        const float age = t - dly[k];
        const float sp = speech * (F(1.0) - F(k < 7 ? k : 1) * F(0.07));
        if (lv < F(0.002)) continue;
        const float g = age <= F(0.0) ? F(0.0) : F(1.0) - oexpf((-age) * recip(sp));
        const float c = ((((cents[k] - (F(1.0) - g) * F(18.0)) + wob * F(3.0)) + tr * F(6.0)) + (k == 7 ? celeste : F(0.0))) + rotc;
        const float fr = (f * RATIO[k]) * oexp2f(c * (F(1.0) / F(1200.0)));
        if (fr > F(0.45) * FSF) continue;
        idx[nr] = k;
        lvl[nr] = (lv * g) * ((F(1.0) + tr * F(0.22)) + wob * F(0.03));
        inc[nr] = (fr * DT) * F(ORG_N);
        const float room = (F(0.45) * FSF) * recip(fr);
        float sh;
        if (room >= F(24.0))
            sh = 0.0f;
        else if (room >= F(4.0))
            sh = (F(24.0) - room) * INV20;
        else
            sh = F(1.0) + oclampf((F(4.0) - room) * INV3, F(0.0), F(1.0));
        share[nr] = sh;
        ++nr;
        tt = tt + lv;
        onset = onset + g;
    }
    tt = (tt > F(1.0) ? F(0.55) * recip(osqrtf(tt)) : F(0.55)) * GAIN[stop];
    tot = tt;
    ch.set(f * F(3.0) < F(9000.0) ? f * F(3.0) : F(9000.0), F(5.0));
    float yb[SUB] = {};
    for (int jj = 0; jj < nr; ++jj) {
        const int r = idx[jj];
        const int lo = share[jj] < F(1.0) ? 0 : 1;
        const float sh = share[jj] - F(lo);
        float p = ph[r];
        const float dp = inc[jj], lv = lvl[jj];
        const int8_t *ta = ORG_TAB[stop][lo], *tb = ORG_TAB[stop][lo + 1];
        for (int i = 0; i < n; ++i) {
            p = p + dp;
            if (p >= F(ORG_N)) p = p - F(ORG_N);
            const int i0 = (int)p;
            const float fr = p - F(i0);
            const int i1 = (i0 + 1) & (ORG_N - 1);
            float a = tabAt(ta, i0, i1, fr);
            if (sh > F(0.001)) {
                const float bb = tabAt(tb, i0, i1, fr);
                a = a + (bb - a) * sh;
            }
            yb[i] = yb[i] + a * lv;
        }
        ph[r] = p;
    }
    const float ons = nr ? onset * recip(F(nr)) : F(0.0);
    for (int i = 0; i < n; ++i) {
        float y = yb[i];
        const float nsv = xsBi(ns);
        y = y * (F(1.0) / F(127.0));
        const float bp = ch.tickBp(nsv);
        airLp = airLp + (nsv - airLp) * F(0.08);
        y = y + (((bp * chf) * chiff) * F(0.5) + (airLp * air) * (F(0.3) + F(0.7) * ons));
        out[i] = y * tt;
        chiff = chiff * F(0.9992);
        if (chiff < CHIFF_FLOOR) chiff = 0.0f;
    }
    t = t + dt;
}

void Organ::post(float *y, const float *e, float f)
{
    const int n = SUB;
    const int stop = clampi((int)(e[0] + F(0.5)), 0, 4);
    const float perc = e[16] * (F(0.9) / F(127.0));
    bool pon = false;
    float pinc = 0, pcoef = 0;
    if (perc > F(0.0)) {
        const float pf = f * F(2.0);
        pon = pf < F(0.45) * FSF;
        pinc = pf * DT;
        const float tau = F(0.04) * oexp2f(e[17] * (F(5.2) / F(127.0)));
        pcoef = oexpf((-DT) * recip(tau));
    } else
        pe = 0.0f;
    const float kk = e[19] * (F(0.48) / F(127.0));
    if (t > KC_TIME) kc = 0.0f;
    const bool kon = kk > F(0.0) && kc > F(0.0);
    int nmix = 0, mj[2];
    float minc[2], mlv[2];
    if (e[21] > F(0.0)) {
        const float st = std::floor(e[MTUN] * (F(36.0) / F(127.0)) + F(0.5));
        const float mt = oexp2f((-st) * (F(1.0) / F(12.0)));
        const float ratios[2] = {F(6.0), F(16.0)}, gains[2] = {F(0.55), F(0.35)};
        for (int q = 0; q < 2; ++q) {
            const float fr = (f * ratios[q]) * mt;
            if (fr < F(0.42) * FSF) {
                mj[nmix] = q;
                minc[nmix] = (fr * DT) * F(ORG_N);
                mlv[nmix] = (e[21] * (gains[q] / F(127.0))) * (F(1.0) / F(127.0));
                ++nmix;
            }
        }
    }
    const bool xon = pon || kon || nmix > 0;
    const float vg = F(1.0);
    const float mf = e[MCHR] * (F(1.0) / F(127.0));
    const float rot = e[22] * (F(1.0) / F(127.0));
    float am = 0, rsw = 0;
    if (rot > F(0.0)) {
        am = F(1.0) - (rot * F(0.3)) * (F(0.5) + F(0.5) * rs);
        rsw = (rot * F(0.5)) * (F(0.5) - F(0.5) * rs);
    }
    const int8_t *ta = ORG_TAB[stop][1], *tm = ORG_TAB[stop != 4 ? 4 : 0][1];
    float b = e[24] * (F(1.0) / F(127.0));
    const float edge = e[30] * (F(1.0) / F(127.0));
    const bool blon = e[29] > F(0.0);
    float gb = 0;
    if (blon) {
        const float tb = F(0.03) * oexp2f(e[29] * (F(6.7) / F(127.0)));
        gb = F(1.0) - oexpf((-t) * recip(tb));
        b = b * gb;
    }
    float lfl = F(1.0), bdark = 0;
    if (b > F(0.0)) {
        lfl = F(1.0) + (b * F(0.45)) * j;
        if (lfl < LFL_MIN) lfl = LFL_MIN;
        bdark = (b * F(0.5)) * oclampf(F(0.5) - F(0.5) * j, F(0.0), F(1.0));
    }
    const bool eon = edge > F(0.0);
    float eg = 0;
    if (eon) {
        eg = edge * F(2.0);
        if (blon) eg = eg * gb;
        eg = ((eg * (F(1.0) + (b * F(0.5)) * j)) * tot) * TRIM;
        ed.set(f, F(6.0));
    }
    const float lfp = lflp, dlf = lfl - lfp;
    const bool glide = b > F(0.0) || lfp != F(1.0);
    lflp = lfl;
    const bool hon = dep > F(0.0);
    float hinc = 0, hn = 0;
    if (hon) {
        hinc = (f * F(0.5)) * DT;
        hn = recip(F(1.0) + dep * F(0.5));
    }
    for (int i = 0; i < n; ++i) {
        float v = y[i];
        if (xon) {
            float x = 0.0f;
            if (pon) {
                x = x + (sinTurns(pph) * pe) * perc;
                pph = pph + pinc;
                pph = pph - std::floor(pph);
                pe = pe * pcoef;
                if (pe < CHIFF_FLOOR) pe = 0.0f;
            }
            if (kon) {
                const float nz = xsBi(kns);
                x = x + ((nz - kprev) * kc) * kk;
                kprev = nz;
                kc = kc * KC_COEF;
            }
            for (int q = 0; q < nmix; ++q) {
                float p = mph[mj[q]] + minc[q];
                if (p >= F(ORG_N)) p = p - F(ORG_N);
                mph[mj[q]] = p;
                const int i0 = (int)p;
                const float fr = p - F(i0);
                const int i1 = (i0 + 1) & (ORG_N - 1);
                float a = tabAt(ta, i0, i1, fr);
                if (mf > F(0.0)) {
                    const float bm = tabAt(tm, i0, i1, fr);
                    a = a + (bm - a) * mf;
                }
                x = x + a * mlv[q];
            }
            v = v + (x * F(0.45)) * vg;
        }
        if (glide) v = v * (lfp + dlf * (F(i + 1) * F(0.03125)));
        if (hon) {
            v = (v * (F(1.0) + dep * sinTurns(hph))) * hn;
            hph = hph + hinc;
            hph = hph - std::floor(hph);
        }
        if (b > F(0.0)) {
            blp = blp + (v - blp) * F(0.12);
            v = v + bdark * (blp - v);
        }
        if (eon) v = v + ed.tickBp(xsBi(jns)) * eg;
        if (rot > F(0.0)) {
            rlp = rlp + (v - rlp) * F(0.15);
            v = v * am + rsw * (rlp - v);
        }
        y[i] = v;
    }
}

void Voice::check(float *y)
{
    bool fin = true;
    for (int i = 0; i < SUB; ++i) {
        const float v = y[i];
        float a = std::fabs(v);
        if (a > BOUND_K) {
            const float u = (a - BOUND_K) * BOUND_IR;
            a = BOUND_K + BOUND_R * (u * recip(F(1.0) + u));
            y[i] = v > F(0.0) ? a : -a;
        }
        fin = fin && std::isfinite(y[i]);
    }
    if (!fin) {
        on = fading = false;
        hasOrg = false;
        for (int i = 0; i < SUB; ++i) y[i] = 0.0f;
    }
}

void Voice::block(const int *knobs, bool trig, float note, int vel, float *out)
{
    float e[32];
    effOf(knobs, e);
    if (trig) {
        pnote = note;
        pvel = F((double)clampi(vel, 0, 127)) * INV127;
        pending = true;
        fading = on;
    }
    if (fading && on) {
        org.render(e, f, out);
        for (int i = 0; i < SUB; ++i) out[i] = out[i] * TRIM;
        org.post(out, e, f);
        for (int i = 0; i < SUB; ++i) out[i] = out[i] * (F(1.0) - F(i + 1) * F(1.0 / SUB));
        fading = on = false;
        check(out);
        return;
    }
    if (pending) {
        pending = false;
        const float nn = std::isfinite(pnote) ? pnote : 0.0f;
        f = noteHz(nn);
        if (!hasOrg) org.init(0x2545F491u + (uint32_t)slot), hasOrg = true;
        org.note(e, pvel);
        on = true;
    }
    if (!on) {
        for (int i = 0; i < SUB; ++i) out[i] = 0.0f;
        return;
    }
    org.render(e, f, out);
    for (int i = 0; i < SUB; ++i) out[i] = out[i] * TRIM;
    org.post(out, e, f);
    check(out);
}
}
}
