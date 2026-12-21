/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
/* Renders a few notes of every machine to WAV files and checks them: sound, no NaN, no clipping, the release ends.
 *   render_voice <out folder>      (no JUCE) */
#include "../dsp/Voice.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace td;

static void wav(const std::string &path, const std::vector<float> &L, const std::vector<float> &R, int sr)
{
    FILE *f = std::fopen(path.c_str(), "wb");
    if (!f)
        return;
    const int n = (int)L.size(), bytes = n * 4;
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f), u32(36 + bytes), std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16), u16(1), u16(2), u32(sr), u32(sr * 4), u16(4), u16(16);
    std::fwrite("data", 1, 4, f), u32(bytes);
    for (int i = 0; i < n; ++i)
        for (float s : {L[i], R[i]}) {
            const int v = (int)std::lround(std::fmax(-1.0f, std::fmin(1.0f, s)) * 32767.0f);
            u16((uint16_t)(int16_t)v);
        }
    std::fclose(f);
}

struct Patch {
    const char *name;
    int mach, filt;
    std::vector<std::pair<int, float>> set;   /* knob, value */
    std::vector<int> notes;                    /* played one after another (a chord: negative = with the one before) */
    float hold, gap;
};

static void defaults(int mach, float *k)
{
    for (int i = 0; i < 32; ++i)
        k[i] = SYN_DEF[mach][i];
    float *v = k + 32;
    v[VP_F_ATK] = 0, v[VP_F_DEC] = 0.4f, v[VP_F_SUS] = 0, v[VP_F_REL] = 0.3f, v[VP_F_FRQ] = 1.0f, v[VP_F_RES] = 0.0f, v[VP_F_TYP] = 0.0f, v[VP_F_ENV] = 0.5f;
    v[VP_F_DEL] = 0, v[VP_F_KEY] = 0, v[VP_F_BASE] = 0, v[VP_F_WID] = 1, v[VP_F_BWRT] = 0, v[VP_F_RST] = 1;
    v[VP_A_ATK] = 0, v[VP_A_HLD] = 1.0f, v[VP_A_DEC] = 0.45f, v[VP_A_SUS] = 1.0f, v[VP_A_REL] = 0.35f, v[VP_A_RST] = 1, v[VP_A_MODE] = 0, v[VP_PAN] = 0.5f, v[VP_VOL] = 0.79f;
    v[VP_X_BR] = 0, v[VP_X_OVR] = 0, v[VP_X_SRR] = 0, v[VP_X_SRRT] = 0, v[VP_X_ODRT] = 0;
}

