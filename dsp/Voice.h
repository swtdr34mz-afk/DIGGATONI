/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
/* DIGGATONI's voice, without JUCE: one note of one track.
 *
 * The source is one of four MACHINES, each with four SYN pages of eight knobs:
 *   FM TONE   four operators (C, A, B1, B2) at twice the rate: dsp/FmTone.h
 *   FM DRUM   a body (C, pitch swept by STIM / SDEP) modulated by A and B with their own decays, a wavefolder, and a
 *             noise / transient part for the stick and the snare wires
 *   WAVETONE  two oscillators morphing through a table of shapes, phase distortion, ring mod or hard sync, a noise part
 *   SWARMER   a main oscillator and a swarm of six detuned ones that drift around it (ANIM), noise on the swarm
 * Then the track's FILTER (multimode, 4-pole lowpass, legacy LP/HP, comb- and comb+, an EQ band, with its ADSR and
 * delay, key tracking), the base-width filter, the amp envelope (AHD or ADSR), bit and sample-rate reduction and the
 * overdrive (before or after the filter), pan and volume. Knob values are 0..1. */
#pragma once
#include <cmath>
#include <cstdint>
#include "rift/Fascia.h"
#include "rift/Silt.h"
#include "rift/Ligature.h"
#include "rift/Organ.h"
#include "rift/Contour.h"
#include "rift/Spall.h"
#include "rift/Strata.h"
#include "rift/Junction.h"
#include "Transient.h"
#include "FmTone.h"
#include <memory>

