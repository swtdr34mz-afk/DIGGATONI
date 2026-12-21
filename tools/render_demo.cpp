/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
/* A short groove through the whole engine (sequencer, voices, sends) to a WAV: render_demo <file.wav> */
#include "../dsp/Engine.h"
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

using namespace td;

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "DIGGATONI-demo.wav";
    const int sr = 48000;
    auto e = std::make_unique<Engine>();
    e->prepare((float)sr);
    auto set = [&](int t, int p, float v) { e->setParam(pidx(t, p), v); };
    const int V = TP_V0;
    Pattern &p = e->pat[0];
    /* 1 kick, 2 snare, 3 hats (FM DRUM) */
    set(0, 0, 0.22f), set(0, 2, 0.45f), set(0, 11, 0.25f), set(0, 17, 0.5f);
    set(1, 0, 0.42f), set(1, 2, 0.25f), set(1, 11, 0.4f), set(1, 17, 0.25f), set(1, 31, 0.8f), set(1, 25, 0.35f), set(1, 28, 0.35f), set(1, 27, 0.5f), set(1, TP_S_REV, 0.35f);
    set(2, 0, 0.85f), set(2, 10, 21.0f / 24), set(2, 11, 0.9f), set(2, 15, 0.8f), set(2, 14, 15.0f / 24), set(2, 17, 0.1f), set(2, 31, 0.6f), set(2, 25, 0.1f), set(2, 28, 0.75f);
    set(2, V + VP_VOL, 0.6f);
    for (int i = 0; i < 16; i += 4)
        p.t[0].s[i].type = TRIG_NOTE;
    p.t[0].s[14].type = TRIG_NOTE, p.t[0].s[14].vel = 70;
    p.t[1].s[4].type = p.t[1].s[12].type = TRIG_NOTE;
    for (int i = 0; i < 16; ++i)
        if (i % 2 == 0 || i == 7 || i == 15) {
            p.t[2].s[i].type = TRIG_NOTE;
            p.t[2].s[i].vel = (uint8_t)(i % 4 == 2 ? 110 : 60);
        }
    p.t[2].s[15].retrig = 1, p.t[2].s[15].rtrRate = 9, p.t[2].s[15].rtrVel = -60;
    /* 5 an FM bass, MONO, with a filter lock */
    e->setMachine(4, M_FMTONE);
    set(4, TP_POLY, 0.0f), set(4, TP_FMACH, choiceValue(FM_LP4, NFMACH));
    set(4, 1, 3.0f / 18), set(4, 2, 3.0f / 24), set(4, 6, 0.45f), set(4, 11, 0.55f), set(4, 9, 0.3f), set(4, 10, 0.15f);
    set(4, V + VP_F_FRQ, 0.5f), set(4, V + VP_F_RES, 0.35f), set(4, V + VP_F_ENV, 0.78f), set(4, V + VP_F_DEC, 0.35f), set(4, V + VP_X_OVR, 0.25f);
    set(4, TP_T_LEN, 0.3f);
    const int bass[16] = {36, 0, 36, 48, 0, 36, 0, 39, 36, 0, 43, 0, 36, 46, 0, 41};
    for (int i = 0; i < 16; ++i)
        if (bass[i]) {
            p.t[4].s[i].type = TRIG_NOTE;
            p.t[4].s[i].note = (uint8_t)bass[i];
        }
    p.t[4].s[10].setLock(V + VP_F_FRQ, 0.75f);
    /* 9 a WAVETONE stab, POLY, on chorus and delay */
    set(8, TP_POLY, 1.0f), set(8, 1, 0.55f), set(8, 5, 0.6f), set(8, 7, 0.6f), set(8, 4, 0.5f + 7.0f / 48), set(8, 14, 0.5f);
    set(8, V + VP_A_MODE, 1.0f), set(8, V + VP_A_SUS, 0.0f), set(8, V + VP_A_DEC, 0.45f), set(8, V + VP_F_FRQ, 0.65f), set(8, V + VP_VOL, 0.6f);
    set(8, TP_S_DEL, 0.5f), set(8, TP_S_CHR, 0.6f), set(8, TP_S_REV, 0.3f), set(8, TP_T_LEN, 0.25f);
    for (int i : {3, 11}) {
        p.t[8].s[i].type = TRIG_NOTE;
        p.t[8].s[i].note = 60;
    }
    /* 13 a SWARMER pad, long, on the reverb */
    set(12, TP_POLY, 1.0f), set(12, 2, 0.55f), set(12, 3, 0.8f), set(12, 6, 0.4f);
    set(12, V + VP_A_MODE, 1.0f), set(12, V + VP_A_ATK, 0.6f), set(12, V + VP_A_REL, 0.6f), set(12, V + VP_F_FRQ, 0.55f), set(12, V + VP_VOL, 0.55f);
    set(12, TP_S_REV, 0.6f), set(12, TP_T_LEN, 0.62f);
    p.t[12].s[0].type = TRIG_NOTE, p.t[12].s[0].note = 57;
    p.t[12].s[8].type = TRIG_NOTE, p.t[12].s[8].note = 53;
    e->setParam(gidx(G_DLY_FDB), 0.45f);
    Transport tr;
    tr.playing = true, tr.bpm = 124.0;
    std::vector<float> L, R;
    const int block = 256;
    const int n = (int)(16.0 * 4 * 60.0 / tr.bpm * sr / 4 * 4);   /* 16 bars */
    std::vector<float> l(block), r(block);
    for (int i = 0; i < n; i += block) {
        if (i > n - (int)(2.0 * sr))
            tr.playing = false;   /* the tails */
        e->process(l.data(), r.data(), block, tr);
        tr.ppq += tr.bpm / 60.0 * block / sr;
        L.insert(L.end(), l.begin(), l.end()), R.insert(R.end(), r.begin(), r.end());
    }
    FILE *f = std::fopen(out, "wb");
    if (!f)
        return 1;
    const uint32_t bytes = (uint32_t)L.size() * 4;
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f), u32(36 + bytes), std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16), u16(1), u16(2), u32(sr), u32(sr * 4), u16(4), u16(16), std::fwrite("data", 1, 4, f), u32(bytes);
    float pk = 0.0f;
    for (size_t i = 0; i < L.size(); ++i)
        for (float s : {L[i], R[i]}) {
            pk = std::max(pk, std::fabs(s));
            u16((uint16_t)(int16_t)std::lround(std::fmax(-1.0f, std::fmin(1.0f, s)) * 32767.0f));
        }
    std::fclose(f);
    std::printf("%s: %.1f s, peak %.1f dB\n", out, (double)L.size() / sr, 20.0 * std::log10(pk + 1e-9));
    return std::isfinite(pk) && pk > 0.01f ? 0 : 1;
}
