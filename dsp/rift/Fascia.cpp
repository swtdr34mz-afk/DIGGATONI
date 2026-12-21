/* SPDX-License-Identifier: AGPL-3.0-or-later (a port of RIFT's FASCIA; used in DIGGATONI with the author's permission)
 * FASCIA by de_patterning (De-Pattern/DN2-Rift, src/dnfw/fascia/live.py), operation for operation in float32.
 * No FMA contraction: every product and sum rounds on its own, as the contract (and the SHARC) does. */
#if defined(__clang__)
#pragma clang fp contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#endif
#include "Fascia.h"
#include "FasciaTables.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace rift
{
namespace fascia
{
namespace
{
inline float F(double x) { return (float)x; }
const double PI_ = 3.14159265358979323846;

const float FLOOR = 1.0e-10f;
const double GUARD = 1.0e4;
const float SAT = 1.0e3f;
const float REL_K1 = F(std::exp(std::log(1.0e-3) / (0.3 * RATE)));
const float REL_END = 1.0e-4f;
const float SQ15 = F(std::sqrt(1.5));
const float LOG2E = F(1.0 / std::log(2.0));
const float INV127 = F(1.0 / 127.0);
const float INVR = F(1.0 / RATE);
const float IDLE = F(IDLE_LEVEL);
const float OUT = F(OUT_LEVEL);

const float EXP2_C[6] = {F(1.0), F(0.6931513547897339), F(0.2401641458272934), F(0.05580046772956848),
                         F(0.009016658179461956), F(0.0018671966390684247)};
const float SIN_C[5] = {F(1.0), F(-0.16666658222675323), F(0.0083330562338233), F(-0.0001980914967134595),
                        F(2.6050893211504444e-06)};
const float COS_C[6] = {F(1.0), F(-0.5), F(0.04166664555668831), F(-0.0013888493413105607), F(2.4767618015175685e-05),
                        F(-2.6198048885817116e-07)};
const float EXPM1_C[6] = {F(1.0), F(1.0 / 2), F(1.0 / 6), F(1.0 / 24), F(1.0 / 120), F(1.0 / 720)};
const float TANH_N[4] = {F(135135.0 / 135135.0), F(17325.0 / 135135.0), F(378.0 / 135135.0), F(1.0 / 135135.0)};
const float TANH_D[4] = {F(135135.0 / 135135.0), F(62370.0 / 135135.0), F(3150.0 / 135135.0), F(28.0 / 135135.0)};
const float TANH_TOP = F(4.97);

inline uint32_t bits(float x) { uint32_t u; std::memcpy(&u, &x, 4); return u; }
inline float fromBits(uint32_t u) { float x; std::memcpy(&x, &u, 4); return x; }

inline float exp2f_(float x)
{
    x = std::min(std::max(x, F(-100.0)), F(100.0));
    const float i = std::floor(x), f = x - i;
    float p = EXP2_C[5];
    for (int c = 4; c >= 0; --c) p = p * f + EXP2_C[c];
    return std::ldexp(p, (int)i);
}
inline float sinp(float h)
{
    const float h2 = h * h;
    float p = SIN_C[4];
    for (int c = 3; c >= 0; --c) p = p * h2 + SIN_C[c];
    return p * h;
}
inline float cosp(float h)
{
    const float h2 = h * h;
    float p = COS_C[5];
    for (int c = 4; c >= 0; --c) p = p * h2 + COS_C[c];
    return p;
}
inline float expm1_(float y)
{
    float p = EXPM1_C[5];
    for (int c = 4; c >= 0; --c) p = p * y + EXPM1_C[c];
    return p * y;
}
inline float recip(float x)
{
    float r = fromBits(0x7EF311C7u - bits(x));
    for (int i = 0; i < 3; ++i) r = r * (F(2.0) - x * r);
    return r;
}
inline float rsqrt(float x)
{
    float r = fromBits(0x5F3759DFu - (bits(x) >> 1));
    const float hx = x * F(0.5);
    for (int i = 0; i < 3; ++i) r = r * (F(1.5) - (r * r) * hx);
    return r;
}
inline float sqrt_(float x) { return x > 0.0f ? x * rsqrt(std::max(x, F(1e-30))) : 0.0f; }
inline float tanh_r(float x)
{
    x = std::min(std::max(x, -TANH_TOP), TANH_TOP);
    const float x2 = x * x;
    float n = TANH_N[3], d = TANH_D[3];
    for (int c = 2; c >= 0; --c) n = n * x2 + TANH_N[c];
    for (int c = 2; c >= 0; --c) d = d * x2 + TANH_D[c];
    return (x * n) * recip(d);
}
inline float frac(float x) { return x - std::floor(x); }
inline float fl(float x) { return (-FLOOR < x && x < FLOOR) ? 0.0f : x; }
inline float tab(float x)
{
    x = std::min(std::max(x, 0.0f), F(SIN_N - 2));
    const int i = (int)std::trunc(x);
    const float f = x - (float)i, a = SIN_T[i];
    return a + f * (SIN_T[i + 1] - a);
}
inline float sin_t(float ph) { return tab(ph * F(256.0)); }
inline float cos_t(float ph) { return tab(ph * F(256.0) + F(64.0)); }
inline float u(int v) { return F(std::min(std::max(v, 0), 127)) * INV127; }
inline float expmap(int v, double lo, double hi) { return F(lo) * exp2f_(u(v) * F(std::log2(hi / lo))); }
inline float onepole_inv(float invSeconds, int samples = 1)
{
    return exp2f_(F(-samples * (1.0 / std::log(2.0)) / RATE) * invSeconds);
}
float smear_pole(float var, int stages)
{
    const float s = var * F(1.0 / stages);
    if (s <= 0.0f) return 0.0f;
    const float t = F(1.0) + F(2.0) * s;
    return (F(2.0) * s) * recip(t + sqrt_(F(1.0) + F(4.0) * s));
}
const double HANN_VAR = 1.0 / 12.0 - 1.0 / (2.0 * PI_ * PI_);

enum Kind { BMEMB, BPLATE, BBAR, BVIBE, BCHIME, BBELL, BGLASS, BTUBE, BSTRING, BOFF };
enum Type { STRIKE, BLOW, BOW, DUST, PULSE, TZFM };
enum ClickK { SNAP, TICK, NOISE, THUMP };
enum XMod { EXCITE, XBEND, CHOKE, TRADE };
enum Ctl { TYPA, TYPB, HARD, CDUST, CTZFM, BEND, MIX, DEC, BODA, BODB, TUNE, GEOM, MATL, POS, COUP, DAMP,
           MORPH, FORM, SHIFT, RING, SIDE, FOLD, LPG, CHAR, ATK, CLIK, CTYP, XMOD, FDBK, BUZZ, WATR, VARY };

inline int clampCtl(int v) { return std::min(std::max(v, 0), 127); }
inline int choice(int v, int n) { return std::min((clampCtl(v) * n) >> 7, n - 1); }

float LOG2R[9][MODES], RATIO[9][MODES];
float TG[6];
const float F_HI = F(0.45 * RATE), F_LO = F(15.0);
const float C_DECAY = F(-3.0 * std::log(10.0) / RATE);
const float H_SCALE = F(PI_ / RATE);
const double LOG2_440 = std::log2(440.0);
const float K_RAMP = F(1.0 / 96.0);
const float K_PE = F(std::exp(-BLOCK / (0.01 * RATE)));
const float BOW_LO = F(0.25 / 0.245), BOW_HI = F(100.0);
const float LIM_TH = F(LIMIT[0]);
const float LIM_KR = F(std::exp(-BLOCK / (LIMIT[2] * RATE)));
const float DC_A = F(std::exp(-2 * PI_ * 20.0 / RATE));
const float K_CHIRP = F(std::exp(-BLOCK / (0.004 * RATE)));
const float SQ2 = F(1.414);

struct Init {
    Init()
    {
        for (int k = 0; k < 9; ++k)
            for (int i = 0; i < MODES; ++i) {
                LOG2R[k][i] = F(std::log2(RATIOS[k][i]));
                RATIO[k][i] = exp2f_(LOG2R[k][i]);
            }
        for (int i = 0; i < 6; ++i) TG[i] = F(TYPE_GAIN[i]);
    }
} init_;

void f0Of(float note, int tune, float &f0, float &l2f0)
{
    const float nn = F(note) + (F(tune) - F(64.0)) * F(0.375);
    const float l2 = (nn - F(69.0)) * F(1.0 / 12.0);
    f0 = F(440.0) * exp2f_(l2);
    l2f0 = l2 + F(LOG2_440);
}

BC blockControls(const int *q, float vel)
{
    BC c;
    const float hv = F(0.5) + F(0.5) * vel;
    c.hard = u(q[HARD]) * hv;
    c.uhard = u(q[HARD]);
    c.tilt = F(1.2) * (F(1.0) - c.hard);
    c.geomE = F(0.6) + F(0.8) * u(q[GEOM]);
    c.invT60 = F(1.0 / 0.03) * exp2f_(-u(127 - q[DAMP]) * F(std::log2(400.0)));
    c.matl = u(q[MATL]);
    c.pos = F(0.02) + F(0.48) * u(q[POS]);
    c.bend = (u(q[BEND]) * F(7.0)) * (F(0.4) + F(0.6) * vel);
    c.ubend = u(q[BEND]);
    c.chirp = (u(q[HARD]) * vel) * F(0.6);
    c.lpg = u(q[LPG]) * F(6.0);
    c.ulpg = u(q[LPG]);
    c.coup = u(q[COUP]);
    c.xmod = choice(q[XMOD], 4);
    c.fdbk = u(q[FDBK]);
    c.buzz = u(q[BUZZ]);
    c.morph = u(q[MORPH]) * F(1.4);
    const float mix = u(q[MIX]) * F(PI_ / 2), side = u(q[SIDE]);
    c.ga = std::max(cosp(mix), 0.0f);
    c.gb = sinp(mix);
    c.dec = expmap(q[DEC], 0.004, 2.0);
    c.DUST = q[CDUST];
    c.udust = u(q[CDUST]);
    c.utz = u(q[CTZFM]);
    c.side = F(0.5) + F(6.5) * (side * sqrt_(side));
    c.ring = q[RING], c.shift = q[SHIFT], c.form = q[FORM], c.watr = q[WATR], c.fold = q[FOLD], c.chr = q[CHAR];
    c.LPG = q[LPG], c.TUNE = q[TUNE];
    return c;
}

float bowTable(float dv, float slope)
{
    const float y = std::fabs(dv * slope) + F(0.75), y2 = y * y;
    const float y4 = std::min(std::max(y2 * y2, BOW_LO), BOW_HI);
    const float kq = std::min(std::max(F(0.25) * recip(y4), F(0.0025)), F(0.245));
    return dv * kq;
}

/* twin_select: the T modes whose twins are kept */
int twinSelect(int kind, const float *L, const float *pair, float f0, const float *strike, int T, int *sel)
{
    const float geomE = strike[0], invT60 = strike[1], matl = strike[2], pos = strike[3], tilt = strike[4];
    float score[MODES];
    for (int i = 0; i < MODES; ++i) {
        const float lr = geomE * L[i], ratio = exp2f_(lr);
        const float f = std::min(std::max(ratio * f0, F_LO), F_HI);
        const float mt = std::min(std::max(matl + F(RING_BIAS[kind]), 0.0f), 1.0f), om = F(1.0) - mt;
        const float a1 = F(4.0) * (om * om) + F(0.015), a2 = F(2.0) * ((om * om) * om) + F(0.002);
        const float fk = f * F(0.001);
        const float inv = std::min(invT60 * ((fk * a2 + a1) * fk + F(1.0)), F(1000.0));
        const float sp = SPATIAL[kind] == 1.0 ? ratio : exp2f_(lr * F(SPATIAL[kind]));
        const float sh = std::fabs(sin_t(frac(sp * (pos * F(0.5)))));
        float s = ((sh * exp2f_(lr * (F(-0.7) * tilt))) * pair[i]) * rsqrt(inv);
        const bool alive = (ratio * f0 < F_HI) && (ratio * f0 > F_LO);
        score[i] = alive ? s : F(-1.0);
    }
    bool used[MODES] = {};
    for (int t = 0; t < T; ++t) {
        int best = -1;
        for (int i = 0; i < MODES; ++i)
            if (!used[i] && (best < 0 || score[i] > score[best])) best = i;
        used[best] = true;
    }
    int n = 0;
    for (int i = 0; i < MODES; ++i)
        if (used[i]) sel[n++] = i;
    return n;
}

enum Stage { S_RING, S_SHIFT, S_FORM, S_WATR, S_FOLD, S_CHAR, S_VCA, NSTAGE };
const bool RAMPED[NSTAGE] = {true, false, false, false, true, true, true};
const float FADE_STEP = F(1.0 / 4);

float shape(int st, float z, float par)
{
    if (st == S_FOLD) {
        const float dr = F(1.0) + F(8.0) * par, k = (dr * F(4.0)) * F(1.0 / (2 * PI_));
        return sin_t(frac(z * k)) * (F(0.25) * (F(1.0) - par * F(0.3)));
    }
    const float dr = F(1.0) + F(20.0) * (par * par), b0 = F(0.1) * par;
    return tanh_r(z * dr + b0) * recip(tanh_r(dr)) - tanh_r(b0);
}
}

const char *ctlName(int i) { return CTL_NAME[i]; }
int ctlDefault(int i) { return CTL_DEF[i]; }
const char *ctlText(int i, int v)
{
    static const char *const types[] = {"STRIKE", "BLOW", "BOW", "DUST", "PULSE", "TZFM"};
    static const char *const bodies[] = {"MEMB", "PLATE", "BAR", "VIBE", "CHIME", "BELL", "GLASS", "TUBE", "STRING", "OFF"};
    static const char *const clicks[] = {"SNAP", "TICK", "NOISE", "THUMP"};
    static const char *const xmods[] = {"EXCITE", "BEND", "CHOKE", "TRADE"};
    switch (i) {
    case TYPA: case TYPB: return types[choice(v, 6)];
    case BODA: return bodies[choice(v, 9)];
    case BODB: return bodies[choice(v, 10)];
    case CTYP: return clicks[choice(v, 4)];
    case XMOD: return xmods[choice(v, 4)];
    default: return nullptr;
    }
}

/* -- noise -- */
XS::XS(uint32_t seed)
{
    const uint64_t sd = seed & 0xFFFF;
    const uint32_t v = (uint32_t)((0x2545F491ull + (sd << 16) + sd) & 0xFFFFFFFFull);
    s = v ? v : 1;
    for (int i = 0; i < 3; ++i) next();
}
uint32_t XS::next()
{
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}
float XS::bi() { return F((double)(int32_t)next() * 0x1p-31); }
float XS::u01() { return F((double)(next() >> 8) * 0x1p-24); }
float XS::gauss()
{
    const float a = bi();
    return (a + bi()) * SQ15;
}

/* -- the bodies -- */
void Body::init(int kd, float f0, XS &rng, float vary, int twinsN, const float *strike)
{
    kind = kd;
    const float *L0 = LOG2R[kind];
    const double split = SPLIT[kind];
    float eps[MODES], ajm[MODES], offsm[MODES] = {}, ajt[MODES] = {};
    for (int k = 0; k < MODES; ++k) eps[k] = rng.bi() * (F(std::sqrt(3.0) * 0.0012 * (1.0 + 0.15 * k)) * vary);
    eps[0] = eps[0] * F(0.2);
    float g2[MODES];
    for (int k = 0; k < MODES; ++k) g2[k] = rng.gauss();
    const float gs = (F(0.10) * vary) * LOG2E;
    for (int k = 0; k < MODES; ++k) ajm[k] = exp2f_(g2[k] * gs);
    if (kind == BCHIME)
        for (int i = 0; i < 3; ++i) ajm[i] = ajm[i] * F(CHIME_WEIGHT[i]);
    if (split != 0.0) {
        float r1[MODES], r2[MODES];
        for (int k = 0; k < MODES; ++k) r1[k] = rng.u01();
        for (int k = 0; k < MODES; ++k) {
            const float beat = std::min(((f0 * RATIO[kind][k]) * F(split)) * (F(0.6) + F(0.8) * r1[k]), F(BEAT_MAX[kind]));
            offsm[k] = std::max(beat, F(0.15));
        }
        for (int k = 0; k < MODES; ++k) r2[k] = rng.u01();
        for (int k = 0; k < MODES; ++k) ajt[k] = ajm[k] * (F(0.5) + F(0.5) * r2[k]);
    }
    float Lj[MODES];
    for (int k = 0; k < MODES; ++k) Lj[k] = L0[k] + (eps[k] * (F(1.0) - F(0.5) * eps[k])) * LOG2E;
    if (split != 0.0) {
        const int T = std::max(0, std::min(twinsN, MODES));
        int sel[MODES], ns = 0;
        if (T >= MODES || !strike) {
            for (int i = 0; i < T; ++i) sel[ns++] = i;
        } else {
            float pair[MODES];
            for (int k = 0; k < MODES; ++k) pair[k] = ajm[k] + ajt[k];
            ns = twinSelect(kind, Lj, pair, f0, strike, T, sel);
        }
        bool folded[MODES];
        for (int k = 0; k < MODES; ++k) folded[k] = true;
        for (int i = 0; i < ns; ++i) folded[sel[i]] = false;
        for (int k = 0; k < MODES; ++k) {
            L[k] = Lj[k];
            aj[k] = folded[k] ? ajm[k] + ajt[k] : ajm[k];
            offs[k] = 0.0f;
            mult[k] = folded[k] ? 2.0f : 1.0f;
        }
        for (int i = 0; i < ns; ++i) {
            L[MODES + i] = Lj[sel[i]];
            aj[MODES + i] = ajt[sel[i]];
            offs[MODES + i] = offsm[sel[i]];
            mult[MODES + i] = 1.0f;
        }
        nfull = F(2 * MODES);
        n = MODES + ns;
    } else {
        for (int k = 0; k < MODES; ++k) L[k] = Lj[k], aj[k] = ajm[k], offs[k] = 0.0f, mult[k] = 1.0f;
        nfull = F(MODES);
        n = MODES;
    }
    spatial = F(SPATIAL[kind]);
    bias = F(RING_BIAS[kind]);
    for (int i = 0; i < MAXM; ++i) y[i] = d[i] = drift[i] = amp[i] = 0.0f;
    dsig = F(std::sqrt(3.0) * 1.5e-5) * vary;
    peak = F(1e-9);
    level = 1.0f;
    hasOg = hasOgPrev = rampOg = hasS2 = hasPrev = false;
}

void Body::coeffs(XS &rng, float f0b, float geomE, float invT60, float matl, float loss, float pos, float tilt, float mexp)
{
    for (int i = 0; i < n; ++i) drift[i] = drift[i] * F(0.995) + rng.bi() * dsig;
    float lr[MAXM], ratio[MAXM], shp[MAXM];
    bool alive[MAXM];
    const float mt = std::min(std::max(matl + bias, 0.0f), 1.0f), om = F(1.0) - mt;
    const float a1 = F(4.0) * (om * om) + F(0.015), a2 = F(2.0) * ((om * om) * om) + F(0.002);
    hasPrev = hasS2;
    for (int i = 0; i < n; ++i) {
        lr[i] = geomE * L[i];
        ratio[i] = exp2f_(lr[i]) * (F(1.0) + drift[i]);
        float f = ratio[i] * f0b + offs[i];
        alive[i] = (f < F_HI) && (f > F_LO);
        f = std::min(std::max(f, F_LO), F_HI);
        const float h = f * H_SCALE, s = sinp(h), swv = (F(2.0) * s) * cosp(h);
        const float fk = f * F(0.001), den = (fk * a2 + a1) * fk + F(1.0);
        const float lf = loss * std::max(ratio[i] - F(1.0), 0.0f) + F(1.0);
        float inv = std::min((invT60 * den) * lf, F(1000.0));
        if (!alive[i]) inv = F(1000.0);
        const float q = -expm1_(inv * C_DECAY), r = F(1.0) - q;
        m[i] = q * (F(2.0) - q);
        const float s2v = s * s;
        k[i] = q * q + F(4.0) * (r * s2v);
        ps2[i] = s2[i], psw[i] = sw[i];
        s2[i] = s2v, sw[i] = swv;
        const float sp = spatial == 1.0f ? ratio[i] : exp2f_(lr[i] * spatial);
        const float sh = std::fabs(sin_t(frac(sp * (pos * F(0.5)))));
        const float tw = exp2f_(lr[i] * (F(-0.7) * tilt));
        shp[i] = (sh * tw) * aj[i];
    }
    hasS2 = true;
    float S = 0.0f;
    for (int i = 0; i < n; ++i) S = S + shp[i];
    const float gn = OUT * recip(std::max(S, F(1e-6)));
    for (int i = 0; i < n; ++i) {
        amp[i] = alive[i] ? shp[i] * gn : 0.0f;
        b[i] = amp[i] * sw[i];
        phi[i] = amp[i] * F(4.0 / OUT_LEVEL);
    }
    hasOgPrev = hasOg;
    if (hasOg) std::memcpy(ogPrev, og, sizeof og);
    if (mexp > 0.0f) {
        float we[MAXM], W = 0.0f;
        for (int i = 0; i < n; ++i) we[i] = exp2f_(lr[i] * mexp);
        for (int i = 0; i < n; ++i) W = W + we[i] * mult[i];
        const float rw = nfull * recip(W);
        for (int i = 0; i < n; ++i) og[i] = we[i] * rw;
        hasOg = true;
    } else
        hasOg = false;
}

void Body::out(float Y[][BLOCK], float *o)
{
    if (hasOg) {
        if (rampOg && hasOgPrev) {
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < BLOCK; ++j) {
                    const float r = F(j + 1) * F(1.0 / BLOCK);
                    Y[i][j] = Y[i][j] * (ogPrev[i] + (og[i] - ogPrev[i]) * r);
                }
        } else
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < BLOCK; ++j) Y[i][j] = Y[i][j] * og[i];
    }
    for (int j = 0; j < BLOCK; ++j) {
        float s = Y[0][j];
        for (int i = 1; i < n; ++i) s = s + Y[i][j];
        o[j] = s;
    }
}

