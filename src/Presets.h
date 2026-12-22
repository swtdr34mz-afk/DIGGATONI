/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
/* A track's sound as a preset: its machine, every SYN, FILTER, AMP, FX, LFO and ARP knob (not the pattern).
 *   - the INIT PATCH (the machine's own start) and three SIGNATURE sounds, built in;
 *   - the player's own, as .dgsnd files in Documents/swtdr34mz/DIGGATONI/Presets (sub-folders are categories).
 * A preset file holds each knob by its host id without the track (f_frq, syn3 ...): it loads on any track. */
#pragma once
#include "PluginProcessor.h"
#include "../common/SwtdFolder.h"
#include "SwtdGesture.h"
#include "../common/SwtdPresets.h"
#include <functional>

namespace dgp
{
using namespace td;

inline juce::File folder()
{
    auto f = swtd::folder::of("DIGGATONI").getChildFile("Presets");
    f.createDirectory();
    return f;
}

/* the knob's id without "tN_" */
inline juce::String key(int t, int tp)
{
    return juce::String(params()[(size_t)pidx(t, tp)].id).fromFirstOccurrenceOf("_", false, false);
}

inline std::unique_ptr<juce::XmlElement> toXml(DgProcessor &p, int t, const juce::String &name)
{
    auto x = std::make_unique<juce::XmlElement>("DIGGATONI_SOUND");
    x->setAttribute("name", name);
#ifdef JucePlugin_VersionString
    x->setAttribute("version", JucePlugin_VersionString);
#endif
    for (int tp = 0; tp < NTP; ++tp)
        x->setAttribute(key(t, tp), (double)p.param(pidx(t, tp))->get());
    return x;
}

/* a set of knobs onto track t: the machine first (its INIT), then everything named; the rest to its default */
inline void apply(DgProcessor &p, int t, const std::function<float(int tp, float def)> &value)
{
    auto set = [&](int tp, float v) {
        auto *pr = p.param(pidx(t, tp));
        swtd::gestureBegin(pr);
        pr->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, v));
        swtd::gestureEnd(pr);
    };
    const float mach = value(TP_MACH, p.param(pidx(t, TP_MACH))->get());
    set(TP_MACH, mach);
    const int m = choiceIndex(mach, NMACH);
    for (int tp = 0; tp < NTP; ++tp) {
        if (tp == TP_MACH)
            continue;
        float def = params()[(size_t)pidx(t, tp)].def;
        if (tp < 32)
            def = SYN_DEF[m][tp];   /* (the SYN knobs: the machine's INIT, not track 1's default machine) */
        set(tp, value(tp, def));
    }
    p.keepSyn(t);   /* (else the machine change would put the SYN knobs back to its INIT) */
}

inline bool applyXml(DgProcessor &p, int t, const juce::XmlElement &x)
{
    if (!x.hasTagName("DIGGATONI_SOUND"))
        return false;
    apply(p, t, [&](int tp, float def) { return (float)x.getDoubleAttribute(key(t, tp), def); });
    return true;
}

/* the built-in sounds: INIT, then the three SIGNATURE ones (each a list of knob settings over the INIT) */
struct Factory {
    const char *name;
    int machine;
    std::vector<std::pair<int, float>> knobs;
};

