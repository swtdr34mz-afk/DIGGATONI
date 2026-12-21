/* SPDX-License-Identifier: AGPL-3.0-or-later (a port of RIFT's LIGATURE; used in DIGGATONI with the author's permission)
 * LIGATURE by de_patterning (De-Pattern/DN2-Rift, src/dnfw/ligature/live.py), operation for operation in float32.
 * Built without FMA contraction. */
#if defined(__clang__)
#pragma clang fp contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#endif
#include "Ligature.h"
#include "RiftMath.h"
#include <cmath>
#include <cstring>

namespace rift
{
namespace ligature
{
using namespace rmath;
namespace
{
enum { NONE, PHASE, WAVE, SLOPE, CYCLE, SLEW, LP, BP, HP, ADD, MULT, MIX };
enum { FOLD = 14, COMP = 15, XOR = 18, FLIP = 19, HOLD = 22, DUST = 23, TICK = 24, SKIN = 26, BAR = 27, SAT = 32,
       CHAOS = 40, CRUSH = 41, RUNGLER = 50, LISSA = 51, CDIV = 56, IMPULSE = 69, CREASE = 70, VCA = 72, ENV = 73 };
enum { S_PITCH = 13, S_GATE, S_TRIG, S_VEL, S_NOISE, S_LFO1, S_LFO2, NSRC };
const float DT = ODT;
const float INV127 = F(1.0 / 127.0);
const float INV16 = F(1.0 / 16777216.0);
const float FS = F(48000.0);
const float REST_AMP = F(1e-4), TRIM = F(0.6);
const int REST_BLOCKS = 16;
const float DIV[12] = {F(64.0), F(32.0), F(16.0), F(8.0), F(4.0), F(8.0 / 3.0), F(2.0), F(4.0 / 3.0), F(1.0), F(2.0 / 3.0), F(0.5), F(0.25)};
const int CDR[16] = {-4, -3, -2, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 24, 32, 64};
const int LRATIO[9][2] = {{1, 1}, {1, 2}, {2, 1}, {2, 3}, {3, 2}, {3, 4}, {4, 3}, {3, 5}, {5, 4}};
const float RATIO[16] = {F(0.25), F(0.5), F(1.0), F(1.5), F(2.0), F(2.5), F(3.0), F(4.0), F(5.0), F(6.0), F(7.0), F(8.0), F(9.0), F(11.0), F(13.0), F(16.0)};
const double MODES_SKIN[NM] = {1.0, 1.594, 2.136, 2.296, 2.653, 2.918};
const double MODES_BAR[NM] = {1.0, 2.756, 5.404, 8.933, 13.344, 18.638};
float L2REL_SKIN[NM], L2REL_BAR[NM], L2K[NM];
struct Init {
    Init()
    {
        for (int k = 0; k < NM; ++k) {
            L2REL_SKIN[k] = F(std::log2(std::max(MODES_SKIN[k], 1.0)));
            L2REL_BAR[k] = F(std::log2(std::max(MODES_BAR[k], 1.0)));
            L2K[k] = F(std::log2(k + 1.0));
        }
    }
} init_;

struct Row { int ty, a, aa, b, ab, d1, d2; };
struct Patch { const char *name; int n; Row rows[NB]; int out, bm; };
const Patch PATCHES[] = {
    {"INIT", 4, {{WAVE, 0, 0, 0, 0, 85, 64}, {SLOPE, 0, 0, 0, 0, 4, 70}, {LP, 1, 100, 2, 60, 50, 30}, {MULT, 3, 100, 2, 100, 64, 64}}, 4, 0},
    {"SYNC LD", 7, {{PHASE, 0, 0, 0, 0, 2, 64}, {PHASE, 7, 12, 1, 100, 3, 70}, {WAVE, 2, 100, 0, 0, 85, 64}, {SLOPE, 0, 0, 0, 0, 2, 64},
                    {LP, 3, 100, 4, 55, 62, 70}, {MULT, 5, 100, 4, 100, 64, 64}, {CYCLE, 0, 0, 0, 0, 22, 64}}, 6, 0},
    {"DX BELL", 8, {{PHASE, 0, 0, 0, 0, 10, 64}, {WAVE, 1, 100, 0, 0, 0, 64}, {SLOPE, 0, 0, 0, 0, 0, 52}, {MULT, 2, 100, 3, 100, 64, 64},
                    {PHASE, 4, 45, 0, 0, 2, 64}, {WAVE, 5, 100, 0, 0, 0, 64}, {SLOPE, 0, 0, 0, 0, 0, 92}, {MULT, 6, 100, 7, 100, 64, 64}}, 8, 0},
    {"PH DIST", 5, {{PHASE, 0, 0, 0, 0, 2, 64}, {SLOPE, 0, 0, 0, 0, 2, 58}, {WAVE, 1, 100, 2, 45, 0, 30}, {SLOPE, 0, 0, 0, 0, 3, 76},
                    {MULT, 3, 100, 4, 100, 64, 64}}, 5, 0},
    {"DRONE", 9, {{PHASE, 0, 0, 0, 0, 2, 64}, {PHASE, 0, 0, 0, 0, 3, 66}, {WAVE, 1, 100, 0, 0, 85, 64}, {WAVE, 2, 100, 0, 0, 85, 64},
                  {ADD, 3, 100, 4, 100, 64, 44}, {CYCLE, 0, 0, 0, 0, 18, 64}, {BP, 5, 100, 6, 70, 70, 96}, {SLEW, S_GATE, 100, 0, 0, 60, 80},
                  {MULT, 7, 100, 8, 100, 64, 64}}, 9, 0},
    {"TANGLE", 8, {{PHASE, 0, 0, 0, 0, 2, 64}, {WAVE, 1, 100, 6, 60, 40, 64}, {FOLD, 2, 100, 5, 50, 70, 64}, {BP, 3, 100, 5, 40, 72, 80},
                   {CYCLE, 0, 0, 0, 0, 34, 30}, {SLEW, 4, 100, 0, 0, 8, 8}, {SLOPE, 0, 0, 0, 0, 3, 70}, {MULT, 4, 100, 7, 100, 64, 64}}, 8, 0},
    {"SH BLIP", 7, {{CYCLE, 0, 0, 0, 0, 58, 10}, {HOLD, S_NOISE, 100, 1, 100, 24, 0}, {PHASE, 2, 30, 0, 0, 4, 64}, {WAVE, 3, 100, 0, 0, 20, 64},
                    {SLOPE, 1, 100, 0, 0, 0, 30}, {MULT, 4, 100, 5, 100, 64, 64}, {MULT, 6, 100, S_GATE, 100, 64, 64}}, 7, 0},
    {"TOMSKIN", 3, {{SLOPE, S_TRIG, 100, 0, 0, 0, 12}, {SKIN, 1, 100, S_VEL, 80, 64, 30}, {SAT, 2, 100, 0, 0, 25, 64}}, 3, 0x2},
    {"PLONK", 4, {{SLOPE, S_TRIG, 100, 0, 0, 0, 22}, {MULT, S_NOISE, 100, 1, 100, 64, 90}, {BAR, 2, 100, 1, 18, 62, 66}, {SAT, 3, 100, 0, 0, 20, 64}}, 4, 0},
    {"MANGRVE", 4, {{IMPULSE, 0, 0, 0, 0, 50, 64}, {FOLD, 1, 100, 0, 0, 40, 64}, {SLOPE, 0, 0, 0, 0, 2, 70}, {MULT, 2, 100, 3, 100, 64, 64}}, 4, 0},
    {"SPLIT", 4, {{IMPULSE, 0, 0, S_LFO1, 40, 26, 40}, {FOLD, 1, 100, 0, 0, 25, 64}, {SLOPE, 0, 0, 0, 0, 3, 80}, {MULT, 2, 100, 3, 100, 64, 64}}, 4, 0},
    {"CREASE", 6, {{PHASE, 0, 0, 0, 0, 2, 64}, {CREASE, 1, 100, 5, 60, 64, 64}, {LP, 2, 100, 0, 0, 70, 30}, {SLOPE, 0, 0, 0, 0, 3, 70},
                   {CYCLE, 0, 0, 0, 0, 20, 64}, {MULT, 3, 100, 4, 100, 64, 64}}, 6, 0},
    {"BENJOLN", 7, {{CYCLE, 3, 35, 0, 0, 96, 64}, {CYCLE, 3, 25, 0, 0, 88, 64}, {RUNGLER, 2, 100, 1, 100, 64, 5}, {COMP, 1, 100, 2, 100, 100, 64},
                    {LP, 4, 100, 3, 40, 70, 100}, {SLEW, S_GATE, 100, 0, 0, 0, 40}, {MULT, 5, 100, 6, 100, 64, 64}}, 7, 0},
};
constexpr int NP = (int)(sizeof PATCHES / sizeof PATCHES[0]);
const char *const NAMES[32] = {"PATCH", "TUNE", "FINE", "LFO1", "LFO2", "VSNS", "DRIV", "LEVL",
                               "S1A", "S1B", "S2A", "S2B", "S3A", "S3B", "S4A", "S4B", "S5A", "S5B", "S6A", "S6B",
                               "S7A", "S7B", "S8A", "S8B", "S9A", "S9B", "S10A", "S10B", "S11A", "S11B", "S12A", "S12B"};

int patchOf(int k) { return std::min((std::min(std::max(k, 0), 127) * NP) >> 7, NP - 1); }
inline float WC(float x) { return x * F(127.0 / 64.0) - F(1.0); }
inline float WG(float x) { return x * F(127.0 / 64.0); }
inline int WN(float x, int n)
{
    const int v = (int)std::trunc(x * F(127.0) + F(0.5));
    return v < 0 ? 0 : (v > n - 1 ? n - 1 : v);
}
inline float wtime(float x) { return F(0.0005) * oexp2f(x * F(14.0)); }
inline float wk(float T)
{
    T = T > F(1e-5) ? T : F(1e-5);
    return F(1.0) - oexpf((-DT) * recip(T));
}
inline float sat(float x)
{
    if (x > F(3.0)) return F(1.0);
    if (x < F(-3.0)) return F(-1.0);
    const float x2 = x * x;
    return (x * (F(27.0) + x2)) * recip(F(27.0) + F(9.0) * x2);
}
inline float wwrap(float p)
{
    if (p >= F(1.0)) {
        p = p - F(1.0);
        if (p >= F(1.0)) p = p - std::floor(p);
    } else if (p < F(0.0)) {
        p = p + F(1.0);
        if (p < F(0.0)) p = p - std::floor(p);
    }
    return p;
}
inline float shapeK(int k, float p)
{
    if (k == 0) return sinTurns(p);
    if (k == 1) {
        if (p < F(0.25)) return F(4.0) * p;
        if (p < F(0.75)) return F(2.0) - F(4.0) * p;
        return F(4.0) * p - F(4.0);
    }
    if (k == 2) return F(2.0) * p - F(1.0);
    return p < F(0.5) ? F(1.0) : F(-1.0);
}
inline uint32_t xs32(uint32_t x)
{
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return x;
}
inline float xsUni(uint32_t &r)
{
    r = xs32(r);
    return F((double)(r >> 8)) * INV16;
}
inline bool rise(float x, float &prev, float thr)
{
    const bool e = x > thr && prev <= thr;
    prev = x;
    return e;
}
}

const char *ctlName(int i) { return NAMES[i]; }
int ctlDefault(int i)
{
    static const int D[8] = {0, 64, 64, 40, 60, 64, 0, 100};
    return i < 8 ? D[i] : 64;
}
const char *patchName(int knob) { return PATCHES[patchOf(knob)].name; }
int numPatches() { return NP; }

void Voice::init(uint32_t seed)
{
    const uint32_t s = seed ? seed : 1u;
    rng = s;
    rng2 = (s ^ 0x5BD1E995u) ? (s ^ 0x5BD1E995u) : 1u;
    on = trig = false;
    gate = 0.0f, noteN = F(60.0), vel = F(1.0), quiet = 0;
    lfo[0] = lfo[1] = 0.0f;
    reset();
    lastPatch = -1;
    bpm = F(120.0), pos = 0.0f, pinc = 0.0f;
}

void Voice::reset()
{
    for (auto &b : blk) b = Block();
    std::memset(buf, 0, sizeof buf);
}

void Voice::note(float nt, float vl)
{
    if (!on) reset();
    on = true, trig = true, gate = F(1.0), pos = 0.0f;
    noteN = nt, vel = vl, quiet = 0;
}

void Voice::block(const int *kn, float *out)
{
    for (int j = 0; j < SUB; ++j) out[j] = 0.0f;
    for (int q = 0; q < 2; ++q) {
        const float hzq = F(0.05) * oexp2f((F(kn[3 + q]) * INV127) * F(9.0));
        lfo[q] = wwrap(lfo[q] + (hzq * DT) * F(SUB));
    }
    if (!on) {
        trig = false;
        return;
    }
    const int k0 = std::min(std::max(kn[0], 0), 127);
    const int pk = 256 + patchOf(k0);
    const Patch &P = PATCHES[patchOf(k0)];
    if (pk != lastPatch) {
        if (lastPatch >= 0) reset();
        lastPatch = pk;
    }
    const float tune = (F(kn[1]) - F(64.0)) * F(24.0 / 63.0);
    const float fine = (F(kn[2]) - F(64.0)) * F(50.0 / 63.0);
    const float nn = (noteN + tune) + fine * F(0.01);
    float hz = noteHz(nn);
    hz = hz < F(12000.0) ? hz : F(12000.0);
    static thread_local float src[NSRC][SUB];
    std::memset(src, 0, sizeof src);
    const float pitch = ((noteN + tune) - F(60.0)) * F(1.0 / 48.0);
    for (int j = 0; j < SUB; ++j) {
        src[S_PITCH][j] = pitch;
        src[S_GATE][j] = gate;
        src[S_VEL][j] = vel;
    }
    src[S_TRIG][0] = trig ? F(1.0) : F(0.0);
    for (int j = 0; j < SUB; ++j) src[S_NOISE][j] = xsUni(rng) * F(2.0) - F(1.0);
    const float l1 = sinTurns(lfo[0]), l2 = sinTurns(lfo[1]);
    for (int j = 0; j < SUB; ++j) src[S_LFO1][j] = l1, src[S_LFO2][j] = l2;
    const float gatev = gate;
    const float bp = bpm > F(20.0) ? bpm : F(20.0);
    pinc = (DT * bp) * F(1.0 / 15.0);
    auto inp = [&](int s) -> const float * { return (s >= 1 && s <= NB) ? buf[s - 1] : src[s]; };
    for (int i = 0; i < NB; ++i) {
        const Row r = i < P.n ? P.rows[i] : Row{NONE, 0, 0, 0, 0, 0, 0};
        if (r.ty == NONE) continue;
        Block &S = blk[i];
        const float x1 = oclampf((F(r.d1) + (F(kn[8 + 2 * i]) - F(64.0))) * INV127, F(0.0), F(1.0));
        float x2 = oclampf((F(r.d2) + (F(kn[9 + 2 * i]) - F(64.0))) * INV127, F(0.0), F(1.0));
        const bool moves = (P.bm >> i) & 1;
        float pa[SUB], pb[SUB];
        std::memcpy(pa, inp(r.a), sizeof pa);
        std::memcpy(pb, inp(r.b), sizeof pb);
        const float ka = F(r.aa) * F(0.01);
        float kb = F(r.ab) * F(0.01);
        const bool ac = r.a != 0, bc = r.b != 0 && !moves;
        if (moves && r.b) x2 = oclampf(x2 + pb[0] * kb, F(0.0), F(1.0));
        if (!bc) kb = 0.0f;
        float yo[SUB] = {};
        run(r.ty, S, x1, x2, pa, ka, pb, kb, ac, bc, src[S_TRIG], gatev, hz, yo);
        std::memcpy(buf[i], yo, sizeof yo);
    }
    pos = pos + pinc * F(SUB);
    if (pos >= F(65536.0)) pos = pos - F(65536.0);
    const float *y = buf[P.out - 1];
    const float vs = F(kn[5]) * INV127;
    const float lv = (F(kn[7]) * INV127) * ((F(1.0) - vs) + vs * vel);
    const float dr = F(1.0) + (F(kn[6]) * INV127) * F(7.0);
    float peak = 0.0f;
    for (int j = 0; j < SUB; ++j) {
        const float v = y[j];
        if (!(v > F(-16.0) && v < F(16.0))) {
            on = false;
            reset();
            trig = false;
            for (int i = 0; i < SUB; ++i) out[i] = 0.0f;
            return;
        }
        const float o = (sat(v * dr) * lv) * TRIM;
        out[j] = o;
        const float a = o >= F(0.0) ? o : -o;
        peak = a > peak ? a : peak;
    }
    trig = false;
    if (gate == F(0.0)) {
        quiet = peak < REST_AMP ? quiet + 1 : 0;
        if (quiet >= REST_BLOCKS) on = false;
    }
}

void Voice::run(int ty, Block &S, float x1, float x2, const float *pa, float ka, const float *pb, float kb, bool ac, bool bc,
                const float *trg, float gatev, float hz, float *yo)
{
    if (ty == PHASE) {
        const float c1 = ((hz * RATIO[WN(x1, 16)]) * oexp2f(WC(x2) * F(1.0 / 12.0))) * DT;
        float ph = S.ph;
        for (int j = 0; j < SUB; ++j) {
            const float a = pa[j] * ka;
            ph = ph + c1 * (F(1.0) + F(8.0) * a);
            ph = wwrap(ph);
            if (bc && rise(pb[j] * kb, S.prevb, F(0.0))) ph = 0.0f;
            yo[j] = ph * F(2.0) - F(1.0);
        }
        S.ph = ph;
    } else if (ty == WAVE) {
        const float k = oclampf(F(0.5) + WC(x2) * F(0.5), F(0.03), F(0.97));
        const float rk = F(0.5) * recip(k), rk1 = F(0.5) * recip(F(1.0) - k);
        const float s3 = x1 * F(3.0);
        int seg = (int)std::trunc(s3);
        seg = seg > 2 ? 2 : seg;
        const float fr = s3 - F(seg), inc = hz * DT;
        float ph = S.ph;
        for (int j = 0; j < SUB; ++j) {
            float p;
            if (ac)
                p = (pa[j] * ka) * F(0.5) + F(0.5);
            else {
                ph = wwrap(ph + inc);
                p = ph;
            }
            p = p + (pb[j] * kb) * F(0.5);
            p = wwrap(p);
            p = p < k ? p * rk : F(0.5) + (p - k) * rk1;
            float v = shapeK(seg, p);
            if (fr > F(0.0)) v = v + (shapeK(seg + 1, p) - v) * fr;
            yo[j] = v;
        }
        S.ph = ph;
    } else if (ty == SLOPE || ty == SLEW) {
        const float kr = wk(wtime(x1)), kf = wk(wtime(x2));
        float yv = S.y;
        for (int j = 0; j < SUB; ++j) {
            const float sc = bc ? oexp2f(((-pb[j]) * kb) * F(4.0)) : F(1.0);
            if (ty == SLOPE) {
                const float gg = ac ? pa[j] * ka : gatev;
                const bool e = rise(gg, S.prev, F(0.5));
                if (e || (!ac && trg[j] > F(0.0))) S.st = 1;
                if (S.st == 1) {
                    yv = yv + (F(1.25) - yv) * oclampf(kr * sc, F(0.0), F(1.0));
                    if (yv >= F(1.0)) yv = F(1.0), S.st = 2;
                } else if (S.st == 2 && gg <= F(0.5))
                    S.st = 0;
                if (S.st == 0) yv = yv - yv * oclampf(kf * sc, F(0.0), F(1.0));
            } else {
                const float r = pa[j] * ka, kk = r > yv ? kr : kf;
                yv = yv + (r - yv) * oclampf(kk * sc, F(0.0), F(1.0));
            }
            yo[j] = yv;
        }
        S.y = yv;
    } else if (ty == CYCLE) {
        const float c1 = (F(0.02) * oexp2f(x1 * F(17.0))) * DT;
        const float k = oclampf(x2, F(0.01), F(0.99)), rk = recip(k), rk1 = recip(F(1.0) - k);
        float ph = S.ph;
        for (int j = 0; j < SUB; ++j) {
            const float inc = ac ? c1 * oexp2f((pa[j] * ka) * F(5.0)) : c1;
            ph = wwrap(ph + inc);
            if (bc && rise(pb[j] * kb, S.prevb, F(0.0))) ph = 0.0f;
            const float v = ph < k ? ph * rk : (F(1.0) - ph) * rk1;
            yo[j] = v * F(2.0) - F(1.0);
        }
        S.ph = ph;
    } else if (ty == LP || ty == BP || ty == HP) {
        const float c1 = F(20.0) * oexp2f(x1 * F(10.0));
        const float R = (F(2.0) - F(1.96) * x2) * F(0.5), R2 = F(2.0) * R;
        const float g = tanf_((F(3.14159265) * oclampf(c1, F(20.0), F(18000.0))) * DT);
        const float d = recip((F(1.0) + R2 * g) + g * g);
        float s1 = S.s1, s2 = S.s2;
        for (int j = 0; j < SUB; ++j) {
            const float a = pa[j] * ka;
            float gg = g, dd = d;
            if (bc) {
                if (!(j & 3)) {
                    const float b = pb[j] * kb;
                    S.g2 = tanf_((F(3.14159265) * oclampf(c1 * oexp2f(b * F(5.0)), F(20.0), F(18000.0))) * DT);
                    S.d2 = recip((F(1.0) + R2 * S.g2) + S.g2 * S.g2);
                }
                gg = S.g2, dd = S.d2;
            }
            const float hp = ((a - (R2 + gg) * s1) - s2) * dd;
            const float bpv = gg * hp + s1;
            s1 = gg * hp + bpv;
            const float lp = gg * bpv + s2;
            s2 = gg * bpv + lp;
            float y = ty == LP ? lp : (ty == BP ? bpv * R2 : hp);
            if (!(y > F(-8.0) && y < F(8.0))) s1 = s2 = y = 0.0f;
            yo[j] = y;
        }
        S.s1 = s1, S.s2 = s2;
    } else if (ty == ADD || ty == MULT || ty == MIX) {
        const float o = WC(x1) * F(2.0), gn = WG(x2);
        for (int j = 0; j < SUB; ++j) {
            const float a = pa[j] * ka, b = pb[j] * kb;
            if (ty == ADD)
                yo[j] = ((a + b) + o) * gn;
            else if (ty == MULT)
                yo[j] = (a * ((bc ? b : F(1.0)) + o)) * gn;
            else
                yo[j] = (a + (b - a) * x1) * gn;
        }
    } else if (ty == FOLD) {
        const float dr = F(1.0) + x1 * F(15.0), o = WC(x2);
        for (int j = 0; j < SUB; ++j) {
            const float a = pa[j] * ka, b = pb[j] * kb;
            yo[j] = sinTurns(((a * dr) * (F(1.0) + b) + o) * F(0.25));
        }
    } else if (ty == COMP || ty == XOR || ty == FLIP) {
        const float thr = WC(x2);
        for (int j = 0; j < SUB; ++j) {
            const float a = pa[j] * ka, b = pb[j] * kb;
            bool r;
            if (ty == COMP)
                r = a > b + thr;
            else if (ty == XOR)
                r = (a > thr) != (b > thr);
            else {
                if (rise(a, S.prev, thr)) S.st ^= 1;
                if (bc && rise(b, S.prevb, thr)) S.st = 0;
                r = S.st == 1;
            }
            yo[j] = r ? x1 : -x1;
        }
    } else if (ty == HOLD) {
        const float kh = x2 > F(0.0) ? wk(wtime(x2 * F(0.8))) : F(1.0);
        const float lv = F(2.0) + x1 * F(30.0), rl = recip(lv);
        for (int j = 0; j < SUB; ++j) {
            const bool e = bc ? rise(pb[j] * kb, S.prevb, F(0.0)) : trg[j] > F(0.0);
            if (e) {
                float qv = pa[j] * ka;
                if (x1 > F(0.0)) qv = (std::floor(((qv * F(0.5) + F(0.5)) * lv) + F(0.5)) * rl) * F(2.0) - F(1.0);
                S.hold = qv;
            }
            S.y = S.y + (S.hold - S.y) * kh;
            yo[j] = S.y;
        }
    } else if (ty == SKIN || ty == BAR) {
        const double *modes = ty == SKIN ? MODES_SKIN : MODES_BAR;
        const float *l2rel = ty == SKIN ? L2REL_SKIN : L2REL_BAR;
        const float pm = bc ? pb[0] * kb : F(0.0);
        const float base = hz * oexp2f(pm), dark = F(1.0) - x2, T0 = F(0.002) * oexp2f(x1 * F(12.0));
        float cs[NM][3];
        for (int k = 0; k < NM; ++k) {
            const float f = base * F(modes[k]);
            const float T = T0 * oexp2f(((-dark) * F(1.2)) * l2rel[k]);
            const float r = oexpf((F(-6.9078) * DT) * recip(T));
            const float gk = oexp2f(((-dark) * F(1.5)) * L2K[k]) * F(0.5);
            const float x = f * DT;
            if (x > F(0.45) || x <= F(0.0))
                cs[k][0] = cs[k][1] = cs[k][2] = 0.0f;
            else
                cs[k][0] = (F(2.0) * r) * sinTurns(x + F(0.25)), cs[k][1] = -(r * r), cs[k][2] = sinTurns(x) * gk;
        }
        float acc[SUB] = {}, ain[SUB], z[2 * NM];
        for (int j = 0; j < SUB; ++j) ain[j] = pa[j] * ka;
        std::memcpy(z, S.z, sizeof z);
        for (int k = 0; k < NM; ++k) {
            float y0 = z[2 * k], y1 = z[2 * k + 1];
            for (int j = 0; j < SUB; ++j) {
                const float yk = (cs[k][0] * y0 + cs[k][1] * y1) + cs[k][2] * ain[j];
                y1 = y0;
                y0 = yk;
                acc[j] = acc[j] + yk;
            }
            z[2 * k] = y0, z[2 * k + 1] = y1;
        }
        bool okk = true;
        for (int j = 0; j < SUB; ++j) okk = okk && (F(-16.0) < acc[j] && acc[j] < F(16.0));
        if (okk) {
            std::memcpy(S.z, z, sizeof z);
            std::memcpy(yo, acc, sizeof acc);
        } else {
            std::fill(S.z, S.z + 2 * NM, 0.0f);
            std::fill(yo, yo + SUB, 0.0f);
        }
    } else if (ty == SAT) {
        const float dr = F(1.0) + x1 * F(15.0), o = WC(x2);
        for (int j = 0; j < SUB; ++j) {
            const float a = pa[j] * ka, m = bc ? oexp2f((pb[j] * kb) * F(2.0)) : F(1.0);
            yo[j] = sat((((a * dr) * m) + o) * F(0.8));
        }
    } else if (ty == IMPULSE) {
        float d = (F(0.02) * oexp2f((-x1) * F(9.0))) * F(48000.0);
        const float r = oclampf(F(1.0) - x2, F(0.01), F(1.0));
        if (bc) d = d * oexp2f((-oclampf(pb[0] * kb, F(-1.0), F(1.0))) * F(3.0));
        d = d > F(2.0) ? d : F(2.0);
        const float rdv = r * d, up = F(2.0) * recip(rdv > F(1.0) ? rdv : F(1.0));
        const float rd1 = (F(1.0) - r) * d;
        const float dn = r >= F(1.0) ? F(2.0) : F(2.0) * recip(rd1 > F(1.0) ? rd1 : F(1.0));
        float ph = S.ph, lv = S.y;
        int st = S.st;
        if (st > 2 || !(lv == lv) || std::fabs(lv) > F(1.0)) st = 0, lv = F(-1.0);
        const float inc = hz * DT;
        for (int j = 0; j < SUB; ++j) {
            bool t;
            if (ac)
                t = rise(pa[j] * ka, S.prev, F(0.0));
            else {
                ph = ph + inc;
                t = ph >= F(1.0);
                if (t) ph = ph - std::floor(ph);
            }
            if (t && st != 1) st = 1;
            if (st == 1) {
                lv = lv + up;
                if (lv >= F(1.0)) lv = F(1.0), st = 2;
            } else if (st == 2) {
                lv = lv - dn;
                if (lv <= F(-1.0)) lv = F(-1.0), st = 0;
            }
            yo[j] = lv;
        }
        S.ph = ph, S.y = lv, S.st = st;
    } else if (ty == CREASE) {
        const float sh = WG(x1), o = WC(x2);
        for (int j = 0; j < SUB; ++j) {
            const float y = (pa[j] * ka + pb[j] * kb) + o;
            yo[j] = y < F(0.0) ? y + sh : y - sh;
        }
    } else if (ty == RUNGLER) {
        const int L = 3 + WN(x2, 6), mask = (1 << L) - 1;
        for (int j = 0; j < SUB; ++j) {
            const bool e = ac ? rise(pa[j] * ka, S.prev, F(0.0)) : trg[j] > F(0.0);
            if (e) {
                const int last = (S.st >> (L - 1)) & 1;
                int nb;
                if (bc)
                    nb = pb[j] * kb > F(0.0) ? 1 : 0;
                else
                    nb = xsUni(rng2) < F(0.5) ? 1 : 0;
                const bool keep = xsUni(rng2) * F(0.999) < x1;
                S.st = ((S.st << 1) | (keep ? last : nb)) & mask;
            }
            yo[j] = F((S.st >> (L - 3)) & 7) * F(2.0 / 7.0) - F(1.0);
        }
    } else if (ty == TICK) {
        const float L = DIV[WN(x1, 12)], rL = recip(L);
        const float spb = (FS * F(15.0)) * recip(bpm > F(20.0) ? bpm : F(20.0));
        for (int j = 0; j < SUB; ++j) {
            const float at = std::floor((pos + pinc * F(j)) * rL);
            float y = 0.0f;
            const float a = pa[j] * ka;
            if (at != S.hold || trg[j] > F(0.0)) {
                S.hold = at;
                if ((!ac || a > F(0.0)) && xsUni(rng2) * F(0.999) < x2) {
                    if (bc) {
                        float b = pb[j] * kb;
                        b = b >= F(0.0) ? b : -b;
                        S.s1 = ((((b * xsUni(rng2)) * L) * F(0.5)) * spb) + F(1.0);
                    } else
                        S.s1 = F(1.0);
                }
            }
            if (S.s1 > F(0.0)) {
                S.s1 = S.s1 - F(1.0);
                if (S.s1 <= F(0.0)) y = F(1.0);
            }
            yo[j] = y;
        }
    } else if (ty == DUST) {
        const float c1 = F(0.5) * oexp2f(x1 * F(12.0)), tau = F(0.04), dec = F(1.0) - DT * recip(tau);
        for (int j = 0; j < SUB; ++j) {
            const float rate = ac ? c1 * oexp2f((pa[j] * ka) * F(6.0)) : c1;
            const float rt = recip(rate * tau + F(1e-3));
            const float brv = (x2 * F(0.95)) * rt;
            float y = 0.0f;
            S.s1 = S.s1 * dec;
            const bool e = bc ? rise(pb[j] * kb, S.prevb, F(0.0)) : trg[j] > F(0.0);
            if (e) S.s1 = S.s1 + (F(6.0) * rt) * (F(0.2) + x2);
            if (S.s1 > F(400.0)) S.s1 = F(400.0);
            if (xsUni(rng2) < (rate * (F(1.0) + S.s1)) * DT) {
                y = F(0.25) + F(0.75) * xsUni(rng2);
                S.s1 = S.s1 + brv;
            }
            yo[j] = y;
        }
    } else if (ty == CHAOS) {
        const float c1 = (F(0.1) * oexp2f(x2 * F(14.6))) * DT, c2 = F(3.4) + F(0.6) * x1;
        for (int j = 0; j < SUB; ++j) {
            bool stp;
            if (ac)
                stp = rise(pa[j] * ka, S.prev, F(0.0));
            else {
                S.ph = S.ph + c1;
                stp = S.ph >= F(1.0);
                if (stp) S.ph = wwrap(S.ph);
            }
            if (!(S.y > F(0.0001) && S.y < F(0.9999))) S.y = F(0.1) + F(0.8) * xsUni(rng2);
            if (stp) {
                const float r = oclampf(bc ? c2 + (pb[j] * kb) * F(0.3) : c2, F(2.8), F(4.0));
                S.y = (r * S.y) * (F(1.0) - S.y);
            }
            yo[j] = S.y * F(2.0) - F(1.0);
        }
    } else if (ty == CRUSH) {
        const float c1 = F(0.5) * oexp2f(F(16.0) - x1 * F(15.0)), rc1 = recip(c1), c2 = oexp2f(x2 * F(6.0));
        for (int j = 0; j < SUB; ++j) {
            const float hl = bc ? c2 * oexp2f((pb[j] * kb) * F(3.0)) : c2;
            S.ph = S.ph + F(1.0);
            if (S.ph >= hl) {
                S.ph = 0.0f;
                S.hold = std::floor((pa[j] * ka) * c1 + F(0.5)) * rc1;
            }
            yo[j] = S.hold;
        }
    } else if (ty == VCA) {
        for (int j = 0; j < SUB; ++j) {
            float g = oclampf(bc ? x1 + pb[j] * kb : x1, F(0.0), F(1.0));
            g = g + (((g * g) * g) - g) * x2;
            yo[j] = ac ? (pa[j] * ka) * g : g;
        }
    } else if (ty == ENV) {
        const float kr = wk(wtime(x1)), kf = wk(wtime(x2));
        float yv = S.y == S.y ? S.y : F(0.0);
        for (int j = 0; j < SUB; ++j) {
            const float sc = bc ? oexp2f((-(pb[j] * kb)) * F(4.0)) : F(1.0);
            const float g = ac ? pa[j] * ka : gatev;
            if (g > F(0.5)) {
                yv = yv + (F(1.25) - yv) * oclampf(kr * sc, F(0.0), F(1.0));
                if (yv > F(1.0)) yv = F(1.0);
            } else
                yv = yv - yv * oclampf(kf * sc, F(0.0), F(1.0));
            yo[j] = yv;
        }
        S.y = yv;
    } else if (ty == CDIV) {
        const int n = CDR[WN(x1, 16)];
        for (int j = 0; j < SUB; ++j) {
            bool fire = false;
            S.ph = S.ph + F(1.0);
            if (bc && rise(pb[j] * kb, S.prevb, F(0.25))) S.s1 = 0.0f, S.z[0] = F(64.0);
            const bool e = ac ? rise(pa[j] * ka, S.prev, F(0.25)) : false;
            if (e) {
                if (S.ph < F(8.0) * FS) S.hold = S.ph;
                S.ph = 0.0f;
                if (n > 0) {
                    fire = S.s1 < F(0.5);
                    S.s1 = S.s1 + F(1.0);
                    if (S.s1 >= F(n)) S.s1 = 0.0f;
                } else {
                    fire = true;
                    S.z[0] = F(1.0);
                }
            } else if (n < 0 && S.hold > F(0.0) && S.z[0] < F(-n) && S.ph >= (S.hold * S.z[0]) * recip(F(-n))) {
                fire = true;
                S.z[0] = S.z[0] + F(1.0);
            }
            if (fire) {
                const float Pp = n > 0 ? S.hold * F(n) : S.hold * recip(F(-n));
                const float w_ = x2 * Pp;
                S.s2 = w_ > F(1.0) ? w_ : F(1.0);
            }
            float y = 0.0f;
            if (S.s2 > F(0.0)) {
                y = F(1.0);
                S.s2 = S.s2 - F(1.0);
            }
            yo[j] = y;
        }
    } else if (ty == LISSA) {
        const float c1 = (F(0.02) * oexp2f(x1 * F(17.0))) * DT;
        const float r0 = F(LRATIO[WN(x2, 9)][0]);
        for (int j = 0; j < SUB; ++j) {
            S.ph = wwrap(ac ? S.ph + c1 * oexp2f((pa[j] * ka) * F(5.0)) : S.ph + c1);
            yo[j] = sinTurns(S.ph * r0);
        }
    }
}
}
}