void Body::done(const float *o)
{
    float pk = 0.0f;
    for (int j = 0; j < BLOCK; ++j) pk = std::max(pk, std::fabs(o[j]));
    peak = std::max(peak, pk);
    level = pk * recip(peak);
}

void Body::run(const float *x, float *o)
{
    float Y[MAXM][BLOCK];
    for (int i = 0; i < n; ++i) {
        float yy = y[i], dd = d[i];
        const float mm = m[i], kk = k[i], bb = b[i];
        if (!x)
            for (int j = 0; j < BLOCK; ++j) {
                dd = dd - mm * dd;
                dd = dd - kk * yy;
                yy = yy + dd;
                Y[i][j] = yy;
            }
        else
            for (int j = 0; j < BLOCK; ++j) {
                dd = dd - mm * dd;
                dd = dd - kk * yy;
                dd = dd + bb * x[j];
                yy = yy + dd;
                Y[i][j] = yy;
            }
        y[i] = yy, d[i] = dd;
    }
    out(Y, o);
    done(o);
}

template <class Force> void Body::runDriven(Force &&force, const float *x, float *o)
{
    float Y[MAXM][BLOCK];
    for (int j = 0; j < BLOCK; ++j) {
        float v = phi[0] * d[0];
        for (int i = 1; i < n; ++i) v = v + phi[i] * d[i];
        v = v * F(40.0);
        float fj = force(j, v);
        if (x) fj = fj + x[j];
        for (int i = 0; i < n; ++i) {
            float dd = d[i];
            dd = dd - m[i] * dd;
            dd = dd - k[i] * y[i];
            dd = dd + b[i] * fj;
            y[i] = y[i] + dd;
            d[i] = dd;
            Y[i][j] = y[i];
        }
    }
    out(Y, o);
    done(o);
}