inline const std::vector<Factory> &factory()
{
    static const std::vector<Factory> f = [] {
        const int V = TP_V0;
        auto c = [](int i, int n) { return choiceValue(i, n); };
        auto ratioB = [](int b1, int b2) { return (float)(b1 * NRATIO_C + b2) / (float)(NRATIO_B - 1); };
        auto cc = [](int v) { return (float)v / 127.0f; };
        std::vector<Factory> v;
        /* INIT: the Digitone II's init sound on any track (its amp as the screen shows it: ADSR, ATK 0, full sustain) */
        v.push_back({"INIT PATCH", M_FMTONE,
                     {{V + VP_A_MODE, c(1, 2)}, {V + VP_A_ATK, 8.0f / 127.0f}, {V + VP_A_HLD, 1.0f}, {V + VP_A_DEC, 32.0f / 127.0f},
                      {V + VP_A_SUS, 1.0f}, {V + VP_A_REL, 24.0f / 127.0f}, {V + VP_F_FRQ, 1.0f}, {V + VP_F_RES, 0.0f},
                      {V + VP_F_DEC, 0.12f}, {V + VP_F_REL, 0.12f}, {V + VP_F_ENV, 0.5f}, {TP_POLY, c(1, 2)}}});
        /* POLY: an FM electric piano with a glassy tine on top - A on C for the body, B2 at 14 over B1 for the bell,
           the bell's envelope short; a touch of drive, chorus and room */
        v.push_back({"SIGNATURE POLY", M_FMTONE,
                     {{0, c(1, 8)}, {1, 3.0f / 18.0f}, {2, 3.0f / 35.0f}, {3, ratioB(3, 16)}, {4, 0.5f}, {5, 0.4f}, {6, 0.08f}, {7, 0.3f},
                      {8, 0.0f}, {9, 0.52f}, {10, 0.4f}, {11, 0.56f}, {12, 0.0f}, {13, 0.32f}, {14, 0.3f}, {15, 0.56f},
                      {28, 0.45f}, {29, 0.4f}, {30, 0.4f},
                      {V + VP_F_FRQ, 0.78f}, {V + VP_F_RES, 0.08f}, {V + VP_F_ENV, 0.58f}, {V + VP_F_DEC, 0.45f},
                      {V + VP_A_ATK, 0.0f}, {V + VP_A_HLD, 1.0f}, {V + VP_A_DEC, 0.62f}, {V + VP_A_SUS, 0.42f}, {V + VP_A_REL, 0.5f},
                      {V + VP_A_MODE, c(1, 2)}, {V + VP_X_OVR, 0.14f}, {TP_S_CHR, 0.42f}, {TP_S_REV, 0.3f}, {TP_S_DEL, 0.12f},
                      {TP_L1 + L_DST, 0.0f}, {TP_POLY, c(1, 2)}}});
        /* PAD: two PRIM waves (soft and bright) a few cents apart, drifting; slow in, long out; the filter breathing
           with a slow LFO; wide in the chorus and the hall */
        v.push_back({"SIGNATURE PAD", M_WAVETONE,
                     {{0, cc(64)}, {1, cc(48)}, {2, cc(58)}, {3, 0.78f}, {4, cc(64)}, {5, cc(84)}, {6, cc(70)}, {7, 0.62f},
                      {8, 0.42f}, {12, 0.58f}, {14, 0.35f}, {11, c(2, 3)},
                      {V + VP_F_FRQ, 0.6f}, {V + VP_F_RES, 0.18f}, {V + VP_F_ENV, 0.56f}, {V + VP_F_ATK, 0.55f}, {V + VP_F_DEC, 0.7f},
                      {V + VP_F_SUS, 0.6f}, {V + VP_A_ATK, 0.58f}, {V + VP_A_HLD, 1.0f}, {V + VP_A_DEC, 0.7f}, {V + VP_A_SUS, 0.85f},
                      {V + VP_A_REL, 0.72f}, {V + VP_A_MODE, c(1, 2)}, {V + VP_X_OVR, 0.06f},
                      {TP_S_CHR, 0.5f}, {TP_S_REV, 0.58f}, {TP_S_DEL, 0.1f},
                      {TP_L1 + L_SPD, 0.56f}, {TP_L1 + L_WAV, c(W_SIN, NWAV)}, {TP_L1 + L_DST, c(V + VP_F_FRQ + 1, NLFODST + 1)}, {TP_L1 + L_DEP, 0.6f},
                      {TP_POLY, c(1, 2)}}});
        /* BASS: a saw-ish wave and a square one an octave down, the four-pole filter snapping shut, some drive;
           mono with a short glide */
        v.push_back({"SIGNATURE BASS", M_WAVETONE,
                     {{0, cc(64)}, {1, cc(78)}, {2, cc(64)}, {3, 0.82f}, {4, cc(52)}, {5, cc(112)}, {6, cc(64)}, {7, 0.66f},
                      {8, 0.54f}, {11, c(1, 3)},
                      {TP_FMACH, c(FM_LP4, NFMACH)}, {V + VP_F_FRQ, 0.36f}, {V + VP_F_RES, 0.32f}, {V + VP_F_ENV, 0.76f},
                      {V + VP_F_ATK, 0.0f}, {V + VP_F_DEC, 0.36f}, {V + VP_F_SUS, 0.12f}, {V + VP_F_REL, 0.3f}, {V + VP_F_KEY, 0.4f},
                      {V + VP_A_ATK, 0.0f}, {V + VP_A_HLD, 1.0f}, {V + VP_A_DEC, 0.5f}, {V + VP_A_SUS, 0.8f}, {V + VP_A_REL, 0.22f},
                      {V + VP_A_MODE, c(1, 2)}, {V + VP_X_OVR, 0.3f}, {V + VP_X_ODRT, c(0, 2)},
                      {V + VP_VOL, 0.95f}, {TP_S_REV, 0.06f}, {TP_POLY, c(0, 2)}, {TP_PORT, 0.12f}, {TP_T_NOTE, 36.0f / 127.0f}}});
        return v;
    }();
    return f;
}

inline void applyFactory(DgProcessor &p, int t, const Factory &f)
{
    apply(p, t, [&](int tp, float def) {
        if (tp == TP_MACH)
            return choiceValue(f.machine, NMACH);
        for (const auto &k : f.knobs)
            if (k.first == tp)
                return k.second;
        return def;
    });
}

/* the player's own: name, category, file */
inline std::vector<swtd::presets::Entry> own() { return swtd::presets::scan(folder(), "*.dgsnd"); }
} // namespace dgp
