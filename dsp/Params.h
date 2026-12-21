/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
/* DIGGATONI's parameters, laid out the way the hardware it is in the spirit of lays them out: sixteen tracks, each
 * with its MACHINE and FILTER MACHINE and the pages SYN 1-4 (the machine's own knobs), FLTR 1-2, AMP, FX (its bit and
 * sample-rate reduction, overdrive and sends) and three LFOs, plus the TRIG page's defaults; then the send effects
 * (delay, reverb, chorus), the compressor and the globals.
 * Values are 0..1 as the host sees them; paramText() shows them the way the display would. */
#pragma once
#include "Voice.h"
#include <string>
#include <vector>

namespace td
{
constexpr int NTR = 16;       /* tracks */
constexpr int NVOICE = 256;   /* voices, shared by the tracks (OS STOCK uses the first 64) */
constexpr int NVOICE_STOCK = 64;
constexpr int NVOICE_TRACK = 16;   /* the most a POLY track plays at once (OS STOCK) */
constexpr int NVOICE_TRACK_RIFT = 32;   /* OS RIFT: RIFT's machines run lean on the DN2; here they get room */

enum TrackParam {
    TP_SYN0 = 0,                          /* the SYN pages: 32 knobs, what they do depends on the machine */
    TP_V0 = 32,                           /* then the voice's knobs in VoiceParam's order (FLTR, AMP, FX) */
    TP_S_DEL = TP_V0 + NVP, TP_S_REV, TP_S_CHR,   /* the sends */
    TP_L1 = TP_S_CHR + 1,                 /* three LFOs of eight: SPD MUL FADE DEST WAVE SPH MODE DEP */
    TP_L2 = TP_L1 + 8,
    TP_L3 = TP_L2 + 8,
    TP_MACH = TP_L3 + 8, TP_FMACH, TP_POLY, TP_T_NOTE, TP_T_VEL, TP_T_LEN, TP_PORT,
    /* the arpeggiator: mode, speed, range, note length, its length, then 16 note offsets */
    TP_ARP_MODE, TP_ARP_SPD, TP_ARP_RNG, TP_ARP_NLEN, TP_ARP_LEN, TP_ARP_OFS0,
    NTP = TP_ARP_OFS0 + 16
};
constexpr int NLOCKABLE = TP_MACH;        /* what a step may lock: every page */
constexpr int NLFODST = TP_L1;            /* an LFO's destinations: the SYN, FLTR, AMP and FX pages and the sends */
enum LfoKnob { L_SPD, L_MUL, L_FAD, L_DST, L_WAV, L_SPH, L_MOD, L_DEP };
enum LfoWave { W_TRI, W_SIN, W_SQR, W_SAW, W_EXP, W_RMP, W_RND, NWAV };
enum ArpMode { AM_OFF, AM_TRUE, AM_UP, AM_DOWN, AM_CYCLE, AM_SHUF, AM_RAND, NAMODE };
constexpr int NARPSPD = 9;   /* 1/32 1/16T 1/16 1/8T 1/8 1/4T 1/4 1/2 1/1 */
extern const char *const ARP_MODE_NAME[NAMODE];
extern const char *const ARP_SPD_NAME[NARPSPD];
extern const float ARP_SPD_Q[NARPSPD];
enum LfoMode { LM_FREE, LM_TRIG, LM_HOLD, LM_ONE, LM_HALF, NLMODE };

enum Global {
    G_DLY_TIM, G_DLY_PP, G_DLY_WID, G_DLY_FDB, G_DLY_HPF, G_DLY_LPF, G_DLY_REV, G_DLY_VOL,
    G_REV_PRE, G_REV_DEC, G_REV_FRQ, G_REV_GAI, G_REV_HPF, G_REV_LPF, G_REV_VOL,
    G_CHR_DEP, G_CHR_SPD, G_CHR_HPF, G_CHR_WID, G_CHR_DEL, G_CHR_REV, G_CHR_VOL,
    G_CMP_THR, G_CMP_ATK, G_CMP_REL, G_CMP_MUP, G_CMP_RAT, G_CMP_MIX, G_CMP_VOL,
    G_OVERDRIVE, G_SWING, G_TEMPO, G_ACCENT, G_VOLUME,
    G_OS,   /* STOCK or RIFT (de_patterning's firmware: its machines in the MACHINE menu) */
    NGLOBAL
};

enum Kind : uint8_t { K_U, K_BI, K_CHOICE, K_ONOFF, K_TIME, K_FREQ, K_PAN, K_BPM, K_SWING, K_NOTE, K_LEN, K_LDST, K_SYN, K_ARPOFS };
inline int arpOffset(float v) { return (int)std::lround(v * 24.0f) - 12; }   /* -12..+12 semitones */
struct ParamDef {
    char id[24];          /* the host's id (stable: saved projects) */
    char name[48];        /* the host's name */
    char label[8];        /* the display's short name */
    float def;            /* 0..1 */
    Kind kind;
    int steps;            /* choices / switches: the number of values; 0 continuous */
    const char *const *choices;
    int track;            /* its track, -1 for the effects and the globals */
    int tp;               /* its TrackParam, or its Global */
};
const std::vector<ParamDef> &params();
inline int numParams() { return (int)params().size(); }
inline int pidx(int track, int tp) { return track * NTP + tp; }
inline int gidx(int g) { return NTR * NTP + g; }
/* a SYN knob's name for a machine ("RATIO A" ...), "" none */
const char *synName(int machine, int knob);
const char *synNameFor(int machine, int knob, float typeKnob);   /* the name shown: JUNCTION's by its TYPE */
/* the display's text (machine: the track's machine, for the SYN knobs) */
std::string paramText(int p, float v, int machine = -1);
inline float choiceValue(int i, int steps) { return steps > 1 ? (float)i / (float)(steps - 1) : 0.0f; }
inline int choiceIndex(float v, int steps)
{
    int i = (int)(v * (float)(steps - 1) + 0.5f);
    return i < 0 ? 0 : (i >= steps ? steps - 1 : i);
}
extern const char *const WAVE_NAME[NWAV];
extern const char *const LMODE_NAME[NLMODE];
} // namespace td