void Body::flush()
{
    for (int i = 0; i < n; ++i)
        if (std::fabs(y[i]) < FLOOR && std::fabs(d[i]) < FLOOR) y[i] = d[i] = 0.0f;
}
float Body::energy() const
{
    float a = 0.0f, c = 0.0f;
    for (int i = 0; i < n; ++i) a = std::max(a, std::fabs(y[i])), c = std::max(c, std::fabs(y[i] - d[i]));
    return a + c;
}
void Body::retune()
{
    if (!hasPrev) return;
    for (int i = 0; i < n; ++i) {
        const float t = d[i] - (F(2.0) * ps2[i]) * y[i];
        d[i] = (F(2.0) * s2[i]) * y[i] + t * (sw[i] * recip(std::max(psw[i], F(1e-6))));
    }
}
void Body::scaleY(float s)
{
    for (int i = 0; i < n; ++i) {
        const float t = (F(1.0) - s) * y[i];
        y[i] = y[i] - t;
        d[i] = d[i] - t;
    }
}
bool Body::ok() const
{
    for (int i = 0; i < n; ++i)
        if (!std::isfinite(y[i]) || !std::isfinite(d[i]) || std::fabs(y[i]) >= GUARD || std::fabs(d[i]) >= GUARD) return false;
    return true;
}

