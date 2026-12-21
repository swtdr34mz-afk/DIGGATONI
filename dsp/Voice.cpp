/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
#include "Voice.h"
#include "Dn2Prim.h"
#include <vector>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace td
{
namespace
{
constexpr float PI = 3.14159265358979f, TWO_PI = 6.28318530717959f;
inline float clamp01(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
inline float noteHz(float n) { return 440.0f * std::exp2((n - 69.0f) / 12.0f); }
inline float envT(float x) { return x < 0.003f ? 0.0f : 0.001f * std::pow(8000.0f, x); }   /* 0 .. 8 s */
/* the coefficient a one-pole needs to get there in about tau seconds (expf: exact for short times too) */
inline float co(float tau, float sr) { return tau <= 0.0f ? 0.0f : std::exp(-1.0f / (tau * sr)); }
inline float bip(float x) { return x * 2.0f - 1.0f; }
inline float softclip(float x) { return x / (1.0f + std::fabs(x)); }
/* an operator's shape: HARM < 0 squares it up (odd harmonics), 0 a sine, > 0 bends it towards a saw (all of them) */
inline float shape(float a, float h)
{
    if (h > 0.0f)
        return std::sin(a + h * 1.3f * std::sin(a));
    const float s = std::sin(a);
    if (h < 0.0f) {
        const float g = -h * 4.0f;
        return s * (1.0f + g) / (1.0f + g * std::fabs(s));
    }
    return s;
}
inline float polyBlep(float t, float dt)
{
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}
inline float frac(double x) { return (float)(x - std::floor(x)); }
/* the basic shapes, band-limited where they jump: 0 sine, 1 triangle, 2 saw, 3 square, 4 narrow pulse */
float basic(int w, float p, float dp)
{
    switch (w) {
    case 0: return std::sin(TWO_PI * p);
    case 1: return 1.0f - 4.0f * std::fabs(p - 0.5f);
    case 2: return 2.0f * p - 1.0f - polyBlep(p, dp);
    case 3: {
        float y = p < 0.5f ? 1.0f : -1.0f;
        y += polyBlep(p, dp);
        y -= polyBlep(frac(p + 0.5f), dp);
        return y;
    }
    default: {
        float y = p < 0.15f ? 1.0f : -0.18f;
        y += polyBlep(p, dp) * 0.59f;
        y -= polyBlep(frac(p + 0.85f), dp) * 0.59f;
        return y;
    }
    }
}
float morph(float pos, float p, float dp)
{
    const float x = clamp01(pos) * 4.0f;
    const int i = std::min(3, (int)x);
    const float f = x - (float)i;
    return basic(i, p, dp) * (1.0f - f) + basic(i + 1, p, dp) * f;
}
} // namespace

const char *const MACH_NAME[NMACH] = {"FM TONE", "FM DRUM", "WAVETONE", "SWARMER", "FASCIA", "SILT", "LIGATURE", "ORGAN", "CONTOUR", "SPALL", "STRATA", "JUNCTION"};
const char *const FMACH_NAME[NFMACH] = {"MULTI-MODE", "LOWPASS 4", "LEGACY LP/HP", "COMB-", "COMB+", "EQUALIZER"};

const char *const SYN_KNOB[NMACH][32] = {
    {"ALGO", "C", "A", "B", "HARM", "DTUN", "FDBK", "MIX",
     "ATK A", "DEC A", "END A", "LEV A", "ATK B", "DEC B", "END B", "LEV B",
     "ADEL", "ATRG", "ARST", "PHRT", "BDEL", "BTRG", "BRST", "",
     "OFSC", "OFSA", "OFB1", "OFB2", "KTA", "KTB1", "KTB2", ""},
    {"TUNE", "STIM", "SDEP", "ALGO", "OP.C", "OPAB", "FDBK", "FOLD",
     "DECA", "ENDA", "RATA", "MODA", "DECB", "ENDB", "RATB", "MODB",
     "HOLD", "DEC", "PH.C", "LEV", "NRST", "NRM", "", "",
     "NHLD", "NDEC", "TRAN", "TLEV", "BASE", "WDTH", "GRAN", "NLEV"},
    {"TUN1", "WAV1", "PD1", "LEV1", "TUN2", "WAV2", "PD2", "LEV2",
     "OFS1", "TBL1", "MOD", "RSET", "OFS2", "TBL2", "DRIF", "",
     "NATK", "NHLD", "NDEC", "NLEV", "BASE", "WDTH", "TYPE", "CHAR",
     "", "", "", "", "", "", "", ""},
    {"TUNE", "SWRM", "DET", "MIX", "M.OCT", "MAIN", "ANIM", "N.MOD",
     "", "", "", "", "", "", "", "",
     "", "", "", "", "", "", "", "",
     "", "", "", "", "", "", "", ""},
    {"TYPA", "TYPB", "HARD", "DUST", "TZFM", "BEND", "MIX", "DEC",
     "BODA", "BODB", "TUNE", "GEOM", "MATL", "POS", "COUP", "DAMP",
     "MORPH", "FORM", "SHIFT", "RING", "SIDE", "FOLD", "LPG", "CHAR",
     "ATK", "CLIK", "CTYP", "XMOD", "FDBK", "BUZZ", "WATR", "VARY"},
    {"PART", "TENS", "MASS", "COHE", "VISC", "GRAIN", "DENS", "BODY",
     "PRESS", "SPEED", "POS", "ROSIN", "SCRAP", "SNAP", "AIR", "INST",
     "SPRD", "VOICE", "DRIFT", "VIBR", "GLISS", "FORM", "ROUGH", "MORPH",
     "MAT", "GEST", "MODE", "DIST", "LOOP", "SHAPE", "TUNE", "QUAL"},
    {"PATCH", "TUNE", "FINE", "LFO1", "LFO2", "VSNS", "DRIV", "LEVL",
     "S1A", "S1B", "S2A", "S2B", "S3A", "S3B", "S4A", "S4B",
     "S5A", "S5B", "S6A", "S6B", "S7A", "S7B", "S8A", "S8B",
     "S9A", "S9B", "S10A", "S10B", "S11A", "S11B", "S12A", "S12B"},
    {"STOP", "R16", "R8", "R4", "R223", "R2", "R135", "R1",
     "CHIFF", "SPCH", "SPRD", "AIR", "WIND", "TREM", "TRATE", "CELST",
     "PERC", "PDEC", "MTUN", "KCLK", "MCHR", "MIXT", "ROTR", "RSPD",
     "BRTH", "TURB", "BREK", "BDEP", "PRES", "BLOM", "EDGE", "PVEL"},
    {"TUNE", "RATIO", "SIZX", "SIZY", "CNTX", "CNTY", "ROT", "DRFT",
     "SURF", "MORPH", "WARP", "FOLD", "FM", "FDBK", "GRIT", "LEV",
     "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", ""},
    {"TYPE", "SIZE", "DENS", "GAP", "EDGE", "CLMP", "MEM", "LEV",
     "TUNE", "SPRD", "ALG", "FRQA", "FRQB", "RING", "COUP", "MIX",
     "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", ""},
    {"SCAN", "SIZE", "DENS", "MASS", "COHE", "TURB", "EROD", "LEV",
     "MRPH", "BLUR", "TUNE", "SHFT", "FORM", "WARP", "BED", "RING",
     "BRTH", "DETH", "SPRD", "FLOW", "SETL", "SEED", "DRV", "VELS",
     "", "", "", "", "", "", "", ""},
    {"TYPE", "TUNE", "PNCH", "DEC", "O1", "O2", "O3", "O4",
     "E1", "E2", "E3", "E4", "E5", "E6", "E7", "E8",
     "QNTY", "POL", "PULS", "SLEW", "MORPH", "LAYER", "MEM", "DIFF",
     "TOPO", "INJ", "JUNC", "PICK", "PITCH", "RAIL", "QUAL", "BEHV"}};

/* the INIT sound of each machine */
const float SYN_DEF[NMACH][32] = {
    /* FM TONE: the Digitone II's own init sound (ALGO 2, C 1.00, A 2.75, B 0.25 / 6.00, MIX in the middle, A and B:
       ATK 0, DEC half, END up) - LEV A and LEV B at 0: a bare sine at the note, as recorded from a DN2 */
    {1.0f / 7.0f, 3.0f / 18.0f, 10.0f / 35.0f, 21.0f / 1295.0f, 0.5f, 0.0f, 0.0f, 0.5f,
     0.0f, 0.5f, 1.0f, 0.0f, 0.0f, 0.5f, 1.0f, 0.0f,
     0.0f, 1.0f, 1.0f, 0.25f, 0.0f, 1.0f, 1.0f, 0.0f,
     0.5f, 0.5f, 0.5f, 0.5f, 0.3f, 0.3f, 0.3f, 0.0f},
    {48.0f / 127.0f, 0.25f, 0.35f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.3f, 0.0f, 3.0f / 24.0f, 0.3f, 0.3f, 0.0f, 7.0f / 24.0f, 0.0f,
     0.0f, 0.45f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0.25f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f},
    {0.5f, 0.5f, 0.5f, 1.0f, 0.5f, 0.0f, 0.5f, 0.0f,
     0.5f, 0.0f, 0.0f, 1.0f, 0.5f, 0.0f, 0.0f, 0.0f,
     0.0f, 1.0f, 0.5f, 0.0f, 0.0f, 1.0f, 0.0f, 0.5f,
     0, 0, 0, 0, 0, 0, 0, 0},
    {0.5f, 0.0f, 0.3f, 0.5f, 0.5f, 2.0f / 3.0f, 0.3f, 0.0f,   /* MAIN a saw, as the DN2 init screen draws it */
     0, 0, 0, 0, 0, 0, 0, 0,
     0, 0, 0, 0, 0, 0, 0, 0,
     0, 0, 0, 0, 0, 0, 0, 0},
    /* FASCIA: RIFT's init (its machines.DEFAULTS since RIFT v0.4: the vibraphone - STRIKE into a VIBE bar over a TUBE) */
    {0.0f / 127.0f, 1.0f / 127.0f, 42.0f / 127.0f, 20.0f / 127.0f, 0.0f / 127.0f, 10.0f / 127.0f, 0.0f / 127.0f, 20.0f / 127.0f, 49.0f / 127.0f, 96.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 96.0f / 127.0f, 28.0f / 127.0f, 70.0f / 127.0f, 34.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 64.0f / 127.0f, 0.0f / 127.0f, 40.0f / 127.0f, 0.0f / 127.0f, 20.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 40.0f / 127.0f},
    /* SILT: RIFT's init (page 4: each option's middle knob) */
    {42.0f / 127.0f, 66.0f / 127.0f, 53.0f / 127.0f, 70.0f / 127.0f, 43.0f / 127.0f, 55.0f / 127.0f, 28.0f / 127.0f, 74.0f / 127.0f, 60.0f / 127.0f, 64.0f / 127.0f, 30.0f / 127.0f, 64.0f / 127.0f, 10.0f / 127.0f, 40.0f / 127.0f, 10.0f / 127.0f, 20.0f / 127.0f, 0.0f / 127.0f, 64.0f / 127.0f, 20.0f / 127.0f, 30.0f / 127.0f, 64.0f / 127.0f, 40.0f / 127.0f, 10.0f / 127.0f, 0.0f / 127.0f, 15.0f / 127.0f, 6.0f / 127.0f, 15.0f / 127.0f, 15.0f / 127.0f, 12.0f / 127.0f, 47.0f / 127.0f, 15.0f / 127.0f, 64.0f / 127.0f},
    /* LIGATURE: RIFT's init (the INIT patch as made) */
    {0.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 40.0f / 127.0f, 60.0f / 127.0f, 64.0f / 127.0f, 0.0f / 127.0f, 100.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f},
    /* ORGAN: RIFT's init */
    {38.0f / 127.0f, 0.0f / 127.0f, 110.0f / 127.0f, 70.0f / 127.0f, 0.0f / 127.0f, 40.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 40.0f / 127.0f, 50.0f / 127.0f, 40.0f / 127.0f, 25.0f / 127.0f, 30.0f / 127.0f, 0.0f / 127.0f, 60.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 40.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 30.0f / 127.0f, 0.0f / 127.0f, 70.0f / 127.0f, 0.0f / 127.0f, 64.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f},
    /* CONTOUR, SPALL, STRATA: RIFT's inits */
    {64.0f / 127.0f, 40.0f / 127.0f, 90.0f / 127.0f, 90.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 100.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f},
    {0.0f / 127.0f, 40.0f / 127.0f, 56.0f / 127.0f, 40.0f / 127.0f, 90.0f / 127.0f, 30.0f / 127.0f, 0.0f / 127.0f, 100.0f / 127.0f, 64.0f / 127.0f, 30.0f / 127.0f, 90.0f / 127.0f, 60.0f / 127.0f, 96.0f / 127.0f, 60.0f / 127.0f, 20.0f / 127.0f, 80.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f},
    {0.0f / 127.0f, 64.0f / 127.0f, 80.0f / 127.0f, 70.0f / 127.0f, 0.0f / 127.0f, 10.0f / 127.0f, 0.0f / 127.0f, 100.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 8.0f / 127.0f, 127.0f / 127.0f, 10.0f / 127.0f, 0.0f / 127.0f, 64.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 64.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f},
    /* JUNCTION: RIFT's init (KICK, QUAL ECO) */
    {5.0f / 127.0f, 64.0f / 127.0f, 30.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 0.0f / 127.0f, 64.0f / 127.0f, 64.0f / 127.0f, 0.0f / 127.0f, 64.0f / 127.0f, 0.0f / 127.0f, 127.0f / 127.0f, 100.0f / 127.0f, 64.0f / 127.0f, 0.0f / 127.0f, 64.0f / 127.0f, 0.0f / 127.0f, 64.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 0.0f / 127.0f, 95.0f / 127.0f, 0.0f / 127.0f}};

const float RATIO_C[] = {0.25f, 0.5f, 0.75f, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
const int NRATIO_C = (int)(sizeof(RATIO_C) / sizeof(RATIO_C[0]));
/* both lists as the Digitone II OS 1.11/1.12 DSP image holds them (C: 19 steps, A/B: 36 steps) */
const float RATIO_AB[] = {0.25f, 0.5f, 0.75f, 1, 1.25f, 1.5f, 1.75f, 2, 2.25f, 2.5f, 2.75f, 3, 3.25f, 3.5f, 3.75f, 4, 4.25f, 4.5f,
                          4.75f, 5, 5.5f, 6, 6.5f, 7, 7.5f, 8, 8.5f, 9, 9.5f, 10, 11, 12, 13, 14, 15, 16};
const int NRATIO_AB = (int)(sizeof(RATIO_AB) / sizeof(RATIO_AB[0]));

namespace { struct PrimBank; const PrimBank &primBank(); }
void Voice::prepare(float sampleRate)
{
    (void)primBank();   /* built once, here, not on the first note */
    sr = sampleRate;
    dt = 1.0f / sr;
    on = false;
    if (!silt) silt = std::make_unique<rift::silt::Voice>();
}

void Voice::setKnobs(const float *knobs) { std::memcpy(k, knobs, sizeof(k)); }

void Voice::start(int machine, int filterMachine, const float *knobs, float nt, float v, uint32_t seed)
{
    mach = std::clamp(machine, 0, NMACH - 1);
    fmach = std::clamp(filterMachine, 0, NFMACH - 1);
    setKnobs(knobs);
    note = nt, vel = v, age = 0.0f;
    rng = seed ? seed : 1u;
    on = gate = true;
    /* the phases: free running (random) unless reset */
    for (double &p : ph)
        p = (double)(noise() * 0.5f + 0.5f);
    fb[0] = fb[1] = 0.0f;
    if (mach == M_FMTONE) {
        const int r = listIndex(k[19], 5);   /* PHRT: OFF, ALL, C, A+B, A+B2 */
        if (r == 1)
            ph[0] = ph[1] = ph[2] = ph[3] = 0.0;
        else if (r == 2)
            ph[0] = 0.0;
        else if (r == 3)
            ph[1] = ph[2] = ph[3] = 0.0;
        else if (r == 4)
            ph[1] = ph[3] = 0.0;
    } else if (mach == M_FMDRUM) {
        ph[0] = (double)(k[18] * 0.25f);
        ph[1] = ph[2] = 0.0;
        if (k[20] > 0.5f)
            rng = 0x2545f491u;   /* NOISE RESET: the same noise every hit */
    } else if (mach == M_WAVETONE) {
        const int r = listIndex(k[11], 3);   /* OFF, ON, RANDOM */
        if (r == 1)
            ph[0] = ph[1] = 0.0;
    }
    if (mach == M_SILT && silt) {
        int q[32];
        float P[32];
        for (int i = 0; i < 32; ++i) q[i] = (int)std::lround(std::clamp(k[i], 0.0f, 1.0f) * 127.0f);
        rift::silt::Voice::effOf(q, P);
        silt->reset((0x2545F491u + seed) | 1u, 120.0f);
        silt->note(P, nt, std::min((float)(int)std::lround(v * 127.0f), 127.0f) * (1.0f / 127.0f));
        siltOff = false;
    }
    if (mach == M_LIGATURE) {
        lig.init(0x6C696700u + 0x01000193u * ((seed & 15u) + 1u));
        lig.note(nt, std::min((float)(int)std::lround(v * 127.0f), 127.0f) * (1.0f / 127.0f));
    }
    if (mach == M_ORGAN) {
        org.clear();
        orgTrig = true;
        orgVel = (int)std::lround(std::clamp(v, 0.0f, 1.0f) * 127.0f);
    }
    if (mach >= M_CONTOUR) {
        riftTrig = true;
        orgVel = (int)std::lround(std::clamp(v, 0.0f, 1.0f) * 127.0f);
        if (mach == M_SPALL) spl = rift::spall::Voice((int)(seed & 15u));
        if (mach == M_STRATA) str = rift::strata::Voice((int)(seed & 15u));
        if (mach == M_JUNCTION) jnc = rift::junction::Voice((int)(seed & 15u));
        riftVel = std::clamp(v, 0.0f, 1.0f);
    }
    if (riftMachine(mach)) {
        fas.rest();
        if (mach == M_FASCIA) fas.noteOn(nt, v);
        for (float &x : fasBuf) x = 0.0f;
        fasStep = 48000.0 / (double)sr;
        fasPos = (double)rift::fascia::BLOCK;   /* the first tick renders the first block */
    }
    envA = envB = 0.0f;
    stA = stB = 0;
    tA = tB = 0.0f;
    for (int i = 0; i < 8; ++i)
        drift[i] = driftTo[i] = 0.0f;
    for (int i = 0; i < 6; ++i)
        animPh[i] = noise() * 0.5f + 0.5f;
    body = 0.0f, nEnv = 0.0f, trEnv = 1.0f, holdLeft = 0.0f;
    shH = 0.0f, shPh = 0.0f;
    nf1.reset(), nf2.reset();
    f1.reset(), f2.reset();
    for (float &l : lad)
        l = 0.0f;
    std::memset(comb, 0, sizeof(comb));
    combW = 0, combLp = 0.0f;
    fenv = aenv = 0.0f;
    fst = ast = 0;
    fDelLeft = 2.0f * k[32 + VP_F_DEL] * k[32 + VP_F_DEL];
    aHoldLeft = 0.0f;
    bwH.reset(), bwL.reset();
    srrPh = 0.0f, srrHold = 0.0f, odPrev = 0.0f;
    const float pan = bip(k[32 + VP_PAN]);
    panL = std::cos((pan + 1.0f) * 0.25f * PI) * 1.41421356f;
    panR = std::sin((pan + 1.0f) * 0.25f * PI) * 1.41421356f;
}

/* ------------------------------------------------------------------------------------------- FM TONE --- */
/* the modulation levels (LEV A / LEV B to the index, in radians): fitted to a Digitone II measured with C0PYC4T. The
   DN2's index rises steeply with LEV (a hint at 25 %, C's fundamental gone near 75 %), and the B pair's far faster than A */
static float TUNE[8] = {14.9f, 3.0f, 34.6f, 3.0f, 2.32f, 1.0f, 0.3f, 0.02f};
#ifdef DG_TUNE
static const bool tuneRead = [] {
    if (const char *e = std::getenv("DG_TUNE"))
        std::sscanf(e, "%f %f %f %f %f %f %f %f", &TUNE[0], &TUNE[1], &TUNE[2], &TUNE[3], &TUNE[4], &TUNE[5], &TUNE[6], &TUNE[7]);
    return true;
}();
#endif
float Voice::fmTone()
{
    /* the operator envelopes: DELAY, ATTACK to full, DECAY to END, then END */
    auto opEnv = [&](float &e, int &st, float &t, float atk, float dec, float end, float del, bool trig) {
        if (!trig) {
            e = 1.0f;
            return;
        }
        t += dt;
        if (st == 0) {
            if (t >= 2.0f * del * del)
                st = 1, t = 0.0f;
            else
                return;
        }
        if (st == 1) {
            const float a = envT(atk) * 0.5f;
            if (a <= 0.0f || t >= a) {
                e = 1.0f, st = 2, t = 0.0f;
            } else
                e = t / a;
            return;
        }
        if (st == 2) {
            const float d = envT(dec) * 0.6f;
            if (d <= 0.0f) {
                e = end;
                return;
            }
            e = end + (e - end) * co(d * 0.35f, sr);
        }
    };
    opEnv(envA, stA, tA, k[8], k[9], k[10], k[16], k[17] > 0.5f);
    opEnv(envB, stB, tB, k[12], k[13], k[14], k[20], k[21] > 0.5f);
    const float f = noteHz(note) * std::exp2((drift[0]) / 1200.0f);
    const float rc = RATIO_C[listIndex(k[1], NRATIO_C)], ra = RATIO_AB[listIndex(k[2], NRATIO_AB)], rb2 = RATIO_AB[listIndex(k[3], NRATIO_AB * NRATIO_AB) % NRATIO_AB],
                rb = RATIO_AB[listIndex(k[3], NRATIO_AB * NRATIO_AB) / NRATIO_AB];
    const float det = k[5] * k[5] * 0.03f;
    const float fr[4] = {f * std::max(0.01f, rc + bip(k[24]) * 0.999f), f * std::max(0.01f, ra + bip(k[25]) * 0.999f) * (1.0f + det),
                         f * std::max(0.01f, rb + bip(k[26]) * 0.999f) * (1.0f - det), f * std::max(0.01f, rb2 + bip(k[27]) * 0.999f) * (1.0f + det * 0.5f)};
    for (int i = 0; i < 4; ++i) {
        ph[i] += (double)(fr[i] * dt);
        ph[i] -= std::floor(ph[i]);
    }
    const float h = bip(k[4]);
    const float semis = (note - 60.0f) / 12.0f;
    const float la = TUNE[0] * std::pow(k[11], TUNE[1]), lb = TUNE[2] * std::pow(k[15], TUNE[3]);
    const float ia = envA * la * std::exp2(-semis * k[28]);
    const float ib1 = envB * lb * std::exp2(-semis * k[29]);
    const float ib2 = envB * lb * std::exp2(-semis * k[30]);
    const float fbAmt = k[6] * k[6] * 2.2f * (fb[0] + fb[1]) * 0.5f;
    const int algo = listIndex(k[0], 8);
    auto op = [&](int i, float pm) { return shape(TWO_PI * (float)ph[i] + pm, h); };
    float x = 0.0f, y = 0.0f, fbOut = 0.0f;
    /* the outputs: a modulator heard as an output carries its own envelope */
    const float ga = std::min(1.0f, 2.0f * envA * k[11]), gb = std::min(1.0f, 2.0f * envB * k[15]);
    /* the eight algorithms exactly as the manual draws them (B.3): who modulates whom, where the feedback sits, and
       which outputs go to X and Y - direct (no envelope) or through their operator envelope */
    switch (algo) {
    case 0: {   /* 1: A(fb) > C < B1 < B2; X = C, Y = B1 */
        const float a = op(1, fbAmt), b2 = op(3, 0.0f);
        const float b1 = op(2, b2 * ib2);
        x = op(0, a * ia + b1 * ib1), y = b1, fbOut = a;
        break;
    }
    case 1: {   /* 2: A > C; B2(fb) > B1; X = C, Y = B1 */
        const float a = op(1, 0.0f), b2 = op(3, fbAmt);
        const float b1 = op(2, b2 * ib2);
        x = op(0, a * ia), y = b1, fbOut = b2;
        break;
    }
    case 2: {   /* 3: A(fb) > C, B2, B1; X = C + B2, Y = B1 */
        const float a = op(1, fbAmt);
        x = op(0, a * ia) + op(3, a * ia), y = op(2, a * ia), fbOut = a;
        x *= 0.5f;
        break;
    }
    case 3: {   /* 4: B2(fb) > B1 > A > C; X = C, Y = B1 */
        const float b2 = op(3, fbAmt);
        const float b1 = op(2, b2 * ib2);
        const float a = op(1, b1 * ib1);
        x = op(0, a * ia), y = b1, fbOut = b2;
        break;
    }
    case 4: {   /* 5: B1(fb) and B2 > A > C; X = C, Y = A */
        const float b1 = op(2, fbAmt), b2 = op(3, 0.0f);
        const float a = op(1, b1 * ib1 + b2 * ib2);
        x = op(0, a * ia), y = a, fbOut = b1;
        break;
    }
    case 5: {   /* 6: A(fb) > C and B1, B2 > C and B1; X = C, Y = B1 */
        const float a = op(1, fbAmt), b2 = op(3, 0.0f);
        const float m = a * ia + b2 * ib2;
        x = op(0, m), y = op(2, m), fbOut = a;
        break;
    }
    case 6: {   /* 7: A(fb) > C, B2 > B1; X = C + A (enveloped), Y = B1 + B2 (enveloped) */
        const float a = op(1, fbAmt), b2 = op(3, 0.0f);
        x = (op(0, a * ia) + a * ga) * 0.5f, y = (op(2, b2 * ib2) + b2 * gb) * 0.5f, fbOut = a;
        break;
    }
    default: {  /* 8: A > C; B2 and B1(fb) heard; X = C + B2 (enveloped), Y = B1 (enveloped) */
        const float a = op(1, 0.0f), b1 = op(2, fbAmt), b2 = op(3, 0.0f);
        x = (op(0, a * ia) + b2 * gb) * 0.5f, y = b1 * gb, fbOut = b1;
        break;
    }
    }
    /* a direct (dotted) Y output still follows its group's LEV: at LEV 0 the DN2's init is a bare sine from C */
    if (algo < 6)
        y *= std::min(1.0f, 2.0f * (algo == 4 ? k[11] : k[15]));
    y *= TUNE[4];
    fb[1] = fb[0];
    fb[0] = fbOut;
    const float m = k[7] * 0.5f * PI;
    return x * std::cos(m) + y * std::sin(m);
}

/* ------------------------------------------------------------------------------------------- FM DRUM --- */
float Voice::fmDrum()
{
    const float t = age;
    /* TUNE in semitones around the note, as measured: 64 the note itself, 32 two and a half octaves down, 127 five up */
    const float f0 = noteHz(note + std::clamp(k[0] * 127.0f - 64.0f, -60.0f, 60.0f));
    const float stim = 0.002f + 0.3f * k[1] * k[1];
    const float f = f0 * (1.0f + k[2] * k[2] * 10.0f * std::exp(-t / stim));
    const float ra = RATIO_AB[listIndex(k[10], NRATIO_AB)], rb = RATIO_AB[listIndex(k[14], NRATIO_AB)];
    ph[0] += (double)(f * dt);
    ph[1] += (double)(f * ra * dt);
    ph[2] += (double)(f * rb * dt);
    for (int i = 0; i < 3; ++i)
        ph[i] -= std::floor(ph[i]);
    /* the modulators' decays (to their END) */
    const float dA = (0.005f + 2.0f * k[8] * k[8]) * TUNE[7], dB = (0.005f + 2.0f * k[12] * k[12]) * TUNE[7];
    const float eA = k[9] + (1.0f - k[9]) * std::exp(-t / dA), eB = k[13] + (1.0f - k[13]) * std::exp(-t / dB);
    const float ia = eA * k[11] * k[11] * 9.0f * TUNE[6], ib = eB * k[15] * k[15] * 9.0f * TUNE[6];
    const float hc = k[4], hab = k[5];
    const float fbAmt = k[6] * k[6] * 2.0f * (fb[0] + fb[1]) * 0.5f;
    float a = shape(TWO_PI * (float)ph[1] + fbAmt, hab), b = shape(TWO_PI * (float)ph[2], hab);
    float c;
    switch (listIndex(k[3], 4)) {
    case 0: c = shape(TWO_PI * (float)ph[0] + a * ia + b * ib, hc); break;
    case 1: a = shape(TWO_PI * (float)ph[1] + b * ib + fbAmt, hab); c = shape(TWO_PI * (float)ph[0] + a * ia, hc); break;
    case 2: c = shape(TWO_PI * (float)ph[0] + a * ia, hc) * 0.7f + b * eB * k[15] * 0.6f; break;
    default: c = shape(TWO_PI * (float)ph[0] + a * ia, hc) * (1.0f - 0.5f * k[15]) + shape(TWO_PI * (float)ph[0] + b * ib, hc) * 0.5f * k[15]; break;
    }
    fb[1] = fb[0];
    fb[0] = a;
    if (k[7] > 0.0f)
        c = std::sin(c * (1.0f + k[7] * 5.0f) * 1.5707963f);
    /* the body's level: HOLD, then DECAY */
    const float hold = k[16] * k[16] * 1.0f;
    const float dec = 0.01f + 4.0f * k[17] * k[17] * k[17];
    const float env = t < hold ? 1.0f : std::exp(-(t - hold) / (dec * 0.25f));
    body = c * env * k[19];
    /* the noise: HOLD, DECAY, through its base-width, as grains, ring-modulated by the body */
    float n = noise();
    if (k[30] > 0.0f) {
        shPh += dt * (24000.0f * (1.0f - k[30]) + 300.0f);
        if (shPh >= 1.0f)
            shPh -= 1.0f, shH = n;
        n = shH;
    }
    n = n * (1.0f - k[21]) + n * c * 2.0f * k[21];
    {
        const float lo = 20.0f * std::pow(1000.0f, k[28]);
        const float hi = std::min(sr * 0.45f, lo * std::exp2(k[29] * 10.0f));
        float l1, b1, h1, l2, b2, h2;
        nf1.tick(n, std::tan(PI * std::min(lo, sr * 0.45f) / sr), 1.4f, l1, b1, h1);
        nf2.tick(h1, std::tan(PI * hi / sr), 1.4f, l2, b2, h2);
        n = l2;
    }
    const float nh = k[24] * k[24] * 0.5f, nd = 0.005f + 2.0f * k[25] * k[25] * k[25];
    nEnv = t < nh ? 1.0f : std::exp(-(t - nh) / (nd * 0.3f));
    float out = body + n * nEnv * k[31] * k[31] * 1.4f;
    /* the transient: a click, a burst, a tick or a thump */
    if (k[27] > 0.0f && t < 0.02f) {
        float tr = 0.0f;
        switch (listIndex(k[26], 4)) {
        case 0: tr = t < 0.0006f ? 1.0f : 0.0f; break;
        case 1: tr = noise() * std::exp(-t / 0.003f); break;
        case 2: tr = std::sin(TWO_PI * 3200.0f * t) * std::exp(-t / 0.002f); break;
        default: tr = std::sin(TWO_PI * 120.0f * t) * std::exp(-t / 0.008f); break;
        }
        out += tr * k[27] * k[27];
    }
    return out;
}

/* ------------------------------------------------------------------------------------------ WAVETONE --- */

/* WAVETONE's PRIM table, rebuilt from the measured harmonics (Dn2Prim.h): one cycle per WAVE value, in seven
   band-limited copies (64 harmonics down to 1); harmonics past the 32 measured follow the last ones' slope */
namespace {
struct PrimBank {
    static constexpr int N = 512, NH = 64, LV = 7;
    std::vector<float> d;
    float *frame(int l, int w) { return &d[((size_t)l * 128 + (size_t)w) * (N + 1)]; }
    const float *frame(int l, int w) const { return &d[((size_t)l * 128 + (size_t)w) * (N + 1)]; }
    PrimBank()
    {
        d.assign((size_t)LV * 128 * (N + 1), 0.0f);
        std::vector<double> amp((size_t)NH + 1, 0.0), sn((size_t)N * 2);
        for (int w = 0; w < 128; ++w) {
            const float *db = DN2_PRIM_DB[w];
            for (int h = 1; h <= 32; ++h)
                amp[(size_t)h] = db[h - 1] <= -89.0f ? 0.0 : std::pow(10.0, db[h - 1] / 20.0);
            double sx = 0, sy = 0, sxx = 0, sxy = 0;
            int c = 0;
            for (int h = 17; h <= 32; ++h)
                if (db[h - 1] > -80.0f) {
                    const double x = std::log2((double)h), y = db[h - 1];
                    sx += x, sy += y, sxx += x * x, sxy += x * y, ++c;
                }
            for (int h = 33; h <= NH; ++h) {
                double y = -90.0;
                if (c >= 4) {
                    const double sl = std::min((c * sxy - sx * sy) / (c * sxx - sx * sx), -3.0), ic = (sy - sl * sx) / c;
                    y = ic + sl * std::log2((double)h);
                }
                amp[(size_t)h] = y < -80.0 ? 0.0 : std::pow(10.0, y / 20.0);
            }
            double g = 1.0;
            for (int l = 0; l < LV; ++l) {
                float *f = frame(l, w);
                const int hm = NH >> l;
                double r2 = 0.0;
                for (int i = 0; i < N; ++i) {
                    double x = 0.0;
                    const double ph = 2.0 * 3.14159265358979 * i / N;
                    for (int h = 1; h <= hm; ++h)
                        if (amp[(size_t)h] > 0.0)
                            x += amp[(size_t)h] * std::sin(h * ph);
                    f[i] = (float)x;
                    r2 += x * x;
                }
                if (l == 0)   /* the level: a sine's (0.707 rms) at WAVE 0, then as measured */
                    g = 0.70710678 * std::pow(10.0, DN2_PRIM_LEVEL[w] / 20.0) / std::max(1e-9, std::sqrt(r2 / N)) ;
                for (int i = 0; i < N; ++i)
                    f[i] = (float)(f[i] * g);
                f[N] = f[0];
            }
        }
    }
    float read(float wav, float p, float dp) const
    {
        const float hAllowed = 0.45f / std::max(1e-7f, dp);
        int l = 0;
        while (l < LV - 1 && (float)(NH >> l) > hAllowed)
            ++l;
        const float wf = std::clamp(wav, 0.0f, 1.0f) * 127.0f;
        const int w0 = std::min((int)wf, 126);
        const float fw = wf - (float)w0;
        const float x = (p - std::floor(p)) * (float)N;
        const int i = std::min((int)x, N - 1);
        const float fi = x - (float)i;
        const float *a = frame(l, w0), *b = frame(l, w0 + 1);
        const float va = a[i] + (a[i + 1] - a[i]) * fi, vb = b[i] + (b[i + 1] - b[i]) * fi;
        return va + (vb - va) * fw;
    }
};
const PrimBank &primBank()
{
    static const PrimBank bank;
    return bank;
}
}

float Voice::waveTone()
{
    for (int i = 0; i < 2; ++i) {
        driftTo[i] += (noise() * 0.5f - driftTo[i] * 0.0005f) * 0.02f;
        drift[i] += (driftTo[i] * 25.0f * k[14] - drift[i]) * 0.0005f;
    }
    /* TUNE: semitones, 64 the note, +-60 (as measured) */
    auto semis = [](float v) { return std::clamp(std::floor(v * 127.0f - 64.0f + 0.5f), -60.0f, 60.0f); };
    const float t1 = semis(k[0]) + bip(k[8]), t2 = semis(k[4]) + bip(k[12]);
    const int mod = listIndex(k[10], 4);   /* OFF, RING, RING FIXED, SYNC */
    const float fq1 = noteHz(note + t1 + drift[0] / 100.0f);
    const float fq2 = mod == 2 ? noteHz(60.0f + t2) : noteHz(note + t2 + drift[1] / 100.0f);
    /* two times over-sampled: the warped shapes have edges */
    float out = 0.0f;
    for (int os = 0; os < 2; ++os) {
        const float d1 = fq1 * dt * 0.5f, d2 = fq2 * dt * 0.5f;
        /* HARD SYNC: oscillator 2 restarts oscillator 1 at the start of each of its cycles (TUNE 2 is then the pitch) */
        ph[1] += (double)d2;
        const bool wrapped = ph[1] >= 1.0;
        ph[1] -= std::floor(ph[1]);
        ph[0] += (double)d1;
        if (mod == 3 && wrapped)
            ph[0] = ph[1] * (double)(fq1 / fq2);
        ph[0] -= std::floor(ph[0]);
        auto osc = [&](int i, float wav, float pd, int table, float dp) {
            /* PD: the phase bent - the first half of the cycle faster or slower */
            float p = (float)ph[i];
            const float m = 0.5f - bip(pd) * 0.45f;
            p = p < m ? p * 0.5f / m : 0.5f + (p - m) * 0.5f / (1.0f - m);
            switch (table) {
            case 0: return primBank().read(wav, p, dp);   /* PRIM: as measured */
            case 1: {   /* HARMONICS: a sine with more and more of its overtones */
                const float n = 1.0f + wav * 11.0f;
                float s = 0.0f, g = 0.0f;
                for (int hh = 1; hh <= (int)n + 1; ++hh) {
                    const float w = hh <= (int)n ? 1.0f : n - (float)(int)n;
                    if ((float)hh * dp * 2.0f > 0.45f)
                        break;
                    s += std::sin(TWO_PI * p * (float)hh) * w / (float)hh;
                    g += w / (float)hh;
                }
                return s / std::max(1.0f, g * 0.7f);
            }
            case 2: {   /* FORMANT: a resonance swept through the cycle */
                const float r = 1.0f + wav * 15.0f;
                return std::sin(TWO_PI * p * r) * (1.0f - p) * 1.6f;
            }
            default: {   /* DIGITAL: the shapes in fewer and fewer steps */
                const float st = 2.0f + (1.0f - wav) * 30.0f;
                return std::round(morph(wav, p, dp) * st) / st;
            }
            }
        };
        float o1 = osc(0, k[1], k[2], listIndex(k[9], 4), d1);
        const float o2 = osc(1, k[5], k[6], listIndex(k[13], 4), d2);
        if (mod == 1 || mod == 2)   /* RING: oscillator 2 modulates oscillator 1 (heard on LEV 1; LEV 2 is 2 dry) */
            o1 *= o2;
        out += 0.5f * (o1 * k[3] + o2 * k[7]);
    }
    /* the noise part: attack, hold, decay; grains, tuned or sample & hold */
    const float t = age;
    const float na = envT(k[16]) * 0.5f, nh = k[17] >= 0.99f ? 1e9f : envT(k[17]) * 0.5f, nd = envT(k[18]) * 0.5f;
    nEnv = t < na ? t / na : (t < na + nh ? 1.0f : std::exp(-(t - na - nh) / std::max(0.001f, nd * 0.3f)));
    if (k[19] > 0.0f) {
        float n = noise();
        const int type = listIndex(k[22], 3);
        if (type == 0) {   /* GRAIN: CHAR thins it out, from full noise (0) to a few grains (127) - as measured */
            if (noise() * 0.5f + 0.5f < k[23])
                n *= 0.02f;
        } else if (type == 1) {   /* TUNED: a band on the note */
            float l, b, h;
            nf1.tick(n, std::tan(PI * std::min(noteHz(note) * std::exp2(k[23] * 4.0f - 1.0f), sr * 0.45f) / sr), 0.05f, l, b, h);
            n = b * 0.5f;
        } else {   /* S&H */
            shPh += dt * (40.0f + 12000.0f * k[23] * k[23]);
            if (shPh >= 1.0f)
                shPh -= 1.0f, shH = n;
            n = shH;
        }
        const float lo = 20.0f * std::pow(1000.0f, k[20]);
        const float hi = std::min(sr * 0.45f, lo * std::exp2(k[21] * 10.0f));
        float l1, b1, h1;
        nf2.tick(n, std::tan(PI * std::min(lo, sr * 0.45f) / sr), 1.4f, l1, b1, h1);
        n = h1;
        if (hi < sr * 0.44f) {   /* (the width's top: a gentle one-pole) */
            prevOut += (n - prevOut) * (1.0f - std::exp(-TWO_PI * hi / sr));
            n = prevOut;
        }
        out += n * nEnv * 4.0f * std::pow(k[19], 3.2f) * TUNE[5];   /* (level and curve as measured) */
    }
    return out;
}

/* ------------------------------------------------------------------------------------------- SWARMER --- */
float Voice::swarmer()
{
    const float base = note + bip(k[0]) * 12.0f;
    const int oct = listIndex(k[4], 5) - 2;
    const float fMain = noteHz(base + 12.0f * (float)oct);
    float out = 0.0f;
    const float n = noise() * k[7] * k[7];
    for (int os = 0; os < 2; ++os) {
        /* the main oscillator */
        const float dm = fMain * dt * 0.5f;
        ph[6] += (double)dm;
        ph[6] -= std::floor(ph[6]);
        const float main = morph(k[5] * 0.75f, (float)ph[6], dm);
        /* the swarm: six around the note, drifting (ANIM) */
        float sw = 0.0f;
        static const float spread[6] = {-1.0f, -0.6f, -0.25f, 0.25f, 0.6f, 1.0f};
        for (int i = 0; i < 6; ++i) {
            animPh[i] += dt * 0.5f * (0.05f + 3.0f * k[6] * k[6]) * (0.6f + 0.15f * (float)i);
            if (animPh[i] >= 1.0f)
                animPh[i] -= 1.0f;
            const float wob = std::sin(TWO_PI * animPh[i]) * k[6];
            const float cents = (spread[i] + 0.35f * wob) * 70.0f * k[2] * k[2] + n * 40.0f;
            const float d = noteHz(base) * std::exp2(cents / 1200.0f) * dt * 0.5f;
            ph[i] += (double)d;
            ph[i] -= std::floor(ph[i]);
            sw += morph(0.5f + k[1] * 0.25f, (float)ph[i], d);
        }
        sw *= 0.3f;
        out += 0.5f * (main * (1.0f - k[3]) + sw * k[3]) * 1.3f;
    }
    return out;
}

/* RIFT's machines (by de_patterning): their 48 kHz blocks of 32, read linearly at the host's rate */
void Voice::riftBlock()
{
    constexpr int B = rift::fascia::BLOCK;
    int q[32];
    for (int i = 0; i < 32; ++i) q[i] = (int)std::lround(std::clamp(k[i], 0.0f, 1.0f) * 127.0f);
    fasBuf[0] = fasBuf[B];
    if (mach == M_SILT && silt) {
        float P[32];
        rift::silt::Voice::effOf(q, P);
        silt->block(P, fasBuf + 1, siltOff);
        siltOff = false;
    } else if (mach == M_LIGATURE)
        lig.block(q, fasBuf + 1);
    else if (mach == M_JUNCTION) {
        jnc.block(q, riftTrig, note, riftVel, fasBuf + 1);
        riftTrig = false;
    } else if (mach == M_CONTOUR || mach == M_SPALL || mach == M_STRATA) {
        if (mach == M_CONTOUR) ctr.block(q, note, riftTrig, fasBuf + 1);
        else if (mach == M_SPALL) spl.block(q, note, riftTrig, fasBuf + 1);
        else str.block(q, note, riftTrig, orgVel, fasBuf + 1);
        riftTrig = false;
    } else if (mach == M_ORGAN) {
        org.block(q, orgTrig, note, orgVel, fasBuf + 1);
        orgTrig = false;
    }
    else
        fas.block(q, fasBuf + 1);
    fasPos -= (double)B;
}

float Voice::fascia() { return rift() * 1.47f; }   /* (set level by loudness with its RIFT init, the vibraphone) */

float Voice::rift()
{
    constexpr int B = rift::fascia::BLOCK;
    if (fasPos >= (double)B) riftBlock();
    const int i = (int)fasPos;
    const float f = (float)(fasPos - (double)i);
    const float y = fasBuf[i] + (fasBuf[i + 1] - fasBuf[i]) * f;
    fasPos += fasStep;
    return y;
}

float Voice::sourceTick()
{
    switch (mach) {
    case M_FMDRUM: return fmDrum();
    /* the stock machines' levels against each other, as measured (FM DRUM the reference) */
    case M_WAVETONE: return waveTone() * 0.457f;
    case M_SWARMER: return swarmer() * 0.30f;   /* (init level against a DN2 recording) */
    case M_FASCIA: return fascia();
    /* RIFT's machines set level with the measured stock ones by loudness (tools/levelmatch: K-weighted, loudest 400 ms,
       the default sound and 16 variations on four notes; the DN2's own gain for them is not known yet) */
    case M_SILT: return rift() * 1.72f;
    case M_LIGATURE: return rift() * 1.51f;
    case M_ORGAN: return rift() * 1.25f;
    case M_CONTOUR: return rift() * 0.74f;
    case M_SPALL: return rift() * 2.7f;   /* (by loudness 12.6: its loud sounds would clip, so held at its loud end) */
    case M_STRATA: return rift() * 0.53f;
    case M_JUNCTION: return rift() * 3.26f;
    default: return fmTone() * 0.56f;   /* (init level against a DN2 recording) */
    }
}

/* -------------------------------------------------------------------------------------------- FILTER --- */
float Voice::filterTick(float x)
{
    const float *v = k + 32;
    /* its envelope: DELAY, then ADSR */
    if (fDelLeft > 0.0f)
        fDelLeft -= dt;
    else {
        if (fst == 0) {
            const float a = envT(v[VP_F_ATK]);
            fenv = a <= 0.0f ? 1.0f : fenv + dt / a;
            if (fenv >= 1.0f)
                fenv = 1.0f, fst = 1;
        } else if (fst == 1) {
            fenv = v[VP_F_SUS] + (fenv - v[VP_F_SUS]) * co(envT(v[VP_F_DEC]) * 0.3f, sr);
        }
        if (!gate && fst < 3)
            fst = 3;
        if (fst == 3)
            fenv *= co(envT(v[VP_F_REL]) * 0.3f, sr);
    }
    const float oct = std::log2(20.0f) + v[VP_F_FRQ] * std::log2(1000.0f) + bip(v[VP_F_ENV]) * 8.0f * fenv +
                      (note - 60.0f) / 12.0f * v[VP_F_KEY];
    const float fc = std::clamp(std::exp2(oct), 16.0f, sr * 0.45f);
    const float g = std::tan(PI * fc / sr);
    const float res = v[VP_F_RES];
    switch (fmach) {
    case FM_LP4: {   /* four poles with the feedback through a soft clip: the classic warm one */
        const float a = g / (1.0f + g);
        const float fbk = res * 4.1f;
        float in = softclip(x - fbk * lad[3]);
        for (int i = 0; i < 4; ++i) {
            lad[i] += a * (in - lad[i]);
            in = lad[i];
        }
        return lad[3] * (1.0f + res * 0.8f);
    }
    case FM_LEGACY: {
        float l, b, h;
        f1.tick(softclip(x * 1.2f) / 1.2f, g, 2.0f - 1.9f * res, l, b, h);
        return v[VP_F_TYP] < 0.5f ? l : h;
    }
    case FM_COMBM:
    case FM_COMBP: {   /* a delay line at the cutoff's period, feedback (RES), damped (TYPE: its lowpass) */
        const float per = std::clamp(sr / fc, 2.0f, 4000.0f);
        float rp = (float)combW - per;
        while (rp < 0.0f)
            rp += 4096.0f;
        const int i0 = (int)rp;
        const float fr = rp - (float)i0;
        const float d = comb[i0 & 4095] * (1.0f - fr) + comb[(i0 + 1) & 4095] * fr;
        combLp += (d - combLp) * (1.0f - 0.95f * v[VP_F_TYP]);
        const float fbk = (fmach == FM_COMBP ? 1.0f : -1.0f) * res * 0.97f;
        comb[combW] = softclip(x + combLp * fbk);
        combW = (combW + 1) & 4095;
        return (x + combLp) * 0.6f;
    }
    case FM_EQ: {   /* a peak: GAIN in RES (+-18 dB), Q in TYPE */
        const float gain = std::exp2(bip(res) * 3.0f);
        const float q = 0.3f + v[VP_F_TYP] * 8.0f;
        float l, b, h;
        f1.tick(x, g, 1.0f / q, l, b, h);
        return x + (gain - 1.0f) * b / q;
    }
    default: {   /* MULTI-MODE: low pass, band pass, high pass in between */
        float l, b, h;
        f1.tick(x, g, 2.0f - 1.96f * res, l, b, h);
        const float tp = v[VP_F_TYP];
        return tp < 0.5f ? l * (1.0f - 2.0f * tp) + b * 2.0f * tp : b * (2.0f - 2.0f * tp) + h * (2.0f * tp - 1.0f);
    }
    }
}

void Voice::render(float *L, float *R, int n)
{
    if (!on)
        return;
    const float *v = k + 32;
    const float bwLo = 20.0f * std::pow(1000.0f, v[VP_F_BASE]);
    const float bwHi = std::min(sr * 0.45f, bwLo * std::exp2(v[VP_F_WID] * 10.0f));
    const float gH = std::tan(PI * std::min(bwLo, sr * 0.45f) / sr), gL = std::tan(PI * bwHi / sr);
    const bool bwOn = v[VP_F_BASE] > 0.001f || v[VP_F_WID] < 0.999f, bwPost = v[VP_F_BWRT] > 0.5f;
    const bool adsr = v[VP_A_MODE] > 0.5f;
    const float aAtk = envT(v[VP_A_ATK]);
    const bool holdNote = v[VP_A_HLD] >= 0.995f;
    const float aHold = holdNote ? 0.0f : envT(v[VP_A_HLD]) * 0.5f;
    /* amp DEC/REL time constants: REL 24 falls 60 dB in about 100 ms as recorded from a DN2 (tau 14.5 ms),
       the top end unchanged (tau 2.4 s) */
    auto ampT = [](float x) { return x < 0.003f ? 0.0f : 0.0145f * std::pow(165.5f, (x - 0.189f) / 0.811f); };
    const float decCo = co(ampT(v[VP_A_DEC]), sr), relCo = co(ampT(v[VP_A_REL]), sr);
    const float od = v[VP_X_OVR], odG = 1.0f + od * od * 30.0f;
    const bool odPost = v[VP_X_ODRT] > 0.5f, srrPost = v[VP_X_SRRT] > 0.5f;
    const float srrStep = 1.0f + v[VP_X_SRR] * v[VP_X_SRR] * 63.0f;
    const float bits = v[VP_X_BR] < 0.005f ? 0.0f : std::exp2(16.0f - 15.0f * v[VP_X_BR]);
    const float vol = 0.4f * std::pow(v[VP_VOL] / 0.79f, 2.0f) * (0.25f + 0.75f * vel);   /* (headroom: sixteen tracks share the mix) */
    for (int i = 0; i < n; ++i) {
        float x = sourceTick();
        age += dt;
        auto drive = [&](float s) {
            if (od <= 0.0f)
                return s;
            return std::tanh(s * odG) / std::tanh(std::min(odG, 3.0f)) ;
        };
        auto crush = [&](float s) {
            if (srrStep > 1.001f) {
                srrPh += 1.0f;
                if (srrPh >= srrStep)
                    srrPh -= srrStep, srrHold = s;
                s = srrHold;
            }
            if (bits > 0.0f)
                s = std::round(s * bits) / bits;
            return s;
        };
        if (!odPost)
            x = drive(x);
        if (!srrPost)
            x = crush(x);
        if (bwOn && !bwPost) {
            float l, b, h;
            bwH.tick(x, gH, 1.41f, l, b, h);
            float l2, b2, h2;
            bwL.tick(h, gL, 1.41f, l2, b2, h2);
            x = l2;
        }
        x = filterTick(x);
        if (bwOn && bwPost) {
            float l, b, h;
            bwH.tick(x, gH, 1.41f, l, b, h);
            float l2, b2, h2;
            bwL.tick(h, gL, 1.41f, l2, b2, h2);
            x = l2;
        }
        if (odPost)
            x = drive(x);
        if (srrPost)
            x = crush(x);
        /* the amp envelope */
        switch (ast) {
        case 0:
            aenv = aAtk <= 0.0f ? 1.0f : aenv + dt / aAtk;
            if (aenv >= 1.0f)
                aenv = 1.0f, ast = 1, aHoldLeft = aHold;
            break;
        case 1:
            if (adsr) {
                aenv = v[VP_A_SUS] + (aenv - v[VP_A_SUS]) * decCo;
            } else if (holdNote ? !gate : (aHoldLeft -= dt) <= 0.0f) {
                ast = 2;
            }
            break;
        case 2: aenv *= decCo; break;
        default: aenv *= relCo; break;
        }
        if (!gate && adsr && ast < 3)
            ast = 3;
        if (mach == M_FMDRUM && !adsr && ast == 1 && !holdNote && aHoldLeft <= 0.0f)
            ast = 2;
        const float y = x * aenv * vol;
        L[i] += y * panL;
        R[i] += y * panR;
    }
    if ((ast >= 2 && aenv < 1.0e-4f) || age > 60.0f || !std::isfinite(aenv))
        on = false;
}
} // namespace td
