/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
/* DIGGATONI's engine tests, without JUCE: the parameters, every machine on a note, the voices, the sequencer (trigs,
 * conditions, locks, retrigs), the pattern's text form, the ear guard and the rest when nothing plays. */
#include "../dsp/Engine.h"
#include <cmath>
#include <cstdio>
#include <memory>
#include <algorithm>
#include <set>
#include <string>
#include <vector>

using namespace td;

static int fails = 0, checks = 0;
static void check(bool ok, const char *what, double got = 0.0)
{
    ++checks;
    if (!ok) {
        std::printf("FAIL  %s   (%.4f)\n", what, got);
        ++fails;
    }
}

struct Run {
    std::unique_ptr<Engine> e = std::make_unique<Engine>();
    Transport tr;
    float sr = 48000.0f;
    explicit Run(float rate = 48000.0f) : sr(rate) { e->prepare(sr); }
    /* sec of audio, in blocks; returns the peak (and the total energy) */
    float run(float sec, double *energy = nullptr, int block = 256)
    {
        std::vector<float> L((size_t)block), R((size_t)block);
        float pk = 0.0f;
        const int n = (int)(sec * sr);
        for (int i = 0; i < n; i += block) {
            const int c = std::min(block, n - i);
            e->process(L.data(), R.data(), c, tr);
            if (tr.playing)
                tr.ppq += tr.bpm / 60.0 * c / sr;
            for (int j = 0; j < c; ++j) {
                if (!std::isfinite(L[(size_t)j]) || !std::isfinite(R[(size_t)j]))
                    pk = 1e9f;
                pk = std::max(pk, std::max(std::fabs(L[(size_t)j]), std::fabs(R[(size_t)j])));
                if (energy)
                    *energy += (double)L[(size_t)j] * L[(size_t)j];
            }
        }
        return pk;
    }
};