/* -- the exciters -- */
void Smear::init(float a)
{
    ca = F(1.0) - a;
    s[0] = s[1] = s[2] = s[3] = 0.0f;
}
float Smear::operator()(float x)
{
    for (int i = 0; i < 4; ++i) {
        s[i] = fl(s[i] + (x - s[i]) * ca);
        x = s[i];
    }
    return x;
}

void TZ::setup(float f0, float ratio, float depth, float tau)
{
    ci = f0 * INVR;
    fm = (f0 * ratio) * INVR;
    d6 = depth * F(6.0);
    ki = onepole_inv(recip(tau));
    ko = onepole_inv(recip(F(3.0) * tau + F(0.005)));
}
float TZ::operator()()
{
    const float mv = sin_t(mph);
    mph = frac(mph + fm);
    const float inc = ci + ((ei * d6) * mv) * fm;
    cph = frac(cph + inc);
    const float y = sin_t(cph) * eo;
    ei = fl(ei * ki);
    eo = fl(eo * ko);
    return y;
}

void Gen::init(int kd, const int *q, float f0_, float vel_, uint32_t seed)
{
    kind = kd, vel = vel_, rng = XS(seed), k = 0;
    const float hard = u(q[HARD]) * (F(0.5) + F(0.5) * vel);
    width = F(4.0e-3) * exp2f_(hard * F(std::log2(0.0125)));
    pn = std::max((int)std::trunc(width * F(RATE)), 2);
    pinv = recip(F(pn));
    en = 1.0f;
    hasBurst = q[CTZFM] > 0 && kind != TZFM;
    burst = TZ(), tz = TZ();
    if (kind == DUST) {
        const int dn = std::max((int)std::trunc(std::max(width, F(1e-4)) * F(RATE)), 2);
        grain.init(smear_pole(F(HANN_VAR) * (F(dn) * F(dn)), 4));
    }
    ph = 0.0f, pe = 1.0f, ep = 1.0f, c = nullptr, f0 = f0_;
}
void Gen::setup()
{
    const float dec = c->dec;
    if (hasBurst) burst.setup(f0, c->side, c->utz, std::min(dec, F(0.03)));
    if (kind == STRIKE) {
        kn = onepole_inv(recip(dec * F(0.25)));
        cn = F(0.15) * c->udust;
    } else if (kind == DUST) {
        const float dens = expmap(c->DUST, 5.0, 3000.0) * (F(0.5) + vel);
        pd = dens * INVR;
        kd = onepole_inv(recip(dec));
        ga = F(2.0) * rsqrt(std::max(dens * dec, F(1.0)));
    } else if (kind == PULSE) {
        const float ub3 = c->ubend * F(3.0), c2 = (f0 * F(2.0)) * INVR;
        const float i0 = c2 * exp2f_(ub3 * pe);
        pe = pe * K_PE;
        const float i1 = c2 * exp2f_(ub3 * pe);
        inc0 = i0, dinc = (i1 - i0) * F(1.0 / BLOCK);
        kep = onepole_inv(recip(dec * F(0.3)));
    } else if (kind == TZFM)
        tz.setup(f0, c->side, std::max(c->utz, F(0.15)), dec);
}
float Gen::operator()()
{
    if (k % BLOCK == 0) setup();
    float pulse = 0.0f, rest = 0.0f;
    if (kind == STRIKE) {
        if (k < pn) pulse = (F(1.0) - cos_t(F(k) * pinv)) * pinv;
        if (cn != 0.0f && en != 0.0f) {
            rest = (rng.gauss() * en) * cn;
            en = fl(en * kn);
        }
    } else if (kind == DUST) {
        float ev = 0.0f;
        if (rng.u01() < pd * en) ev = rng.bi() * ga;
        en = fl(en * kd);
        rest = grain(ev);
    } else if (kind == PULSE) {
        ph = frac(ph + (inc0 + F(k % BLOCK) * dinc));
        rest = sin_t(ph) * ep;
        ep = fl(ep * kep);
    } else
        rest = tz();
    float x = (pulse + rest) * TG[kind];
    if (hasBurst) x = x + burst() * TG[TZFM];
    k = k + 1;
    return x * vel;
}

void Exciter::init(int kd, const int *q, float f0, float vel_, XS &r, uint32_t seed)
{
    kind = kd, vel = vel_, rng = &r, t = 0;
    atk = q[ATK] > 0 ? expmap(q[ATK], 0.0002, 0.5) : 0.0f;
    driven = kind == BOW || kind == BLOW;
    isDone = false, nEnd = 1, latched = false, hasLag = false, hasPress = false, nPress = 0;
    if (!driven) {
        gen.init(kind, q, f0, vel, seed);
        if (atk > 0.0f) {
            const int mm = std::max((int)std::trunc(atk * F(RATE)), 2);
            am = mm;
            cS = F(6.0) * recip((F(mm - 1) * F(mm)) * F(2 * mm - 1));
            fm = F(mm), fm2 = F(mm) * F(mm);
            accStart[0] = 0, accStart[1] = mm;
            for (auto &a : acc) a[0] = a[1] = a[2] = 0.0f;
            lag.init(kind, q, f0, vel, seed);
            hasLag = true;
        }
    }
    oq = 1.0f, hold = 1.0f;
    if (kind == BOW) {
        const float rr = r.u01();
        sph = (rr * F(6.0)) * F(1.0 / (2.0 * PI_));
        grit = 0.0f;
    }
    if (kind == BLOW) breath = 0.0f;
}

