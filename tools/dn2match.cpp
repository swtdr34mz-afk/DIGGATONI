/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
/* The engine against a Digitone II measured with C0PYC4T: every step of the recording played again with the same
 * knobs and measured with C0PYC4T's own analysis, so the two can be compared number by number.
 *   dn2match <steps.txt> <out.txt> [machine]
 * steps.txt: one step per line: index machine note velocity hold, then the 32 SYN knobs (0..1, -1: the machine's INIT)
 * out.txt:   index peakDb rmsDb f0 cents centroid attackMs decayMs releaseMs sustainDb, then 16 harmonics and 31 third-octave bands (dB)
 * (built with -DDG_C0PYC4T=<path to C0PYC4T's core>; no JUCE) */
#include "../dsp/Voice.h"
#include "Copycat.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace td;

/* the DN2 as C0PYC4T leaves it: a new project, the filter open, the amp in ADSR mode at full sustain, no sends */
static void dn2Defaults(int mach, float *k)
{
    for (int i = 0; i < 32; ++i)
        k[i] = SYN_DEF[mach][i];
    float *v = k + 32;
    v[VP_F_ATK] = 0, v[VP_F_DEC] = 0.4f, v[VP_F_SUS] = 0, v[VP_F_REL] = 0.3f, v[VP_F_FRQ] = 1.0f, v[VP_F_RES] = 0.0f, v[VP_F_TYP] = 0.0f, v[VP_F_ENV] = 0.5f;
    v[VP_F_DEL] = 0, v[VP_F_KEY] = 0, v[VP_F_BASE] = 0, v[VP_F_WID] = 1, v[VP_F_BWRT] = 0, v[VP_F_RST] = 1;
    v[VP_A_ATK] = 0, v[VP_A_HLD] = 1.0f, v[VP_A_DEC] = 0.45f, v[VP_A_SUS] = 1.0f, v[VP_A_REL] = 0.35f, v[VP_A_RST] = 1, v[VP_A_MODE] = 1, v[VP_PAN] = 0.5f, v[VP_VOL] = 0.79f;
    v[VP_X_BR] = 0, v[VP_X_OVR] = 0, v[VP_X_SRR] = 0, v[VP_X_SRRT] = 0, v[VP_X_ODRT] = 0;
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        std::fprintf(stderr, "dn2match <steps.txt> <out.txt> [machine]\n");
        return 2;
    }
    const int only = argc > 3 ? std::atoi(argv[3]) : -1;
    const float sr = 48000.0f, tailS = 3.0f;
    std::ifstream in(argv[1]);
    std::ofstream out(argv[2]);
    std::string line;
    int n = 0;
    while (std::getline(in, line)) {
        std::istringstream is(line);
        int idx, mach, note, vel;
        float hold;
        is >> idx >> mach >> note >> vel >> hold;
        if (only >= 0 && mach != only)
            continue;
        float k[NKNOB];
        dn2Defaults(mach, k);
        for (int i = 0; i < 32; ++i) {
            float x;
            is >> x;
            if (x >= 0.0f)
                k[i] = x;
        }
        Voice v;
        v.prepare(sr);
        v.start(mach, FM_MULTI, k, (float)note, (float)vel / 127.0f, 4242u + (uint32_t)idx);
        const int nOn = (int)(hold * sr), nAll = nOn + (int)(tailS * sr);
        cc::Take t;
        t.l.assign((size_t)nAll, 0.0f), t.r.assign((size_t)nAll, 0.0f);
        v.render(t.l.data(), t.r.data(), nOn);
        v.release();
        v.render(t.l.data() + nOn, t.r.data() + nOn, nAll - nOn);
        t.length = nAll, t.noteOn = 0, t.noteOff = nOn;
        cc::Step s;
        s.test = cc::T_MREF, s.note = note, s.velocity = vel, s.holdS = hold, s.machine = mach;
        const auto a = cc::analyse(cc::monoOf(t), sr, t, s, -110.0f);
        out << idx << ' ' << a.peakDb << ' ' << a.rmsDb << ' ' << a.f0 << ' ' << a.cents << ' ' << a.centroidHz << ' ' << a.attackMs << ' '
            << a.decayMs << ' ' << a.releaseMs << ' ' << a.sustainDb;
        for (int h = 0; h < 16; ++h)
            out << ' ' << a.harm[(size_t)h];
        for (int b = 0; b < cc::kBands; ++b)
            out << ' ' << a.bands[(size_t)b];
        out << '\n';
        ++n;
    }
    std::printf("%d steps\n", n);
    return 0;
}
