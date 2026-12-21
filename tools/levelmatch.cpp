/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
/* How loud each machine sounds, so the machines can be set level with each other (RIFT's against the four measured stock
 * machines). Per machine: its default sound plus 16 variations around it (each knob moved up to +-0.3), on four notes;
 * each take K-weighted (ITU-R BS.1770's shelf and high-pass) and its loudest 400 ms taken, as a momentary loudness meter
 * does - fair to drums and pads alike. Prints each machine's median against the stock machines' median, in dB.
 *   levelmatch    (no JUCE; built like dn2match, without C0PYC4T) */
#include "../dsp/Voice.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
using namespace td;

static void defaults(int mach, float *k)
{
    for (int i = 0; i < 32; ++i)
        k[i] = SYN_DEF[mach][i];
    float *v = k + 32;
    v[VP_F_ATK] = 0, v[VP_F_DEC] = 0.4f, v[VP_F_SUS] = 0, v[VP_F_REL] = 0.3f, v[VP_F_FRQ] = 1.0f, v[VP_F_RES] = 0.0f, v[VP_F_TYP] = 0.0f, v[VP_F_ENV] = 0.5f;
    v[VP_F_DEL] = 0, v[VP_F_KEY] = 0, v[VP_F_BASE] = 0, v[VP_F_WID] = 1, v[VP_F_BWRT] = 0, v[VP_F_RST] = 1;
    v[VP_A_ATK] = 0, v[VP_A_HLD] = 1.0f, v[VP_A_DEC] = 0.45f, v[VP_A_SUS] = 1.0f, v[VP_A_REL] = 0.35f, v[VP_A_RST] = 1, v[VP_A_MODE] = 1, v[VP_PAN] = 0.5f, v[VP_VOL] = 0.79f;
    v[VP_X_BR] = 0, v[VP_X_OVR] = 0, v[VP_X_SRR] = 0, v[VP_X_SRRT] = 0, v[VP_X_ODRT] = 0;
}

struct Biquad {
    double b0, b1, b2, a1, a2, z1 = 0, z2 = 0;
    double tick(double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

static double loudness(const std::vector<float> &l, const std::vector<float> &r)
{
    /* BS.1770's K filter at 48 kHz */
    Biquad sh{1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, 0.73248077421585};
    Biquad hp{1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621};
    Biquad sh2 = sh, hp2 = hp;
    const size_t n = l.size(), w = 19200;   /* 400 ms */
    std::vector<double> e(n);
    for (size_t i = 0; i < n; ++i) {
        const double a = hp.tick(sh.tick(l[i])), b = hp2.tick(sh2.tick(r[i]));
        e[i] = a * a + b * b;
    }
    double s = 0.0, best = 0.0;
    for (size_t i = 0; i < n; ++i) {
        s += e[i];
        if (i >= w) s -= e[i - w];
        best = std::max(best, s / (double)w);
    }
    return -0.691 + 10.0 * std::log10(std::max(best, 1e-12));
}

int main()
{
    const float sr = 48000.0f;
    const char *name[NMACH] = {"FM TONE", "FM DRUM", "WAVETONE", "SWARMER", "FASCIA", "SILT", "LIGATURE", "ORGAN", "CONTOUR", "SPALL", "STRATA", "JUNCTION"};
    std::vector<double> med(NMACH);
    uint32_t rng = 12345u;
    auto rnd = [&] { rng = rng * 1664525u + 1013904223u; return (float)(rng >> 8) / 16777216.0f; };
    for (int m = 0; m < NMACH; ++m) {
        std::vector<double> ls;
        for (int var = 0; var < 17; ++var) {
            float k[NKNOB];
            defaults(m, k);
            if (var > 0)
                for (int i = 0; i < 32; ++i)
                    k[i] = std::clamp(k[i] + (rnd() - 0.5f) * 0.6f, 0.0f, 1.0f);
            for (int note : {36, 48, 60, 72}) {
                Voice v;
                v.prepare(sr);
                v.start(m, FM_MULTI, k, (float)note, 100.0f / 127.0f, 777u + (uint32_t)(var * 7 + note));
                const int on = (int)(1.0f * sr), all = on + (int)(1.5f * sr);
                std::vector<float> l((size_t)all, 0.0f), r((size_t)all, 0.0f);
                v.render(l.data(), r.data(), on);
                v.release();
                v.render(l.data() + on, r.data() + on, all - on);
                const double L = loudness(l, r);
                if (L > -70.0) ls.push_back(L);   /* (a silent variation says nothing) */
            }
        }
        std::sort(ls.begin(), ls.end());
        med[(size_t)m] = ls.empty() ? -99.0 : ls[ls.size() / 2];
    }
    std::vector<double> st(med.begin(), med.begin() + NMACH_STOCK);
    std::sort(st.begin(), st.end());
    const double ref = 0.5 * (st[1] + st[2]);
    for (int m = 0; m < NMACH; ++m)
        std::printf("%-9s %+6.1f dB\n", name[m], med[(size_t)m] - ref);
    return 0;
}