void Exciter::genBlock(const BC &cIn, float f0In, float *out)
{
    const int k0 = t;
    const BC *c = &cIn;
    float f0 = f0In;
    if (atk > 0.0f && !driven) {
        if (!latched) latchC = cIn, latchF0 = f0In, latched = true;
        c = &latchC, f0 = latchF0;
    }
    nEnd = (int)std::trunc(((c->dec * F(4.0) + F(0.01)) + atk) * F(RATE));
    for (int j = 0; j < BLOCK; ++j) out[j] = 0.0f;
    if (isDone || k0 >= nEnd) {
        isDone = true;
        hasPress = false;
        t = k0 + BLOCK;
        return;
    }
    if (driven) {
        runDriven(*c, k0);
        return;
    }
    gen.c = c, gen.f0 = f0;
    if (hasLag) lag.c = c, lag.f0 = f0;
    for (int j = 0; j < BLOCK; ++j) {
        const int k = k0 + j;
        if (k >= nEnd) {
            isDone = true;
            break;
        }
        const float x = gen();
        if (!hasLag) {
            out[j] = x;
            continue;
        }
        const int mm = am;
        const float xo = k >= mm ? lag() : 0.0f;
        float y = 0.0f;
        for (int w = 0; w < 2; ++w) {
            float *a = acc[w];
            if (k == accStart[w] + 2 * mm) accStart[w] = k, a[0] = a[1] = a[2] = 0.0f;
            if (k < accStart[w]) continue;
            a[2] = (a[2] + F(2.0) * a[1]) + a[0];
            a[1] = a[1] + a[0];
            a[0] = a[0] + x;
            if (k - mm >= accStart[w]) {
                a[0] = a[0] - xo;
                a[1] = a[1] - xo * fm;
                a[2] = a[2] - xo * fm2;
            }
            if (accStart[w] == 0 || k >= accStart[w] + mm) y = a[2];
        }
        out[j] = y * cS;
    }
    t = k0 + BLOCK;
    if (t >= nEnd) isDone = true;
}

void Exciter::runDriven(const BC &c, int k0)
{
    const float decR = c.dec * F(RATE);
    const bool bow = kind == BOW;
    const float kh = F(std::exp(-1.0 / ((bow ? 0.08 : 0.06) * RATE)));
    const float pv = bow ? (F(0.2) + F(0.8) * vel) : (F(0.4) + F(0.6) * vel);
    const bool hasKo = atk > 0.0f;
    const float ko = hasKo ? onepole_inv(recip(atk * F(1.0 / 3.0))) : 0.0f;
    float pg = 0, ud = 0, sinc = 0, a = 0, ca = 0, bg = 0;
    if (bow) {
        pg = expmap(c.DUST, 20.0, 4000.0) * INVR;
        ud = c.udust;
        sinc = F(0.7) * INVR;
    } else {
        const float cut = F(400.0) * exp2f_(c.uhard * F(std::log2(30.0)));
        a = exp2f_(cut * F(-2.0 * PI_ / std::log(2.0) / RATE));
        ca = F(1.0) - a;
        bg = F(0.3) + F(0.7) * c.udust;
    }
    int n = 0;
    for (int j = 0; j < BLOCK; ++j) press[j] = drive[j] = 0.0f;
    for (int j = 0; j < BLOCK; ++j) {
        const int k = k0 + j;
        if (k >= nEnd) break;
        float on;
        if (!hasKo)
            on = std::min(F(k) * K_RAMP, F(1.0));
        else {
            on = F(1.0) - oq;
            oq = oq * ko;
        }
        if (F(k) > decR) hold = hold * kh;
        const float pr = (on * hold) * pv;
        if (bow) {
            float sp = F(0.25) + F(0.15) * sin_t(sph);
            sph = frac(sph + sinc);
            if (ud != 0.0f) {
                float ev = 0.0f;
                if (rng->u01() < pg) ev = rng->bi();
                grit = grit * F(0.6) + ev;
                sp = sp * (F(1.0) + (grit * ud) * F(0.5));
            } else
                grit = 0.0f;
            press[j] = pr, drive[j] = sp;
        } else {
            breath = ca * rng->gauss() + a * breath;
            press[j] = pr * (F(1.0) + breath * bg);
        }
        n = j + 1;
    }
    nPress = n, hasPress = n > 0;
    t = k0 + BLOCK;
    if (t >= nEnd) isDone = true;
}

float Exciter::force(const BC &c, float g, int j, float v) const
{
    if (j >= nPress) return 0.0f;
    if (kind == BOW) {
        const float slope = F(1.5) + F(6.0) * (F(1.0) - c.hard);
        const float gb = (F(4.0) * g) * (F(0.5) + F(1.5) * c.hard);
        return (bowTable(drive[j] - v, slope) * press[j]) * gb;
    }
    const float gf = F(0.03) * g, dp = press[j] - v * F(0.6);
    return (dp * std::max(0.0f, F(1.0) - std::fabs(dp) * F(0.9))) * gf;
}

/* -- clicks -- */
void Click::init(int kd, float hard, float lvl, XS &r)
{
    kind = kd, rng = &r, k = 0, level = lvl;
    const float h1 = F(1.0) - hard;
    if (kind == SNAP) {
        n = std::max((int)std::trunc((F(0.00015) + F(0.0006) * h1) * F(RATE)), 3);
        ninv = recip(F(n));
        len = n + 1;
        gain = F(n) * F(0.35);
    } else if (kind == TICK) {
        len = (int)(0.004 * RATE);
        inc = (F(2500.0) + F(3000.0) * hard) * INVR;
        ke = onepole_inv(recip(F(0.0004) + F(0.0008) * h1));
    } else if (kind == NOISE) {
        len = (int)(0.012 * RATE);
        prev = 0.0f;
        ke = onepole_inv(recip(F(0.0008) + F(0.003) * h1));
    } else {
        len = (int)(0.06 * RATE);
        ke = onepole_inv(recip(F(0.012) + F(0.01) * h1));
        kp = F(std::exp(-1.0 / (0.008 * RATE)));
        pe = 1.0f;
    }
    ph = 0.0f, e = 1.0f;
}
float Click::hann(int j) const
{
    if (j < 0 || j >= n) return 0.0f;
    return F(0.5) - F(0.5) * cos_t(F(j) * ninv);
}
void Click::block(float *o)
{
    for (int j = 0; j < BLOCK; ++j) {
        o[j] = 0.0f;
        if (k >= len) continue;
        float x;
        if (kind == SNAP)
            x = (hann(k) - hann(k - 1)) * gain;
        else if (kind == TICK) {
            x = sin_t(ph) * e;
            ph = frac(ph + inc);
            e = e * ke;
        } else if (kind == NOISE) {
            const float g = rng->gauss();
            x = ((g - prev) * e) * F(0.5);
            prev = g;
            e = e * ke;
        } else {
            ph = frac(ph + (F(40.0) + F(50.0) * pe) * INVR);
            pe = pe * kp;
            x = sin_t(ph) * e;
            e = e * ke;
        }
        o[j] = x * level;
        k = k + 1;
    }
}

/* -- after the bodies -- */
void SVF::reset(int nn)
{
    n = nn;
    for (int i = 0; i < 6; ++i) ic1[i] = ic2[i] = 0.0f;
}
void SVF::set(const float *fc, float q)
{
    kk = F(1.0) * recip(q);
    for (int i = 0; i < n; ++i) {
        const float f = std::min(fc[i], F_HI), h = f * H_SCALE;
        const float g = sinp(h) * recip(cosp(h));
        a1[i] = recip(F(1.0) + g * (g + kk));
        a2[i] = g * a1[i];
        a3[i] = g * a2[i];
    }
}
void SVF::tick(const float *x, float *v1, float *v2)
{
    for (int i = 0; i < n; ++i) {
        const float v3 = x[i] - ic2[i];
        v1[i] = a1[i] * ic1[i] + a2[i] * v3;
        v2[i] = (ic2[i] + a2[i] * ic1[i]) + a3[i] * v3;
        ic1[i] = F(2.0) * v1[i] - ic1[i];
        ic2[i] = F(2.0) * v2[i] - ic2[i];
    }
}
void SVF::flush()
{
    for (int i = 0; i < n; ++i) {
        if (std::fabs(ic1[i]) < FLOOR) ic1[i] = 0.0f;
        if (std::fabs(ic2[i]) < FLOOR) ic2[i] = 0.0f;
    }
}