int main(int argc, char **argv)
{
    const std::string dir = argc > 1 ? argv[1] : ".";
    const int sr = 48000;
    const int V = 32 + VP_F_ATK;   /* where the non-SYN knobs start */
    std::vector<Patch> ps = {
        {"fmtone_init", M_FMTONE, FM_MULTI, {}, {48, 55, 60}, 0.8f, 0.4f},
        {"fmtone_epiano", M_FMTONE, FM_LP4, {{0, 0.0f}, {1, 3.0f / 18}, {2, 11.0f / 24}, {11, 0.35f}, {9, 0.35f}, {10, 0.05f}, {V + VP_F_FRQ, 0.75f}, {V + VP_A_MODE, 1.0f}, {V + VP_A_SUS, 0.0f}, {V + VP_A_DEC, 0.6f}},
         {48, -52, -55, -59, 60, -64, -67}, 1.4f, 0.4f},
        {"fmtone_bell", M_FMTONE, FM_MULTI, {{0, 2.0f / 7}, {1, 3.0f / 18}, {2, 16.0f / 24}, {3, 20.0f / 24}, {11, 0.6f}, {15, 0.5f}, {9, 0.6f}, {10, 0.1f}, {V + VP_A_MODE, 1.0f}, {V + VP_A_SUS, 0.0f}, {V + VP_A_DEC, 0.7f}},
         {72, 79, 76}, 1.5f, 0.6f},
        {"fmtone_bass", M_FMTONE, FM_LP4, {{0, 0.0f}, {1, 3.0f / 18}, {2, 3.0f / 24}, {6, 0.5f}, {11, 0.55f}, {9, 0.3f}, {10, 0.2f}, {V + VP_F_FRQ, 0.55f}, {V + VP_F_RES, 0.3f}, {V + VP_F_ENV, 0.75f}, {V + VP_X_OVR, 0.3f}},
         {36, 36, 39, 43}, 0.3f, 0.1f},
        {"fmdrum_kick", M_FMDRUM, FM_MULTI, {{0, 0.32f}, {2, 0.45f}, {1, 0.2f}, {11, 0.25f}, {17, 0.45f}, {V + VP_A_HLD, 0.0f}}, {60, 60}, 0.1f, 0.6f},
        {"fmdrum_snare", M_FMDRUM, FM_MULTI, {{0, 0.48f}, {2, 0.25f}, {11, 0.4f}, {17, 0.25f}, {31, 0.8f}, {25, 0.35f}, {28, 0.35f}, {29, 0.6f}, {27, 0.5f}, {26, 0.4f}, {V + VP_A_HLD, 0.0f}}, {60, 60}, 0.1f, 0.5f},
        {"fmdrum_hat", M_FMDRUM, FM_MULTI, {{0, 0.85f}, {10, 21.0f / 24}, {11, 0.9f}, {15, 0.8f}, {14, 15.0f / 24}, {3, 0.0f}, {17, 0.12f}, {31, 0.6f}, {25, 0.12f}, {28, 0.75f}, {V + VP_A_HLD, 0.0f}}, {60, 60, 60, 60}, 0.05f, 0.2f},
        {"wavetone_init", M_WAVETONE, FM_MULTI, {}, {48, 55, 60}, 0.8f, 0.4f},
        {"wavetone_pad", M_WAVETONE, FM_LP4, {{1, 0.45f}, {5, 0.6f}, {7, 0.6f}, {4, 0.5f + 0.5f / 48}, {14, 0.6f}, {2, 0.65f}, {V + VP_F_FRQ, 0.6f}, {V + VP_A_MODE, 1.0f}, {V + VP_A_ATK, 0.55f}, {V + VP_A_REL, 0.6f}},
         {48, -55, -60, -63}, 2.5f, 1.5f},
        {"wavetone_sync", M_WAVETONE, FM_MULTI, {{10, 1.0f}, {4, 0.5f + 7.0f / 48}, {7, 1.0f}, {3, 0.0f}, {5, 0.5f}, {V + VP_A_MODE, 1.0f}}, {45, 48, 52}, 0.6f, 0.2f},
        {"swarmer_init", M_SWARMER, FM_MULTI, {}, {48, 55, 60}, 0.8f, 0.4f},
        {"fascia_init", M_FASCIA, FM_MULTI, {{V + VP_A_MODE, 1.0f}, {V + VP_A_REL, 0.7f}}, {48, 55, 60}, 0.3f, 1.2f},
        {"fascia_bell", M_FASCIA, FM_MULTI, {{8, 78.0f / 127}, {9, 121.0f / 127}, {15, 80.0f / 127}, {22, 0.0f}, {V + VP_A_MODE, 1.0f}, {V + VP_A_REL, 0.6f}},
         {72, 79, 76, 84}, 0.3f, 1.5f},
        {"fascia_bow", M_FASCIA, FM_MULTI, {{0, 53.0f / 127}, {6, 0.0f}, {7, 90.0f / 127}, {8, 106.0f / 127}, {9, 121.0f / 127}, {V + VP_A_MODE, 1.0f}, {V + VP_A_REL, 0.6f}},
         {48, 55}, 1.2f, 0.8f},
        {"ligature_dxbell", M_LIGATURE, FM_MULTI, {{0, 26.0f / 127}, {V + VP_A_MODE, 1.0f}, {V + VP_A_REL, 0.5f}}, {60, 67, 72}, 0.6f, 0.6f},
        {"ligature_benjoln", M_LIGATURE, FM_MULTI, {{0, 123.0f / 127}, {V + VP_A_MODE, 1.0f}, {V + VP_A_REL, 0.5f}}, {48}, 1.5f, 0.6f},
        {"organ_flute", M_ORGAN, FM_MULTI, {{V + VP_A_MODE, 1.0f}, {V + VP_A_REL, 0.4f}}, {60, 64, 67}, 1.0f, 0.5f},
        {"organ_trumpet_rotor", M_ORGAN, FM_MULTI, {{0, 115.0f / 127}, {22, 0.6f}, {16, 0.5f}, {V + VP_A_MODE, 1.0f}, {V + VP_A_REL, 0.4f}}, {48, 55, 60}, 1.0f, 0.5f},
        {"contour_edge", M_CONTOUR, FM_MULTI, {{8, 88.0f / 127}, {10, 0.4f}, {13, 4.0f / 127}, {V + VP_A_MODE, 1.0f}, {V + VP_A_REL, 0.4f}}, {48, 55}, 0.8f, 0.5f},
        {"spall_tone", M_SPALL, FM_MULTI, {{0, 70.0f / 127}, {V + VP_A_MODE, 1.0f}, {V + VP_A_REL, 0.5f}}, {60}, 1.2f, 0.6f},
        {"strata_bell", M_STRATA, FM_MULTI, {{0, 90.0f / 127}, {V + VP_A_MODE, 1.0f}, {V + VP_A_REL, 0.5f}}, {48, 60}, 1.2f, 0.6f},
        {"junction_kick", M_JUNCTION, FM_MULTI, {{V + VP_A_HLD, 0.0f}}, {48, 48}, 0.1f, 0.6f},
        {"junction_hat", M_JUNCTION, FM_MULTI, {{0, 48.0f / 127}, {V + VP_A_HLD, 0.0f}}, {60, 60, 60}, 0.05f, 0.3f},
        {"junction_clap", M_JUNCTION, FM_MULTI, {{0, 69.0f / 127}, {5, 110.0f / 127}, {V + VP_A_HLD, 0.0f}}, {60}, 0.1f, 0.6f},
        {"silt_bow", M_SILT, FM_MULTI, {{V + VP_A_MODE, 1.0f}, {V + VP_A_REL, 0.5f}}, {48, 55}, 1.2f, 0.6f},
        {"silt_membrane", M_SILT, FM_MULTI, {{24, 47.0f / 127}, {25, 6.0f / 127}, {6, 120.0f / 127}, {8, 120.0f / 127}, {26, 47.0f / 127}, {V + VP_A_MODE, 1.0f}, {V + VP_A_REL, 0.5f}}, {57, 64}, 0.8f, 0.6f},
        {"silt_fluid", M_SILT, FM_MULTI, {{24, 111.0f / 127}, {26, 47.0f / 127}, {V + VP_A_MODE, 1.0f}, {V + VP_A_REL, 0.5f}}, {50}, 1.5f, 0.6f},
        {"swarmer_supersaw", M_SWARMER, FM_LP4, {{2, 0.6f}, {3, 0.75f}, {6, 0.4f}, {V + VP_F_FRQ, 0.7f}, {V + VP_A_MODE, 1.0f}, {V + VP_A_REL, 0.5f}},
         {57, -60, -64, -69}, 2.0f, 1.0f},
        {"comb_pluck", M_FMTONE, FM_COMBP, {{11, 0.6f}, {9, 0.2f}, {10, 0.0f}, {V + VP_F_RES, 0.9f}, {V + VP_F_TYP, 0.4f}, {V + VP_F_FRQ, 0.45f}, {V + VP_A_MODE, 1.0f}, {V + VP_A_SUS, 0.0f}, {V + VP_A_DEC, 0.55f}},
         {48, 55, 60, 67}, 0.5f, 0.3f},
    };
    int bad = 0;
    for (auto &p : ps) {
        float k[NKNOB];
        defaults(p.mach, k);
        for (auto &s : p.set)
            k[s.first] = s.second;
        std::vector<Voice> vs(8);
        for (auto &v : vs)
            v.prepare((float)sr);
        std::vector<float> L, R;
        int vi = 0;
        uint32_t seed = 1234;
        auto run = [&](float sec) {
            const int n = (int)(sec * sr);
            const size_t at = L.size();
            L.resize(at + n, 0.0f), R.resize(at + n, 0.0f);
            for (auto &v : vs)
                v.render(L.data() + at, R.data() + at, n);
        };
        for (size_t i = 0; i < p.notes.size(); ++i) {
            const int nt = std::abs(p.notes[i]);
            vs[(size_t)(vi++ % 8)].start(p.mach, p.filt, k, (float)nt, 0.9f, seed += 77);
            const bool more = i + 1 < p.notes.size() && p.notes[i + 1] < 0;
            if (more)
                continue;
            run(p.hold);
            for (auto &v : vs)
                v.release();
            run(p.gap);
        }
        run(4.0f);   /* (the amp release as measured on a DN2: REL 0.7 rings ~2.5 s) */
        float pk = 0.0f;
        bool finite = true;
        for (size_t i = 0; i < L.size(); ++i) {
            finite = finite && std::isfinite(L[i]) && std::isfinite(R[i]);
            pk = std::fmax(pk, std::fmax(std::fabs(L[i]), std::fabs(R[i])));
        }
        bool alive = false;
        for (auto &v : vs)
            alive = alive || v.active();
        const float db = 20.0f * std::log10(pk + 1e-9f);
        const bool ok = finite && db > -30.0f && db < 6.0f && !alive;
        bad += ok ? 0 : 1;
        std::printf("%s %-20s peak %6.1f dB%s%s\n", ok ? "ok  " : "FAIL", p.name, db, finite ? "" : "  NaN", alive ? "  still sounding" : "");
        /* (the files at -1 dB peak: to hear the sound, not its level) */
        const float g = pk > 0.0f ? 0.89f / pk : 1.0f;
        for (size_t i = 0; i < L.size(); ++i)
            L[i] *= g, R[i] *= g;
        wav(dir + "/" + p.name + ".wav", L, R, sr);
    }
    std::printf(bad ? "%d FAILED\n" : "all passed\n", bad);
    return bad ? 1 : 0;
}
