/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
#include <algorithm>
#include "Params.h"
#include "Dn2Trans.h"
#include "rift/Junction.h"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace td
{
const char *const ARP_MODE_NAME[NAMODE] = {"OFF", "TRUE", "UP", "DOWN", "CYCLE", "SHUF", "RND"};
const char *const ARP_SPD_NAME[NARPSPD] = {"1/32", "1/16T", "1/16", "1/8T", "1/8", "1/4T", "1/4", "1/2", "1/1"};
const float ARP_SPD_Q[NARPSPD] = {0.125f, 1.0f / 6.0f, 0.25f, 1.0f / 3.0f, 0.5f, 2.0f / 3.0f, 1.0f, 2.0f, 4.0f};
static const char *const ARP_RNG_NAME[4] = {"1 OCT", "2 OCT", "3 OCT", "4 OCT"};
static const char *const ARP_LEN_NAME[16] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16"};

const char *const WAVE_NAME[NWAV] = {"TRI", "SINE", "SQR", "SAW", "EXP", "RAMP", "RND"};
const char *const LMODE_NAME[NLMODE] = {"FREE", "TRIG", "HOLD", "ONE", "HALF"};
namespace
{
const char *const MACH_CH[NMACH] = {"FM TONE", "FM DRUM", "WAVETONE", "SWARMER", "FASCIA", "SILT", "LIGATURE", "ORGAN", "CONTOUR", "SPALL", "STRATA", "JUNCTION"};
const char *const FMACH_CH[NFMACH] = {"MULTI-MODE", "LOWPASS 4", "LEGACY LP/HP", "COMB-", "COMB+", "EQUALIZER"};
const char *const ONOFF[2] = {"OFF", "ON"};
const char *const OS_CH[2] = {"STOCK", "RIFT"};
const char *const PREPOST[2] = {"PRE", "POST"};
const char *const AMPMODE[2] = {"AHD", "ADSR"};
const char *const POLY[2] = {"MONO", "POLY"};
const char *const MULT[12] = {"1", "2", "4", "8", "16", "32", "64", "128", "256", "512", "1K", "2K"};

/* the machine each track starts with: drums on 1-4, then tones, waves and swarms */
int defaultMachine(int t) { return t < 4 ? M_FMDRUM : (t < 8 ? M_FMTONE : (t < 12 ? M_WAVETONE : M_SWARMER)); }
} // namespace

const char *synName(int machine, int knob)
{
    if (machine < 0 || machine >= NMACH || knob < 0 || knob >= 32)
        return "";
    return SYN_KNOB[machine][knob];
}

const char *synNameFor(int machine, int knob, float typeKnob)
{
    if (machine == M_JUNCTION && knob >= 0 && knob < 32)   /* JUNCTION: each TYPE names its knobs (as on RIFT) */
        return rift::junction::ctlName(rift::junction::typeOf((int)std::lround(typeKnob * 127.0f)), knob);
    return synName(machine, knob);
}

const std::vector<ParamDef> &params()
{
    static const std::vector<ParamDef> list = [] {
        std::vector<ParamDef> v;
        auto add = [&](const std::string &id, const std::string &name, const char *label, float def, Kind kind, int steps,
                       const char *const *ch, int track, int tp) {
            ParamDef d{};
            std::snprintf(d.id, sizeof d.id, "%s", id.c_str());
            std::snprintf(d.name, sizeof d.name, "%s", name.c_str());
            std::snprintf(d.label, sizeof d.label, "%s", label);
            d.def = def, d.kind = kind, d.steps = steps, d.choices = ch, d.track = track, d.tp = tp;
            v.push_back(d);
        };
        for (int t = 0; t < NTR; ++t) {
            const std::string T = "t" + std::to_string(t + 1) + "_", N = "T" + std::to_string(t + 1) + " ";
            const int m = defaultMachine(t);
            const bool drum = m == M_FMDRUM;
            for (int k = 0; k < 32; ++k)
                add(T + "syn" + std::to_string(k + 1), N + "SYN " + std::to_string(k / 8 + 1) + std::string(1, (char)('A' + k % 8)), "SYN",
                    SYN_DEF[m][k], K_SYN, 0, nullptr, t, TP_SYN0 + k);
            const int V = TP_V0;
            add(T + "f_atk", N + "Filter Attack", "ATK", 0.0f, K_TIME, 0, nullptr, t, V + VP_F_ATK);
            add(T + "f_dec", N + "Filter Decay", "DEC", 0.12f, K_TIME, 0, nullptr, t, V + VP_F_DEC);
            add(T + "f_sus", N + "Filter Sustain", "SUS", 0.0f, K_U, 0, nullptr, t, V + VP_F_SUS);
            add(T + "f_rel", N + "Filter Release", "REL", 0.12f, K_TIME, 0, nullptr, t, V + VP_F_REL);
            add(T + "f_frq", N + "Filter Frequency", "FREQ", 1.0f, K_FREQ, 0, nullptr, t, V + VP_F_FRQ);
            add(T + "f_res", N + "Filter Resonance", "RESO", 0.0f, K_U, 0, nullptr, t, V + VP_F_RES);
            add(T + "f_typ", N + "Filter Type", "TYPE", 0.0f, K_U, 0, nullptr, t, V + VP_F_TYP);
            add(T + "f_env", N + "Filter Env Depth", "ENV", 0.5f, K_BI, 0, nullptr, t, V + VP_F_ENV);
            add(T + "f_del", N + "Filter Env Delay", "DEL", 0.0f, K_U, 0, nullptr, t, V + VP_F_DEL);
            add(T + "f_key", N + "Filter Key Track", "KEY.T", 0.0f, K_U, 0, nullptr, t, V + VP_F_KEY);
            add(T + "f_base", N + "Base", "BASE", 0.0f, K_FREQ, 0, nullptr, t, V + VP_F_BASE);
            add(T + "f_wid", N + "Width", "WDTH", 1.0f, K_U, 0, nullptr, t, V + VP_F_WID);
            add(T + "f_bwrt", N + "Base-Width Routing", "BW.RT", 0.0f, K_CHOICE, 2, PREPOST, t, V + VP_F_BWRT);
            add(T + "f_rst", N + "Filter Env Reset", "RSET", 1.0f, K_ONOFF, 2, ONOFF, t, V + VP_F_RST);
            add(T + "a_atk", N + "Amp Attack", "ATK", 8.0f / 127.0f, K_TIME, 0, nullptr, t, V + VP_A_ATK);
            add(T + "a_hld", N + "Amp Hold", "HOLD", 1.0f, K_U, 0, nullptr, t, V + VP_A_HLD);
            add(T + "a_dec", N + "Amp Decay", "DEC", 32.0f / 127.0f, K_TIME, 0, nullptr, t, V + VP_A_DEC);
            add(T + "a_sus", N + "Amp Sustain", "SUS", 1.0f, K_U, 0, nullptr, t, V + VP_A_SUS);
            add(T + "a_rel", N + "Amp Release", "REL", 24.0f / 127.0f, K_TIME, 0, nullptr, t, V + VP_A_REL);
            add(T + "a_rst", N + "Amp Env Reset", "RSET", 1.0f, K_ONOFF, 2, ONOFF, t, V + VP_A_RST);
            add(T + "a_mode", N + "Amp Mode", "MODE", 1.0f, K_CHOICE, 2, AMPMODE, t, V + VP_A_MODE);
            add(T + "pan", N + "Pan", "PAN", 0.5f, K_PAN, 0, nullptr, t, V + VP_PAN);
            add(T + "vol", N + "Volume", "VOL", 0.79f, K_U, 0, nullptr, t, V + VP_VOL);
            add(T + "x_br", N + "Bit Reduction", "BR", 0.0f, K_U, 0, nullptr, t, V + VP_X_BR);
            add(T + "x_ovr", N + "Overdrive", "OVER", 0.0f, K_U, 0, nullptr, t, V + VP_X_OVR);
            add(T + "x_srr", N + "Sample Rate Reduction", "SRR", 0.0f, K_U, 0, nullptr, t, V + VP_X_SRR);
            add(T + "x_srrt", N + "SRR Routing", "SR.RT", 0.0f, K_CHOICE, 2, PREPOST, t, V + VP_X_SRRT);
            add(T + "x_odrt", N + "Overdrive Routing", "OD.RT", 0.0f, K_CHOICE, 2, PREPOST, t, V + VP_X_ODRT);
            add(T + "s_del", N + "Delay Send", "DEL", 0.0f, K_U, 0, nullptr, t, TP_S_DEL);
            add(T + "s_rev", N + "Reverb Send", "REV", 0.0f, K_U, 0, nullptr, t, TP_S_REV);
            add(T + "s_chr", N + "Chorus Send", "CHR", 0.0f, K_U, 0, nullptr, t, TP_S_CHR);
            for (int l = 0; l < 3; ++l) {
                const std::string L = T + "lfo" + std::to_string(l + 1) + "_", LN = N + "LFO " + std::to_string(l + 1) + " ";
                const int b = TP_L1 + l * 8;
                add(L + "spd", LN + "Speed", "SPD", 0.6f, K_BI, 0, nullptr, t, b + L_SPD);
                add(L + "mul", LN + "Multiplier", "MULT", 2.0f / 11.0f, K_CHOICE, 12, MULT, t, b + L_MUL);
                add(L + "fad", LN + "Fade", "FADE", 0.5f, K_BI, 0, nullptr, t, b + L_FAD);
                add(L + "dst", LN + "Destination", "DEST", 0.0f, K_LDST, NLFODST + 1, nullptr, t, b + L_DST);
                add(L + "wav", LN + "Waveform", "WAVE", 0.0f, K_CHOICE, NWAV, WAVE_NAME, t, b + L_WAV);
                add(L + "sph", LN + "Start Phase", "SPH", 0.0f, K_U, 0, nullptr, t, b + L_SPH);
                add(L + "mod", LN + "Trig Mode", "MODE", 0.0f, K_CHOICE, NLMODE, LMODE_NAME, t, b + L_MOD);
                add(L + "dep", LN + "Depth", "DEP", 0.5f, K_BI, 0, nullptr, t, b + L_DEP);
            }
            add(T + "mach", N + "Machine", "MACH", choiceValue(m, NMACH), K_CHOICE, NMACH, MACH_CH, t, TP_MACH);
            add(T + "fmach", N + "Filter Machine", "FLTR", 0.0f, K_CHOICE, NFMACH, FMACH_CH, t, TP_FMACH);
            add(T + "poly", N + "Voice Mode", "VOIC", 1.0f, K_CHOICE, 2, POLY, t, TP_POLY);   /* POLY on every track, drums too */
            add(T + "note", N + "Trig Note", "NOTE", 60.0f / 127.0f, K_NOTE, 0, nullptr, t, TP_T_NOTE);
            add(T + "vel", N + "Trig Velocity", "VEL", 100.0f / 127.0f, K_U, 0, nullptr, t, TP_T_VEL);
            add(T + "len", N + "Trig Length", "LEN", 0.4f, K_LEN, 0, nullptr, t, TP_T_LEN);
            add(T + "port", N + "Portamento", "PORT", 0.0f, K_TIME, 0, nullptr, t, TP_PORT);
            add(T + "arp_mode", N + "Arp Mode", "MODE", 0.0f, K_CHOICE, NAMODE, ARP_MODE_NAME, t, TP_ARP_MODE);
            add(T + "arp_spd", N + "Arp Speed", "SPD", choiceValue(2, NARPSPD), K_CHOICE, NARPSPD, ARP_SPD_NAME, t, TP_ARP_SPD);
            add(T + "arp_rng", N + "Arp Range", "RNG", 0.0f, K_CHOICE, 4, ARP_RNG_NAME, t, TP_ARP_RNG);
            add(T + "arp_nlen", N + "Arp Note Length", "N.LEN", 0.5f, K_U, 0, nullptr, t, TP_ARP_NLEN);
            add(T + "arp_len", N + "Arp Length", "LEN", 0.0f, K_CHOICE, 16, ARP_LEN_NAME, t, TP_ARP_LEN);
            for (int o = 0; o < 16; ++o)
                add(T + "arp_ofs" + std::to_string(o + 1), N + "Arp Offset " + std::to_string(o + 1), "OFS", 0.5f, K_ARPOFS, 0, nullptr, t,
                    TP_ARP_OFS0 + o);
        }
        auto g = [&](const char *id, const char *name, const char *label, float def, Kind kind, int gi, int steps = 0, const char *const *ch = nullptr) {
            add(id, name, label, def, kind, steps, ch, -1, gi);
        };
        g("dly_tim", "Delay Time", "TIME", 23.0f / 127.0f, K_U, G_DLY_TIM);
        g("dly_pp", "Delay Ping-Pong", "X", 0.0f, K_ONOFF, G_DLY_PP, 2, ONOFF);
        g("dly_wid", "Delay Width", "WID", 1.0f, K_U, G_DLY_WID);
        g("dly_fdb", "Delay Feedback", "FDBK", 0.4f, K_U, G_DLY_FDB);
        g("dly_hpf", "Delay HPF", "HPF", 0.1f, K_FREQ, G_DLY_HPF);
        g("dly_lpf", "Delay LPF", "LPF", 0.8f, K_FREQ, G_DLY_LPF);
        g("dly_rev", "Delay Reverb Send", "REV", 0.0f, K_U, G_DLY_REV);
        g("dly_vol", "Delay Volume", "VOL", 0.8f, K_U, G_DLY_VOL);
        g("rev_pre", "Reverb Predelay", "PRE", 0.1f, K_U, G_REV_PRE);
        g("rev_dec", "Reverb Decay", "DEC", 0.55f, K_U, G_REV_DEC);
        g("rev_frq", "Reverb Shelving Freq", "FREQ", 0.6f, K_FREQ, G_REV_FRQ);
        g("rev_gai", "Reverb Shelving Gain", "GAIN", 0.6f, K_U, G_REV_GAI);
        g("rev_hpf", "Reverb HPF", "HPF", 0.15f, K_FREQ, G_REV_HPF);
        g("rev_lpf", "Reverb LPF", "LPF", 0.85f, K_FREQ, G_REV_LPF);
        g("rev_vol", "Reverb Volume", "VOL", 0.8f, K_U, G_REV_VOL);
        g("chr_dep", "Chorus Depth", "DPTH", 0.5f, K_U, G_CHR_DEP);
        g("chr_spd", "Chorus Speed", "SPD", 0.3f, K_U, G_CHR_SPD);
        g("chr_hpf", "Chorus HPF", "HPF", 0.1f, K_FREQ, G_CHR_HPF);
        g("chr_wid", "Chorus Width", "WDTH", 1.0f, K_U, G_CHR_WID);
        g("chr_del", "Chorus Delay Send", "DEL", 0.0f, K_U, G_CHR_DEL);
        g("chr_rev", "Chorus Reverb Send", "REV", 0.0f, K_U, G_CHR_REV);
        g("chr_vol", "Chorus Volume", "VOL", 0.8f, K_U, G_CHR_VOL);
        g("cmp_thr", "Compressor Threshold", "THR", 1.0f, K_U, G_CMP_THR);
        g("cmp_atk", "Compressor Attack", "ATK", 0.3f, K_U, G_CMP_ATK);
        g("cmp_rel", "Compressor Release", "REL", 0.4f, K_U, G_CMP_REL);
        g("cmp_mup", "Compressor Makeup", "MUP", 0.0f, K_U, G_CMP_MUP);
        g("cmp_rat", "Compressor Ratio", "RAT", 0.3f, K_U, G_CMP_RAT);
        g("cmp_mix", "Compressor Mix", "MIX", 1.0f, K_U, G_CMP_MIX);
        g("cmp_vol", "Compressor Volume", "VOL", 0.79f, K_U, G_CMP_VOL);
        g("overdrive", "Master Overdrive", "OVER", 0.0f, K_U, G_OVERDRIVE);
        g("swing", "Swing", "SWNG", 0.0f, K_SWING, G_SWING);
        g("tempo", "Tempo", "BPM", (120.0f - 30.0f) / 270.0f, K_BPM, G_TEMPO);
        g("accent", "Accent", "ACC", 0.5f, K_U, G_ACCENT);
        g("volume", "Main Volume", "MAIN", 0.79f, K_U, G_VOLUME);
        g("os", "OS", "OS", 0.0f, K_CHOICE, G_OS, 2, OS_CH);
        return v;
    }();
    return list;
}

std::string paramText(int p, float v, int machine)
{
    const auto &ps = params();
    if (p < 0 || p >= (int)ps.size())
        return "";
    const ParamDef &d = ps[(size_t)p];
    char t[32];
    switch (d.kind) {
    case K_CHOICE:
    case K_ONOFF: return d.choices ? d.choices[choiceIndex(v, d.steps)] : std::to_string(choiceIndex(v, d.steps));
    case K_BI: std::snprintf(t, sizeof t, "%d", (int)std::lround(v * 127.0f) - 64); return t;
    case K_ARPOFS: std::snprintf(t, sizeof t, "%+d", arpOffset(v)); return t;
    case K_PAN: {
        const int x = (int)std::lround(v * 127.0f) - 64;
        std::snprintf(t, sizeof t, x == 0 ? "C" : (x < 0 ? "L%d" : "R%d"), x < 0 ? -x : x);
        return t;
    }
    case K_BPM: std::snprintf(t, sizeof t, "%.1f", 30.0f + v * 270.0f); return t;
    case K_SWING: std::snprintf(t, sizeof t, "%d%%", 50 + (int)std::lround(v * 30.0f)); return t;
    case K_NOTE: {
        static const char *nm[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        const int n = (int)std::lround(v * 127.0f);
        std::snprintf(t, sizeof t, "%s%d", nm[n % 12], n / 12 - 1);
        return t;
    }
    case K_LDST: {
        const int i = choiceIndex(v, d.steps);
        if (i == 0)
            return "---";
        const int tp = i - 1;
        if (tp < TP_V0) {
            const char *nm = synName(machine, tp);
            if (*nm) return nm;
            static thread_local char sn[12];
            std::snprintf(sn, sizeof sn, "SYN%d%c", tp / 8 + 1, (char)('A' + tp % 8));
            return sn;
        }
        for (const auto &q : ps)
            if (q.track == d.track && q.tp == tp)
                return q.label;
        return "?";
    }
    case K_SYN: {
        if (machine == M_FMTONE && (d.tp == 1 || d.tp == 2)) {
            const float r = d.tp == 1 ? RATIO_C[listIndex(v, NRATIO_C)] : RATIO_AB[listIndex(v, NRATIO_AB)];
            std::snprintf(t, sizeof t, "%.2f", r);
            return t;
        }
        if (machine == M_FMTONE && d.tp == 3) { /* B1 and B2: B2 runs up to 16, wraps, and B1 steps */
            const int b = listIndex(v, NRATIO_B);
            std::snprintf(t, sizeof t, "%g:%g", RATIO_C[b / NRATIO_C], RATIO_C[b % NRATIO_C]);
            return t;
        }
        if (machine == M_FMTONE && d.tp == 4) {
            std::snprintf(t, sizeof t, "%+.0f", (v - 0.5f) * 52.0f);
            return std::fabs(v - 0.5f) < 0.0095f ? "0" : t;
        }
        if (machine == M_JUNCTION && (d.tp == 0 || (d.tp >= 24 && d.tp < 32))) return rift::junction::ctlText(d.tp, (int)std::lround(v * 127.0f));
        if (machine == M_CONTOUR && d.tp == 8) return rift::contour::surfName((int)std::lround(v * 127.0f));
        if (machine == M_SPALL && (d.tp == 0 || d.tp == 10)) return rift::spall::ctlText(d.tp, (int)std::lround(v * 127.0f));
        if (machine == M_STRATA && d.tp == 0) return rift::strata::matName((int)std::lround(v * 127.0f));
        if (machine == M_ORGAN && d.tp == 0) return rift::organ::stopName((int)std::lround(v * 127.0f));
        if (machine == M_LIGATURE && d.tp == 0) return rift::ligature::patchName((int)std::lround(v * 127.0f));
        if (machine == M_SILT && d.tp >= 24 && d.tp < 32) {
            if (const char *ch = rift::silt::ctlText(d.tp, (int)std::lround(v * 127.0f))) return ch;
        }
        if (machine == M_FASCIA && d.tp < 32) {
            if (const char *ch = rift::fascia::ctlText(d.tp, (int)std::lround(v * 127.0f))) return ch;
        }
        if (machine == M_FMDRUM && d.tp == 26) return TR_NAME[listIndex(v, TR_NUM)];
        if (machine == M_FMDRUM && d.tp == 0) {   /* TUNE: semitones from the note */
            std::snprintf(t, sizeof t, "%+d", std::clamp((int)std::lround(v * 127.0f) - 64, -60, 60));
            return t;
        }
        if (machine == M_FMDRUM && d.tp == 3) {   /* ALGO: four of them */
            std::snprintf(t, sizeof t, "%d", listIndex(v, 4) + 1);
            return t;
        }
        if (machine == M_FMTONE && d.tp == 0) {
            std::snprintf(t, sizeof t, "%d", listIndex(v, 8) + 1);
            return t;
        }
        std::snprintf(t, sizeof t, "%d", (int)std::lround(v * 127.0f));
        return t;
    }
    default: std::snprintf(t, sizeof t, "%d", (int)std::lround(v * 127.0f)); return t;
    }
}
} // namespace td