void Shifter::reset()
{
    in1 = in2 = iprev = ph = 0.0f;
    for (int i = 0; i < 4; ++i) ay1[i] = ay2[i] = by1[i] = by2[i] = 0.0f;
}
static float chain(float x, float in2, const float *c2, float *y1, float *y2)
{
    float old2 = in2;
    for (int i = 0; i < 4; ++i) {
        const float y = c2[i] * (x + y2[i]) - old2;
        old2 = y2[i];
        y2[i] = y1[i];
        y1[i] = y;
        x = y;
    }
    return x;
}
float Shifter::tick(float x, float inc)
{
    const float ya = chain(x, in2, A2, ay1, ay2), yb = chain(x, in2, B2, by1, by2);
    in2 = in1, in1 = x;
    const float i = iprev;
    iprev = ya;
    const float y = i * cos_t(ph) + yb * sin_t(ph);
    ph = frac(ph + inc);
    return y;
}
void Shifter::flush()
{
    for (float *a : {ay1, ay2, by1, by2})
        for (int i = 0; i < 4; ++i)
            if (std::fabs(a[i]) < FLOOR) a[i] = 0.0f;
}

void Water::reset()
{
    lp1.reset(1), lp2.reset(1), an.reset(6), car.reset(6);
    for (int i = 0; i < 6; ++i) e[i] = es[i] = 0.0f;
    ss = sw = 0.0f;
    hasG = hasAmt = hasKey = false;
}
void Water::set(float f0, float l2f0, float am)
{
    if (hasKey && keyF0 == f0 && keyAmt == am) return;
    hasKey = true, keyF0 = f0, keyAmt = am;
    const float lf = f0 * F(1.8);
    lp1.set(&lf, F(std::sqrt(0.5)));
    lp2.set(&lf, F(std::sqrt(0.5)));
    const float span = std::min(F(5.0), F(std::log2(9000.0 / 2.2)) - l2f0), b0 = f0 * F(2.2);
    float fc[6], fcc[6];
    for (int i = 0; i < 6; ++i) {
        fc[i] = b0 * exp2f_(span * F(WATER_USE[i] / 7.0));
        use[i] = fc[i] <= F(0.4 * RATE);
        if (!use[i]) fc[i] = F(1000.0);
    }
    an.set(fc, F(3.0));
    const float cm = F(1.04) + F(0.04) * am;
    for (int i = 0; i < 6; ++i) fcc[i] = fc[i] * cm;
    car.set(fcc, F(14.0));
}
void Water::block(const float *z, float am, float *o)
{
    const float KA1 = F(std::exp(-1 / (0.0008 * RATE))), KR1 = F(std::exp(-1 / (0.012 * RATE)));
    const float KA2 = F(std::exp(-1 / (0.02 * RATE))), KR2 = F(std::exp(-1 / (0.15 * RATE)));
    float body[BLOCK], skin[BLOCK], wet[BLOCK];
    for (int j = 0; j < BLOCK; ++j) {
        float v1[6], v2[6], l1, l2;
        lp1.tick(&z[j], v1, &l1);
        lp2.tick(&l1, v1, &l2);
        const float bb = l2, s = z[j] - bb;
        body[j] = bb, skin[j] = s;
        float sv[6], v1a[6], v1c[6];
        for (int i = 0; i < 6; ++i) sv[i] = s;
        an.tick(sv, v1a, v2);
        car.tick(sv, v1c, v2);
        float w = 0.0f;
        for (int i = 0; i < 6; ++i) {
            const float anv = an.kk * v1a[i], cv = car.kk * v1c[i], av = std::fabs(anv);
            e[i] = av + (e[i] - av) * (av > e[i] ? KA1 : KR1);
            es[i] = av + (es[i] - av) * (av > es[i] ? KA2 : KR2);
            const float ratio = e[i] * recip(es[i] + F(1e-6));
            const float gate = std::min(ratio * ratio, F(6.0));
            const float wi = use[i] ? cv * gate : 0.0f;
            w = i == 0 ? wi : w + wi;
        }
        wet[j] = w;
    }
    for (int j = 0; j < BLOCK; ++j) {
        ss = ss + skin[j] * skin[j];
        sw = sw + wet[j] * wet[j];
    }
    float gg = sw > F(1e-20) ? sqrt_(ss * recip(sw)) : F(1.0);
    gg = std::min(gg, F(16.0));
    const float g0 = hasG ? g : gg;
    g = gg, hasG = true;
    const float a1 = am, a0 = hasAmt ? amt : a1;
    amt = a1, hasAmt = true;
    for (int j = 0; j < BLOCK; ++j) {
        const float st = F(j + 1) * F(1.0 / BLOCK);
        const float ramp = g0 + (gg - g0) * st;
        const float a = a0 == a1 ? a1 : a0 + (a1 - a0) * st;
        o[j] = (body[j] + skin[j] * (F(1.0) - a)) + (wet[j] * ramp) * a;
    }
}
void Water::flush()
{
    lp1.flush(), lp2.flush(), an.flush(), car.flush();
    for (int i = 0; i < 6; ++i) {
        if (std::fabs(e[i]) < FLOOR) e[i] = 0.0f;
        if (std::fabs(es[i]) < FLOOR) es[i] = 0.0f;
    }
}

/* -- the voice -- */
void Voice::noteOn(float nt, float vl)
{
    pNote = std::isfinite(nt) ? nt : 0.0f;
    pVel = std::isfinite(vl) ? std::min(std::max(vl, 0.0f), 1.0f) : 1.0f;
    pending = true;
    fading = on;
}

void Voice::strike(const int *q)
{
    pending = false;
    note = pNote, vel = pVel;
    rng = XS(seed);
    vary = u(q[VARY]) * F(3.2);
    float f0, l2;
    f0Of(note, q[TUNE], f0, l2);
    const int ka = choice(q[BODA], 9), kb = choice(q[BODB], 10);
    const BC c0 = blockControls(q, vel);
    const float st[5] = {c0.geomE, c0.invT60, c0.matl, c0.pos, c0.tilt};
    a.init(ka, f0, rng, vary, twins, st);
    bratio = F(B_RATIO[kb]);
    const float stb[5] = {c0.geomE, c0.invT60, c0.matl, c0.pos * F(0.73), c0.tilt};
    hasB = kb != BOFF;
    if (hasB) b.init(kb, f0 * bratio, rng, vary, twins, stb);
    ea.init(choice(q[TYPA], 6), q, f0, vel, rng, seed * 4 + 1);
    eb.init(choice(q[TYPB], 6), q, f0, vel, rng, seed * 4 + 2);
    const float hard = u(q[HARD]) * (F(0.5) + F(0.5) * vel);
    hasClk = q[CLIK] > 0;
    if (hasClk) clk.init(choice(q[CTYP], 4), hard, (u(q[CLIK]) * vel) * F(0.5), rng);
    t = 0;
    sat = off = false, rg = 1.0f;
    cenv = lenv = menv = venv = 1.0f;
    for (float &x : obPrev) x = 0.0f;
    rattle = dcX = dcY = lim = ringPh = 0.0f;
    for (int i = 0; i < NSTAGE; ++i) hasLv[i] = hasPar[i] = false, lv[i] = par[i] = 0.0f;
    hasPitch = false;
    hasShift = hasForm = hasWater = hasFormWet = hasFormV = false;
    on = true, fading = false, blocks = 0;
}

