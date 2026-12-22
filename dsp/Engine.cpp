/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
#include "Engine.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <sstream>
#include "../common/swtd_delay.h"

namespace td
{
const uint8_t PCT_VALUES[21] = {1, 2, 4, 6, 9, 13, 19, 25, 33, 41, 50, 59, 67, 75, 81, 87, 91, 94, 96, 98, 99};
const float SPEED_VALUES[7] = {0.125f, 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f};
const uint8_t RTR_RATES[17] = {1, 2, 3, 4, 5, 6, 8, 10, 12, 16, 20, 24, 32, 40, 48, 64, 80};
const char *const COND_NAME[NCOND] = {"---", "%", "FILL", "!FILL", "PRE", "!PRE", "NEI", "!NEI", "1ST", "!1ST", "A:B", "FIL%", ">=", "<"};

const std::vector<CondDef> &condList()
{
    static const std::vector<CondDef> l = [] {
        std::vector<CondDef> v{{C_NONE, 0, 0}};
        for (int i = 0; i < 21; ++i) v.push_back({C_PCT, (uint8_t)i, 0});
        for (uint8_t c : {C_FILL, C_NFILL, C_PRE, C_NPRE, C_NEI, C_NNEI, C_1ST, C_N1ST}) v.push_back({c, 0, 0});
        for (int b = 2; b <= 8; ++b)
            for (int a = 1; a <= b; ++a) v.push_back({C_AB, (uint8_t)a, (uint8_t)b});
        for (int i = 0; i < 21; ++i) v.push_back({C_FILLPCT, (uint8_t)i, 0});
        for (int i = 2; i <= 8; ++i) v.push_back({C_GE, (uint8_t)i, 0});
        for (int i = 2; i <= 8; ++i) v.push_back({C_LT, (uint8_t)i, 0});
        return v;
    }();
    return l;
}
int condIndex(uint8_t cond, uint8_t a, uint8_t b)
{
    const auto &l = condList();
    for (size_t i = 0; i < l.size(); ++i)
        if (l[i].cond == cond && (l[i].a == a || cond == C_NONE) && (l[i].b == b || cond != C_AB)) return (int)i;
    return 0;
}
std::string condText(uint8_t cond, uint8_t a, uint8_t b)
{
    char t[16];
    switch (cond) {
    case C_PCT: std::snprintf(t, sizeof t, "%d%%", PCT_VALUES[std::min<int>(a, 20)]); return t;
    case C_FILLPCT: std::snprintf(t, sizeof t, "F%d%%", PCT_VALUES[std::min<int>(a, 20)]); return t;
    case C_AB: std::snprintf(t, sizeof t, "%d:%d", std::max(1, (int)a), std::max(2, (int)b)); return t;
    case C_GE: std::snprintf(t, sizeof t, ">=%d", std::max(1, (int)a)); return t;
    case C_LT: std::snprintf(t, sizeof t, "<%d", std::max(1, (int)a)); return t;
    default: return cond < NCOND ? COND_NAME[cond] : "---";
    }
}

bool Step::hasLock(int p) const
{
    for (const auto &l : lock)
        if (l.p == p)
            return true;
    return false;
}
float Step::lockOr(int p, float def) const
{
    for (const auto &l : lock)
        if (l.p == p)
            return l.v;
    return def;
}
bool Step::setLock(int p, float v)
{
    for (auto &l : lock)
        if (l.p == p) {
            l.v = v;
            return true;
        }
    for (auto &l : lock)
        if (l.p == 255) {
            l.p = (uint8_t)p, l.v = v;
            return true;
        }
    return false;
}
void Step::clearLock(int p)
{
    for (auto &l : lock)
        if (l.p == p)
            l.p = 255;
}
bool Pattern::empty() const
{
    for (const auto &ts : t)
        for (const auto &s : ts.s)
            if (s.type != TRIG_NONE)
                return false;
    return true;
}
void euclid(TrackSeq &ts, int pulses, int steps, int rotate)
{
    steps = std::max(1, std::min(steps, NSTEP));
    pulses = std::max(0, std::min(pulses, steps));
    ts.length = (uint8_t)steps;
    for (int i = 0; i < steps; ++i) {
        const int j = ((i - rotate) % steps + steps) % steps;
        const bool on = pulses > 0 && (j * pulses) % steps < pulses;
        Step &s = ts.s[i];
        if (on && s.type == TRIG_NONE)
            s.type = TRIG_NOTE;
        if (!on && s.type == TRIG_NOTE)
            s.type = TRIG_NONE;
    }
}

/* one line per track that differs from new ("T 3 16 4") and per set step ("S 3 0 1 0 255 60 ..." then "p:v" locks) */
std::string patternText(const Pattern &p)
{
    std::ostringstream o;
    for (int t = 0; t < NTR; ++t) {
        const TrackSeq &ts = p.t[t];
        if (ts.length != 16 || ts.speed != 4)
            o << "T " << t << ' ' << (int)ts.length << ' ' << (int)ts.speed << '\n';
        for (int i = 0; i < NSTEP; ++i) {
            const Step &s = ts.s[i];
            bool locks = false;
            for (const auto &l : s.lock)
                locks = locks || l.p != 255;
            if (s.type == TRIG_NONE && !locks)
                continue;
            o << "S " << t << ' ' << i << ' ' << (int)s.type << ' ' << (int)s.accent << ' ' << (int)s.vel << ' ' << (int)s.note << ' ' << (int)s.len << ' '
              << (int)s.micro << ' ' << (int)s.retrig << ' ' << (int)s.rtrRate << ' ' << (int)s.rtrLen << ' ' << (int)s.rtrVel << ' ' << (int)s.cond << ' '
              << (int)s.condA << ' ' << (int)s.condB << ' ' << (int)s.mute << ' ' << (int)s.slide << ' ' << (int)s.swing;
            for (const auto &l : s.lock)
                if (l.p != 255)
                    o << ' ' << (int)l.p << ':' << l.v;
            o << '\n';
        }
    }
    return o.str();
}

bool patternFromText(const std::string &str, Pattern &p)
{
    p.clear();
    std::istringstream in(str);
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream ls(line);
        std::string tag;
        ls >> tag;
        if (tag == "T") {
            int t, len, spd;
            if (!(ls >> t >> len >> spd) || t < 0 || t >= NTR)
                continue;
            p.t[t].length = (uint8_t)std::clamp(len, 1, NSTEP);
            p.t[t].speed = (uint8_t)std::clamp(spd, 0, 6);
        } else if (tag == "S") {
            int v[18];
            for (int &x : v)
                if (!(ls >> x))
                    return false;
            if (v[0] < 0 || v[0] >= NTR || v[1] < 0 || v[1] >= NSTEP)
                continue;
            Step &s = p.t[v[0]].s[v[1]];
            s.type = (uint8_t)std::clamp(v[2], 0, 2), s.accent = (uint8_t)(v[3] != 0), s.vel = (uint8_t)std::clamp(v[4], 0, 255);
            s.note = (uint8_t)std::clamp(v[5], 0, 255), s.len = (uint8_t)std::clamp(v[6], 0, 255), s.micro = (int8_t)std::clamp(v[7], -23, 23);
            s.retrig = (uint8_t)(v[8] != 0), s.rtrRate = (uint8_t)std::clamp(v[9], 0, 16), s.rtrLen = (uint8_t)std::clamp(v[10], 1, 255);
            s.rtrVel = (int8_t)std::clamp(v[11], -127, 127), s.cond = (uint8_t)std::clamp(v[12], 0, NCOND - 1);
            s.condA = (uint8_t)std::clamp(v[13], 0, 255), s.condB = (uint8_t)std::clamp(v[14], 0, 255);
            s.mute = (uint8_t)(v[15] != 0), s.slide = (uint8_t)(v[16] != 0), s.swing = (uint8_t)(v[17] != 0);
            std::string lk;
            while (ls >> lk) {
                const auto c = lk.find(':');
                if (c == std::string::npos)
                    continue;
                const int pp = std::atoi(lk.substr(0, c).c_str());
                const float vv = (float)std::atof(lk.substr(c + 1).c_str());
                if (pp >= 0 && pp < NLOCKABLE && std::isfinite(vv))
                    s.setLock(pp, std::clamp(vv, 0.0f, 1.0f));
            }
        }
    }
    return true;
}

