/* SPDX-License-Identifier: AGPL-3.0-or-later (a port of RIFT's SILT; used in DIGGATONI with the author's permission)
 * SILT by de_patterning (De-Pattern/DN2-Rift, src/dnfw/silt/live.py), operation for operation in float32.
 * Built without FMA contraction. */
#if defined(__clang__)
#pragma clang fp contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#endif
#include "Silt.h"
#include "RiftMath.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace rift
{
namespace silt
{
using namespace rmath;
namespace
{
const float FS = F(48000.0), IFS = F(1.0 / 48000.0), DT = F(32.0 / 48000.0);
const float PI = F(3.14159265358979), TWO_PI = F(6.2831853), INV127 = F(1.0 / 127.0);
const float REST_AMP = F(1e-4);
const int QN_MASS[3] = {2, 3, 4}, QN_SOLO[3] = {1, 2, 4};
const float LOG2_10 = F(3.32192809488736), INV_LN2_2 = F(2.0 / 0.693147180559945);
const float HARM[8] = {F(0.0), F(1200.0), F(702.0), F(1902.0), F(2400.0), F(1586.0), F(969.0), F(1902.0)};
const float MEM[6] = {F(1.0), F(1.59), F(2.14), F(2.30), F(2.65), F(2.92)};
const float BFR[4] = {F(290.0), F(470.0), F(1150.0), F(2600.0)};
const float BGN[4] = {F(1.0 * 0.012), F(0.7 * 0.012), F(0.45 * 0.012), F(0.25 * 0.012)};
float FACK[8], IMPK[8], SGNK[8], ALTK[8];
struct Init {
    Init()
    {
        for (int k = 0; k < 8; ++k) {
            FACK[k] = (F(0.85) + (F(0.3) * F((k * 7) % 5)) * F(0.25)) - F(1.0);
            IMPK[k] = F(0.6) + (F(0.4) * F((k * 3) % 4)) * F(1.0 / 3.0);
            SGNK[k] = k % 2 ? 1.0f : -1.0f;
            ALTK[k] = k % 2 == 0 ? 1.0f : -1.0f;
        }
    }
} init_;

const char *const NAMES[32] = {"PART", "TENS", "MASS", "COHE", "VISC", "GRAIN", "DENS", "BODY",
                               "PRESS", "SPEED", "POS", "ROSIN", "SCRAP", "SNAP", "AIR", "INST",
                               "SPREAD", "VOICES", "DRIFT", "VIBR", "GLISS", "FORM", "ROUGH", "MORPH",
                               "MAT", "GEST", "MODE", "DIST", "LOOP", "SHAPE", "TUNE", "QUAL"};
const int DEF[32] = {42, 66, 53, 70, 43, 55, 28, 74, 60, 64, 30, 64, 10, 40, 10, 20,
                     0, 64, 20, 30, 64, 40, 10, 0, 0, 0, 0, 0, 0, 1, 0, 1};
const char *const MATS[] = {"FIBER", "SILT", "SKIN", "FLUID"};
const char *const GESTS[] = {"BOW", "SCRAPE", "STACC", "TREMO", "SPICC", "LEGNO", "GLISS", "FRACT", "SWELL", "QUAKE"};
const char *const MODES[] = {"SOLO", "MASS", "MASS-8", "SWARM"};
const char *const DISTS[] = {"NARROW", "WIDE", "BIMODAL", "ASYM"};
const char *const LOOPS[] = {"OFF", "1/16", "1/8", "1/4", "FREE"};
const char *const SHAPES[] = {"SOFT", "LINEAR", "EXP", "CHAOTIC"};
const char *const TUNES[] = {"FREE", "SCALE", "MICRO", "HARM"};
const char *const QUALS[] = {"ECO", "NORMAL", "DEEP"};
const char *const *const OPT[8] = {MATS, GESTS, MODES, DISTS, LOOPS, SHAPES, TUNES, QUALS};
const int NOPT[8] = {4, 10, 4, 4, 5, 4, 4, 3};

inline float mn(float a, float b) { return a < b ? a : b; }
inline float mx(float a, float b) { return a > b ? a : b; }
inline float clip(float x, float lo, float hi) { return mn(mx(x, lo), hi); }
float log2f_(float x)
{
    if (x <= 0.0f) return F(-126.0);
    uint32_t b;
    std::memcpy(&b, &x, 4);
    const int e = (int)((b >> 23) & 0xFF) - 127;
    const uint32_t mb = (b & 0x7FFFFFu) | 0x3F800000u;
    float m;
    std::memcpy(&m, &mb, 4);
    const float t = (m - F(1.0)) * recip(m + F(1.0)), t2 = t * t;
    float p = F(1.0 / 9.0);
    for (float c : {F(1.0 / 7.0), F(1.0 / 5.0), F(1.0 / 3.0), F(1.0)}) p = p * t2 + c;
    return F(e) + INV_LN2_2 * (t * p);
}
inline float powf_(float x, float y) { return x <= 0.0f ? 0.0f : exp2f_(y * log2f_(x)); }
inline float ex(float x) { return exp2f_(x * F(1.44269504088896)); }
float crv(float x, int shape)
{
    if (x <= 0.0f) return 0.0f;
    if (x >= 1.0f) return 1.0f;
    if (shape == 0) return (x * x) * (F(3.0) - F(2.0) * x);
    if (shape == 2) return powf_(x, F(2.5));
    return x;
}
inline uint32_t xs32(uint32_t s)
{
    uint32_t x = s ? s : 0x2545F491u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return x;
}
inline float rd(const float *buf, int n, int w, float d)
{
    const int di = (int)d;
    const float fr = d - F(di);
    int r0 = w - di;
    if (r0 < 0) r0 += n;
    int r1 = r0 - 1;
    if (r1 < 0) r1 += n;
    return buf[r0] + (buf[r1] - buf[r0]) * fr;
}
inline void wander(float *x, float k, Rng &rng, int slot)
{
    const float a = mn(F(1.0), (k * DT) * F(2.0));
    x[slot + 1] = x[slot + 1] + (rng.bi() * F(1.7) - x[slot + 1]) * a;
    x[slot] = x[slot] + (x[slot + 1] - x[slot]) * mn(F(1.0), k * DT);
}
inline float bowK(float dv, float slope, float offset)
{
    const float bt = std::fabs(dv * slope) + offset, b2 = bt * bt, b4 = b2 * b2;
    return b4 <= F(1.0) ? F(1.0) : recip(b4);
}
inline float absf(float x) { return std::fabs(x); }
}

const char *ctlName(int i) { return NAMES[i]; }
int knobOption(int k, int n) { return std::min((k * n) >> 7, n - 1); }
int ctlDefault(int i)
{
    if (i < 24) return DEF[i];
    const int n = NOPT[i - 24], o = DEF[i];
    int lo = -1, hi = -1;
    for (int k = 0; k < 128; ++k)
        if (knobOption(k, n) == o) {
            if (lo < 0) lo = k;
            hi = k;
        }
    return (lo + hi) / 2;
}
const char *ctlText(int i, int v)
{
    if (i < 24 || i >= 32) return nullptr;
    return OPT[i - 24][knobOption(std::clamp(v, 0, 127), NOPT[i - 24])];
}

float Rng::bi()
{
    s = xs32(s);
    return F((double)(int32_t)s) * F(1.0 / 2147483648.0);
}
float Rng::u() { return bi() * F(0.5) + F(0.5); }

void Voice::effOf(const int *knobs, float *P)
{
    for (int i = 0; i < 24; ++i) P[i] = (float)std::clamp(knobs[i], 0, 127);
    for (int j = 0; j < 8; ++j) P[24 + j] = (float)knobOption(std::clamp(knobs[24 + j], 0, 127), NOPT[j]);
}

void Voice::reset(uint32_t sd, float b)
{
    seed = sd;
    rng = Rng(sd);
    rng2 = Rng((uint32_t)((uint64_t)sd * 7u));
    bpm = F(b);
    std::memset(br, 0, sizeof br), std::memset(nk, 0, sizeof nk), std::memset(sb, 0, sizeof sb);
    wb = wk = 0;
    for (int k = 0; k < NSEC; ++k) sw[k] = 0, scnt[k] = 0;
    for (float *a : {slp, sbow, soff, svph, sdx, sdy, sdel}) std::fill(a, a + NSEC, 0.0f);
    std::fill(sdrift, sdrift + 2 * NSEC, 0.0f);
    std::memset(body, 0, sizeof body), std::memset(md, 0, sizeof md);
    for (float *a : {bubF, bubA, bubP, bubR}) std::fill(a, a + 4, 0.0f);
    std::fill(wnd, wnd + 16, 0.0f), std::fill(skAp, skAp + 8, 0.0f);
    simp = lp = bow = hp = fm1 = fm2 = envE = amp = skDx = skDy = skEs = skLp = skE = skS1 = skS2 = pA = aval = prevTgt =
        loopT = qph = clHp = clB = moC = h1 = h2 = h3 = h4 = hx1 = hx2 = hx3 = hx4 = fAx = fAy = gHold = tNote = partT =
            burst = strike = sq = vibPh = vibEnv = glAmt = 0.0f;
    loopPer = 1.0f, f0 = 110.0f, vel = 1.0f;
    pN = pI = gCnt = 0;
    gate = 0;
    for (int &x : L4) x = 0;
    rest = true;
}

void Voice::note(const float *Pin, float nt, float vl)
{
    f0 = F(440.0) * exp2f_((F(nt) - F(69.0)) * F(1.0 / 12.0));
    vel = vl, gate = 1, rest = false;
    tNote = 0.0f, strike = 1.0f, burst = 0.0f, vibEnv = 0.0f, glAmt = 0.0f;
    for (int c = 0; c < 8; ++c) L4[c] = (int)Pin[24 + c];
    const int dist = L4[3], tune = L4[6];
    const float spread = Pin[16];
    for (int k = 0; k < NSEC; ++k) {
        const float u = rng.bi();
        float c;
        if (dist == 0) c = u * F(0.5);
        else if (dist == 1) c = u;
        else if (dist == 2) c = (F(0.6) + F(0.4) * absf(u)) * ALTK[k];
        else c = powf_(absf(u), F(0.7));
        float cents = c * (F(5.0) + spread * F(195.0 / 127.0));
        if (tune == 1) {
            if (spread > F(70.0)) cents = std::floor(cents * F(0.01) + F(0.5)) * F(100.0);
        } else if (tune == 2)
            cents = std::floor(cents * F(0.02) + F(0.5)) * F(50.0);
        else if (tune == 3)
            cents = cents * F(0.2) + HARM[k] * mn(F(1.0), spread * F(1.0 / 64.0));
        soff[k] = cents;
        sbow[k] = 0.0f;
        sdel[k] = ((F(0.002) + (Pin[22] * INV127) * F(0.035)) + (F(1.0) - Pin[3] * INV127) * F(0.02)) * rng2.u();
        scnt[k] = -(int)(sdel[k] * FS);
    }
    const int g_ = L4[1];
    simp = (g_ == 5 || g_ == 7 || (L4[0] == 2 && (g_ == 2 || g_ == 4))) ? F(0.6) + F(0.4) * vel : 0.0f;
    loopT = 0.0f;
    loopPer = (F(0.04) + (F(1.0) - Pin[9] * INV127) * F(0.5)) * (F(1.0) + ((Pin[12] + Pin[22]) * F(0.8 / 254.0)) * rng2.bi());
}

void Voice::block(const float *P, float *out, bool off)
{
    if (off) gate = 0;
    if (rest) {
        std::fill(out, out + SUB, 0.0f);
        return;
    }
    render(P, out);
    for (int i = 0; i < SUB; ++i)
        if (!std::isfinite(out[i])) {
            std::fill(out, out + SUB, 0.0f);
            reset(seed, bpm);
            return;
        }
}

void Voice::render(const float *P, float *out)
{
    float t_note = tNote + DT;
    const int loopk = L4[4];
    if (gate && loopk > 0 && t_note > DT) {
        if (loopk < 4) {
            const float m[3] = {F(0.25), F(0.5), F(1.0)};
            loopPer = (F(60.0) * recip(bpm)) * m[loopk - 1];
        }
        loopT = loopT + DT;
        if (loopT >= loopPer) {
            loopT = loopT - loopPer;
            t_note = DT;
            strike = 1.0f;
            for (int k = 0; k < NSEC; ++k) scnt[k] = -(int)(sdel[k] * FS);
            if (loopk == 4)
                loopPer = (F(0.04) + (F(1.0) - P[9] * INV127) * F(0.5)) * (F(1.0) + ((P[12] + P[22]) * F(0.8 / 254.0)) * rng2.bi());
        }
    }
    tNote = t_note;
    float n[24];
    for (int i = 0; i < 24; ++i) n[i] = P[i] * INV127;
    const float part = n[0], tens = n[1], mass = n[2], cohe = n[3], visc = n[4], grain = n[5], dens = n[6], bodyk = n[7];
    const float press = n[8], speedk = n[9], pos = n[10], rosin = n[11], scrap = n[12], snap = n[13], air = n[14], inst = n[15];
    const float spread = n[16], voices = n[17], drift = n[18], vibr = n[19], form = n[21], rough = n[22], morph = n[23];
    const int mat = L4[0], gest = L4[1], mode = L4[2], distk = L4[3], shape = L4[5], qual = L4[7];
    const bool ens = mode == 1 || mode == 2;
    const float lock = cohe > F(0.55) ? (cohe - F(0.55)) * F(1.0 / 0.45) : 0.0f;
    const float loose = cohe < F(0.55) ? (F(0.55) - cohe) * F(1.0 / 0.55) : 0.0f;
    float sadd = 0.0f, entry = 1.0f, tgt = 0.0f, ppush = 0.0f, imp = 0.0f, damp_x = 1.0f, noisy = 0.0f, gn = 0.0f;
    float *w = wnd;
    const float one_m_snap = F(1.0) - snap;
    const float atk = (F(0.004) + (one_m_snap * one_m_snap) * F(0.6)) * (shape == 0 ? F(3.0) : (shape == 2 ? F(0.3) : F(1.0)));
    const float spd = (F(0.04) + speedk * F(0.28)) * (F(0.6) + F(0.4) * vel);
    const float stlen = F(0.03) + grain * F(0.25);
    const bool held = gate || t_note < F(0.05);
    if (gest == 0)
        tgt = held ? spd : 0.0f;
    else if (gest == 1) {
        wander(w, F(9.0), rng, 6);
        tgt = held ? spd * (F(0.7) + F(0.6) * w[6]) : 0.0f;
        ppush = F(0.35) + F(0.2) * w[6];
        noisy = F(0.25);
    } else if (gest == 2) {
        tgt = t_note < stlen ? spd * F(1.3) : 0.0f;
        ppush = F(0.15);
        if (t_note >= stlen) damp_x = F(1.0) + F(6.0) * (F(1.0) - mn(F(1.0), (t_note - stlen) * F(1.0 / 0.08)));
    } else if (gest == 3) {
        const float rate = F(6.0) + speedk * F(14.0);
        float ph = t_note * rate;
        ph = ph - std::floor(ph);
        tgt = (gate || t_note < F(0.1)) ? (ph < F(0.5) ? spd : -spd) : 0.0f;
    } else if (gest == 4) {
        int k_b = 0;
        float tt = t_note, per = F(0.09) + (F(1.0) - speedk) * F(0.12), amp_b = 1.0f;
        while (tt > per && k_b < 12) {
            tt = tt - per;
            per = per * F(0.82);
            k_b += 1;
            amp_b = amp_b * F(0.85);
        }
        tgt = (tt < stlen * F(0.6) && k_b < 12) ? (spd * F(1.4)) * amp_b : 0.0f;
    } else if (gest == 5)
        imp = strike * (F(0.6) + F(0.4) * vel);
    else if (gest == 6) {
        tgt = held ? spd : 0.0f;
        gn = clip((P[20] - F(64.0)) * F(1.0 / 63.0), F(-1.0), F(1.0));
        glAmt = (gn * F(12.0)) * crv(t_note * recip(F(0.4) + (F(1.0) - speedk) * F(3.0)), shape);
    } else if (gest == 8) {
        const float ramp = crv(t_note * recip(F(0.3) + (F(1.0) - speedk) * F(4.0)), shape);
        tgt = held ? spd * (F(0.15) + F(0.85) * ramp) : 0.0f;
        ppush = F(0.3) * ramp;
        sadd = F(0.35) * ramp;
        entry = ramp;
    } else if (gest == 9) {
        const float ramp = crv(t_note * recip(F(0.5) + (F(1.0) - speedk) * F(4.0)), shape);
        const float q = qph + (F(3.0) + F(17.0) * ramp) * DT;
        qph = q - std::floor(q);
        wander(w, F(6.0) + F(20.0) * ramp, rng, 10);
        tgt = held ? spd * (F(1.0) + (F(0.5) * ramp) * sinf_(TWO_PI * qph)) : 0.0f;
        ppush = (F(0.3) * ramp) * (F(0.5) + F(0.5) * w[10]);
        sadd = F(0.7) * ramp;
    } else {
        imp = strike;
        if (t_note < F(0.05) + grain * F(0.8) && rng.u() < (F(0.15) + dens * F(0.8)) * (F(1.0) - t_note))
            imp = imp + (F(0.5) * rng.u()) * (F(1.0) - mn(F(1.0), t_note * F(1.5)));
    }
    const float imp_sub = gest == 7 ? imp - strike : 0.0f;
    strike = 0.0f;
    if (gest != 6 && absf(P[20] - F(64.0)) > F(0.5)) {
        gn = clip((P[20] - F(64.0)) * F(1.0 / 63.0), F(-1.0), F(1.0));
        glAmt = (gn * F(12.0)) * (F(1.0) - crv(t_note * recip(F(0.03) + (F(1.0) - speedk) * F(0.6)), shape));
    }
    if (loose > 0.0f && tgt != 0.0f) {
        wander(w, F(2.5), rng2, 12);
        tgt = tgt * (F(1.0) + (loose * F(0.45)) * w[12]);
    }
    if (shape == 2 && t_note < F(0.15)) ppush = ppush + F(0.3) * ex(-t_note * F(20.0));
    float stress = mn(F(1.0), (((((F(0.45) * press) * press + (F(0.25) * rosin) * inst) + (F(0.5) * inst) * inst) + F(0.3) * rough) +
                               F(0.25) * scrap) + sadd);
    if (stress > F(0.6)) stress = F(0.6) + F(0.25) * tanh_r((stress - F(0.6)) * F(4.0));
    if (morph > F(0.01) && (gest == 2 || gest == 4 || gest == 5 || gest == 7) && tgt == 0.0f && t_note < F(0.05) + F(0.6) * morph &&
        rng2.u() < morph * (F(0.1) + dens * F(0.6)))
        imp = imp + (morph * F(0.5)) * rng2.u();
    if (mat == 2 && P[6] > F(32.0) && t_note < F(0.05) + grain * F(0.4) && rng2.u() < (P[6] - F(32.0)) * F(0.25 / 95.0))
        imp = imp + F(0.25) * (F(0.4) + F(0.6) * rng2.u());
    if (imp > 0.0f) {
        pN = std::max(4, (int)((F(0.00015) + (one_m_snap * one_m_snap) * F(0.004)) * FS));
        pI = 0;
        pA = imp;
    }
    if (mat == 2 && tgt != 0.0f && prevTgt == 0.0f && (gest == 2 || gest == 3 || gest == 4)) {
        pN = std::max(4, (int)((F(0.0002) + (one_m_snap * one_m_snap) * F(0.003)) * FS));
        pI = 0;
        pA = F(0.3) + F(0.5) * snap;
    }
    prevTgt = tgt;
    if (shape == 3) {
        wander(w, F(5.0), rng, 8);
        tgt = tgt * (F(1.0) + F(0.5) * w[8]);
    }
    if (morph > F(0.01) && tgt != 0.0f) {
        partT = partT - DT;
        const float pmin = F(0.002) + (F(1.0) - dens) * F(0.08);
        if (partT <= 0.0f) {
            partT = pmin * (F(0.5) + rng.u());
            burst = rng.u() < F(0.3) + F(0.7) * cohe ? F(1.0) : F(0.3);
            moC = ((morph * morph) * F(350.0)) * rng2.bi();
        }
        tgt = tgt * (F(1.0) - morph) + ((tgt * morph) * burst) * (partT > pmin * F(0.6) ? F(2.0) : 0.0f);
    }
    /* pitch */
    vibEnv = mn(F(1.0), vibEnv + DT * F(1.0 / 0.6));
    const float v = vibPh + (F(4.5) + F(2.0) * inst) * DT;
    vibPh = v - std::floor(v);
    wander(w, F(0.6), rng, 0);
    wander(w, F(11.0), rng, 2);
    wander(w, F(7.0), rng, 4);
    const float vib_s = sinf_(TWO_PI * vibPh);
    float cents = (((vibr * F(45.0)) * vibEnv) * vib_s + (drift * F(25.0)) * w[0]) + ((stress * stress) * F(25.0)) * w[2];
    const float glp = distk != 3 ? glAmt * F(100.0) : 0.0f;
    cents = cents + glp;
    if (morph > F(0.01)) cents = cents + moC;
    const float alpha = ((F(0.15) + F(0.6) * press) * snap) * (mat == 2 ? F(0.0) : F(0.25));
    const float tau = F(0.01) + mass * F(0.12);
    const float ov = F(1200.0) * log2f_(F(1.0) + alpha * ex(-t_note * recip(tau)));
    cents = cents + ov;
    sq = sq * F(0.6703200460);
    if (mat == 0 && stress > F(0.35) && tgt != 0.0f && rng.u() < ((stress * stress) * stress * DT) * F(6.0)) sq = F(0.6) + F(0.4) * stress;
    const float f = f0 * exp2f_(cents * F(1.0 / 1200.0));
    /* per-block coefficients */
    const float per = FS * recip(mx(f, F(25.0)));
    float lpc = (F(0.32) + (F(0.55) * (F(1.0) - visc * F(0.8))) * (F(0.55) + F(0.45) * tens)) * (F(1.0) - F(0.3) * mass);
    lpc = clip(damp_x != F(1.0) ? lpc * recip(sqrt_(damp_x)) : lpc, F(0.08), F(0.95));
    const float lpd = (F(1.0) - lpc) * recip(lpc);
    const float tot = mn(per - lpd, F(NBR - 4));
    const float beta = F(0.04) + pos * F(0.4);
    float db = clip(tot * beta, F(1.5), F(NBR - 4.0));
    const float dn = clip(tot - db, F(1.5), F(NBR - 4.0));
    const float half = clip(db + per * F(0.5), F(2.0), F(NBR - 4.0));
    const float a_hp = recip(F(1.0) + ((TWO_PI * F(0.45)) * f) * IFS);
    const float lossm = morph > 0.0f ? F(0.995) - (F(0.4) * morph) * morph : F(0.995);
    const float stiff = P[0] > F(42.0) ? (P[0] - F(42.0)) * F(1.0 / 85.0) : 0.0f;
    float fapc = F(-0.9) * stiff;
    if (stiff > 0.0f) {
        float fad = (F(1.0) - fapc) * recip(F(1.0) + fapc);
        if (fad > tot * F(0.25)) {
            fad = tot * F(0.25);
            fapc = (F(1.0) - fad) * recip(F(1.0) + fad);
        }
        db = clip(db - fad, F(1.5), F(NBR - 4.0));
    }
    int ghold = 1;
    if (P[5] > F(55.0)) {
        const float gg = (P[5] - F(55.0)) * F(1.0 / 72.0);
        ghold = 1 + (int)((gg * gg) * F(60.0));
    }
    const float crk = P[6] > F(32.0) ? (P[6] - F(32.0)) * F(1.0 / 95.0) : 0.0f;
    const float pr = mn(F(1.0), (press * F(0.85) + ppush) + (F(0.3) * stress) * w[4]);
    const float slope = F(5.5) - pr * F(4.2);
    const float offset = F(0.92) - rosin * F(0.3);
    const float breakup = pr > F(0.7) ? (pr - F(0.7)) * F(1.6) : 0.0f;
    const float att = F(1.0) - ex(-recip(atk * FS));
    const float rel = F(0.000694203);
    float scr = mn(F(1.0), (F(0.5) * scrap + noisy) + stress * F(0.15));
    if (scr > F(0.3)) scr = F(0.3) + (scr - F(0.3)) * F(0.5);
    const float fs_b = exp2f_(-mass * F(1.9));
    const float rr = ex(-recip((F(0.02) + F(0.03) * (F(1.0) - visc)) * FS));
    float bc[4], bs[4];
    for (int k = 0; k < 4; ++k) {
        const float wk_ = ((TWO_PI * BFR[k]) * fs_b) * IFS;
        bc[k] = rr * cosf_(wk_);
        bs[k] = rr * sinf_(wk_);
    }
    const float fcen = F(300.0) * exp2f_(form * F(4.5) + (envE * F(2.0)) * form);
    const float g_f = tanf_((PI * mn(fcen, F(16000.0))) * IFS);
    const float kq = F(1.0 / 3.0);
    const float fa1 = recip(F(1.0) + g_f * (g_f + kq)), fa2 = g_f * fa1, fa3 = g_f * fa2;
    const int nm = 2 + (int)(F(4.0) * voices + F(0.5));
    float mc[6] = {}, ms[6] = {};
    if (mat == 1) {
        const float ppart = F(1.0) + part;
        for (int k = 0; k < 6; ++k) {
            const float har = F(k + 1);
            const float mr = powf_(MEM[k] + (har - MEM[k]) * tens, ppart);
            float fk = (f * mr) * (F(1.0) + ((inst * F(0.02)) * envE) * F(k + 1));
            fk = fk * exp2f_((soff[k] * spread) * F(3.0 / 1200.0));
            fk = mn(fk, F(20000.0));
            float dec = ((F(0.04) + (F(1.0) - visc) * F(0.9)) * (F(1.0) + mass)) * recip((F(1.0) + F(0.6) * F(k)) * damp_x);
            dec = dec * (F(1.0) - F(0.85) * morph);
            const float r = ex(-recip(dec * FS));
            mc[k] = r * cosf_((TWO_PI * fk) * IFS);
            ms[k] = r * sinf_((TWO_PI * fk) * IFS);
        }
    }
    float a_lp = 0, apc = 0, Lsk = 0, gsk = 0, nlk = 0, inlk = 0, b1 = 0, b2 = 0, b3 = 0;
    int skd = 1;
    if (mat == 2) {
        const float el = (F(0.03) + (F(1.0) - tens) * F(0.15)) + press * F(0.08);
        const float sk_E = skE;
        const float sk_cut = mn(F(16000.0), (f * ((F(1.0) + F(3.0) * tens) + (F(30.0) * sk_E) * (F(0.3) + press)) + (F(2500.0) * snap) * sk_E) *
                                                (F(1.0) - F(0.4) * visc));
        const float cut_l = mn(F(18000.0), ((f * (F(3.0) + F(25.0) * tens)) * (F(1.0) + F(0.5) * sk_E)) * (F(1.0) - F(0.5) * visc));
        a_lp = F(1.0) - ex((-TWO_PI * cut_l) * IFS);
        const float fsk = f * (F(1.0) + (el * F(2.5)) * mx(F(0.0), sk_E - skEs));
        const float perk = FS * recip(fsk);
        const float dmax = perk * F(1.0 / 16.0);
        apc = F(-0.95) * powf_(part, F(0.7));
        if ((F(1.0) - apc) * recip(F(1.0) + apc) > dmax) apc = (F(1.0) - dmax) * recip(F(1.0) + dmax);
        Lsk = clip((perk - (F(1.0) - a_lp) * recip(a_lp)) - (F(4.0) * (F(1.0) - apc)) * recip(F(1.0) + apc), F(2.0), F(NBR - 4.0));
        const float om = F(1.0) - visc;
        const float dsk = (((F(0.05) + (om * sqrt_(om)) * F(2.5)) * (F(0.5) + mass)) * recip(damp_x)) * (F(1.0) - F(0.8) * morph);
        gsk = exp2f_((F(-3.0) * LOG2_10) * recip(dsk * fsk));
        nlk = (F(1.0) + F(2.0) * inst) + F(1.5) * stress;
        inlk = recip(nlk);
        const float g2 = tanf_((PI * mn(sk_cut, F(18000.0))) * IFS);
        const float k2 = recip(F(0.6) + inst * F(2.5));
        b1 = recip(F(1.0) + g2 * (g2 + k2)), b2 = g2 * b1, b3 = g2 * b2;
        skd = std::max(1, (int)(Lsk * (F(0.03) + F(0.47) * pos)));
    }
    wander(w, F(0.8) + F(3.0) * (F(1.0) - visc), rng2, 14);
    float fl_f = 0, fl_a = 0, fl_apc = 0, fl_L = 0, gfl = 0, drate = 0, drp_dec = 0;
    if (mat == 3) {
        const float melt = crv(t_note * recip((F(0.4) + visc * F(4.0)) * (F(0.5) + (F(1.0) - speedk))), shape);
        fl_f = f * exp2f_((-(F(1.0) - tens) * F(160.0 / 1200.0)) * melt);
        const float fl_cut = mn(F(16000.0), (fl_f * (F(2.0) + (F(22.0) * tens) * (F(1.0) - F(0.7) * melt))) * (F(1.0) - F(0.5) * visc));
        fl_a = F(1.0) - ex((-TWO_PI * fl_cut) * IFS);
        fl_apc = F(-0.5) * part - (F(0.3) * melt) * (F(0.5) + F(0.5) * w[14]);
        const float perf = FS * recip(fl_f);
        const float dmx = perf * F(1.0 / 16.0);
        if ((F(1.0) - fl_apc) * recip(F(1.0) + fl_apc) > dmx) fl_apc = (F(1.0) - dmx) * recip(F(1.0) + dmx);
        fl_L = clip((perf - (F(1.0) - fl_a) * recip(fl_a)) - (F(4.0) * (F(1.0) - fl_apc)) * recip(F(1.0) + fl_apc), F(2.0), F(NBR - 4.0));
        const float dfl = ((((F(0.3) + F(2.0) * (F(1.0) - visc)) * (F(0.5) + mass)) * (F(1.0) - F(0.5) * melt)) * recip(damp_x)) *
                          (F(1.0) - F(0.8) * morph);
        gfl = exp2f_((F(-3.0) * LOG2_10) * recip(dfl * fl_f));
        drate = ((F(0.5) + (dens * dens) * F(30.0)) * (F(0.3) + F(0.7) * melt)) * (F(1.0) + F(2.0) * stress);
        drp_dec = ex(-recip(((F(0.01) + F(0.05) * (F(1.0) - visc)) + F(0.03) * grain) * FS));
    }
    const int pw0 = std::max(4, (int)((F(0.00015) + (one_m_snap * one_m_snap) * F(0.004)) * FS));
    const float av_dec = ex(-recip((F(0.01) + grain * F(0.08)) * FS));
    float wpos[6] = {};
    if (mat == 1)
        for (int k = 0; k < 6; ++k) wpos[k] = F(0.25) + F(0.75) * absf(sinf_((PI * F(k + 1)) * (F(0.03) + F(0.47) * pos)));
    /* filaments */
    int nsec = 0;
    if (mode >= 1) {
        nsec = QN_MASS[qual];
        nsec = std::max(1, (int)(((F(nsec) * (F(0.25) + F(0.75) * voices)) * (F(0.4) + F(0.6) * vel)) + F(0.5)));
    } else if (voices > F(0.01) && (mat == 0 || mat == 2))
        nsec = std::max(1, (int)(F(QN_SOLO[qual]) * voices + F(0.5)));
    float sper[NSEC] = {};
    const float base_c = (cents - glp) - ov;
    for (int k = 0; k < nsec; ++k) {
        wander(sdrift, F(0.3) + F(0.8) * drift, rng, 2 * k);
        const float vv = svph[k] + ((F(4.0) + F(0.37) * F(k)) + F(2.0) * inst) * DT;
        svph[k] = vv - std::floor(vv);
        if (lock > 0.0f) {
            float dphi = vibPh - svph[k];
            dphi = dphi - std::floor(dphi + F(0.5));
            svph[k] = svph[k] + (dphi * lock) * F(0.2);
        }
        const float uk = (F(k) * recip(F(std::max(1, nsec - 1))) - F(0.5)) * F(2.0);
        float sc = 1.0f, gk = 0.0f;
        if (gest == 6) {
            const float gp = t_note * recip(F(0.4) + (F(1.0) - speedk) * F(3.0));
            if (distk == 0)
                gk = glAmt * F(100.0);
            else if (distk == 1)
                gk = ((gn * F(1200.0)) * crv(gp * recip(F(1.0) + F(0.35) * uk), shape)) * (F(1.0) + F(0.15) * uk);
            else if (distk == 2)
                gk = ((glAmt * F(100.0)) * ALTK[k]) * (F(1.0) + F(0.75) * uk);
            else {
                const float pp = crv(gp, shape);
                sc = gn > 0.0f ? F(1.0) + (gn * pp) * F(3.0) : F(1.0) + gn * pp;
            }
        }
        const float dr = sdrift[2 * k] * (F(1.0) - lock) + w[0] * lock;
        const float c = (((soff[k] * sc + ((drift * F(60.0)) * dr) * (F(1.0) + loose)) +
                          ((vibr * F(40.0)) * vibEnv) * sinf_(TWO_PI * svph[k])) +
                         gk) +
                        ((stress * F(30.0)) * w[2]) * SGNK[k];
        const float fk = f0 * exp2f_((c + base_c) * F(1.0 / 1200.0));
        sper[k] = mx(mn(FS * recip(mx(fk, F(25.0))), F(NSL - 4)), F(2.0));
    }
    const float prate = F(5.0) + (dens * dens) * F(2500.0);
    const float sgn = recip(sqrt_(F(1.0) + ((prate * (absf(bow) * F(6.0) + imp * F(40.0))) + ((aval * F(30.0)) * (dens + F(0.2))) * prate) *
                                               F(1.0 / 400.0)));
    /* samples */
    const bool bowc = gest == 0 || gest == 1 || gest == 6 || gest == 8 || gest == 9;
    const bool hpchain = gest != 0 && gest != 6 && gest != 8;
    const float prate_fs = prate * IFS;
    for (int i = 0; i < SUB; ++i) {
        const float nz = rng.bi();
        float y = 0.0f, pv = 0.0f;
        if (pI < pN) {
            const float pn = F(pN);
            pv = (pA * sqrt_(F(8.0) * recip(pn))) * sinf_((PI * (F(pI) + F(0.5))) * recip(pn));
            if (pI < 24) pv = pv + ((nz * snap) * F(0.4)) * pA;
            pI += 1;
        }
        float exv = 0.0f;
        if (mat == 0) {
            const float a0 = rd(br, NBR, wb, db), a1 = rd(nk, NBR, wk, dn);
            lp = lp + (a0 - lp) * lpc;
            float brr;
            if (stiff > 0.0f) {
                const float fy = (fapc * lp + fAx) - fapc * fAy;
                fAx = lp;
                fAy = fy;
                brr = -fy * lossm;
            } else
                brr = -lp * lossm;
            const float nr = -a1, sv = brr + nr;
            bow = bow + (tgt - bow) * (tgt != 0.0f ? att : rel);
            const float contact = (tgt != 0.0f || bowc) ? F(1.0) : mn(F(1.0), absf(bow) * F(60.0));
            const float dv = bow - sv;
            float bt = bowK(dv, slope, offset);
            if (breakup > 0.0f) bt = bt * (F(1.0) + (breakup * F(0.6)) * nz);
            const float slip = F(1.0) - bt;
            float gz = nz;
            if (ghold > 1) {
                gCnt -= 1;
                if (gCnt <= 0) {
                    gHold = nz;
                    gCnt = ghold;
                }
                gz = gHold * F(1.4);
            }
            float nv = (dv * bt + (((gz * scr) * slip) * F(0.06)) * (F(0.4) + pr)) * contact;
            if (crk > 0.0f && bow != 0.0f && rng2.u() < (crk * crk) * F(0.004)) nv = nv + (rng2.bi() * F(0.35)) * crk;
            nv = nv + pv * F(0.9);
            nk[wk] = clip(brr + nv, F(-2.0), F(2.0));
            br[wb] = clip(nr + nv, F(-2.0), F(2.0));
            wb = wb + 1 < NBR ? wb + 1 : 0;
            wk = wk + 1 < NBR ? wk + 1 : 0;
            y = a0;
            if (sq > F(0.01)) y = a0 * (F(1.0) - sq) + (sq * F(0.8)) * (a0 + rd(br, NBR, wb, half));
            if (hpchain) {
                h1 = a_hp * ((h1 + y) - hx1), hx1 = y;
                h2 = a_hp * ((h2 + h1) - hx2), hx2 = h1;
                h3 = a_hp * ((h3 + h2) - hx3), hx3 = h2;
                h4 = a_hp * ((h4 + h3) - hx4), hx4 = h3;
                y = h4;
            }
            exv = nv;
            const float hn = nz - hp;
            hp = hp + (nz - hp) * F(0.25);
            y = y + ((hn * air) * absf(bow)) * F(0.3);
        } else if (mat == 2) {
            bow = bow + (tgt - bow) * (tgt != 0.0f ? att : rel);
            const float a = rd(br, NBR, wb, Lsk);
            skLp = skLp + (a - skLp) * a_lp;
            float xa = skLp;
            for (int q = 0; q < 4; ++q) {
                const float apy = (apc * xa + skAp[2 * q]) - apc * skAp[2 * q + 1];
                skAp[2 * q] = xa;
                skAp[2 * q + 1] = apy;
                xa = apy;
            }
            float vv = tanh_r((xa * gsk) * nlk) * inlk;
            const float dcy = (vv - skDx) + F(0.995) * skDy;
            skDx = vv, skDy = dcy, vv = dcy;
            float drive = pv * F(0.8);
            if (bow != 0.0f) {
                const float dv = bow - vv * F(0.5), bt = bowK(dv, slope, offset);
                const float reg = recip(F(1.0) + F(6.0) * mx(F(0.0), skE - (F(0.2) + F(0.5) * press)));
                drive = drive + (((dv * bt) * F(1.6) + ((nz * scr) * (F(1.0) - bt)) * F(0.03)) * reg);
            }
            if (stress > F(0.3) && rng2.u() < ((stress * stress) * stress) * F(0.002)) drive = drive + (nz * F(0.2)) * stress;
            exv = drive;
            if (pv != 0.0f) {
                int jx = wb - skd;
                if (jx < 0) jx += NBR;
                br[jx] = br[jx] - pv * F(0.8);
            }
            br[wb] = clip(vv + drive, F(-2.0), F(2.0));
            wb = wb + 1 < NBR ? wb + 1 : 0;
            const float v3 = a - skS2, v1 = b1 * skS1 + b2 * v3, v2 = (skS2 + b2 * skS1) + b3 * v3;
            skS1 = F(2.0) * v1 - skS1;
            skS2 = F(2.0) * v2 - skS2;
            y = v2 * F(2.2) + ((nz * air) * F(0.02)) * (absf(bow) + absf(pv));
            const float e = absf(y) * F(2.5);
            skE = skE + (e - skE) * (e > skE ? F(0.01) : F(0.0006));
            if (skE > F(1.0)) skE = F(1.0);
            skEs = skEs + (skE - skEs) * (F(0.00015) + F(0.0006) * (F(1.0) - mass));
        } else if (mat == 1) {
            const bool p_on = rng.u() < prate_fs * ((absf(bow) * F(6.0) + imp * F(40.0)) + (aval * F(30.0)) * (dens + F(0.2)));
            float d = 0.0f;
            if (p_on) {
                const float ru = rng.u();
                d = ((((F(0.3) + F(0.7) * ru) * (F(1.0) + (cohe * F(2.0)) * burst)) * F(0.012)) * (F(0.4) + press)) * sgn;
                aval = mn(F(1.5), aval + (cohe * (F(0.25) + F(0.5) * stress)) * (F(0.5) + F(0.5) * rosin));
            }
            aval = aval * av_dec;
            d = d + pv * F(0.08);
            exv = d;
            float acc = 0.0f, pk = 1.0f;
            const float hpart = F(1.0) - part * F(0.5);
            for (int k = 0; k < 6; ++k) {
                float re = mc[k] * md[k][0] - ms[k] * md[k][1];
                if (k < nm && d != 0.0f) re = re + ((d * (F(0.4) + F(0.6) * rng.u())) * pk) * wpos[k];
                const float im = ms[k] * md[k][0] + mc[k] * md[k][1];
                md[k][0] = re;
                md[k][1] = im;
                acc = acc + im;
                pk = pk * hpart;
            }
            y = (acc * F(0.5)) * (F(1.0) - F(0.5) * morph) + (nz * d) * (grain * F(2.0) + morph * F(3.0));
            hp = hp + (nz - hp) * F(0.3);
            y = y + (((hp * absf(bow)) * (scrap * F(0.12) + air * F(0.06))) + ((nz * aval) * air) * F(0.01));
            bow = bow + (tgt - bow) * (tgt != 0.0f ? att : rel);
        } else {
            bow = bow + (tgt - bow) * (tgt != 0.0f ? att : rel);
            const float a = rd(br, NBR, wb, fl_L);
            skLp = skLp + (a - skLp) * fl_a;
            float xa = skLp;
            for (int q = 0; q < 4; ++q) {
                const float apy = (fl_apc * xa + skAp[2 * q]) - fl_apc * skAp[2 * q + 1];
                skAp[2 * q] = xa;
                skAp[2 * q + 1] = apy;
                xa = apy;
            }
            float vv = xa * gfl;
            const float dcy = (vv - skDx) + F(0.995) * skDy;
            skDx = vv, skDy = dcy, vv = dcy;
            float drive = pv * F(0.6);
            if (bow != 0.0f) {
                const float dv = bow - vv * F(0.5), bt = bowK(dv, slope, offset);
                const float reg = recip(F(1.0) + F(6.0) * mx(F(0.0), skE - (F(0.15) + F(0.4) * press)));
                drive = drive + ((dv * bt) * F(1.2)) * reg;
            }
            if ((gate || t_note < F(2.0)) && rng2.u() < (drate * (F(1.0) + aval * F(4.0))) * IFS) {
                const int j = (int)(rng2.u() * F(3.999));
                const float uu = rng2.u();
                const int kh = 1 + (int)(powf_(uu, F(0.5) + pos * F(1.5)) * (F(1.0) + part * F(6.0)));
                bubF[j] = (fl_f * F(kh)) * (F(1.0) + F(0.004) * rng2.bi());
                bubA[j] = ((F(0.3) + F(0.7) * rng2.u()) * (F(0.3) + press)) * F(0.5);
                bubR[j] = 0.0f;
                drive = drive + bubA[j] * F(0.15);
                aval = mn(F(1.5), aval + cohe * F(0.5));
            }
            aval = aval * av_dec;
            float drs = 0.0f;
            for (int j = 0; j < 4; ++j)
                if (bubA[j] > F(1e-4)) {
                    bubR[j] = bubR[j] + IFS;
                    const float fj = bubF[j] * (F(1.0) + ((F(1.0) - visc) * F(3.0)) * mn(bubR[j], F(0.03)));
                    const float bp = bubP[j] + fj * IFS;
                    bubP[j] = bp - std::floor(bp);
                    drs = drs + bubA[j] * sinf_(TWO_PI * bubP[j]);
                    bubA[j] = bubA[j] * drp_dec;
                }
            exv = drive + drs * F(0.1);
            br[wb] = clip(vv + drive, F(-2.0), F(2.0));
            wb = wb + 1 < NBR ? wb + 1 : 0;
            y = a * F(1.6) + drs * F(0.35);
            hp = hp + (nz - hp) * F(0.08);
            y = y + ((hp * (absf(bow) + drs)) * air) * F(0.1);
            const float e = absf(a) * F(2.5);
            skE = skE + (e - skE) * (e > skE ? F(0.01) : F(0.0006));
            if (skE > F(1.0)) skE = F(1.0);
        }
        /* filaments */
        const float yprev = y;
        if (nsec > 0) {
            float sacc = 0.0f;
            for (int k = 0; k < nsec; ++k) {
                float *sbk = sb[k];
                const float a = rd(sbk, NSL, sw[k], sper[k]);
                slp[k] = slp[k] + (a - slp[k]) * lpc;
                float v_s;
                if (mode == 2)
                    v_s = -slp[k] * F(0.996);
                else {
                    v_s = (slp[k] * F(0.996) - sdx[k]) + F(0.995) * sdy[k];
                    sdx[k] = slp[k] * F(0.996);
                    sdy[k] = v_s;
                }
                float nvk;
                if (mode == 0)
                    nvk = (yprev * F(0.03)) * (F(0.4) + F(1.2) * cohe);
                else if (mat == 0 || mat == 1) {
                    const float fac = F(1.0) + (FACK[k] * (F(1.0) - lock)) * (F(1.0) + F(2.0) * loose);
                    const float ent = gest == 8 ? clip(entry * F(nsec) - F(k), F(0.0), F(1.0)) : F(1.0);
                    sbow[k] = sbow[k] + ((tgt * fac) * ent - sbow[k]) * (tgt != 0.0f ? att : rel);
                    const float dvk = sbow[k] - v_s;
                    const float btk = bowK(dvk, slope * F(1.1), offset);
                    const float ck = (tgt != 0.0f || bowc) ? F(1.0) : mn(F(1.0), absf(sbow[k]) * F(60.0));
                    nvk = (dvk * btk + ((nz * scr) * (F(1.0) - btk)) * F(0.05)) * ck;
                    if (imp_sub > 0.0f && i < 6) nvk = nvk + ((imp_sub * F(0.25)) * IMPK[k]) * (F(1.0) - F(i) * F(1.0 / 6.0));
                } else
                    nvk = exv * F(0.3);
                if (simp > 0.0f && mode >= 1 && scnt[k] < pw0) {
                    scnt[k] += 1;
                    if (scnt[k] > 0)
                        nvk = nvk + ((simp * F(0.5)) * sqrt_(F(8.0) * recip(F(pw0)))) * sinf_((PI * F(scnt[k])) * recip(F(pw0)));
                }
                sbk[sw[k]] = clip(v_s + nvk, F(-2.0), F(2.0));
                sw[k] = sw[k] + 1 < NSL ? sw[k] + 1 : 0;
                sacc = sacc + a;
            }
            if (mode == 0)
                y = y + (sacc * F(0.6)) * voices;
            else
                y = y * (ens ? F(0.55) : F(0.8)) + (sacc * F(1.6)) * recip(sqrt_(F(nsec)) + F(1.0));
        }
        if (mode == 3) {
            if (rng.u() < prate_fs * (absf(bow) * F(8.0) + F(0.2))) burst = mn(F(1.5), burst + F(0.5) * (F(0.3) + cohe));
            burst = burst * (F(0.9995) - (F(1.0) - cohe) * F(0.002));
            hp = hp + (nz - hp) * (F(0.05) + F(0.4) * part);
            y = y + ((hp * burst) * F(0.12)) * (F(0.3) + grain);
        }
        if (ens && dens > F(0.25)) {
            if (rng2.u() < prate_fs * (absf(bow) * F(8.0) + F(0.1))) clB = mn(F(1.5), clB + F(0.5) * (F(0.3) + cohe));
            clB = clB * (F(0.9995) - (F(1.0) - cohe) * F(0.002));
            clHp = clHp + (nz - clHp) * (F(0.05) + F(0.4) * part);
            y = y + ((((clHp * clB) * F(0.12)) * (F(0.3) + grain)) * (dens - F(0.25))) * F(1.0 / 0.75);
        }
        float bo = 0.0f;
        for (int k = 0; k < 4; ++k) {
            const float re = (bc[k] * body[k][0] - bs[k] * body[k][1]) + y * BGN[k];
            const float im = bs[k] * body[k][0] + bc[k] * body[k][1];
            body[k][0] = re;
            body[k][1] = im;
            bo = bo + im;
        }
        y = y + (bodyk * bo) * F(1.5);
        const float v3 = y - fm2, v1 = fa1 * fm1 + fa2 * v3, v2 = (fm2 + fa2 * fm1) + fa3 * v3;
        fm1 = F(2.0) * v1 - fm1;
        fm2 = F(2.0) * v2 - fm2;
        y = y * (F(1.0) - form * F(0.6)) + (v1 * form) * F(1.8);
        const float ee = mn(F(1.0), absf(exv) * F(4.0));
        envE = envE + (ee - envE) * (ee > envE ? F(0.02) : F(0.0015));
        amp = amp + ((gate ? F(1.0) : F(0.0)) - amp) * (gate ? F(0.01) : F(0.0004));
        out[i] = tanh_r(y * F(0.6)) * amp;
    }
    if (!gate && amp < REST_AMP) rest = true;
}
}
}