void Voice::block(const int *controls, float *out)
{
    int q[NCTL];
    for (int i = 0; i < NCTL; ++i) q[i] = clampCtl(controls[i]);
    if (fading && on) {
        runBlock(q, out);
        fading = false, on = false;
        for (int j = 0; j < BLOCK; ++j) out[j] = out[j] * (F(1.0) - F(j + 1) * F(1.0 / BLOCK));
        return;
    }
    if (pending) strike(q);
    if (!on) {
        for (int j = 0; j < BLOCK; ++j) out[j] = 0.0f;
        return;
    }
    runBlock(q, out);
}

void Voice::runBlock(const int *q, float *z)
{
    const BC c = blockControls(q, vel);
    float f0, l2f0;
    f0Of(note, q[TUNE], f0, l2f0);
    float x[BLOCK] = {}, s[BLOCK];
    bool hasX = false;
    Exciter *ex[2] = {&ea, &eb};
    const float gg[2] = {c.ga, c.gb};
    for (int e = 0; e < 2; ++e) {
        if (ex[e]->isDone) {
            ex[e]->hasPress = false;
            continue;
        }
        ex[e]->genBlock(c, f0, s);
        if (!ex[e]->driven) {
            for (int j = 0; j < BLOCK; ++j) x[j] = x[j] + s[j] * gg[e];
            hasX = true;
        }
    }
    const bool excDone = ea.isDone && eb.isDone;
    const float ch = c.chirp * cenv;
    cenv = fl(cenv * K_CHIRP);
    const float bend = exp2f_((c.bend * a.level + ch) * F(1.0 / 12.0));
    const float gl = lenv;
    lenv = fl(lenv * onepole_inv(std::min(c.invT60 * F(4.0), F(100.0)), BLOCK));
    const float loss = c.lpg * (F(1.0) - gl);
    const int xmod = c.xmod;
    const float back = c.fdbk + (xmod == TRADE ? c.coup : 0.0f);
    if (hasB && back > 0.0f) {
        bool any = false;
        for (int j = 0; j < BLOCK; ++j) {
            x[j] = x[j] + (tanh_r(obPrev[j] * F(2.0)) * back) * F(0.08);
            any = any || obPrev[j] != 0.0f;
        }
        hasX = hasX || any;
    }
    const bool retune = hasPitch && !(pitchL2 == l2f0 && pitchG == c.geomE);
    hasPitch = true, pitchL2 = l2f0, pitchG = c.geomE;
    float mexp = 0.0f;
    const bool hasM0 = blocks != 0;
    const float m0 = morph;
    morph = blocks == 0 ? c.morph : morph + (c.morph - morph) * F(0.25);
    if (morph < F(1e-6)) morph = 0.0f;
    a.rampOg = hasM0 && m0 != morph;
    if (hasB) b.rampOg = a.rampOg;
    if (morph > 0.0f) mexp = (morph * (F(1.0) - menv)) * F(0.5);
    menv = fl(menv * onepole_inv(std::min(c.invT60 * F(1.0 / 0.35), F(20.0)), BLOCK));
    a.coeffs(rng, f0 * bend, c.geomE, c.invT60, c.matl, loss, c.pos, c.tilt, mexp);
    if (retune) a.retune();
    const bool fa = ea.forceOn(c.ga), fb = eb.forceOn(c.gb);
    float oa[BLOCK], ob[BLOCK] = {};
    const float *xa = hasX ? x : nullptr;
    if (fa || fb)
        a.runDriven(
            [&](int j, float v) {
                if (fa && fb) return ea.force(c, c.ga, j, v) + eb.force(c, c.gb, j, v);
                return fa ? ea.force(c, c.ga, j, v) : eb.force(c, c.gb, j, v);
            },
            xa, oa);
    else
        a.run(xa, oa);
    bool hasBz = false;
    float bz[BLOCK];
    if (c.buzz > 0.0f) {
        hasBz = true;
        const float gap = F(0.25) * (F(1.0) - c.buzz) + F(0.004);
        float nz[BLOCK];
        for (int j = 0; j < BLOCK; ++j) nz[j] = rng.gauss();
        for (int j = 0; j < BLOCK; ++j) {
            const float ex2 = std::max(std::fabs(oa[j]) - gap, 0.0f);
            const float prev = j == 0 ? rattle : nz[j - 1];
            const float hp = nz[j] - prev;
            const float sg = oa[j] > 0.0f ? 1.0f : (oa[j] < 0.0f ? -1.0f : 0.0f);
            bz[j] = ((hp * ex2) * F(0.8) + (sg * ex2) * F(0.5)) * c.buzz;
        }
        rattle = nz[BLOCK - 1];
    }
    if (hasB) {
        float invTb = c.invT60;
        float bb = exp2f_((c.bend * b.level + ch) * F(1.0 / 12.0));
        float xb[BLOCK];
        for (int j = 0; j < BLOCK; ++j) xb[j] = hasBz ? x[j] + bz[j] * F(0.5) : x[j];
        bool hasXb = hasX || hasBz;
        const float coup = c.coup;
        if (xmod == EXCITE || xmod == TRADE) {
            bool any = false;
            for (int j = 0; j < BLOCK; ++j) {
                xb[j] = (F(1.0) - coup) * xb[j] + (coup * std::min(std::max(oa[j], F(-1.0)), F(1.0))) * F(0.5);
                any = any || oa[j] != 0.0f;
            }
            hasXb = hasXb || (coup > 0.0f && any);
        } else if (xmod == XBEND)
            bb = bb * exp2f_(coup * a.level);
        else if (xmod == CHOKE)
            invTb = invTb * (F(1.0) + (coup * F(30.0)) * a.level);
        b.coeffs(rng, (f0 * bratio) * bb, c.geomE, invTb, c.matl, loss, c.pos * F(0.73), c.tilt, mexp);
        if (retune) b.retune();
        b.run(hasXb ? xb : nullptr, ob);
        if (xmod == TRADE) a.scaleY(F(1.0) - coup * F(0.002));
        std::memcpy(obPrev, ob, sizeof ob);
    }
    float y[BLOCK];
    for (int j = 0; j < BLOCK; ++j) {
        y[j] = oa[j] + ob[j];
        if (hasBz) y[j] = y[j] + bz[j];
    }
    a.flush();
    if (hasB) b.flush();
    for (Exciter *e : ex)
        if (e->driven) {
            e->oq = fl(e->oq);
            e->hold = fl(e->hold);
            if (e->kind == BOW)
                e->grit = fl(e->grit);
            else
                e->breath = fl(e->breath);
        }
    bool ended = false;
    float ymax = 0.0f;
    for (float v : y) ymax = std::max(ymax, std::fabs(v));
    if (excDone && (!hasClk || clk.done()) && ymax < IDLE && a.energy() < IDLE && (!hasB || b.energy() < IDLE)) ended = true;
    if (hasClk && !clk.done()) {
        float ck[BLOCK];
        clk.block(ck);
        for (int j = 0; j < BLOCK; ++j) y[j] = y[j] + ck[j];
    }
    float x1 = dcX, y1 = dcY;
    for (int j = 0; j < BLOCK; ++j) {
        y1 = (y[j] - x1) + DC_A * y1;
        x1 = y[j];
        z[j] = y1;
    }
    dcX = x1, dcY = std::fabs(y1) < FLOOR ? 0.0f : y1;
    float pk = 0.0f;
    for (int j = 0; j < BLOCK; ++j) pk = std::max(pk, std::fabs(z[j]));
    lim = pk > lim ? pk : lim * LIM_KR;
    if (lim > LIM_TH) {
        const float g = LIM_TH * recip(lim);
        for (int j = 0; j < BLOCK; ++j) z[j] = z[j] * g;
    }
    post(z, oa, ob, c, f0, l2f0);
    if (sat && off) {
        float g = rg;
        for (int j = 0; j < BLOCK; ++j) {
            g = g * REL_K1;
            z[j] = z[j] * g;
        }
        rg = g;
        if (g < REL_END) ended = true;
    }
    t += BLOCK;
    blocks += 1;
    float smx = 0.0f;
    bool nan = false;
    for (Body *bd : {&a, &b}) {
        if (bd == &b && !hasB) continue;
        for (int i = 0; i < bd->n; ++i) {
            nan = nan || std::isnan(bd->y[i]) || std::isnan(bd->d[i]);
            smx = std::max(smx, std::max(std::fabs(bd->y[i]), std::fabs(bd->d[i])));
        }
    }
    if (!nan && smx > SAT && std::isfinite(smx)) {
        const float sc = SAT * recip(smx);
        for (Body *bd : {&a, &b}) {
            if (bd == &b && !hasB) continue;
            for (int i = 0; i < bd->n; ++i) bd->y[i] = bd->y[i] * sc, bd->d[i] = bd->d[i] * sc;
        }
        sat = true;
    }
    bool fin = true;
    for (int j = 0; j < BLOCK; ++j) fin = fin && std::isfinite(z[j]);
    if (!(a.ok() && (!hasB || b.ok()) && fin)) {
        faults++;
        on = false;
        for (int j = 0; j < BLOCK; ++j) z[j] = 0.0f;
        return;
    }
    if (ended) on = false;
}