int main()
{
    /* FM DRUM's transients: every one sounds, stays finite and ends inside 170 ms */
    {
        bool ok = true;
        float worst = 0.0f;
        for (int ty = 0; ty < TR_NUM; ++ty) {
            TransientPlayer p;
            p.prepare(44100.0f);
            p.start(ty);
            float pk = 0.0f;
            int n = 0;
            while (p.active() && n < 44100) {
                const float x = p.tick();
                ok = ok && std::isfinite(x);
                pk = std::max(pk, std::fabs(x));
                ++n;
            }
            ok = ok && pk > 0.01f && pk < 1.5f && n < (int)(0.17f * 44100.0f);
            worst = std::max(worst, pk);
        }
        check(ok, "FM DRUM transients: all of them sound, finite, short", worst);
    }
    /* FM TONE's init on a tone track is a bare sine at the note, as recorded from a Digitone II (LEV A/B at 0) */
    {
        Run r;
        r.e->noteOn(4, 48, 0.8f);
        r.run(0.3f);
        std::vector<float> L(24000), R(24000);
        r.e->process(L.data(), R.data(), 24000, r.tr);
        auto mag = [&](double f) {
            double re = 0, im = 0;
            for (size_t i = 0; i < L.size(); ++i)
                { const double w = 0.5 - 0.5 * std::cos(2 * M_PI * i / L.size()); re += w * L[i] * std::cos(2 * M_PI * f * i / 48000.0), im += w * L[i] * std::sin(2 * M_PI * f * i / 48000.0); }
            return std::sqrt(re * re + im * im) + 1e-12;
        };
        const double f0 = 440.0 * std::pow(2.0, (48 - 69) / 12.0);
        const double h1 = mag(f0), worst = std::max({mag(2 * f0), mag(3 * f0), mag(f0 * 0.25), mag(f0 * 6.0)});
        check(20 * std::log10(worst / h1) < -60.0, "FM TONE init: a bare sine (no partials above -60 dB)", (float)(20 * std::log10(worst / h1)));
    }
    /* the parameters: ids unique, defaults in range, every track's every page */
    {
        std::set<std::string> ids;
        bool ok = true;
        for (const auto &d : params()) {
            ok = ok && ids.insert(d.id).second && d.def >= 0.0f && d.def <= 1.0f;
            ok = ok && !paramText((int)ids.size() - 1, d.def, 0).empty();
        }
        check(ok, "parameters: ids unique, defaults 0..1, every one has a text");
        check(numParams() == NTR * NTP + NGLOBAL, "parameters: all of them", numParams());
        /* a fresh plugin starts with the DN2's init amp and filter on every track (not only after INIT PATCH) */
        /* FM TONE: the init sound is a bare sine; LEV A brings partials; the B list; velocity's 40 dB */
    {
        auto partial = [](const std::vector<float> &x, float hz) {
            double a = 0, b = 0;
            for (size_t i = 0; i < x.size(); ++i) {
                const double w = 0.5 - 0.5 * std::cos(6.283185307 * (double)i / (double)x.size());
                a += w * x[i] * std::cos(6.283185307 * hz * (double)i / 48000.0), b += w * x[i] * std::sin(6.283185307 * hz * (double)i / 48000.0);
            }
            return 20.0 * std::log10(std::sqrt(a * a + b * b) + 1e-9);
        };
        auto play = [](float levA, float vel) {
            float k[NKNOB] = {};
            std::copy(SYN_DEF[M_FMTONE], SYN_DEF[M_FMTONE] + 32, k);
            k[11] = levA;
            float *v = k + 32;
            v[VP_F_FRQ] = 1.0f, v[VP_F_ENV] = 0.5f, v[VP_F_WID] = 1.0f, v[VP_A_HLD] = v[VP_A_SUS] = v[VP_A_MODE] = 1.0f, v[VP_PAN] = 0.5f, v[VP_VOL] = 0.79f;
            Voice o;
            o.prepare(48000.0f);
            o.start(M_FMTONE, FM_MULTI, k, 69.0f, vel, 1u);
            std::vector<float> l(24000), r(24000);
            o.render(l.data(), r.data(), 24000);
            return std::vector<float>(l.begin() + 4800, l.end());
        };
        const auto a = play(0.0f, 1.0f), b = play(0.6f, 1.0f), c = play(0.0f, 27.0f / 127.0f);
        const double f = partial(a, 440.0f);
        double top = -200.0;
        for (int h = 2; h < 12; ++h)
            top = std::max(top, partial(a, 440.0f * (float)h) - f);
        check(top < -55.0, "FM TONE init: a bare sine", (float)top);
        check(partial(b, 880.0f) - partial(b, 440.0f) > -15.0, "FM TONE: LEV A brings the partials", (float)(partial(b, 880.0f) - partial(b, 440.0f)));
        check(std::fabs(f - partial(c, 440.0f) - 31.4) < 0.5, "velocity: 0.314 dB a step", (float)(f - partial(c, 440.0f)));
        check(NRATIO_B == 360 && listIndex(SYN_DEF[M_FMTONE][3], NRATIO_B) == 3 * NRATIO_C + 3, "ratio B: 360 pairs, init 1 : 1", NRATIO_B);
    }
    {
            bool amp = true;
            for (int t = 0; t < NTR; ++t) {
                auto d = [&](int vp) { return params()[t * NTP + TP_V0 + vp].def; };
                amp = amp && d(VP_A_MODE) == 1.0f && std::fabs(d(VP_A_ATK) - 8.0f / 127.0f) < 1e-6f && d(VP_A_HLD) == 1.0f
                      && std::fabs(d(VP_A_DEC) - 32.0f / 127.0f) < 1e-6f && d(VP_A_SUS) == 1.0f
                      && std::fabs(d(VP_A_REL) - 24.0f / 127.0f) < 1e-6f && d(VP_F_FRQ) == 1.0f
                      && params()[t * NTP + TP_POLY].def == 1.0f;
            }
            check(amp, "defaults: every track starts with the init amp (ADSR, ATK 8, DEC 32, SUS full, REL 24) and the filter open, POLY");
        }
        /* the ratio lists exactly as the DN2 firmware holds them */
        check(NRATIO_C == 19 && RATIO_C[3] == 1.0f && RATIO_C[18] == 16.0f, "ratio C: 19 steps, 0.25..16", NRATIO_C);
        check(NRATIO_AB == 36 && RATIO_AB[8] == 2.25f && RATIO_AB[20] == 5.5f && RATIO_AB[30] == 11.0f && RATIO_AB[35] == 16.0f,
              "ratio A/B: 36 steps (quarters to 5, halves to 10, whole to 16)", NRATIO_AB);
    }
    /* every machine on every filter machine: a note sounds, stays finite, and ends after its release */
    for (int m = 0; m < NMACH; ++m)
        for (int f = 0; f < NFMACH; ++f) {
            Run r;
            r.e->setMachine(0, m);
            r.e->setParam(pidx(0, TP_FMACH), choiceValue(f, NFMACH));
            r.e->setParam(pidx(0, TP_V0 + VP_A_MODE), 1.0f);
            r.e->setParam(pidx(0, TP_V0 + VP_F_FRQ), 0.7f);
            if (f >= FM_COMBM)
                r.e->setParam(pidx(0, TP_V0 + VP_F_RES), 0.8f);
            r.e->noteOn(0, 48, 0.9f);
            const float pk = r.run(0.5f);
            r.e->noteOff(0, 48);
            r.run(6.0f);
            bool alive = false;
            for (int v = 0; v < NVOICE; ++v)
                alive = alive || r.e->voiceTrack(v) >= 0;
            char t[96];
            std::snprintf(t, sizeof t, "machine %s through %s: sounds, finite, ends", MACH_NAME[m], FMACH_NAME[f]);
            check(pk > 0.003f && pk < 1.0f && !alive, t, pk);
        }
    /* POLY takes a voice per note, MONO keeps one */
    {
        Run r;
        r.e->setParam(pidx(4, TP_POLY), 1.0f);
        for (int nt : {48, 52, 55, 59})
            r.e->noteOn(4, nt, 0.8f);
        r.run(0.05f);
        int n = 0;
        for (int v = 0; v < NVOICE; ++v)
            n += r.e->voiceTrack(v) == 4;
        check(n == 4, "POLY: four notes, four voices", n);
        r.e->setParam(pidx(0, TP_POLY), 0.0f);
        r.e->noteOn(0, 36, 0.8f);
        r.e->noteOn(0, 40, 0.8f);
        r.run(0.05f);
        n = 0;
        for (int v = 0; v < NVOICE; ++v)
            n += r.e->voiceTrack(v) == 0;
        check(n == 1, "MONO: two notes, one voice", n);
        /* a POLY track plays sixteen at most; all tracks together 64 */
        for (int i = 0; i < 20; ++i)
            r.e->noteOn(6, 40 + i, 0.5f);
        r.run(0.02f);
        n = 0;
        for (int v = 0; v < NVOICE; ++v)
            n += r.e->voiceTrack(v) == 6;
        check(n == NVOICE_TRACK, "POLY: 20 notes, 16 voices on the track", n);
        for (int t = 0; t < NTR; ++t) {
            r.e->setParam(pidx(t, TP_POLY), 1.0f);
            for (int i = 0; i < 8; ++i)
                r.e->noteOn(t, 50 + i, 0.4f);
        }
        r.run(0.02f);
        n = 0;
        for (int v = 0; v < NVOICE; ++v)
            n += r.e->voiceTrack(v) >= 0;
        check(n == NVOICE_STOCK, "128 notes on all tracks: 64 voices play", n);
        /* more notes than voices: the oldest goes, nothing breaks */
        for (int i = 0; i < 40; ++i)
            r.e->noteOn(5, 40 + i, 0.5f);
        check(r.run(0.2f) < 1.0f, "40 notes on 16 voices: no harm");
        /* OS RIFT: 32 a track, 256 in all */
        r.e->setParam(gidx(G_OS), 1.0f);
        r.run(3.0f);
        for (int i = 0; i < 40; ++i)
            r.e->noteOn(6, 30 + i, 0.5f);
        r.run(0.02f);
        n = 0;
        for (int v = 0; v < NVOICE; ++v)
            n += r.e->voiceTrack(v) == 6;
        check(n == NVOICE_TRACK_RIFT, "OS RIFT, POLY: 40 notes, 32 voices on the track", n);
        for (int t = 0; t < NTR; ++t)
            for (int i = 0; i < 20; ++i)
                r.e->noteOn(t, 40 + i, 0.4f);
        r.run(0.02f);
        n = 0;
        for (int v = 0; v < NVOICE; ++v)
            n += r.e->voiceTrack(v) >= 0;
        check(n == NVOICE, "OS RIFT: 320 notes on all tracks, 256 voices play", n);
        check(r.run(0.2f) < 1.0f, "OS RIFT: 256 voices, no harm");
        r.e->setParam(gidx(G_OS), 0.0f);
    }
    /* a long release really is long (a note still sounds a second after the note off) */
    {
        Run r;
        r.e->setMachine(4, M_FMTONE);
        r.e->setParam(pidx(4, TP_V0 + VP_A_MODE), 1.0f);
        r.e->setParam(pidx(4, TP_V0 + VP_A_REL), 1.0f);
        r.e->noteOn(4, 60, 1.0f);
        r.run(0.3f);
        r.e->noteOff(4, 60);
        r.run(1.0f);
        double en = 0.0;
        r.run(0.2f, &en);
        check(en > 1e-4, "release at max: still sounding 1 s after the note off", en);
    }
    /* the sequencer: four trigs a bar, each plays once per loop; 1ST only on the first loop; a trigless lock */
    {
        Run r;
        r.tr.playing = true, r.tr.bpm = 120.0;
        Pattern &p = r.e->pat[0];
        for (int i : {0, 4, 8, 12})
            p.t[0].s[i].type = TRIG_NOTE;
        p.t[1].s[2].type = TRIG_NOTE;
        p.t[1].s[2].cond = C_1ST;
        uint32_t flashes0 = 0, flashes1 = 0;
        const int block = 64;
        std::vector<float> L(block), R(block);
        int n0 = 0, n1 = 0;
        for (int i = 0; i < (int)(4.0f * 48000.0f) / block; ++i) {   /* two bars */
            r.e->process(L.data(), R.data(), block, r.tr);
            r.tr.ppq += 2.0 * block / 48000.0;
            const uint32_t f = r.e->flash.exchange(0);
            n0 += (f & 1u) ? 1 : 0;
            n1 += (f & 2u) ? 1 : 0;
            (void)flashes0, (void)flashes1;
        }
        check(n0 == 8, "sequencer: 4 trigs a bar, two bars: 8 notes", n0);
        check(n1 == 1, "sequencer: 1ST plays on the first loop only", n1);
    }
    /* patterns: a change waits for the pattern's end; a chain plays in turn; the song plays its rows and repeats
       (16 steps at 120 BPM: 2 s a pattern) */
    {
        Run r;
        r.tr.playing = true, r.tr.bpm = 120.0;
        for (int p = 0; p < 3; ++p)
            r.e->pat[p].t[p].s[0].type = TRIG_NOTE;
        r.run(0.5f);
        r.e->queuePattern(1);
        r.run(1.0f);
        check(r.e->patIndex.load() == 0, "pattern change: waits for the end", r.e->patIndex.load());
        r.run(0.6f);
        check(r.e->patIndex.load() == 1, "pattern change: at the end", r.e->patIndex.load());
        r.e->chain[0] = 1, r.e->chain[1] = 2, r.e->chainLen.store(2);
        r.run(2.0f);
        check(r.e->patIndex.load() == 2, "chain: the next pattern", r.e->patIndex.load());
        r.run(2.0f);
        check(r.e->patIndex.load() == 1, "chain: around again", r.e->patIndex.load());
        r.e->chainLen.store(0);
        /* the song: A02 twice, then A01, from its top when the transport starts */
        r.tr.playing = false;
        r.run(0.1f);
        r.e->song[0] = {1, 2}, r.e->song[1] = {0, 1}, r.e->songLen.store(2), r.e->songMode.store(true);
        r.tr.playing = true, r.tr.ppq = 0.0;
        int seen[4];
        for (int i = 0; i < 4; ++i) {
            r.run(1.0f);
            seen[i] = r.e->patIndex.load();
            r.run(1.0f);
        }
        check(seen[0] == 1 && seen[1] == 1 && seen[2] == 0 && seen[3] == 1, "song: rows and repeats, then from the top",
              seen[0] * 1000 + seen[1] * 100 + seen[2] * 10 + seen[3]);
        r.e->songMode.store(false);
    }
    /* LIVE RECORDING: a note played in lands on its step with its note, velocity and length; a knob turned, a lock */
    {
        Run r;
        r.tr.playing = true, r.tr.bpm = 120.0;
        r.e->recArm.store(true);
        r.run(0.51f);   /* step 4 (0.125 s a step), a hair late */
        r.e->noteOn(5, 64, 100.0f / 127.0f);
        r.run(0.25f);   /* two steps */
        r.e->noteOff(5, 64);
        r.e->recLock(5, TP_SYN0 + 3, 0.75f);
        const Step &s = r.e->pat[0].t[5].s[4];
        check(s.type == TRIG_NOTE && s.note == 64 && s.vel == 100 && s.micro > 0 && s.micro < 6, "live rec: the note on its step", s.micro);
        const double steps = 0.125 * std::pow(2.0, s.len / 127.0 * 10.0);
        check(std::fabs(steps - 2.0) < 0.3, "live rec: its length", steps);
        check(r.e->pat[0].t[5].s[6].type == TRIG_LOCK && std::fabs(r.e->pat[0].t[5].s[6].lockOr(TP_SYN0 + 3, 0) - 0.75f) < 1e-4f,
              "live rec: a knob turned, a trigless lock");
        r.e->recArm.store(false);
        r.e->noteOn(5, 70, 0.5f);
        check(r.e->pat[0].t[5].s[8].type == TRIG_NONE, "live rec off: nothing written");
    }
    /* the arpeggiator: a chord held plays its notes one by one, up, at the speed set (1/16 at 120 BPM: 8 a second) */
    {
        Run r;
        r.e->setParam(pidx(2, TP_ARP_MODE), choiceValue(AM_UP, NAMODE));
        r.e->setParam(pidx(2, TP_ARP_SPD), choiceValue(2, NARPSPD));
        for (int nt : {67, 60, 64})
            r.e->noteOn(2, nt, 0.8f);
        std::vector<int> heard;
        std::vector<float> L(64), R(64);
        for (int i = 0; i < (int)(0.99f * 48000.0f) / 64; ++i) {
            r.e->process(L.data(), R.data(), 64, r.tr);
            for (int v = 0; v < NVOICE; ++v)
                if (r.e->voiceTrack(v) == 2 && r.e->voiceAt(v).gated()) {
                    const int nt = (int)std::lround(r.e->voiceAt(v).note);
                    if (heard.empty() || heard.back() != nt) heard.push_back(nt);
                }
        }
        check(heard.size() >= 7 && heard[0] == 60 && heard[1] == 64 && heard[2] == 67 && heard[3] == 60, "arp: up, 8 notes a second",
              (double)heard.size());
        for (int nt : {67, 60, 64})
            r.e->noteOff(2, nt);
        r.run(0.3f);
        int on = 0;
        for (int v = 0; v < NVOICE; ++v)
            on += r.e->voiceTrack(v) == 2 && r.e->voiceAt(v).gated();
        check(on == 0, "arp: keys up, it stops", on);
    }
    /* the pattern's text form: everything comes back */
    {
        Pattern a, b;
        a.t[3].length = 32, a.t[3].speed = 5;
        Step &s = a.t[3].s[7];
        s.type = TRIG_NOTE, s.note = 67, s.vel = 90, s.micro = -5, s.retrig = 1, s.rtrRate = 9, s.cond = C_AB, s.condA = 2, s.condB = 4, s.slide = 1;
        s.setLock(TP_SYN0 + 2, 0.25f);
        s.setLock(TP_V0 + VP_F_FRQ, 0.5f);
        a.t[9].s[0].type = TRIG_LOCK;
        a.t[9].s[0].setLock(TP_S_REV, 1.0f);
        check(patternFromText(patternText(a), b), "pattern text: reads back");
        const Step &t = b.t[3].s[7];
        check(b.t[3].length == 32 && b.t[3].speed == 5 && t.type == TRIG_NOTE && t.note == 67 && t.vel == 90 && t.micro == -5 && t.retrig && t.rtrRate == 9 &&
                  t.cond == C_AB && t.condA == 2 && t.condB == 4 && t.slide && std::fabs(t.lockOr(TP_SYN0 + 2, -1) - 0.25f) < 1e-4f &&
                  std::fabs(t.lockOr(TP_V0 + VP_F_FRQ, -1) - 0.5f) < 1e-4f && b.t[9].s[0].type == TRIG_LOCK && b.t[9].s[0].hasLock(TP_S_REV),
              "pattern text: every field comes back");
    }
    /* a loud FM TONE chord stays clean: six notes at full velocity, nothing but the six sines (the guard must not crackle) */
    {
        auto dirt = [](float vel) {
            Run r;
            const int nt[6] = {48, 55, 60, 64, 67, 71};
            for (int n : nt)
                r.e->noteOn(4, n, vel);
            r.run(0.5f);
            std::vector<float> l(48000), rr(48000);
            for (int i = 0; i < 48000; i += 256)
                r.e->process(l.data() + i, rr.data() + i, std::min(256, 48000 - i), r.tr);
            double all = 0.0, own = 0.0;
            for (int i = 0; i < 48000; ++i) {
                l[(size_t)i] *= 0.5f - 0.5f * std::cos(6.2831853f * (float)i / 48000.0f);
                all += (double)l[(size_t)i] * l[(size_t)i];
            }
            for (int n : nt) {
                const int c = (int)(440.0 * std::pow(2.0, (n - 69) / 12.0) + 0.5);
                for (int f = c - 6; f <= c + 6; ++f) {
                    double a = 0.0, b = 0.0;
                    for (int i = 0; i < 48000; ++i)
                        a += l[(size_t)i] * std::cos(6.283185307179586 * f * i / 48000.0), b += l[(size_t)i] * std::sin(6.283185307179586 * f * i / 48000.0);
                    own += 2.0 * (a * a + b * b) / 48000.0;
                }
            }
            return (float)(10.0 * std::log10(std::max(1.0e-9, (all - own) / all)));
        };
        const float a = dirt(100.0f / 127.0f), b = dirt(1.0f);
        check(a < -55.0f, "FM TONE chord at velocity 100: clean", a);
        check(b < -32.0f, "FM TONE chord at full velocity: no crackle", b);
    }
    /* playback: every step plays once, however roughly the host tells its position (ticks, floats, jitter) */
    {
        uint32_t seed = 7u;
        auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return (double)(seed >> 8) / 16777216.0; };
        int bad = 0;
        for (int host = 0; host < 4; ++host)
            for (int blk : {64, 441, 512}) {
                Run r;
                TrackSeq &ts = r.e->pat[0].t[4];
                for (int s = 0; s < 16; ++s)
                    ts.s[s].type = TRIG_NOTE, ts.s[s].len = 0, ts.s[s].note = (uint8_t)60;
                r.e->setParam(pidx(4, TP_POLY), 0.0f);
                r.tr.playing = true, r.tr.bpm = 125.0;
                std::vector<float> l((size_t)blk), q((size_t)blk);
                int hits = 0;
                for (long pos = 0; (double)pos / 48000.0 * 125.0 / 60.0 < 31.9; pos += blk) {
                    const double p = (double)pos / 48000.0 * 125.0 / 60.0;
                    r.tr.ppq = host == 0 ? p : host == 1 ? (double)(float)p : host == 2 ? std::round(p * 960.0) / 960.0 : std::max(0.0, p + (rnd() - 0.5) * 0.002);
                    r.e->flash.store(0);
                    r.e->process(l.data(), q.data(), blk, r.tr);
                    hits += (r.e->flash.load() >> 4) & 1;
                }
                bad += std::abs(hits - 128);
            }
        check(bad == 0, "playback: every step once with any host clock", (float)bad);
    }
    /* a one-bar loop in the DAW, going round in the middle of a block: sixteen steps a lap, step 1 never twice */
    {
        int bad = 0;
        for (int blk : {64, 441, 1024})
            for (double bpm : {120.0, 125.0, 133.7}) {
                Run r;
                TrackSeq &ts = r.e->pat[0].t[4];
                for (int s = 0; s < 16; ++s)
                    ts.s[s].type = TRIG_NOTE, ts.s[s].len = 0, ts.s[s].note = (uint8_t)60;
                r.tr.playing = true, r.tr.bpm = bpm;
                std::vector<float> l((size_t)blk), q((size_t)blk);
                int hits = 0;
                double pos = 0.0, all = 0.0;
                while (all < 63.6) {
                    r.tr.ppq = pos;
                    r.e->flash.store(0);
                    r.e->process(l.data(), q.data(), blk, r.tr);
                    hits += (r.e->flash.load() >> 4) & 1;
                    pos += bpm / 60.0 * blk / 48000.0, all += bpm / 60.0 * blk / 48000.0;
                    if (pos >= 4.0 - 1.0e-9)
                        pos = std::max(0.0, pos - 4.0);
                }
                bad += std::abs(hits - (int)std::ceil(all / 0.25 - 1.0e-9));
            }
        check(bad == 0, "a DAW loop: every step once a lap", (float)bad);
    }
    /* a MONO track's next note takes the voice over without a click */
    {
        Run r;
        r.e->setParam(pidx(4, TP_POLY), 0.0f);
        std::vector<float> all;
        for (int k = 0; k < 6; ++k) {
            r.e->noteOn(4, 57 + k, 0.8f);
            std::vector<float> l(4999), q(4999);
            r.e->process(l.data(), q.data(), 4999, r.tr);
            all.insert(all.end(), l.begin(), l.end());
        }
        float m = 0.0f;
        for (size_t i = 2; i < all.size(); ++i)
            m = std::max(m, std::fabs(all[i] - 2.0f * all[i - 1] + all[i - 2]));
        check(m < 0.01f, "MONO: no click at the next note", m);
    }
    /* the ear guard: the loudest, harshest patch on all tracks at once never goes above -3 dBFS */
    {
        Run r;
        for (int t = 0; t < NTR; ++t) {
            for (int k = 0; k < 32; ++k)
                r.e->setParam(pidx(t, TP_SYN0 + k), 1.0f);
            r.e->setParam(pidx(t, TP_V0 + VP_X_OVR), 1.0f);
            r.e->setParam(pidx(t, TP_V0 + VP_VOL), 1.0f);
            r.e->setParam(pidx(t, TP_V0 + VP_F_RES), 1.0f);
            r.e->setParam(pidx(t, TP_FMACH), choiceValue(t % NFMACH, NFMACH));
            r.e->setParam(pidx(t, TP_S_DEL), 1.0f);
            r.e->setParam(pidx(t, TP_S_REV), 1.0f);
            r.e->noteOn(t, 30 + t * 4, 1.0f);
        }
        r.e->setParam(gidx(G_DLY_FDB), 1.0f);
        r.e->setParam(gidx(G_OVERDRIVE), 1.0f);
        r.e->setParam(gidx(G_VOLUME), 1.0f);
        const float pk = r.run(3.0f);
        check(pk <= 0.7080f * 1.02f, "ear guard: everything at once stays at -3 dBFS", pk);
    }
    /* nothing plays: after the tails, the output is silent and the engine rests */
    {
        Run r;
        r.e->noteOn(4, 60, 1.0f);
        r.run(0.2f);
        r.e->noteOff(4, 60);
        r.run(20.0f);
        double en = 0.0;
        const float pk = r.run(1.0f, &en);
        check(r.e->idle() && pk < 1e-6f, "at rest: silent and idle", pk);
    }
    /* other sample rates: the same note sounds alike */
    for (float rate : {44100.0f, 96000.0f}) {
        Run r(rate);
        r.e->noteOn(4, 60, 1.0f);
        const float pk = r.run(0.5f);
        check(pk > 0.01f && pk < 1.0f, "44.1 / 96 kHz: a note sounds", pk);
    }
    std::printf(fails ? "\n%d of %d FAILED\n" : "\nall %d checks passed\n", fails ? fails : checks, checks);
    return fails ? 1 : 0;
}
