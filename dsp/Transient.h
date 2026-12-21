/* DIGGATONI - FM DRUM's transients: each one a short spectrogram (24 noise bands and one tone track over 160 ms),
   played back as white noise through 24 band filters plus a sine. The 31 stock types were rebuilt from a Digitone II
   recording by analysis (tools/trans/analyze.py) - no samples; the rest are new designs made the same way. */
#pragma once
#include <cmath>
#include <cstdint>
#include "Dn2Trans.h"

namespace td {

struct TransientPlayer {
    int type = -1;
    float t = 0.0f;          /* in frames */
    double ph[TR_TONES] = {};
    float s1[TR_BANDS] = {}, s2[TR_BANDS] = {};
    uint32_t rng = 0x1234567u;
    float g[TR_BANDS] = {}, kq = 0.0f;
    float sr = 48000.0f;

    void prepare(float rate)
    {
        sr = rate;
        kq = 1.0f / TR_Q;
        for (int b = 0; b < TR_BANDS; ++b)
            g[b] = (float)std::tan(3.14159265 * std::fmin(TR_FC[b], rate * 0.45f) / rate);
    }
    void start(int ty, uint32_t seed = 0x1234567u)
    {
        rng = seed;
        type = (ty >= 0 && ty < TR_NUM) ? ty : -1;
        t = 0.0f;
        for (auto &p : ph)
            p = 0.0;
        for (int b = 0; b < TR_BANDS; ++b)
            s1[b] = s2[b] = 0.0f;
    }
    bool active() const { return type >= 0; }
    static float dbAmp(uint8_t v) { return v == 0 ? 0.0f : std::pow(10.0f, ((float)v * 0.5f - 120.0f) / 20.0f); }
    float tick()
    {
        if (type < 0)
            return 0.0f;
        const int f = (int)t;
        if (f >= TR_FRAMES - 1) {
            type = -1;
            return 0.0f;
        }
        const float fr = t - (float)f;
        t += TR_FRATE / sr;
        rng = rng * 1664525u + 1013904223u;
        const float n = (float)(int32_t)rng * (1.0f / 2147483648.0f);
        float out = 0.0f;
        const uint8_t *a = TR_NOISE[type][f], *b = TR_NOISE[type][f + 1];
        for (int k = 0; k < TR_BANDS; ++k) {
            if (a[k] == 0 && b[k] == 0 && std::fabs(s1[k]) + std::fabs(s2[k]) < 1e-7f)
                continue;
            /* (TPT state-variable band-pass, unity gain at the centre) */
            const float gk = g[k], h = 1.0f / (1.0f + gk * (gk + kq));
            const float hp = (n - (kq + gk) * s1[k] - s2[k]) * h;
            const float bp = gk * hp + s1[k];
            s1[k] = gk * hp + bp;
            const float lp = gk * bp + s2[k];
            s2[k] = gk * bp + lp;
            out += bp * kq * (dbAmp(a[k]) * (1.0f - fr) + dbAmp(b[k]) * fr);
        }
        for (int k = 0; k < TR_TONES; ++k) {
            const float ta = dbAmp(TR_TONE_DB[type][k][f]) * (1.0f - fr) + dbAmp(TR_TONE_DB[type][k][f + 1]) * fr;
            if (ta <= 0.0f)
                continue;
            const uint16_t h0 = TR_TONE_HZ[type][k][f], h1 = TR_TONE_HZ[type][k][f + 1];
            const float hz = h0 == 0 ? (float)h1 : h1 == 0 ? (float)h0 : (float)h0 * (1.0f - fr) + (float)h1 * fr;
            ph[k] += hz / sr;
            ph[k] -= std::floor(ph[k]);
            out += ta * (float)std::sin(6.283185307 * ph[k]);
        }
        return out;
    }
};

} // namespace td