void Voice::post(float *z, const float *ra, const float *rb, const BC &c, float f0, float l2f0)
{
    const bool first = blocks == 0;
    const bool ons[NSTAGE] = {c.ring > 0, c.shift != 64, c.form > 0, c.watr > 0, c.fold > 0, c.chr > 0, c.LPG > 0};
    const float kv = onepole_inv(std::min(c.invT60, F(100.0)));
    float g[BLOCK];
    for (int st = 0; st < NSTAGE; ++st) {
        const bool o = ons[st];
        float lv0 = hasLv[st] ? lv[st] : 0.0f, lv1;
        if (first)
            lv0 = lv1 = o ? 1.0f : 0.0f;
        else
            lv1 = o ? std::min(lv0 + FADE_STEP, F(1.0)) : std::max(lv0 - FADE_STEP, 0.0f);
        lv[st] = lv1, hasLv[st] = true;
        const bool hadP0 = hasPar[st];
        const float p0 = par[st];
        if (o) {
            float p;
            switch (st) {
            case S_RING: p = u(c.ring); break;
            case S_SHIFT: {
                const float sv = (F(c.shift) - F(64.0)) * F(1.0 / 63.0);
                const float hz = F(5.0) * exp2f_(std::fabs(sv) * F(std::log2(400.0)));
                p = (sv > 0.0f ? hz : -hz) * INVR;
                break;
            }
            case S_FORM: p = (float)c.form; break;
            case S_WATR: p = u(c.watr); break;
            case S_FOLD: p = u(c.fold); break;
            case S_CHAR: p = u(c.chr); break;
            default: p = c.ulpg;
            }
            par[st] = p, hasPar[st] = true;
        }
        const bool useP0 = !first && RAMPED[st] && hadP0 && p0 != par[st];
        if (st == S_VCA) {
            float e = venv;
            for (int j = 0; j < BLOCK; ++j) {
                g[j] = e;
                e = e * kv;
            }
            venv = fl(e);
        }
        if (lv0 == 0.0f && lv1 == 0.0f) {
            if (st == S_SHIFT) hasShift = false;
            else if (st == S_FORM) hasForm = false, hasFormV = false, hasFormWet = false;
            else if (st == S_WATR) hasWater = false;
            continue;
        }
        float w[BLOCK];
        stage(st, z, ra, rb, f0, l2f0, par[st], g, useP0, p0, w);
        if (lv0 == 1.0f && lv1 == 1.0f)
            std::memcpy(z, w, sizeof w);
        else
            for (int j = 0; j < BLOCK; ++j) {
                const float r = lv0 + (lv1 - lv0) * (F(j + 1) * F(1.0 / BLOCK));
                z[j] = z[j] + r * (w[j] - z[j]);
            }
    }
    for (int j = 0; j < BLOCK; ++j) z[j] = tanh_r(z[j] * F(1.5)) * F(1.0 / 1.5);
}

void Voice::stage(int st, const float *z, const float *ra, const float *rb, float f0, float l2f0, float p, const float *g,
                  bool ramp, float p0, float *w)
{
    auto rr = [](int j) { return F(j + 1) * F(1.0 / BLOCK); };
    switch (st) {
    case S_RING: {
        float car[BLOCK];
        if (hasB)
            for (int j = 0; j < BLOCK; ++j) car[j] = rb[j] * F(8.0);
        else {
            const float inc = (f0 * SQ2) * INVR;
            for (int j = 0; j < BLOCK; ++j) {
                car[j] = sin_t(ringPh);
                ringPh = frac(ringPh + inc);
            }
        }
        for (int j = 0; j < BLOCK; ++j) {
            const float d = ramp ? p0 + (p - p0) * rr(j) : p;
            w[j] = z[j] * (F(1.0) - d) + (tanh_r(ra[j] * F(8.0)) * tanh_r(car[j])) * (F(0.25) * d);
        }
        return;
    }
    case S_SHIFT:
        if (!hasShift) shift.reset(), hasShift = true;
        for (int j = 0; j < BLOCK; ++j) w[j] = shift.tick(z[j], p);
        shift.flush();
        return;
    case S_FORM: {
        if (!hasForm) form.reset(2), hasForm = true;
        const int fv = (int)p;
        if (!hasFormV || formV != fv) {
            hasFormV = true, formV = fv;
            const float v = u(fv) * F(5 - 1);
            const int jj = std::min((int)std::trunc(v), 5 - 2);
            const float fr = v - F(jj);
            float fc[2];
            for (int i = 0; i < 2; ++i) fc[i] = VOWELS[jj][i] * (F(1.0) - fr) + VOWELS[jj + 1][i] * fr;
            form.set(fc, F(8.0));
            const float w1 = std::min(F(fv) * F(1.0 / 16.0), F(1.0)) * F(0.8);
            formW0 = hasFormWet ? formWet : w1;
            formWet = w1, hasFormWet = true;
        } else
            formW0 = formWet;
        const float w0 = formW0, w1 = formWet, dw = (w1 - w0) * F(1.0 / BLOCK);
        for (int j = 0; j < BLOCK; ++j) {
            const float xx[2] = {z[j], z[j]};
            float v1[2], v2[2];
            form.tick(xx, v1, v2);
            const float fsum = form.kk * v1[0] + form.kk * v1[1];
            const float wet = dw == 0.0f ? w1 : w0 + F(j + 1) * dw;
            w[j] = (F(1.0) - wet) * z[j] + (wet * fsum) * F(2.0);
        }
        form.flush();
        return;
    }
    case S_WATR:
        if (!hasWater) water.reset(), hasWater = true;
        water.set(f0, l2f0, p);
        water.block(z, p, w);
        water.flush();
        return;
    case S_FOLD:
    case S_CHAR:
        for (int j = 0; j < BLOCK; ++j) {
            const float s1 = shape(st, z[j], p);
            if (!ramp)
                w[j] = s1;
            else {
                const float s0 = shape(st, z[j], p0);
                w[j] = s0 + rr(j) * (s1 - s0);
            }
        }
        return;
    default:
        for (int j = 0; j < BLOCK; ++j) {
            const float ul = ramp ? p0 + (p - p0) * rr(j) : p;
            w[j] = z[j] * ((F(1.0) - ul * F(0.5)) + (ul * F(0.5)) * g[j]);
        }
    }
}
}
}
