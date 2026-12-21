/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
/* DIGGATONI's engine, without JUCE.
 *
 * The sound: 64 voices shared by sixteen tracks (a MONO track keeps one, a POLY track up to sixteen; past that the
 * oldest note goes). Each voice plays its track's machine through its filter, amp and FX page (dsp/Voice.h); the dry sound and
 * the sends go to the delay, the reverb and the chorus; the mix through the compressor and the master overdrive, then
 * the ear guard (no NaN, no DC, a peak limit at -3 dBFS).
 *
 * The sequencer (from HERZRASEN): every track up to 64 steps with its own length and speed; trigs and trigless locks;
 * per trig its note, velocity, length, micro timing, retrigs, accent, a trig condition (probability, FILL, PRE, NEI,
 * 1ST, A:B and their opposites) and up to NLOCK parameter locks, slides between trigs. */
#pragma once
#include "Params.h"
#include "Voice.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace td
{
constexpr int NSTEP = 64, NLOCK = 16, NPAT = 16;

enum Cond : uint8_t { C_NONE, C_PCT, C_FILL, C_NFILL, C_PRE, C_NPRE, C_NEI, C_NNEI, C_1ST, C_N1ST, C_AB, C_FILLPCT, C_GE, C_LT, NCOND };
extern const char *const COND_NAME[NCOND];
std::string condText(uint8_t cond, uint8_t a, uint8_t b);
extern const uint8_t PCT_VALUES[21];
extern const float SPEED_VALUES[7];       /* a track's speed: 1/8, 1/4, 1/2, 3/4, 1, 3/2, 2 */
extern const uint8_t RTR_RATES[17];

struct Lock {
    uint8_t p = 255;     /* a TrackParam < NLOCKABLE, 255: free */
    float v = 0.0f;
};
enum TrigType : uint8_t { TRIG_NONE, TRIG_NOTE, TRIG_LOCK };
struct Step {
    uint8_t type = TRIG_NONE;
    uint8_t accent = 0;
    uint8_t vel = 255;          /* 0..127, 255: the track's default */
    uint8_t note = 255;         /* the MIDI note, 255: the track's default */
    uint8_t len = 255;          /* the LEN index (0..127), 255: the track's default */
    int8_t micro = 0;           /* -23..23: 1/24ths of a step */
    uint8_t retrig = 0, rtrRate = 3, rtrLen = 4;
    int8_t rtrVel = 0;
    uint8_t cond = C_NONE, condA = 0, condB = 0;
    uint8_t mute = 0, slide = 0, swing = 1;
    Lock lock[NLOCK];
    bool hasLock(int p) const;
    float lockOr(int p, float def) const;
    bool setLock(int p, float v);
    void clearLock(int p);
    void clear() { *this = Step(); }
};
struct TrackSeq {
    Step s[NSTEP];
    uint8_t length = 16, speed = 4;
};
struct Pattern {
    TrackSeq t[NTR];
    bool empty() const;
    void clear() { *this = Pattern(); }
};
void euclid(TrackSeq &ts, int pulses, int steps, int rotate);
/* the pattern as text (only what is set) and back: the plugin's state, the tests */
std::string patternText(const Pattern &p);
bool patternFromText(const std::string &s, Pattern &p);

struct Transport {
    bool playing = false;
    double ppq = 0.0;
    double bpm = 120.0;
};

class Engine
{
public:
    Engine();
    void prepare(float sampleRate);
    void setParam(int p, float v) { param[(size_t)p] = v; }
    float getParam(int p) const { return param[(size_t)p]; }
    /* a track's machine: its SYN knobs back to the machine's INIT */
    void setMachine(int track, int machine);
    int machineOf(int track) const { return choiceIndex(tp(track, TP_MACH), NMACH); }
    void process(float *L, float *R, int n, const Transport &t);
    /* a note from MIDI or the keys, now (vel 0..1) */
    void noteOn(int track, int note, float vel);
    void noteOff(int track, int note);
    void allNotesOff();
    void panic();

    Pattern pat[NPAT];
    std::atomic<int> patIndex{0};
    std::atomic<bool> fill{false};
    std::atomic<uint32_t> muteMask{0};
    std::atomic<int> stepNow[NTR];
    std::atomic<uint32_t> flash{0};          /* a bit per track: a note since the panel last looked */
    std::atomic<float> level[NTR];
    std::atomic<float> mainLevel{0.0f};
    void restart() { wasPlaying = false; }
    const Voice &voiceAt(int i) const { return voice[i].v; }
    int voiceTrack(int i) const { return voice[i].v.active() ? voice[i].track : -1; }
    bool idle() const { return idleSamples > (long)(sr * 12.0f); }

private:
    float sr = 48000.0f;
    std::vector<float> param;
    struct Slot {
        Voice v;
        int track = -1, key = -1;
        uint32_t order = 0;
        float gateLeft = -1.0f;          /* seconds of the note left (a sequencer note), -1: until the note off */
        float lock[NLOCKABLE];
        float slA[NLOCKABLE], slB[NLOCKABLE];
        bool slOn[NLOCKABLE] = {};
        float slT = 0.0f, slDur = 0.0f;
        float glideFrom = 0.0f, glideTo = 0.0f, glideT = 0.0f, glideDur = 0.0f;
        float lfoPh[3] = {}, lfoFade[3] = {}, lfoHeld[3] = {};
        bool lfoDone[3] = {};
    } voice[NVOICE];
    uint32_t order = 0;
    float tp(int track, int p) const { return param[(size_t)pidx(track, p)]; }
    float gp(int g) const { return param[(size_t)gidx(g)]; }
    float lockNow[NTR][NLOCKABLE];
    float freeLfoPh[NTR][3] = {};
    uint32_t lfoSeed = 0x1234567u;
    float lfoRnd[NTR][3] = {};
    /* the sequencer */
    uint32_t rnd = 0x9e3779b9u;
    float rand01() { rnd = rnd * 1664525u + 1013904223u; return (float)(rnd >> 8) * (1.0f / 16777216.0f); }
    long lastK[NTR], rtK[NTR], startK[NTR];
    bool rtOk[NTR] = {}, lastCond[NTR] = {};
    bool wasPlaying = false;
    double lastBpm = 120.0;
    struct Ev { int pos; int track; int step; long k; float curve; bool retrig; };
    std::vector<Ev> evs;
    void schedule(int n, const Transport &tr);
    bool condTrue(int track, const Step &s, long k);
    void fire(int track, int step, long k, float curve, bool retrig);
    void startSlide(int track, int stepI);
    int start(int track, int note, float vel, float lenSec, const Step *s);
    void knobsFor(Slot &sl, float *k, float sec);
    /* the effects */
    std::vector<float> dlyL, dlyR, chL, chR, preB;
    int dlyW = 0, chW = 0, preW = 0;
    float dlyHL = 0, dlyHR = 0, dlyLL = 0, dlyLR = 0, dlyTime = -1.0f, chPh = 0.0f;
    struct Comb {
        std::vector<float> b;
        int w = 0;
        float lp = 0.0f;
    } rv[8];
    std::vector<float> ap[4];
    int apW[4] = {};
    float rvHp[2] = {}, rvSh[2] = {};
    float cmpEnv = 0.0f, dcL = 0, dcR = 0, dcXL = 0, dcXR = 0, limGain = 1.0f;
    std::vector<float> bD[2], bR[2], bC[2], bV[2];
    void fxBlock(float *L, float *R, int n, double bpm);
    long idleSamples = 0;
};
} // namespace td