namespace td
{
enum Machine { M_FMTONE, M_FMDRUM, M_WAVETONE, M_SWARMER, M_FASCIA, M_SILT, M_LIGATURE, M_ORGAN, M_CONTOUR, M_SPALL, M_STRATA, M_JUNCTION, NMACH };
constexpr int NMACH_STOCK = 4;   /* the stock OS's machines; RIFT adds the rest (FASCIA ...) */
inline bool riftMachine(int m) { return m >= NMACH_STOCK; }
extern const char *const MACH_NAME[NMACH];
extern const char *const SYN_KNOB[NMACH][32];   /* the four SYN pages' knobs ("" none) */
extern const float SYN_DEF[NMACH][32];

enum FilterMachine { FM_MULTI, FM_LP4, FM_LEGACY, FM_COMBM, FM_COMBP, FM_EQ, NFMACH };
extern const char *const FMACH_NAME[NFMACH];

/* a voice's knobs past the SYN pages */
enum VoiceParam {
    VP_F_ATK, VP_F_DEC, VP_F_SUS, VP_F_REL, VP_F_FRQ, VP_F_RES, VP_F_TYP, VP_F_ENV,   /* FLTR page 1 (RES/TYP per machine) */
    VP_F_DEL, VP_F_KEY, VP_F_BASE, VP_F_WID, VP_F_BWRT, VP_F_RST,                    /* FLTR page 2 */
    VP_A_ATK, VP_A_HLD, VP_A_DEC, VP_A_SUS, VP_A_REL, VP_A_RST, VP_A_MODE, VP_PAN, VP_VOL,   /* AMP */
    VP_X_BR, VP_X_OVR, VP_X_SRR, VP_X_SRRT, VP_X_ODRT,                               /* FX page: the track's own part */
    NVP
};
constexpr int NKNOB = 32 + NVP;   /* the SYN pages, then the rest */

/* the lists the ratio knobs step through */
extern const float RATIO_C[];
extern const int NRATIO_C;
extern const float RATIO_AB[];
extern const int NRATIO_AB;
inline int listIndex(float x, int n)
{
    int i = (int)(x * (float)(n - 1) + 0.5f);
    return i < 0 ? 0 : (i >= n ? n - 1 : i);
}

struct Svf {
    float s1 = 0, s2 = 0;
    void reset() { s1 = s2 = 0; }
    inline void tick(float x, float g, float k, float &lp, float &bp, float &hp)
    {
        const float a1 = 1.0f / (1.0f + g * (g + k));
        hp = (x - (g + k) * s1 - s2) * a1;
        const float v1 = g * hp;
        bp = v1 + s1;
        s1 = bp + v1;
        const float v2 = g * bp;
        lp = v2 + s2;
        s2 = lp + v2;
    }
};

class Voice
{
public:
    void prepare(float sampleRate);
    /* a new note: the machine, the filter machine, the knobs (NKNOB values 0..1), note, velocity 0..1 */
    void start(int machine, int filterMachine, const float *knobs, float note, float vel, uint32_t seed);
    void release() { gate = false; fas.noteOff(); siltOff = true; lig.off(); }
    /* the knobs while it plays (locks, LFOs): read every sample block */
    void setKnobs(const float *knobs);
    /* adds n samples to L, R */
    void render(float *L, float *R, int n);
    bool active() const { return on; }
    bool gated() const { return gate; }
    float note = 60.0f;
    float age = 0.0f;        /* seconds since the note on */
    float bpm = 120.0f;      /* the tempo (FM TONE's envelope delays) */

private:
    /* a function of a knob costs once, not at every sample: the same argument gives the last result */
    struct Memo {
        float a = std::nanf(""), r = 0.0f;
        template <class F> float operator()(float x, F f) { return x == a ? r : (a = x, r = f(x)); }
    } mm[40];
    float fltG = 0.0f, fltStep = 0.0f, fltFc = 1000.0f, fltOct = -1.0e9f;   /* the filter's coefficient, ramped over 8 samples */
    int fltCnt = 0;
    float swInc[6] = {};
    int swCnt = 0;
    float outL = 0, outR = 0, tailL = 0, tailR = 0;   /* a voice taken over by a new note: its last value fades (no click) */
    float sr = 48000.0f, dt = 1.0f / 48000.0f;
    int mach = M_FMTONE, fmach = FM_MULTI;
    float k[NKNOB] = {};
    bool on = false, gate = false;
    float vel = 1.0f;
    uint32_t rng = 1;
    float noise() { rng = rng * 1664525u + 1013904223u; return (float)(int32_t)rng * (1.0f / 2147483648.0f); }
    /* the machines' state */
    double ph[8] = {};
    float fb[2] = {};             /* the feedback operator's last two outputs */
    float envA = 0, envB = 0;     /* the operator envelopes (FM TONE), the modulators' (FM DRUM) */
    int stA = 0, stB = 0;         /* 0 delay, 1 attack, 2 decay, 3 done */
    float tA = 0, tB = 0;
    float drift[8] = {}, driftTo[8] = {};
    float body = 0, nEnv = 0, trEnv = 0, holdLeft = 0;
    float shH = 0, shPh = 0;      /* sample & hold noise */
    Svf nf1, nf2;                 /* the noise part's base-width */
    float prevOut = 0;
    float animPh[6] = {};
    /* the filter */
    Svf f1, f2;
    float lad[4] = {};
    float comb[4096] = {};
    int combW = 0;
    float combLp = 0;
    float fenv = 0, aenv = 0;
    int fst = 0, ast = 0;         /* 0 delay/attack ... 4 done */
    float fDelLeft = 0, aHoldLeft = 0;
    Svf bwH, bwL;
    float srrPh = 0, srrHold = 0;
    float odPrev = 0;
    float gainL = 0, gainR = 0, fltRes = 0, fltTyp = 0;
    bool fresh = true;            /* (a new note: the ramps start where the knobs are) */
    float sourceTick();
    float fmTone();
    float fmDrum();
    float waveTone();
    float swarmer();
    float fascia();
    float rift();
    void riftBlock();
    std::unique_ptr<rift::silt::Voice> silt;   /* RIFT's SILT (48 KB of lines: made once, in prepare) */
    bool siltOff = false;
    rift::ligature::Voice lig;
    rift::organ::Voice org;
    rift::contour::Voice ctr;
    rift::spall::Voice spl;
    rift::strata::Voice str;
    rift::junction::Voice jnc;
    FmTone fmt;            /* FM TONE's operators */
    TransientPlayer trp;   /* FM DRUM's transient */
    float riftVel = 1.0f;
    bool riftTrig = false;
    bool orgTrig = false;
    int orgVel = 127;
    /* RIFT's FASCIA (48 kHz, blocks of 32), read at the host's rate */
    rift::fascia::Voice fas;
    float fasBuf[rift::fascia::BLOCK + 1] = {};
    double fasPos = 0.0, fasStep = 1.0;
    float filterTick(float x);
};
} // namespace td
