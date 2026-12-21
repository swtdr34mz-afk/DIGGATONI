/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
/* DIGGATONI's FM TONE: four operators at twice the host's rate, controls 1500 times a second.
 *
 * Its behaviour follows the Digitone II's own FM TONE, measured knob by knob (tools/fmref, docs in HANDOFF.md):
 *  - LEV A: C's modulation, along a curve (LEV_CURVE, up to 2.2 cycles)
 *  - LEV B: two depths from one knob. B1 on its target rises over the first 3/8, falls back to 1/8 at 3/4 and rises
 *    again; B2 on B1 comes in from 3/8 to 3/4 and stays
 *  - the operator envelopes move the depth BEFORE the curve, and in most algorithms the modulator's level as well
 *  - HARM: 26 mixes of harmonics at 1/n, normalised; below 0 for C, above for A and B1, blended between steps
 *  - DTUN adds to the ratios of A and B2; KEY TRACK takes depth away in proportion to the frequency (C1 to C7)
 *  - DEL is in bars: full is one bar at the tempo */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace td
{
/* the B ratios: one knob, 360 steps, B2 running through its list for each B1 (both from the C list) */
constexpr int NRATIO_B = 360;

namespace fmt
{
constexpr int NHARM = 27, TSIZE = 256;
constexpr float DEPTH = 2.205386f;              /* cycles of phase at full depth */
constexpr uint32_t PHASE = 1u << 24, PMASK = PHASE - 1u;

/* the harmonics of each HARM step (0: a sine), each at 1/n */
struct HarmSet { uint8_t n; uint8_t h[8]; };
constexpr HarmSet HARMONICS[NHARM] = {
    {1, {1}}, {2, {1, 2}}, {3, {1, 2, 3}}, {4, {1, 2, 3, 4}}, {5, {1, 2, 3, 4, 5}}, {6, {1, 2, 3, 4, 5, 6}},
    {7, {1, 2, 3, 4, 5, 6, 7}}, {8, {1, 2, 3, 4, 5, 6, 7, 8}}, {7, {1, 3, 4, 5, 6, 7, 8}}, {6, {1, 4, 5, 6, 7, 8}},
    {5, {1, 5, 6, 7, 8}}, {4, {1, 6, 7, 8}}, {3, {1, 7, 8}}, {2, {1, 8}}, {3, {1, 3, 8}}, {2, {1, 3}}, {3, {1, 3, 5}},
    {4, {1, 3, 5, 7}}, {5, {1, 3, 5, 7, 9}}, {6, {1, 3, 5, 7, 9, 11}}, {5, {1, 5, 7, 9, 11}}, {2, {1, 5}},
    {3, {1, 5, 9}}, {4, {1, 5, 9, 11}}, {2, {1, 4}}, {3, {1, 4, 7}}, {4, {1, 4, 7, 10}}};

struct Tables {
    float w[NHARM][TSIZE + 1];
    Tables()
    {
        for (int t = 0; t < NHARM; ++t) {
            float pk = 0.0f;
            for (int i = 0; i < TSIZE; ++i) {
                double s = 0.0;
                for (int j = 0; j < HARMONICS[t].n; ++j)
                    s += std::sin(6.283185307179586 * HARMONICS[t].h[j] * i / TSIZE) / HARMONICS[t].h[j];
                w[t][i] = (float)s;
                pk = std::max(pk, std::fabs(w[t][i]));
            }
            for (int i = 0; i < TSIZE; ++i)
                w[t][i] /= pk;
            w[t][TSIZE] = w[t][0];
        }
    }
};
inline const Tables &tables()
{
    static const Tables t;
    return t;
}

/* depth over the knob (0..1), as measured every eighth step */
inline float levCurve(float x)
{
    static constexpr float C[17] = {0.0f, 0.0045595f, 0.0093235f, 0.014818f, 0.021919f, 0.031855f, 0.046203f, 0.066891f, 0.096198f,
                                    0.13675f, 0.19154f, 0.26389f, 0.35747f, 0.47633f, 0.62485f, 0.80776f, 1.0305f};
    x = std::clamp(x, 0.0f, 1.0f) * 16.0f;
    const int i = std::min((int)x, 15);
    const float f = x - (float)i;
    /* (a cubic through the neighbours) */
    const float a = i > 0 ? C[i - 1] : -C[1], b = C[i], c = C[i + 1], d = i < 15 ? C[i + 2] : 1.297f;
    return std::min(1.0f, b + 0.5f * f * (c - a + f * (2.0f * a - 5.0f * b + 4.0f * c - d + f * (3.0f * (b - c) + d - a))));
}

/* envelope times in seconds (the attack's length; the decay falls to a tenth in it) */
inline float envSeconds(float x)
{
    static constexpr float K[13] = {0, 1, 2, 3, 4, 8, 16, 32, 48, 64, 96, 112, 127};
    static constexpr float S[13] = {0.0f, 0.000667f, 0.002f, 0.004f, 0.00667f, 0.02667f, 0.12867f, 0.67533f, 1.814f, 3.67533f, 9.99867f, 14.646f, 20.0f};
    const float k = std::clamp(x, 0.0f, 1.0f) * 127.0f;
    if (k <= 1.0f)
        return k * S[1];
    int i = 1;
    while (i < 11 && k > K[i + 1])
        ++i;
    return S[i] * std::pow(S[i + 1] / S[i], std::log(k / K[i]) / std::log(K[i + 1] / K[i]));
}

/* DTUN (0..1): what it adds to A's and B2's ratio */
inline void detune(float x, float &a, float &b2)
{
    static constexpr float A[9] = {0.05f, 0.075f, 0.1f, 0.125f, 0.15f, 0.25f, 0.3f, 0.4f, 0.5f};
    static constexpr float B[9] = {0.15f, 0.2f, 0.25f, 0.3f, 0.4f, 0.5f, 0.6f, 0.7f, 0.75f};
    const float k = std::clamp(x, 0.0f, 1.0f) * 127.0f;
    if (k < 1.0f)
        a = 0.000158f * k, b2 = 0.000089f * k;
    else if (k < 119.0f)
        a = 0.0001503f * std::exp(0.0488f * k), b2 = 0.0000834f * std::exp(0.063f * k);
    else {
        const int i = std::min((int)k - 119, 7);
        const float f = k - 119.0f - (float)i;
        a = A[i] + (A[i + 1] - A[i]) * f, b2 = B[i] + (B[i + 1] - B[i]) * f;
    }
}
} // namespace fmt

/* its knobs, 0..1 as the SYN pages hold them, but the ratios and the offsets as numbers */
struct FmKnobs {
    int algo = 0;                                    /* 0..7 */
    float ratio[4] = {1, 1, 1, 1};                   /* C, A, B1, B2, their offsets added */
    float harm = 0.0f;                               /* -26 .. 26 */
    float dtun = 0, fdbk = 0, mix = 0;
    float atk[2] = {0, 0}, dec[2] = {0, 0}, end[2] = {1, 1}, lev[2] = {0, 0}, del[2] = {0, 0};   /* A, B */
    bool trig[2] = {true, true};                     /* on: attack, decay; off: held until the note off */
    float key[3] = {0, 0, 0};                        /* A, B1, B2 */
};

class FmTone
{
public:
    void prepare(float sampleRate)
    {
        sr = sampleRate;
        block = std::max(8, (int)std::lround(sr / 1500.0f));
        fmt::tables();
    }
    /* reset: PHRT (0 off, 1 all, 2 C, 3 A and the Bs, 4 A and B2); rnd: the free phases */
    void start(int reset, const uint32_t rnd[4])
    {
        const bool r[4] = {reset == 1 || reset == 2, reset == 1 || reset >= 3, reset == 1 || reset == 3, reset == 1 || reset >= 3};
        for (int i = 0; i < 4; ++i)
            ph[i] = r[i] ? 0u : (rnd[i] & fmt::PMASK);
        for (Env &e : env)
            e = Env();
        for (int i = 0; i < 4; ++i)
            depth[i][0] = depth[i][1] = depthTo[i][0] = depthTo[i][1] = 0.0f;
        fbLast = 0.0f, gx = gxTo = gy = gyTo = 0.0f;
        left = 0, first = true;
        for (float &x : hist)
            x = 0.0f;
        hp = 0;
    }
    float tick(const FmKnobs &k, float hz, bool gate, float bpm)
    {
        if (left <= 0) {
            control(k, hz, gate, bpm);
            left = block;
        }
        --left;
        push(sample());
        push(sample());
        /* the halfband down to the host's rate */
        auto at = [&](int d) { return hist[(hp + 32 - d) & 31]; };
        return 0.5f * at(8) + 0.30887f * (at(7) + at(9)) - 0.08205f * (at(5) + at(11)) + 0.02986f * (at(3) + at(13)) - 0.00668f * (at(1) + at(15));
    }

private:
    struct Env {
        int st = 0;                   /* 0 delay, 1 attack, 2 held (TRIG off), 3 decay */
        float v = 0.0f, from = 0.0f;  /* now, at the block's start */
        int wait = 0;
    };
    float sr = 48000.0f;
    int block = 32, left = 0;
    bool first = true;
    uint32_t ph[4] = {}, inc[4] = {};
    Env env[2];
    float ev[2] = {}, evStep[2] = {};
    float depth[4][2] = {}, depthTo[4][2] = {}, depthStep[4][2] = {};
    float fb = 0.0f, fbLast = 0.0f;
    float gx = 0, gy = 0, gxTo = 0, gyTo = 0, gxStep = 0, gyStep = 0;
    int algo = 0;
    const float *tab[4][2] = {};
    float blend[4] = {};
    float hist[32] = {};
    int hp = 0;

    void push(float x) { hp = (hp + 1) & 31, hist[hp] = x; }

    void envelope(Env &e, const FmKnobs &k, int g, bool gate, float bpm)
    {
        e.from = e.v;
        const float ctl = sr / (float)block;
        if (e.st == 0) {
            if ((float)e.wait++ < k.del[g] * 0.992f * 240.0f / bpm * ctl)
                return;
            e.st = 1;
        }
        if (e.st == 1) {
            const float t = fmt::envSeconds(k.atk[g]);
            e.v += t * ctl <= 1.0f ? 1.0f : 1.0f / (t * ctl);
            if (e.v >= 1.0f)
                e.v = 1.0f, e.st = k.trig[g] ? 3 : 2;
        } else if (e.st == 2) {
            if (!gate)
                e.st = 3;
        } else {
            const float t = fmt::envSeconds(k.dec[g]) * 0.43429f, d = t * ctl < 0.2f ? 0.0f : std::exp(-1.0f / (t * ctl));
            const float to = k.end[g] * 0.9921875f;
            e.v = to + (e.v - to) * d;
        }
    }

    void control(const FmKnobs &k, float hz, bool gate, float bpm)
    {
        using namespace fmt;
        algo = std::clamp(k.algo, 0, 7);
        float da, db;
        detune(k.dtun, da, db);
        const float add[4] = {0.0f, da, 0.0f, db};
        const float step = (float)PHASE / (2.0f * sr);
        for (int i = 0; i < 4; ++i)
            inc[i] = (uint32_t)std::min(std::max(0.0f, k.ratio[i] + add[i]) * hz * step, (float)PHASE * 0.5f);
        /* the shapes: C below 0, A and B1 above */
        for (int i = 0; i < 4; ++i) {
            const float h = i == 0 ? std::max(0.0f, -k.harm) : (i == 3 ? 0.0f : std::max(0.0f, k.harm));
            const int n = std::min((int)h, NHARM - 2);
            tab[i][0] = tables().w[n], tab[i][1] = tables().w[n + 1], blend[i] = std::min(1.0f, h - (float)n);
        }
        if (first)
            first = false;   /* (the DN2's first block is still silent modulation: the envelopes start with the second) */
        else
            for (int g = 0; g < 2; ++g)
                envelope(env[g], k, g, gate, bpm);
        for (int g = 0; g < 2; ++g)
            ev[g] = env[g].from, evStep[g] = (env[g].v - env[g].from) / (float)(2 * block);
        /* the depths */
        const float hi = std::clamp((hz - 32.703f) / 2060.3f, 0.0f, 1.0f), top = 127.0f / 128.0f;
        auto key = [&](float a) { return hz <= 32.8f ? 1.0f : std::max(0.0f, top - a * top * hi); };
        const float a = k.lev[0] * top, b = k.lev[1] * top;
        const float b1 = b <= 0.375f ? b * (8.0f / 3.0f) : (b <= 0.75f ? 1.875f - b * (7.0f / 3.0f) : 3.5f * b - 2.5f);
        const float b2 = b <= 0.375f ? 0.0f : std::min(1.0f, b * (8.0f / 3.0f) - 1.0f);
        const float D = DEPTH * (float)PHASE;
        const float dA = levCurve(a * key(k.key[0]) * env[0].v) * D, dB1 = levCurve(std::min(1.0f, b1) * key(k.key[1]) * env[1].v) * D,
                    dB2 = levCurve(b2 * key(k.key[2]) * env[1].v) * D;
        for (auto &d : depthTo)
            d[0] = d[1] = 0.0f;
        switch (algo) {
        case 0: depthTo[0][0] = dA, depthTo[0][1] = dB1, depthTo[2][0] = dB2; break;
        case 1: depthTo[0][0] = dA, depthTo[2][0] = dB2; break;
        case 2: depthTo[0][0] = depthTo[2][0] = depthTo[3][0] = dA; break;
        case 3: depthTo[0][0] = dA, depthTo[1][0] = dB1, depthTo[2][0] = dB2; break;
        case 4: depthTo[0][0] = dA, depthTo[1][0] = depthTo[3][0] = dB1, depthTo[1][1] = dB2; break;
        case 5: depthTo[0][0] = depthTo[2][0] = dA, depthTo[0][1] = depthTo[2][1] = dB2; break;
        case 6: depthTo[0][0] = dA, depthTo[2][0] = dB2; break;
        default: depthTo[0][0] = dA; break;
        }
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 2; ++j)
                depthStep[i][j] = (depthTo[i][j] - depth[i][j]) / (float)(2 * block);
        fb = k.fdbk * top * 0.63662f * (float)PHASE;
        gyTo = std::clamp(k.mix, 0.0f, 1.0f) * 0.31372f, gxTo = 0.31372f - gyTo;
        if (gx == 0.0f && gy == 0.0f)
            gx = gxTo, gy = gyTo;
        gxStep = (gxTo - gx) / (float)(2 * block), gyStep = (gyTo - gy) / (float)(2 * block);
    }

    float op(int i, float pm)
    {
        ph[i] = (ph[i] + inc[i]) & fmt::PMASK;
        const uint32_t p = (ph[i] + (uint32_t)(int32_t)pm) & fmt::PMASK, n = p >> 16;
        const float f = (float)(p & 0xffffu) * (1.0f / 65536.0f);
        const float *t = tab[i][0];
        float y = t[n] + (t[n + 1] - t[n]) * f;
        if (blend[i] > 0.0f) {
            t = tab[i][1];
            y += (t[n] + (t[n + 1] - t[n]) * f - y) * blend[i];
        }
        return y;
    }

    float sample()
    {
        const float ea = ev[0], eb = ev[1];
        float x = 0.0f, y = 0.0f;
        auto back = [&](int i, float e) {
            const float o = op(i, fb * fbLast);
            fbLast = o * e;
            return o;
        };
        const auto &d = depth;
        switch (algo) {
        case 0: {   /* A (fb) > C < B1 < B2 */
            const float a = back(1, ea), b2 = op(3, 0), b1 = op(2, b2 * d[2][0]), c = op(0, a * d[0][0] + b1 * d[0][1]);
            x = 2 * c, y = 2 * b1;
            break;
        }
        case 1: {   /* A > C, B2 (fb) > B1 */
            const float a = op(1, 0) * ea, b2 = back(3, eb) * eb, b1 = op(2, b2 * d[2][0]), c = op(0, a * d[0][0]);
            x = 2 * c, y = 2 * b1;
            break;
        }
        case 2: {   /* A (fb) > C, B2, B1 */
            const float a = back(1, ea), b2 = op(3, a * d[3][0]), b1 = op(2, a * ea * d[2][0]), c = op(0, a * d[0][0]);
            x = c + b2, y = 2 * b1;
            break;
        }
        case 3: {   /* B2 (fb) > B1 > A > C */
            const float b2 = back(3, eb) * eb, b1 = op(2, b2 * d[2][0]), a = op(1, b1 * eb * d[1][0]) * ea, c = op(0, a * d[0][0]);
            x = 2 * c, y = 2 * b1;
            break;
        }
        case 4: {   /* B1 (fb) > B2, B1 and B2 > A > C */
            const float b1 = back(2, eb) * eb, b2 = op(3, b1 * d[3][0]) * eb, a = op(1, b1 * d[1][0] + b2 * d[1][1]), c = op(0, a * ea * d[0][0]);
            x = 2 * c, y = 2 * a;
            break;
        }
        case 5: {   /* A (fb) and B2 > C and B1 */
            const float a = back(1, ea) * ea, b2 = op(3, 0) * eb, b1 = op(2, a * d[2][0] + b2 * d[2][1]), c = op(0, a * d[0][0] + b2 * d[0][1]);
            x = 2 * c, y = 2 * b1;
            break;
        }
        case 6: {   /* A (fb) > C, B2 > B1; the modulators heard too */
            const float a = back(1, ea) * ea, b2 = op(3, 0) * eb, b1 = op(2, b2 * d[2][0]) * eb, c = op(0, a * d[0][0]);
            x = c + a, y = b1 + b2;
            break;
        }
        default: {  /* A > C; B2, B1 (fb) */
            const float a = op(1, 0) * ea, b1 = back(2, eb) * eb, b2 = op(3, 0) * eb, c = op(0, a * d[0][0]);
            x = c + b2, y = 2 * b1;
            break;
        }
        }
        const float out = x * gx + y * gy;
        ev[0] += evStep[0], ev[1] += evStep[1];
        gx += gxStep, gy += gyStep;
        for (int i = 0; i < 4; ++i)
            depth[i][0] += depthStep[i][0], depth[i][1] += depthStep[i][1];
        return out;
    }
};
} // namespace td