namespace
{
constexpr float PI = 3.14159265358979f, TWO_PI = 6.28318530718f;
constexpr int CHUNK = 32;
const float NaN = std::numeric_limits<float>::quiet_NaN();
inline float clamp01(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
inline float bip(float x) { return x * 2.0f - 1.0f; }
inline float envT(float x) { return x < 0.003f ? 0.0f : 0.001f * std::pow(8000.0f, x); }
inline float freqKnob(float x) { return 20.0f * std::pow(1000.0f, x); }
inline float lpA(float hz, float sr) { return 1.0f - std::exp(-TWO_PI * std::min(hz, sr * 0.45f) / sr); }
float lfoWave(int w, float ph, float &rnd)
{
    switch (w) {
    case W_TRI: return ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
    case W_SIN: return std::sin(TWO_PI * ph);
    case W_SQR: return ph < 0.5f ? 1.0f : -1.0f;
    case W_SAW: return 1.0f - 2.0f * ph;
    case W_EXP: return std::exp(-ph * 5.0f) * 2.0f - 1.0f;
    case W_RMP: return 2.0f * ph - 1.0f;
    default: return rnd;
    }
}
} // namespace

Engine::Engine()
{
    for (auto &c : cutMod)
        c.store(0.0f);
    const auto &ps = params();
    param.resize(ps.size());
    for (size_t i = 0; i < ps.size(); ++i)
        param[i] = ps[i].def;
    for (int t = 0; t < NTR; ++t) {
        stepNow[t].store(-1);
        level[t].store(0.0f);
        lastK[t] = rtK[t] = startK[t] = -1, recK[t] = -1, recI[t] = -1;
        for (float &l : lockNow[t])
            l = NaN;
    }
    for (auto &s : voice)
        for (float &l : s.lock)
            l = NaN;
}

void Engine::prepare(float sampleRate)
{
    sr = sampleRate;
    evs.reserve(8192);   /* (never grows while it plays) */
    resetLimiter();
    for (auto &s : voice)
        s.v.prepare(sr);
    dlyL.assign((size_t)(sr * 8.5f), 0.0f), dlyR.assign(dlyL.size(), 0.0f);
    chL.assign((size_t)(sr * 0.06f), 0.0f), chR.assign(chL.size(), 0.0f);
    preB.assign((size_t)(sr * 0.55f), 0.0f);
    static const int combs[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
    static const int aps[4] = {556, 441, 341, 225};
    for (int i = 0; i < 8; ++i)
        rv[i].b.assign((size_t)(combs[i] * sr / 44100.0f * 1.3f) + (i & 1) * 23, 0.0f), rv[i].w = 0, rv[i].lp = 0.0f;
    for (int i = 0; i < 4; ++i)
        ap[i].assign((size_t)(aps[i] * sr / 44100.0f), 0.0f), apW[i] = 0;
    for (int c = 0; c < 2; ++c)
        bD[c].assign(CHUNK, 0.0f), bR[c].assign(CHUNK, 0.0f), bC[c].assign(CHUNK, 0.0f), bV[c].assign(CHUNK, 0.0f);
    dlyW = chW = preW = 0;
    idleSamples = 0;
}

void Engine::setMachine(int track, int machine)
{
    machine = std::clamp(machine, 0, NMACH - 1);
    param[(size_t)pidx(track, TP_MACH)] = choiceValue(machine, NMACH);
    for (int k = 0; k < 32; ++k)
        param[(size_t)pidx(track, TP_SYN0 + k)] = SYN_DEF[machine][k];
}

/* ------------------------------------------------------------------------------------------- the sequencer --- */
bool Engine::condTrue(int track, const Step &s, long k)
{
    const int len = std::max<int>(1, pat[patIndex.load()].t[track].length);
    const long loop = (long)std::floor((double)k / len) - (long)std::floor((double)startK[track] / len);
    bool r = true, self = true;
    switch (s.cond) {
    case C_PCT: r = rand01() * 100.0f < (float)PCT_VALUES[std::min<int>(s.condA, 20)]; break;
    case C_FILL: r = fill.load(); break;
    case C_NFILL: r = !fill.load(); break;
    case C_PRE: r = lastCond[track]; self = false; break;
    case C_NPRE: r = !lastCond[track]; self = false; break;
    case C_NEI: r = track > 0 && lastCond[track - 1]; self = false; break;
    case C_NNEI: r = !(track > 0 && lastCond[track - 1]); self = false; break;
    case C_1ST: r = loop == 0; break;
    case C_N1ST: r = loop != 0; break;
    case C_AB: {
        const int b = std::max(2, (int)s.condB), a = std::max(1, std::min((int)s.condA, b));
        r = (int)(loop % b) == a - 1;
        break;
    }
    case C_FILLPCT: r = fill.load() && rand01() * 100.0f < (float)PCT_VALUES[std::min<int>(s.condA, 20)]; break;
    case C_GE: r = loop >= std::max(1, (int)s.condA) - 1; break;
    case C_LT: r = loop < std::max(1, (int)s.condA) - 1; break;
    default: self = s.cond != C_NONE; break;
    }
    if (self && s.cond != C_NONE)
        lastCond[track] = r;
    return r;
}

/* by position, equal ones in their order; in place (std::stable_sort asks for memory, and this is the audio thread) */
void Engine::sortEvents()
{
    for (size_t i = 1; i < evs.size(); ++i) {
        const Ev x = evs[i];
        size_t j = i;
        for (; j > 0 && evs[j - 1].pos > x.pos; --j)
            evs[j] = evs[j - 1];
        evs[j] = x;
    }
}

void Engine::schedule(int n, const Transport &tr)
{
    evs.clear();
    if (!tr.playing) {
        if (wasPlaying)
            for (auto &s : voice)
                if (s.gateLeft >= 0.0f)
                    s.gateLeft = 0.0f;   /* (stopped: the sequencer's notes end) */
        wasPlaying = false;
        for (auto &s : stepNow)
            s.store(-1);
        return;
    }
    const Pattern &P = pat[patIndex.load()];
    const double p0 = tr.ppq - patStart, p1 = tr.end - patStart;   /* (from the pattern's start) */
    const double bps = std::max(1.0e-12, (p1 - p0) / n);
    const float swing = 0.5f + gp(G_SWING) * 0.3f;
    for (int t = 0; t < NTR; ++t) {
        const TrackSeq &ts = P.t[t];
        const int len = std::max<int>(1, ts.length);
        const double stepLen = 0.25 / SPEED_VALUES[std::min<int>(ts.speed, 6)];
        if (!wasPlaying) {
            startK[t] = (long)std::floor(p0 / stepLen + 1.0e-9);
            lastCond[t] = false;
            rtOk[t] = false;
        }
        const long kNow = (long)std::floor(p0 / stepLen + 1.0e-9);
        stepNow[t].store((int)(((kNow % len) + len) % len));
        const long ka = (long)std::floor(p0 / stepLen) - 2, kb = (long)std::floor(p1 / stepLen) + 1;
        for (long k = ka; k <= kb; ++k) {
            const int i = (int)(((k % len) + len) % len);
            const Step &s = ts.s[i];
            if (s.type == TRIG_NONE)
                continue;
            double tm = (double)k * stepLen + (double)s.micro / 24.0 * stepLen;
            if ((k & 1) && s.swing)
                tm += (swing - 0.5) * 2.0 * stepLen;
            if (tm >= segLimit)
                continue;
            if (tm >= p0 && tm < p1)
                evs.push_back({std::min(n - 1, (int)((tm - p0) / bps)), t, i, k, 1.0f, false});
            if (s.type == TRIG_NOTE && s.retrig) {
                const double every = 4.0 / RTR_RATES[std::min<int>(s.rtrRate, 16)];
                const double span = std::max(1, (int)s.rtrLen) * 0.25 * stepLen;
                for (int j = 1; j < 512 && j * every < span; ++j) {
                    const double tj = tm + j * every;
                    if (tj >= p1)
                        break;
                    if (tj < p0)
                        continue;
                    const float curve = 1.0f + (float)s.rtrVel / 127.0f * (float)(j * every / span);
                    evs.push_back({std::min(n - 1, (int)((tj - p0) / bps)), t, i, k, std::max(0.05f, std::min(2.0f, curve)), true});
                }
            }
        }
    }
    wasPlaying = true;
    sortEvents();
}

void Engine::fire(int track, int stepI, long k, float curve, bool retrig)
{
    const Step &s = pat[patIndex.load()].t[track].s[stepI];
    if (muteMask.load() & (1u << track))
        return;
    if (k == recK[track] && stepI == recI[track])   /* (just played in by hand) */
        return;
    if (retrig) {
        if (!(rtOk[track] && rtK[track] == k))
            return;
    } else {
        lastK[track] = k;
        const bool ok = condTrue(track, s, k);
        rtOk[track] = ok, rtK[track] = k;
        if (!ok)
            return;
    }
    if (s.mute)
        return;
    if (s.type == TRIG_LOCK) {
        for (float &l : lockNow[track])
            l = NaN;
        for (const auto &l : s.lock)
            if (l.p < NLOCKABLE)
                lockNow[track][l.p] = l.v;
        for (auto &sl : voice)
            if (sl.v.active() && sl.track == track)
                std::memcpy(sl.lock, lockNow[track], sizeof sl.lock);
        if (s.slide && !retrig)
            startSlide(track, stepI);
        return;
    }
    float vel = s.vel == 255 ? tp(track, TP_T_VEL) : (float)s.vel / 127.0f;
    if (retrig)
        vel *= curve;
    if (s.accent)
        vel *= 1.0f + gp(G_ACCENT) * 0.6f;
    const int note = s.note == 255 ? (int)std::lround(tp(track, TP_T_NOTE) * 127.0f) : (int)s.note;
    const float lenIdx = s.len == 255 ? tp(track, TP_T_LEN) : (float)s.len / 127.0f;
    const double stepLen = 0.25 / SPEED_VALUES[std::min<int>(pat[patIndex.load()].t[track].speed, 6)];
    /* LEN: 1/8 step .. 128 steps (the top: as long as 128 steps, "INF" in all but name) */
    const float lenSec = (float)(0.125 * std::pow(2.0, lenIdx * 10.0) * stepLen * 60.0 / lastBpm);
    if (arpOn(track)) {   /* the arpeggiator plays it, as long as its length */
        arpAdd(track, note, std::min(1.0f, vel), arpQNow + lenSec * lastBpm / 60.0);
        return;
    }
    start(track, note, std::min(1.0f, vel), lenSec, &s);
    if (s.slide && !retrig)
        startSlide(track, stepI);
}

void Engine::startSlide(int track, int stepI)
{
    const TrackSeq &ts = pat[patIndex.load()].t[track];
    const int len = std::max<int>(1, ts.length);
    int d = 1;
    for (; d < len; ++d)
        if (ts.s[(stepI + d) % len].type != TRIG_NONE)
            break;
    const Step &nx = ts.s[(stepI + d) % len];
    const double stepLen = 0.25 / SPEED_VALUES[std::min<int>(ts.speed, 6)];
    for (auto &sl : voice) {
        if (!sl.v.active() || sl.track != track)
            continue;
        sl.slDur = (float)(d * stepLen * 60.0 / lastBpm);
        sl.slT = 0.0f;
        bool any = false;
        for (int p = 0; p < NLOCKABLE; ++p) {
            const float base = tp(track, p);
            const float a = std::isnan(sl.lock[p]) ? base : sl.lock[p];
            const float b = nx.lockOr(p, base);
            sl.slOn[p] = std::fabs(a - b) > 1.0e-6f;
            sl.slA[p] = a, sl.slB[p] = b;
            any = any || sl.slOn[p];
        }
        if (!any)
            sl.slDur = 0.0f;
    }
}

/* ------------------------------------------------------------------------------------------- the voices --- */
int Engine::start(int track, int note, float vel, float lenSec, const Step *s)
{
    const bool mono = tp(track, TP_POLY) < 0.5f;
    const bool riftOs = gp(G_OS) > 0.5f;
    const int pool = riftOs ? NVOICE : NVOICE_STOCK, perTrack = riftOs ? NVOICE_TRACK_RIFT : NVOICE_TRACK;
    int vi = -1;
    if (mono)
        for (int i = 0; i < NVOICE; ++i)
            if (voice[i].v.active() && voice[i].track == track)
                vi = i;
    /* MONO with portamento, the note still held: glide to the new note, no new attack */
    if (vi >= 0 && voice[vi].v.gated() && tp(track, TP_PORT) > 0.003f) {
        Slot &sl = voice[vi];
        sl.glideFrom = sl.v.note, sl.glideTo = (float)note, sl.glideT = 0.0f, sl.glideDur = envT(tp(track, TP_PORT));
        sl.key = note, sl.gateLeft = lenSec > 0.0f ? lenSec : -1.0f;
        if (s) {
            for (float &l : sl.lock)
                l = NaN;
            for (const auto &l : s->lock)
                if (l.p < NLOCKABLE)
                    sl.lock[l.p] = l.v;
        }
        return vi;
    }
    if (vi < 0 && !mono) {   /* a POLY track at its most (16, RIFT 32): its own oldest note goes */
        int n = 0, oldest = -1;
        for (int i = 0; i < NVOICE; ++i)
            if (voice[i].v.active() && voice[i].track == track) {
                ++n;
                if (oldest < 0 || voice[i].order < voice[oldest].order)
                    oldest = i;
            }
        if (n >= perTrack)
            vi = oldest;
    }
    if (vi < 0) {
        for (int i = 0; i < pool && vi < 0; ++i)
            if (!voice[i].v.active())
                vi = i;
        if (vi < 0) {   /* all busy: the oldest released one, else the oldest */
            uint32_t best = UINT32_MAX;
            for (int pass = 0; pass < 2 && vi < 0; ++pass)
                for (int i = 0; i < pool; ++i)
                    if ((pass == 1 || !voice[i].v.gated()) && voice[i].order < best)
                        best = voice[i].order, vi = i;
        }
    }
    Slot &sl = voice[vi];
    sl.track = track, sl.key = note, sl.order = ++order;
    sl.gateLeft = lenSec > 0.0f ? lenSec : -1.0f;
    sl.slDur = 0.0f;
    sl.glideDur = 0.0f, sl.glideTo = (float)note;
    for (float &l : sl.lock)
        l = NaN;
    if (s) {
        for (float &l : lockNow[track])
            l = NaN;
        for (const auto &l : s->lock)
            if (l.p < NLOCKABLE)
                lockNow[track][l.p] = sl.lock[l.p] = l.v;
    }
    for (int l = 0; l < 3; ++l) {
        const int b = TP_L1 + l * 8;
        sl.lfoPh[l] = tp(track, b + L_SPH);
        const float f = bip(tp(track, b + L_FAD));
        sl.lfoFade[l] = f < 0.0f ? 0.0f : 1.0f;
        sl.lfoDone[l] = false;
        float r = 0.0f;
        sl.lfoHeld[l] = lfoWave(choiceIndex(tp(track, b + L_WAV), NWAV), freeLfoPh[track][l], r);
    }
    float k[NLOCKABLE];
    knobsFor(sl, k, 0.0f);
    sl.v.bpm = (float)lastBpm;
    sl.v.start(machineOf(track), choiceIndex(tp(track, TP_FMACH), NFMACH), k, (float)note, vel, (uint32_t)(order * 2654435761u + 1u));
    flash.fetch_or(1u << track);
    idleSamples = 0;
    return vi;
}

void Engine::noteOn(int track, int note, float vel)
{
    if (track < 0 || track >= NTR)
        return;
    if (arpOn(track))
        arpAdd(track, note, vel, -1.0);
    else
        start(track, note, vel, -1.0f, nullptr);
    recNoteOn(track, note, vel);
}

void Engine::noteOff(int track, int note)
{
    if (track >= 0 && track < NTR) {
        recNoteOff(track, note);
        arpRemove(track, note);
    }
    for (auto &sl : voice)
        if (sl.v.active() && sl.track == track && sl.key == note && sl.gateLeft < 0.0f)
            sl.v.release();
}

void Engine::allNotesOff()
{
    for (auto &sl : voice)
        if (sl.v.active())
            sl.v.release();
}

void Engine::panic()
{
    for (auto &sl : voice)
        sl.v.prepare(sr);
    for (auto *b : {&dlyL, &dlyR, &chL, &chR, &preB})
        std::fill(b->begin(), b->end(), 0.0f);
    for (auto &c : rv)
        std::fill(c.b.begin(), c.b.end(), 0.0f), c.lp = 0.0f;
    for (auto &a : ap)
        std::fill(a.begin(), a.end(), 0.0f);
    dlyHL = dlyHR = dlyLL = dlyLR = 0.0f;
    cmpEnv = 0.0f, dcL = dcR = dcXL = dcXR = 0.0f;
    resetLimiter();
}

/* a voice's knobs now: the track's, its locks (and slides), its LFOs */
void Engine::knobsFor(Slot &sl, float *k, float sec)
{
    const int t = sl.track;
    if (sl.slDur > 0.0f) {
        sl.slT += sec;
        const float a = std::min(1.0f, sl.slT / sl.slDur);
        for (int p = 0; p < NLOCKABLE; ++p)
            if (sl.slOn[p])
                sl.lock[p] = sl.slA[p] + (sl.slB[p] - sl.slA[p]) * a;
        if (a >= 1.0f)
            sl.slDur = 0.0f;
    }
    for (int p = 0; p < NLOCKABLE; ++p)
        k[p] = std::isnan(sl.lock[p]) ? tp(t, p) : sl.lock[p];
    k[TP_V0 + VP_F_FRQ] = clamp01(k[TP_V0 + VP_F_FRQ] + cutMod[t].load(std::memory_order_relaxed));
    const double bpm = lastBpm;
    for (int l = 0; l < 3; ++l) {
        const int b = TP_L1 + l * 8;
        const int dst = choiceIndex(tp(t, b + L_DST), NLFODST + 1);
        const float dep = bip(k[b + L_DEP]);
        if (dst == 0 || std::fabs(dep) < 1.0e-4f)
            continue;
        const int mode = choiceIndex(tp(t, b + L_MOD), NLMODE), wav = choiceIndex(tp(t, b + L_WAV), NWAV);
        float val;
        if (mode == LM_FREE) {
            float r = lfoRnd[t][l];
            val = lfoWave(wav, freeLfoPh[t][l], r);
        } else {
            const float spd = bip(k[b + L_SPD]) * 64.0f;
            const float mult = std::exp2((float)choiceIndex(tp(t, b + L_MUL), 12));
            const float hz = spd * mult / 128.0f * (float)bpm / 240.0f;
            if (!sl.lfoDone[l]) {
                sl.lfoPh[l] += hz * sec;
                const float lim = mode == LM_HALF ? 0.5f : 1.0f;
                if ((mode == LM_ONE || mode == LM_HALF) && std::fabs(sl.lfoPh[l] - tp(t, b + L_SPH)) >= lim)
                    sl.lfoDone[l] = true;
                sl.lfoPh[l] -= std::floor(sl.lfoPh[l]);
            }
            float r = lfoRnd[t][l];
            val = mode == LM_HOLD ? sl.lfoHeld[l] : lfoWave(wav, sl.lfoPh[l], r);
            /* FADE: negative fades in, positive fades out (over up to 8 s) */
            const float f = bip(tp(t, b + L_FAD));
            if (std::fabs(f) > 0.01f) {
                const float tt = std::fabs(f) * 8.0f;
                sl.lfoFade[l] = f < 0.0f ? std::min(1.0f, sl.lfoFade[l] + sec / tt) : std::max(0.0f, sl.lfoFade[l] - sec / tt);
                val *= sl.lfoFade[l];
            }
        }
        k[dst - 1] = clamp01(k[dst - 1] + val * dep * 0.5f);
    }
}

/* ------------------------------------------------------------------------------- patterns, chains, the song --- */
double Engine::patQuarters(int p) const
{
    double q = 0.0;
    for (const auto &ts : pat[std::clamp(p, 0, NPAT - 1)].t)
        q = std::max(q, std::max<int>(1, ts.length) * 0.25 / SPEED_VALUES[std::min<int>(ts.speed, 6)]);
    return std::max(q, 0.25);
}

void Engine::queuePattern(int p)
{
    p = std::clamp(p, 0, NPAT - 1);
    if (running)
        patNext.store(p);
    else
        patIndex.store(p), patNext.store(-1);
}

bool Engine::nextPattern()
{
    const int was = patIndex.load();
    int to = was;
    if (songMode.load() && songLen.load() > 0) {
        const int n = songLen.load();
        int sp = std::clamp(songPos.load(), 0, n - 1);
        if (++songRep >= std::max<int>(1, song[sp].reps))
            songRep = 0, sp = (sp + 1) % n;
        songPos.store(sp);
        to = song[sp].pat;
    } else if (const int q = patNext.exchange(-1); q >= 0) {
        to = q;
        for (int i = 0; i < chainLen.load(); ++i)   /* (a pattern of the chain picked: the chain goes on from there) */
            if (chain[i] == q) chainPos = i;
    } else if (chainLen.load() > 1) {
        chainPos = (chainPos + 1) % chainLen.load();
        to = chain[chainPos];
    }
    to = std::clamp(to, 0, NPAT - 1);
    if (to == was)
        return false;
    patIndex.store(to);
    wasPlaying = false;   /* (each track starts again at its first step; 1ST and A:B count from here) */
    return true;
}

/* The transport. A host's position is only roughly the last one plus the block (rounded to ticks, a float, jitter): taken
   as it is, a step on the seam of two blocks plays twice or not at all. So every block starts exactly where the last one
   ended, and small differences are made up over the next blocks; a real jump (a loop, a click in the timeline) is followed. */
void Engine::process(float *L, float *R, int n, const Transport &tr)
{
    if (n <= 0)
        return;
    if (!tr.playing) {
        running = false;
        processSeg(L, R, n, tr);
        return;
    }
    Transport t = tr;
    t.bpm = std::max(5.0, tr.bpm);
    const double len = t.bpm / 60.0 / sr * n;
    double err = tr.ppq - clock;
    if (!running || std::fabs(err) > 0.03 + 0.25 * len) {
        /* a loop going round goes on exactly where the last block ended, one loop earlier: its first step was played already
           if that block reached past the loop's end, else it plays now. A start a hair past a step plays that step. */
        const double lap = std::round((clock - tr.ppq) * 96.0) / 96.0, grid = std::round(tr.ppq * 96.0) / 96.0;
        if (running)
            clock = std::fabs(clock - lap - tr.ppq) < 0.002 ? clock - lap : tr.ppq;
        else
            clock = std::fabs(tr.ppq - grid) < 0.002 ? grid : tr.ppq;
        err = tr.ppq - clock;
    }
    t.ppq = clock;
    t.end = clock = clock + len + std::clamp(err * std::min(1.0, n / (0.05 * sr)), -0.5 * len, 0.5 * len);
    play(L, R, n, t);
}

void Engine::play(float *L, float *R, int n, const Transport &tr)
{
    if (!running) {   /* starting: the song from its top, else on the pattern grid (a host can start mid-song) */
        running = true, songRep = 0, chainPos = 0;
        if (songMode.load() && songLen.load() > 0) {
            songPos.store(0);
            patIndex.store(song[0].pat);
            patStart = tr.ppq;
        } else {
            if (const int q = patNext.exchange(-1); q >= 0) patIndex.store(q);
            const double Q = patQuarters(patIndex.load());
            patStart = std::floor(tr.ppq / Q + 1.0e-9) * Q;
        }
        loopEnd = patStart + patQuarters(patIndex.load());
        wasPlaying = false;
    }
    if (tr.ppq < patStart - 1.0e-6 || tr.ppq > loopEnd + 1.0) {   /* (the host jumped) */
        const double Q = patQuarters(patIndex.load());
        patStart = std::floor(tr.ppq / Q + 1.0e-9) * Q, loopEnd = patStart + Q;
        wasPlaying = false;
    }
    if (tr.end > loopEnd) {   /* a loop of the pattern ends in this block: maybe another pattern from here */
        const bool change = songMode.load() || patNext.load() >= 0 || chainLen.load() > 1;
        const double end = std::max(loopEnd, tr.ppq);
        const int at = std::clamp((int)std::lround((end - tr.ppq) / (tr.end - tr.ppq) * n), 0, n);
        Transport a = tr, b = tr;
        a.end = b.ppq = end;
        if (at > 0) {
            segLimit = change ? loopEnd - patStart : 1.0e18;   /* (the old pattern plays nothing past its end) */
            processSeg(L, R, at, a);
            segLimit = 1.0e18;
        }
        const double was = loopEnd;
        if (nextPattern())
            patStart = was;
        loopEnd = was + patQuarters(patIndex.load());
        if (at < n)
            play(L + at, R + at, n - at, b);
        else
            clock = end;   /* (the rest, less than a sample, belongs to the next block) */
        return;
    }
    processSeg(L, R, n, tr);
}

/* ------------------------------------------------------------------------------------------- LIVE RECORDING --- */
bool Engine::recStep(int track, double &stepLen, long &k, int &micro) const
{
    if (!recArm.load() || !running)
        return false;
    const TrackSeq &ts = pat[patIndex.load()].t[track];
    stepLen = 0.25 / SPEED_VALUES[std::min<int>(ts.speed, 6)];
    const double kf = (ppqEnd - patStart) / stepLen;
    k = (long)std::floor(kf + 0.5);
    micro = std::clamp((int)std::lround((kf - (double)k) * 24.0), -23, 23);
    return true;
}

void Engine::recNoteOn(int track, int note, float vel)
{
    double stepLen;
    long k;
    int micro;
    if (!recStep(track, stepLen, k, micro))
        return;
    TrackSeq &ts = pat[patIndex.load()].t[track];
    const int len = std::max<int>(1, ts.length), i = (int)(((k % len) + len) % len);
    Step &st = ts.s[i];
    st.type = TRIG_NOTE, st.note = (uint8_t)std::clamp(note, 0, 127), st.vel = (uint8_t)std::clamp((int)std::lround(vel * 127.0f), 1, 127);
    st.micro = (int8_t)(recQuantize.load() ? 0 : micro);
    st.cond = C_NONE;
    recHeld[track][note & 127] = {i, ppqEnd};
    recK[track] = k, recI[track] = i;   /* (it already sounds: the sequencer does not play it again on this pass) */
}

void Engine::recNoteOff(int track, int note)
{
    RecHeld &h = recHeld[track][note & 127];
    if (h.step < 0)
        return;
    double stepLen;
    long k;
    int micro;
    if (recStep(track, stepLen, k, micro)) {   /* the length held, as LEN (1/8 step .. 128 steps) */
        const double steps = std::max(0.125, (ppqEnd - h.at) / stepLen);
        const float idx = (float)(std::log2(steps / 0.125) / 10.0);
        pat[patIndex.load()].t[track].s[h.step].len = (uint8_t)std::clamp((int)std::lround(idx * 127.0f), 0, 127);
    }
    h.step = -1;
}

void Engine::recLock(int track, int p, float v)
{
    double stepLen;
    long k;
    int micro;
    if (track < 0 || track >= NTR || p < 0 || p >= NLOCKABLE || !recStep(track, stepLen, k, micro))
        return;
    TrackSeq &ts = pat[patIndex.load()].t[track];
    const int len = std::max<int>(1, ts.length), i = (int)(((k % len) + len) % len);
    Step &st = ts.s[i];
    if (st.type == TRIG_NONE)
        st.type = TRIG_LOCK;   /* a trigless lock */
    st.setLock(p, v);
}

/* ------------------------------------------------------------------------------------------- the arpeggiator --- */
void Engine::arpAdd(int t, int note, float vel, double until)
{
    Arp &a = arp[t];
    for (int i = 0; i < a.n; ++i)
        if (a.note[i] == note) {   /* (held again: its time renewed) */
            a.until[i] = until;
            return;
        }
    if (a.n == 0) {   /* the first note: at once when stopped, on the grid while the pattern plays */
        a.idx = 0, a.step = 0, a.dir = 1;
        const double div = ARP_SPD_Q[choiceIndex(tp(t, TP_ARP_SPD), NARPSPD)];
        a.next = running ? std::ceil(arpQNow / div - 1.0e-6) * div : arpQNow;
    }
    if (a.n < 16)
        a.note[a.n] = note, a.until[a.n] = until, ++a.n;
    a.vel = vel;
}

void Engine::arpRemove(int t, int note)
{
    Arp &a = arp[t];
    for (int i = 0; i < a.n; ++i)
        if (a.note[i] == note && a.until[i] < 0.0) {
            for (int j = i; j + 1 < a.n; ++j)
                a.note[j] = a.note[j + 1], a.until[j] = a.until[j + 1];
            --a.n;
            return;
        }
}

void Engine::arpTick(int t)
{
    Arp &a = arp[t];
    for (int i = 0; i < a.n;)   /* the sequencer's notes past their length go */
        if (a.until[i] >= 0.0 && a.until[i] <= arpQNow + 1.0e-9) {
            for (int j = i; j + 1 < a.n; ++j)
                a.note[j] = a.note[j + 1], a.until[j] = a.until[j + 1];
            --a.n;
        } else
            ++i;
    if (a.n == 0)
        return;
    const int mode = choiceIndex(tp(t, TP_ARP_MODE), NAMODE), rng = choiceIndex(tp(t, TP_ARP_RNG), 4) + 1;
    int base[16];
    for (int i = 0; i < a.n; ++i)
        base[i] = a.note[i];
    if (mode != AM_TRUE)
        std::sort(base, base + a.n);
    int seq[64], m = 0;   /* the notes over the octaves */
    for (int o = 0; o < rng; ++o)
        for (int i = 0; i < a.n; ++i)
            seq[m++] = base[i] + 12 * o;
    int pick;
    switch (mode) {
    case AM_DOWN: pick = m - 1 - (a.idx % m); ++a.idx; break;
    case AM_CYCLE: {   /* up, then down, the ends once */
        const int period = std::max(1, 2 * m - 2), ph = a.idx % period;
        pick = ph < m ? ph : period - ph;
        ++a.idx;
        break;
    }
    case AM_SHUF: {   /* each round every note once, in a new order */
        const int ph = a.idx % m;
        if (ph == 0) {
            for (int i = 0; i < m; ++i)
                a.order[i] = i;
            for (int i = m - 1; i > 0; --i)
                std::swap(a.order[i], a.order[(int)(rand01() * (float)(i + 1)) % (i + 1)]);
        }
        pick = a.order[std::min(ph, 63)];
        ++a.idx;
        break;
    }
    case AM_RAND: pick = (int)(rand01() * (float)m) % m; break;
    default: pick = a.idx % m; ++a.idx; break;   /* TRUE (as played), UP */
    }
    const int len = choiceIndex(tp(t, TP_ARP_LEN), 16) + 1;
    const int note = std::clamp(seq[pick] + arpOffset(tp(t, TP_ARP_OFS0 + a.step % len)), 0, 127);
    ++a.step;
    const double div = ARP_SPD_Q[choiceIndex(tp(t, TP_ARP_SPD), NARPSPD)];
    const float nlen = 0.05f + 0.95f * tp(t, TP_ARP_NLEN);
    start(t, note, a.vel, (float)(div * nlen * 60.0 / lastBpm), nullptr);
}

void Engine::arpSchedule(int n, const Transport &tr)
{
    const double q0 = tr.playing ? tr.ppq : arpClock, q1 = tr.playing ? tr.end : q0 + std::max(20.0, tr.bpm) / 60.0 / sr * n;
    const double bps = std::max(1.0e-12, (q1 - q0) / n);
    for (int t = 0; t < NTR; ++t) {
        Arp &a = arp[t];
        if (!arpOn(t)) {
            a.n = 0;
            continue;
        }
        if (a.n == 0)
            continue;
        const double div = ARP_SPD_Q[choiceIndex(tp(t, TP_ARP_SPD), NARPSPD)];
        if (a.next < q0 - div || a.next > q1 + 4.0 * div)   /* (the clock jumped: back on the grid) */
            a.next = tr.playing ? std::ceil(q0 / div - 1.0e-6) * div : q0;
        for (int g = 0; g < 64 && a.next < q1; ++g, a.next += div)
            if (a.next >= q0 - 1.0e-9)
                evs.push_back({std::min(n - 1, (int)std::max(0.0, (a.next - q0) / bps)), t, -1, 0, 1.0f, false});
    }
    if (!tr.playing)
        arpClock = q1;
    arpQNow = q0;
}

void Engine::processSeg(float *L, float *R, int n, const Transport &tr)
{
    ppqEnd = tr.playing ? tr.end : tr.ppq;
    lastBpm = std::max(20.0, tr.bpm);
    schedule(n, tr);
    arpSchedule(n, tr);
    sortEvents();
    const double arpQ0 = arpQNow, arpBps = lastBpm / 60.0 / sr;
    std::memset(L, 0, sizeof(float) * (size_t)n);
    std::memset(R, 0, sizeof(float) * (size_t)n);
    size_t ei = 0;
    float vL[CHUNK], vR[CHUNK];
    float trackPeak[NTR] = {};
    for (int pos = 0; pos < n;) {
        while (ei < evs.size() && evs[ei].pos <= pos) {
            arpQNow = arpQ0 + evs[ei].pos * arpBps;
            if (evs[ei].step < 0)
                arpTick(evs[ei].track);
            else
                fire(evs[ei].track, evs[ei].step, evs[ei].k, evs[ei].curve, evs[ei].retrig);
            ++ei;
        }
        int c = std::min(CHUNK, n - pos);
        if (ei < evs.size())
            c = std::max(1, std::min(c, evs[ei].pos - pos));
        const float sec = (float)c / sr;
        /* the free-running LFOs (one phase per track and LFO) */
        for (int t = 0; t < NTR; ++t)
            for (int l = 0; l < 3; ++l) {
                const int b = TP_L1 + l * 8;
                const float spd = bip(tp(t, b + L_SPD)) * 64.0f, mult = std::exp2((float)choiceIndex(tp(t, b + L_MUL), 12));
                float &ph = freeLfoPh[t][l];
                ph += spd * mult / 128.0f * (float)lastBpm / 240.0f * sec;
                if (ph >= 1.0f || ph < 0.0f) {
                    ph -= std::floor(ph);
                    lfoSeed = lfoSeed * 1664525u + 1013904223u;
                    lfoRnd[t][l] = (float)(int32_t)lfoSeed / 2147483648.0f;
                }
            }
        for (int ch = 0; ch < 2; ++ch) {
            std::fill(bD[ch].begin(), bD[ch].begin() + c, 0.0f);
            std::fill(bR[ch].begin(), bR[ch].begin() + c, 0.0f);
            std::fill(bC[ch].begin(), bC[ch].begin() + c, 0.0f);
        }
        bool any = false;
        for (auto &sl : voice) {
            if (!sl.v.active())
                continue;
            any = true;
            float k[NLOCKABLE];
            knobsFor(sl, k, sec);
            if (sl.glideDur > 0.0f) {
                sl.glideT += sec;
                const float a = std::min(1.0f, sl.glideT / sl.glideDur);
                sl.v.note = sl.glideFrom + (sl.glideTo - sl.glideFrom) * a;
                if (a >= 1.0f)
                    sl.glideDur = 0.0f;
            }
            sl.v.setKnobs(k);
            std::memset(vL, 0, sizeof(float) * (size_t)c);
            std::memset(vR, 0, sizeof(float) * (size_t)c);
            sl.v.render(vL, vR, c);
            const float sd = k[TP_S_DEL] * k[TP_S_DEL], sv = k[TP_S_REV] * k[TP_S_REV], sc = k[TP_S_CHR] * k[TP_S_CHR];
            float pk = 0.0f;
            for (int i = 0; i < c; ++i) {
                L[pos + i] += vL[i], R[pos + i] += vR[i];
                bD[0][(size_t)i] += vL[i] * sd, bD[1][(size_t)i] += vR[i] * sd;
                bR[0][(size_t)i] += vL[i] * sv, bR[1][(size_t)i] += vR[i] * sv;
                bC[0][(size_t)i] += vL[i] * sc, bC[1][(size_t)i] += vR[i] * sc;
                pk = std::max(pk, std::fabs(vL[i]) + std::fabs(vR[i]));
            }
            trackPeak[sl.track] = std::max(trackPeak[sl.track], pk * 0.5f);
            if (sl.gateLeft >= 0.0f) {
                sl.gateLeft -= sec;
                if (sl.gateLeft <= 0.0f && sl.v.gated())
                    sl.v.release(), sl.gateLeft = -2.0f;
            }
        }
        idleSamples = any ? 0 : idleSamples + c;
        if (!idle())
            fxBlock(L + pos, R + pos, c, lastBpm);
        pos += c;
    }
    float mp = 0.0f;
    for (int i = 0; i < n; ++i)
        mp = std::max(mp, std::max(std::fabs(L[i]), std::fabs(R[i])));
    mainLevel.store(std::max(mp, mainLevel.load() * 0.9f));
    for (int t = 0; t < NTR; ++t)
        level[t].store(std::max(trackPeak[t], level[t].load() * 0.9f));
}

/* the send effects, the compressor, the master overdrive and the ear guard, on L/R (the dry mix) */
void Engine::fxBlock(float *L, float *R, int n, double bpm)
{
    /* the chorus: two modulated delays, its sends to the delay and the reverb */
    const float tChDep = gp(G_CHR_DEP), chSpd = 0.05f + 4.0f * gp(G_CHR_SPD) * gp(G_CHR_SPD), chWid = gp(G_CHR_WID);
    const float chHp = lpA(freqKnob(gp(G_CHR_HPF)), sr), tChVol = gp(G_CHR_VOL) / 0.79f;
    const float chToD = gp(G_CHR_DEL), chToR = gp(G_CHR_REV);
    const int chN = (int)chL.size();
    /* the delay: TIME in 128th notes */
    const float dTime = std::clamp((1.0f + gp(G_DLY_TIM) * 127.0f) * (float)(60.0 / bpm) / 32.0f * sr, 4.0f, (float)dlyL.size() - 4.0f);
    if (dlyTime < 0.0f)
        dlyTime = dTime;
    const float fdb = gp(G_DLY_FDB) * 1.05f, hpA = lpA(freqKnob(gp(G_DLY_HPF)), sr), lpAa = lpA(freqKnob(gp(G_DLY_LPF)), sr);
    const bool pp = gp(G_DLY_PP) > 0.5f;
    const float dWid = gp(G_DLY_WID), tDVol = gp(G_DLY_VOL) / 0.79f, dToR = gp(G_DLY_REV);
    const int dN = (int)dlyL.size();
    /* the reverb */
    const float rDec = 0.7f + 0.29f * gp(G_REV_DEC), rDamp = 1.0f - lpA(freqKnob(gp(G_REV_LPF)), sr) * 0.9f;
    const float rHp = lpA(freqKnob(gp(G_REV_HPF)), sr), tRVol = gp(G_REV_VOL) / 0.79f;
    const float shA = lpA(freqKnob(gp(G_REV_FRQ)), sr), tShG = std::exp2((gp(G_REV_GAI) - 0.5f) * 4.0f) - 1.0f;
    const int pre = std::min((int)preB.size() - 1, (int)(gp(G_REV_PRE) * 0.5f * sr));
    const int pN = (int)preB.size();
    /* the compressor */
    const float tThr = std::pow(10.0f, (-40.0f + 40.0f * gp(G_CMP_THR)) / 20.0f), ratio = 1.0f + 19.0f * gp(G_CMP_RAT) * gp(G_CMP_RAT);
    const float cA = std::exp(-1.0f / ((0.0001f + 0.03f * gp(G_CMP_ATK)) * sr)), cR = std::exp(-1.0f / ((0.05f + 1.0f * gp(G_CMP_REL)) * sr));
    const float tMup = std::pow(10.0f, 24.0f * gp(G_CMP_MUP) / 20.0f), cMix = gp(G_CMP_MIX), tCVol = gp(G_CMP_VOL) / 0.79f;
    const float od = gp(G_OVERDRIVE), odG = 1.0f + od * od * 12.0f;
    const float tVol = std::pow(gp(G_VOLUME) / 0.79f, 2.0f);
    const float lim = 0.7079f;   /* -3 dBFS */
    const float limRel = 1.0f / (0.9f * sr);
    /* the levels and depths, ramped over the block: turned or automated, they move without steps */
    const float to[9] = {tVol, tChVol, tCVol, tMup, tThr, tRVol, tShG, tDVol, tChDep};
    float st[9];
    for (int j = 0; j < 9; ++j) {
        if (!fxRampOn)
            fxRamp[j] = to[j];
        st[j] = (to[j] - fxRamp[j]) / (float)n;
    }
    fxRampOn = true;
    const float &mVol = fxRamp[0], &chVol = fxRamp[1], &cVol = fxRamp[2], &mup = fxRamp[3], &thr = fxRamp[4], &rVol = fxRamp[5], &shG = fxRamp[6], &dVol = fxRamp[7], &chDep = fxRamp[8];
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < 9; ++j)
            fxRamp[j] += st[j];
        /* chorus */
        float cl = bC[0][(size_t)i], cr = bC[1][(size_t)i];
        dcXL += (cl - dcXL) * chHp, dcXR += (cr - dcXR) * chHp;
        cl -= dcXL, cr -= dcXR;
        chL[(size_t)chW] = cl, chR[(size_t)chW] = cr;
        chPh += chSpd / sr;
        if (chPh >= 1.0f)
            chPh -= 1.0f;
        auto tap = [&](std::vector<float> &b, float d) {
            float rp = (float)chW - d;
            while (rp < 0.0f)
                rp += (float)chN;
            const int a = (int)rp;
            const float f = rp - (float)a;
            return b[(size_t)(a % chN)] * (1.0f - f) + b[(size_t)((a + 1) % chN)] * f;   /* (a hair below 0 rounds up to chN) */
        };
        const float m1 = std::sin(TWO_PI * chPh), m2 = std::sin(TWO_PI * (chPh + 0.25f * chWid + 0.25f));
        const float oL = tap(chL, (0.007f + 0.012f * chDep * (0.5f + 0.5f * m1)) * sr) * chVol;
        const float oR = tap(chR, (0.007f + 0.012f * chDep * (0.5f + 0.5f * m2)) * sr) * chVol;
        chW = (chW + 1) % chN;
        /* delay */
        float inL = bD[0][(size_t)i] + oL * chToD, inR = bD[1][(size_t)i] + oR * chToD;
        const float mid = (inL + inR) * 0.5f;
        inL = mid + (inL - mid) * dWid, inR = mid + (inR - mid) * dWid;
        const float dGain = swtd_dl_move(&dlyTime, &dlyDip, dTime, 0.0005f, 1.0f, sr);   /* (a jump dips and is there: no chirp, no bent echo) */
        float rp = (float)dlyW - dlyTime;
        while (rp < 0.0f)
            rp += (float)dN;
        const int a = (int)rp % dN;
        const float fr = rp - std::floor(rp);
        float yl = (dlyL[(size_t)a] * (1.0f - fr) + dlyL[(size_t)((a + 1) % dN)] * fr) * dGain;
        float yr = (dlyR[(size_t)a] * (1.0f - fr) + dlyR[(size_t)((a + 1) % dN)] * fr) * dGain;
        dlyLL += (yl - dlyLL) * lpAa, dlyLR += (yr - dlyLR) * lpAa;
        dlyHL += (dlyLL - dlyHL) * hpA, dlyHR += (dlyLR - dlyHR) * hpA;
        const float fl = std::tanh(dlyLL - dlyHL), frr = std::tanh(dlyLR - dlyHR);
        if (pp) {
            dlyL[(size_t)dlyW] = (inL + inR) * 0.7f + frr * fdb;
            dlyR[(size_t)dlyW] = fl * fdb;
        } else {
            dlyL[(size_t)dlyW] = inL + fl * fdb;
            dlyR[(size_t)dlyW] = inR + frr * fdb;
        }
        dlyW = (dlyW + 1) % dN;
        const float dOutL = yl * dVol, dOutR = yr * dVol;
        /* reverb: a predelay, eight damped combs, two allpasses per side */
        float rin = (bR[0][(size_t)i] + bR[1][(size_t)i]) * 0.5f + (dOutL + dOutR) * 0.5f * dToR + (oL + oR) * 0.5f * chToR;
        preB[(size_t)preW] = rin;
        rin = preB[(size_t)((preW - pre + pN) % pN)];
        preW = (preW + 1) % pN;
        rvHp[0] += (rin - rvHp[0]) * rHp;
        rin = (rin - rvHp[0]) * 0.25f;
        float acc[2] = {};
        for (int c = 0; c < 8; ++c) {
            Comb &cb = rv[c];
            const float y = cb.b[(size_t)cb.w];
            cb.lp = y * (1.0f - rDamp) + cb.lp * rDamp;
            cb.b[(size_t)cb.w] = rin + cb.lp * rDec;
            cb.w = (cb.w + 1) % (int)cb.b.size();
            acc[c & 1] += y;
        }
        for (int s = 0; s < 2; ++s)
            for (int j = 0; j < 2; ++j) {
                auto &b = ap[s * 2 + j];
                int &w = apW[s * 2 + j];
                const float bo = b[(size_t)w];
                const float x = acc[s];
                b[(size_t)w] = x + bo * 0.5f;
                acc[s] = bo - x;
                w = (w + 1) % (int)b.size();
            }
        for (int s = 0; s < 2; ++s) {   /* the shelving: above FREQ up or down by GAIN */
            rvSh[s] += (acc[s] - rvSh[s]) * shA;
            acc[s] = acc[s] + (acc[s] - rvSh[s]) * shG;
        }
        float l = L[i] + oL + dOutL + acc[0] * rVol, r = R[i] + oR + dOutR + acc[1] * rVol;
        /* compressor */
        const float lvl = std::max(std::fabs(l), std::fabs(r));
        cmpEnv = lvl > cmpEnv ? lvl + (cmpEnv - lvl) * cA : lvl + (cmpEnv - lvl) * cR;
        float g = 1.0f;
        if (cmpEnv > thr)
            g = std::pow(cmpEnv / thr, 1.0f / ratio - 1.0f);
        const float cg = (1.0f - cMix + cMix * g * mup) * cVol;
        l *= cg, r *= cg;
        if (od > 0.0f)
            l = std::tanh(l * odG) / std::sqrt(odG), r = std::tanh(r * odG) / std::sqrt(odG);
        l *= mVol, r *= mVol;
        /* the ear guard: no DC, no NaN, never above -3 dBFS */
        dcL += (l - dcL) * 0.0001f, dcR += (r - dcR) * 0.0001f;
        l -= dcL, r -= dcR;
        if (!std::isfinite(l) || !std::isfinite(r)) {
            panic();
            l = r = 0.0f;
        }
        /* it looks ahead: the gain is down, smoothly, before the peak leaves; it holds, then comes back over 0.9 s */
        const float need = std::min(1.0f, lim / std::max(1.0e-6f, std::max(std::fabs(l), std::fabs(r))));
        if (need < limGain + 0.02f)
            limHold = limN + (int)(0.15f * sr);
        if (need < limGain)
            limGain = need;
        else if (limHold > 0)
            --limHold;
        else
            limGain += (1.0f - limGain) * limRel;
        const size_t w = (size_t)limW;
        limSum += (double)limGain - (double)limG[w];
        limG[w] = limGain;
        const float dl = limL[w], dr = limR[w], g2 = (float)(limSum / limN);
        limL[w] = l, limR[w] = r;
        limW = (limW + 1) % limN;
        L[i] = std::clamp(dl * g2, -lim, lim), R[i] = std::clamp(dr * g2, -lim, lim);
    }
}
} // namespace td
