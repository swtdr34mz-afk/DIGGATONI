/* SPDX-License-Identifier: AGPL-3.0-or-later (a port of RIFT's JUNCTION; used in DIGGATONI with the author's permission)
 * JUNCTION by de_patterning (De-Pattern/DN2-Rift, src/dnfw/junction/live.py), operation for operation in float32, with
 * RIFT's current settings (RETRIG_FADE, HALF for HAT). Built without FMA contraction. */
#if defined(__clang__)
#pragma clang fp contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#endif
#include "Junction.h"
#include "JunctionTables.h"
#include "RiftMath.h"
#include <cmath>
#include <cstring>

namespace rift
{
namespace junction
{
using namespace rmath;
namespace
{
enum { KICK, SNARE, HAT, CLAP, CYMBAL, TOM };
enum { T_RATE, T_LOSS, T_TH, T_TR, T_JIT, T_DROP, T_PJ, T_HY, T_LEAK, T_INJ, T_PV, T_PF, T_SAT, T_ILEN, T_BIAS, T_MEM };
enum { K_EXP, K_EXPQ, K_EXPP, K_MULQ, K_ADD, K_HYST };
enum { S_TOPO, S_INJ, S_JUNC, S_PICK, S_PITCH, S_RAIL, S_QUAL, S_BEHV };
const float DT = ODT;
const float SQ = F(0.70710678);
const float INV127 = F(1.0) / F(127.0);
const float IDLE = F(2.5e-4), DC_R = F(0.99673);
const float H_IN = F(9.0 / 16.0), H_OUT = F(1.0 / 16.0);
const float OUT_CEIL = F(0.9), OUT_IN = F(1.0) / F(0.9);
const float PCT_PNCH = F(30.0 / 127.0), PCT_PROBE = F(100.0 / 127.0);
const double PI_D = 3.141592653589793;
const float M_HARM[6] = {F(1.0), F(2.0), F(3.0), F(4.0), F(5.0), F(6.0)};
const float M_808[6] = {F(205.3 / 205.3), F(296.9 / 205.3), F(365.3 / 205.3), F(409.3 / 205.3), F(522.7 / 205.3), F(540.0 / 205.3)};
const float M_WIDE[6] = {F(1.0 * 1.0), F(1.4142 * 1.013), F(1.7321 * 0.991), F(2.2361 * 1.021), F(2.9189 * 0.984), F(3.3166 * 1.009)};
const float M_PH0[6] = {F(0.0), F(0.17), F(0.41), F(0.59), F(0.73), F(0.89)};
const float M_BASE = F(400.0), M_GS = F(1.587 / 6.0), M_GN = F(0.7937), M_GB = F(2.38), M_NG = F(0.55);
inline float hpA(double fc) { return F(std::exp(-2.0 * PI_D * fc / 48000.0)); }
inline void bpC(double fc, double q, float &b, float &a1, float &a2)
{
    const double w0 = 2.0 * PI_D * fc / 48000.0, al = std::sin(w0) / (2.0 * q), a0 = 1.0 + al;
    b = F(al / a0), a1 = F(-2.0 * std::cos(w0) / a0), a2 = F((1.0 - al) / a0);
}
const float H_W1 = F(2.0 * 3.141592653589793 * 7500.0 / 48000.0), H_W2 = F(2.0 * 3.141592653589793 * 7000.0 / 48000.0);
const float H_WS = F(2.0 * 3.141592653589793 * 18000.0 / 48000.0);
const float H_TICK = F(0.004);
const float H_ROLL[3] = {F(0.8), F(0.7), F(0.6)}, H_ECHO[3] = {F(0.5), F(0.25), F(0.125)};
const float M_INC_MAX = F(0.499);
const float SN_GB = F(0.2);
const float PK_HZ = F(330.0);
const float PK_RATIO[6] = {F(1.0), F(1.0), F(1.0), F(1.0), F(5.4), F(5.4)};
const float PK_GS = F(0.25), PK_GN = F(0.12), PK_TICK = F(1.5), PK_FAST = F(0.0012), PK_Q2 = F(1.0 / (2.0 * 6.0));
const float PK_HW = F(0.35), PK_GB = F(0.9), CL_GB = F(0.5), CL_FAST = F(0.0045);
const float CL_GAINS[4] = {F(0.75), F(0.9), F(0.8), F(1.0)}, CL_AT[4] = {F(0.0), F(1.0), F(2.1), F(3.3)};
const float CL_TAIL = F(0.45), CL_Q2 = F(1.0 / (2.0 * 1.4));
struct Consts {
    float M_HA1, M_HA2, M_BB, M_BA1, M_BA2, SN_HA1, SN_BB, SN_BA1, SN_BA2, CL_HA1, PK_HA1;
    Consts()
    {
        M_HA1 = hpA(7500.0), M_HA2 = hpA(7000.0);
        bpC(10500.0, 1.2, M_BB, M_BA1, M_BA2);
        SN_HA1 = hpA(1800.0);
        bpC(5200.0, 0.9, SN_BB, SN_BA1, SN_BA2);
        CL_HA1 = hpA(2500.0);
        PK_HA1 = hpA(3000.0);
    }
};
const Consts &K()
{
    static const Consts k;
    return k;
}

inline float qv(int k) { return F(k) * INV127; }
inline float cv(int k) { return (F(k) - F(64.0)) * F(1.0 / 64.0); }
inline int optionN(int k, int n) { return std::min((k * n) >> 7, n - 1); }
float decayF(float t) { return oexpf(F(0.0) - recip(std::max(t, F(1.0e-4)) * F(48000.0))); }
float satF(float x)
{
    if (x >= F(3.0)) return F(1.0);
    if (x <= F(-3.0)) return F(-1.0);
    const float x2 = x * x;
    return (x * (F(27.0) + x2)) * recip(F(27.0) + F(9.0) * x2);
}
inline void bandpass(float fc, float q2, float &bb, float &ba1, float &ba2)
{
    const float t = fc * (F(1.0) / F(48000.0));
    const float sn = sinTurns(t), cs = sinTurns(t + F(0.25));
    const float al = sn * q2, ia = recip(F(1.0) + al);
    bb = al * ia, ba1 = (F(-2.0) * cs) * ia, ba2 = (F(1.0) - al) * ia;
}
}

int typeOf(int knob) { return optionN(std::clamp(knob, 0, 127), 6); }
const char *ctlName(int type, int i)
{
    static const char *const P1[4] = {"TYPE", "TUNE", "PNCH", "DEC"};
    type = std::clamp(type, 0, 5);
    if (i < 4) return P1[i];
    if (i < 8) return OWN_NAMES[type][i - 4];
    if (i < 16) return CIRC_NAMES[type][i - 8];
    if (i < 24) return SHARED_NAMES[i - 16];
    return STRUCT_NAMES[i - 24];
}
int ctlDefault(int i) { return DEFAULTS[i]; }
const char *ctlText(int i, int v)
{
    v = std::clamp(v, 0, 127);
    if (i == 0) return TYPE_NAMES[optionN(v, 6)];
    if (i >= 24 && i < 32) return CHOICE_NAMES[i - 24][optionN(v, NCHOICE[i - 24])];
    return nullptr;
}

void Hit::make(const int *kn, float note, float vel)
{
    const Consts &C = K();
    ti = optionN(kn[0], 6);
    const Type &T = TYPES_T[ti];
    int ch[8];
    for (int i = 0; i < 8; ++i) ch[i] = optionN(kn[24 + i], NCHOICE[i]);
    const Topo &tp = T.topo[ch[S_TOPO]];
    E = ch[S_QUAL] == 1 ? tp.eEco : tp.eNorm;
    N = T.n;
    for (int e = 0; e < E; ++e) ea[e] = tp.ea[e], eb[e] = tp.eb[e];
    const int nb = T.eBase;
    float A[8][E_MAX];   /* rate loss th tr jit drop pj hy, by edge */
    const double *src[7] = {T.rate, T.loss, T.th, T.tr, T.jit, T.drop, T.pj};
    for (int a = 0; a < 7; ++a)
        for (int e = 0; e < E; ++e) A[a][e] = F(src[a][e % nb]);
    int dio[E_MAX];
    for (int e = 0; e < E; ++e) dio[e] = T.diode[e % nb], A[T_HY][e] = F(0.5);
    float B[3][N_MAX];   /* leak inj pv, by node */
    const double *bsrc[3] = {T.leak, T.inj, T.pv};
    const int bn[3] = {T.nLeak, T.nInj, T.nPv};
    for (int a = 0; a < 3; ++a)
        for (int i = 0; i < N_MAX; ++i) B[a][i] = i < bn[a] ? F(bsrc[a][i]) : F(a == 0 ? 1.0 : 0.0);
    float P[5] = {F(T.pf), F(T.sat), F(T.ilen), F(0.0), F(0.0)};   /* pf sat ilen bias mem */
    const int pitch = ch[S_PITCH];
    float semis = F(kn[1]) - F(64.0);
    if (pitch != 1) semis = semis + (F(note) - F(60.0));
    float *rate_ = A[T_RATE];
    if (pitch == 2) {
        const float r0 = rate_[0], ir0 = recip(rate_[0]);
        for (int e = 0; e < E; ++e) rate_[e] = r0 * F(std::max(1, (int)(rate_[e] * ir0 + F(0.5))));
    } else if (pitch == 3)
        for (int e = 0; e < E; ++e) rate_[e] = rate_[e] * oexp2f(F(0.12) * F(e));
    const float tune = oexp2f(semis * F(1.0 / 12.0));
    for (int e = 0; e < E; ++e) rate_[e] = rate_[e] * tune;
    const float pn = qv(kn[2]) - PCT_PNCH;
    const float gInj = oexp2f(F(2.0) * pn);
    P[2] = P[2] * oexp2f(F(-2.0) * pn);
    const float dec = oexp2f(F(3.0) * cv(kn[3]));
    for (int e = 0; e < E; ++e) A[T_LOSS][e] = A[T_LOSS][e] * dec;
    for (int i = 0; i < N_MAX; ++i) B[0][i] = B[0][i] * dec;
    for (int r = 0; r < T.nrows; ++r) {
        const Row &row = T.rows[r];
        const float amt = F(row.amt);
        const int k = kn[row.ci];
        float f;
        switch (row.kind) {
        case K_EXP: f = oexp2f(amt * cv(k)); break;
        case K_EXPQ: f = oexp2f(amt * (qv(k) - F(1.0))); break;
        case K_EXPP: f = oexp2f(amt * (qv(k) - PCT_PROBE)); break;
        case K_MULQ: f = F(1.0) + amt * qv(k); break;
        case K_ADD: f = amt * qv(k); break;
        default: f = F(0.5) - amt * qv(k);
        }
        if (row.tgt >= T_PF) {
            float &p = P[row.tgt - T_PF];
            p = row.kind == K_ADD ? p + f : p * f;
            continue;
        }
        float *xs;
        int len;
        if (row.tgt <= T_HY)
            xs = A[row.tgt], len = E;
        else
            xs = B[row.tgt - T_LEAK], len = N_MAX;
        for (int i = 0; i < len; ++i) {
            if (row.which && !((row.which >> i) & 1)) continue;
            xs[i] = row.kind == K_HYST ? f : (row.kind == K_ADD ? xs[i] + f : xs[i] * f);
        }
    }
    float injA[N_MAX], pvA[N_MAX], pjA[E_MAX];
    std::memcpy(injA, B[1], sizeof injA);
    std::memcpy(pvA, B[2], sizeof pvA);
    std::memcpy(pjA, A[T_PJ], sizeof(float) * E);
    if (ch[S_INJ]) {
        float tot = 0.0f;
        for (int i = 0; i < N; ++i) tot = tot + std::fabs(injA[i]);
        const double *pat = T.injPat[ch[S_INJ] - 1];
        for (int i = 0; i < N_MAX; ++i) injA[i] = F(pat[i]) * tot;
    }
    float *hy = A[T_HY];
    trans = 0;
    switch (ch[S_JUNC]) {
    case 1:
        for (int e = 0; e < E; ++e) dio[e] = 1, hy[e] = F(0.9);
        break;
    case 3:
        for (int e = 0; e < E; ++e) hy[e] = F(0.2);
        break;
    case 4:
        for (int e = 0; e < E; ++e) dio[e] = e % 2;
        break;
    case 2: trans = 1; break;
    default: break;
    }
    const int pick = ch[S_PICK];
    if (pick != 0) {
        float sv = 0.0f;
        for (int i = 0; i < N; ++i) sv = sv + std::fabs(pvA[i]);
        for (int e = 0; e < E; ++e) sv = sv + std::fabs(pjA[e]);
        const float amt = sv + F(0.05);
        for (int i = 0; i < N_MAX; ++i) pvA[i] = 0.0f;
        for (int e = 0; e < E; ++e) pjA[e] = 0.0f;
        if (pick == 1)
            pvA[0] = amt;
        else if (pick == 2)
            pjA[0] = amt;
        else if (pick == 3) {
            pvA[0] = amt * F(0.5);
            pvA[N / 2] = F(0.0) - amt * F(0.5);
        } else if (pick == 4) {
            P[0] = P[0] + F(4.0) * amt;
            pvA[0] = amt * F(0.25);
        } else if (pick == 5)
            pjA[E - 1] = amt;
        else
            for (int i = 0; i < N; ++i) pvA[i] = amt * recip(F(N));
    }
    float *dropA = A[T_DROP], *trA = A[T_TR], *lossA = A[T_LOSS], *jitA = A[T_JIT];
    if (ch[S_RAIL] == 1)
        P[1] = P[1] * F(3.0);
    else if (ch[S_RAIL] == 2)
        for (int e = 0; e < E; ++e) dropA[e] = dropA[e] * F(2.0);
    switch (ch[S_BEHV]) {
    case 1:
        for (int e = 0; e < E; ++e) trA[e] = trA[e] * F(0.25), lossA[e] = lossA[e] * F(1.5);
        break;
    case 2:
        for (int e = 0; e < E; ++e) trA[e] = trA[e] * F(2.0), jitA[e] = jitA[e] + F(0.5);
        break;
    case 3:
        for (int i = 1; i < N_MAX; i += 2) injA[i] = F(0.0) - injA[i];
        break;
    case 4:
        for (int e = 0; e < E; ++e) hy[e] = F(0.05);
        break;
    default: break;
    }
    for (int e = 0; e < E; ++e) {
        rate[e] = rate_[e];
        drop[e] = dropA[e];
        damp[e] = decayF(lossA[e]);
        th[e] = std::max(A[T_TH][e], F(0.0));
        tl[e] = th[e] * hy[e];
        tr[e] = std::min(std::max(trA[e], F(0.0)), F(0.5));
        jit[e] = jitA[e];
        diode[e] = dio[e];
        pj[e] = pjA[e];
    }
    for (int i = 0; i < N; ++i) sh[i] = decayF(B[0][i]);
    for (int i = 0; i < N; ++i) inj[i] = (injA[i] * gInj) * vel;
    const float il = P[2];
    ilen = il < F(2.0) ? 2 : (il > F(480.0) ? 480 : (int)il);
    wInj = F(2.0) * recip(F(ilen));
    hlf = ti == HAT;
    if (hlf) {
        for (int e = 0; e < E; ++e) damp[e] = damp[e] * damp[e], tr[e] = (F(2.0) - tr[e]) * tr[e];
        for (int i = 0; i < N; ++i) sh[i] = sh[i] * sh[i];
        wInj = wInj * F(2.0);
    }
    for (int i = 0; i < N; ++i) pv[i] = pvA[i];
    pf = P[0];
    sat = std::max(P[1], F(0.25));
    nSat = recip(sat);
    bias = P[3], mem = P[4];
    gain = F(T.gain);
    metal = ti == HAT;
    layer = metal, mosc = metal, hold = 1, ns = 0;
    ha1 = C.M_HA1, ha2 = C.M_HA2;
    bb = C.M_BB, ba1 = C.M_BA1, ba2 = C.M_BA2;
    ng = M_NG, hw = F(1.0), bw = F(0.5), gb = M_GB;
    menv0 = F(1.0), fk = 0.0f, sfin = 0.0f;
    for (int i = 0; i < 4; ++i) st[i] = 0, sg[i] = 0.0f;
    if (ti == SNARE && kn[7] > 96) {
        const float amt = (F(kn[7]) - F(96.0)) * F(1.0 / 31.0);
        layer = true;
        mgs = 0.0f, mgn = amt * vel;
        const float qd = qv(kn[3]);
        mk = decayF(F(0.022) * oexp2f(F(4.4919) * qd));
        hold = 1 + (int)(F(5.0) * (amt * amt) + F(0.5));
        ha1 = C.SN_HA1, ha2 = F(1.0);
        bb = C.SN_BB, ba1 = C.SN_BA1, ba2 = C.SN_BA2;
        ng = F(1.0), hw = F(0.8), bw = F(0.9), gb = SN_GB;
    }
    if (ti == CLAP && kn[5] > 64) {
        const float amt = (F(kn[5]) - F(64.0)) * F(1.0 / 63.0);
        layer = true;
        mgs = 0.0f, mgn = amt * vel;
        const float qc = qv(kn[4]), qt = qv(kn[7]), qd = qv(kn[3]);
        const float sp = (F(0.0004) + F(0.016) * (qc * qc)) * F(48000.0);
        ns = 4;
        for (int i = 0; i < 4; ++i) st[i] = (int)(sp * CL_AT[i]), sg[i] = CL_GAINS[i];
        sfin = CL_TAIL;
        fk = decayF(CL_FAST);
        mk = decayF((F(0.02) + F(0.25) * (qt * qt)) + F(0.1) * qd);
        menv0 = 0.0f;
        const float fc = F(1150.0) * oexp2f((F(kn[1]) - F(64.0)) * F(1.0 / 40.0));
        bandpass(fc, CL_Q2, bb, ba1, ba2);
        ha1 = C.CL_HA1, ha2 = F(1.0);
        ng = F(1.0), hw = F(0.25), bw = F(1.6), gb = CL_GB;
    }
    if (ti == CYMBAL && kn[7] > 96) {
        const float amt = (F(kn[7]) - F(96.0)) * F(1.0 / 31.0);
        layer = true, mosc = true;
        const float fc = PK_HZ * oexp2f(semis * F(1.0 / 12.0) - (F(kn[1]) - F(64.0)) * F(1.0 / 24.0));
        const float inc = fc * (F(1.0) / F(48000.0));
        for (int i = 0; i < M_OSC; ++i) minc[i] = std::min(inc * PK_RATIO[i], M_INC_MAX);
        mgs = (amt * vel) * PK_GS, mgn = (amt * vel) * PK_GN;
        const float qd = qv(kn[3]);
        mk = decayF(F(0.05) + F(0.3) * (qd * qd));
        ns = 1;
        st[0] = 0, st[1] = st[2] = st[3] = -1;
        sg[0] = PK_TICK, sg[1] = sg[2] = sg[3] = 0.0f;
        fk = decayF(PK_FAST);
        bandpass(fc, PK_Q2, bb, ba1, ba2);
        ha1 = C.PK_HA1, ha2 = F(1.0);
        ng = F(1.0), hw = PK_HW, bw = F(1.0), gb = PK_GB;
    }
    slw = msw = dw = rmx = 0.0f, crush = 1, qn = M_OSC, qa = qg = 0.0f;
    if (metal) {
        const float dz = qv(kn[7]);
        float ra[M_OSC];
        for (int i = 0; i < M_OSC; ++i) {
            if (dz < F(0.5)) {
                const float a = dz * F(2.0);
                ra[i] = M_HARM[i] * (F(1.0) - a) + M_808[i] * a;
            } else {
                const float a = (dz - F(0.5)) * F(2.0);
                ra[i] = M_808[i] * (F(1.0) - a) + M_WIDE[i] * a;
            }
        }
        if (kn[16] > 64) {
            const float sq_ = (F(kn[16]) - F(64.0)) * F(3.0 / 63.0);
            for (float &r : ra) r = r * (F(1.0) + (r - F(1.0)) * sq_);
        }
        if (kn[21] != 0) {
            const float ly = oexp2f(qv(kn[21]) * F(-2.0));
            for (int i = 0; i < 3; ++i) ra[i] = ra[i] * ly;
            dw = qv(kn[21]) * F(1.5);
        }
        const float hz = M_BASE * tune;
        for (int i = 0; i < M_OSC; ++i) minc[i] = std::min((hz * ra[i]) * (F(1.0) / F(48000.0)), M_INC_MAX);
        if (kn[16] < 64) {
            const int nq = 1 + (int)(F(kn[16]) * F(5.0 / 64.0));
            for (int i = 0; i < M_OSC; ++i) {
                if (i >= nq) minc[i] = 0.0f;
                mph[i] = i < nq ? F(0.0) : F(0.5);
            }
            qn = nq;
            qa = F((double)(M_OSC - nq));
            qg = F(6.0) * recip(F((double)nq));
        }
        if (kn[13] != 0) rmx = qv(kn[13]);
        const float op = qv(kn[4]);
        float tau = (F(0.02) + F(0.4) * (op * op)) * oexp2f(cv(kn[3]));
        if (kn[14] != 127) {
            const float lq = qv(kn[14]);
            tau = tau * (F(0.04) + F(0.96) * (lq * lq));
        }
        mk = decayF(tau);
        mgs = (qv(kn[6]) * vel) * M_GS;
        mgn = (qv(kn[5]) * vel) * M_GN;
        if (kn[8] != 0) {
            const float aq = qv(kn[8]);
            crush = 2 + (int)(F(38.0) * (aq * aq) + F(0.5));
        }
        if (kn[9] != 64 || kn[10] != 64) {
            const float fc = std::min(F(10500.0) * oexp2f((F(kn[9]) - F(64.0)) * F(1.0 / 16.0)), F(18000.0));
            float q2 = F(1.0 / 2.4) * oexp2f((F(64.0) - F(kn[10])) * F(1.0 / 16.0));
            q2 = std::min(std::max(q2, F(1.0 / 32.0)), F(2.0));
            bandpass(fc, q2, bb, ba1, ba2);
        }
        if (kn[11] != 0) {
            const float b = oexp2f(qv(kn[11]) * F(-6.0));
            ha1 = oexpf(F(0.0) - H_W1 * b);
            ha2 = oexpf(F(0.0) - H_W2 * b);
        }
        if (kn[12] != 64) bw = F(0.5) * oexp2f((F(kn[12]) - F(64.0)) * F(1.0 / 12.0));
        if (kn[15] != 100) ng = M_NG * oexp2f((F(kn[15]) - F(100.0)) * F(1.0 / 5.0));
        if (kn[23] != 0) gb = gb * oexp2f(qv(kn[23]) * F(5.0));
        const bool tick = kn[17] != 0, rep = kn[18] != 64;
        if (tick || rep) {
            ns = rep ? 4 : 1;
            st[0] = 0, st[1] = st[2] = st[3] = -1;
            for (float &g : sg) g = 0.0f;
            if (tick) sg[0] = qv(kn[17]) * F(16.0);
            fk = decayF(H_TICK);
            if (rep) {
                float sp;
                const float *g;
                if (kn[18] > 64) {
                    sp = F(0.06) * oexp2f((F(64.0) - F(kn[18])) * F(1.0 / 19.0));
                    g = H_ROLL;
                } else {
                    sp = F(0.08) + F(0.17) * (F(1.0) - F(kn[18]) * F(1.0 / 64.0));
                    g = H_ECHO;
                }
                sp = sp * F(48000.0);
                for (int i = 1; i < 4; ++i) st[i] = (int)(sp * F((double)i)), sg[i] = g[i - 1];
                fk = mk;
            }
        }
        if (kn[19] != 0) slw = F(1.0) - oexpf(F(0.0) - H_WS * oexp2f(qv(kn[19]) * F(-6.5)));
        if (kn[20] != 64) msw = oexp2f(cv(kn[20]) * F(0.04));
    }
}

void Voice::trigger(const int *kn, float note, float vel)
{
    h.make(kn, note, vel);
    const float keep = h.mem;
    for (int i = 0; i < N_MAX; ++i) v[i] = i < h.N ? v[i] * keep : F(0.0);
    for (int e = 0; e < E_MAX; ++e) j[e] = e < h.E ? j[e] * keep : F(0.0);
    if (h.bias != F(0.0)) v[0] = v[0] + h.bias;
    for (int &c : cond) c = 0;
    on = true, n = 0, e0 = 0.0f;
    for (int e = 0; e < E_MAX; ++e) cc[e] = F(1.0), ss[e] = 0.0f;
    fixc = false;
    mon = h.layer;
    mnq = false;
    if (mon) {
        for (int i = 0; i < M_OSC; ++i) mph[i] = h.qn == M_OSC ? M_PH0[i] : h.mph[i];
        menv = h.menv0;
        chc = 0, chx = 0.0f;
        fenv = 0.0f, si = 0, hc = 0;
        sly = 0.0f;
        if (h.metal && kn[22] != 0) {
            const float mq = qv(kn[22]);
            const float r1 = oxsBi(mrng), r2 = oxsBi(mrng), r3 = oxsBi(mrng);
            const float pf = oexp2f(mq * r1);
            for (float &m : h.minc) m = std::min(m * pf, M_INC_MAX);
            const float bal = (mq * F(0.8)) * r2;
            h.mgs = h.mgs * (F(1.0) + bal);
            h.mgn = h.mgn * (F(1.0) - bal);
            menv = F(1.0) + (mq * F(0.5)) * r3;
        }
    }
}

void Voice::coefs()
{
    float en = 0.0f;
    for (int i = 0; i < h.N; ++i) en = en + v[i] * v[i];
    for (int e = 0; e < h.E; ++e) en = en + j[e] * j[e];
    if (n <= h.ilen) e0 = en + F(1.0e-12);
    const float ratio = n > h.ilen ? std::min(en * recip(e0), F(4.0)) : F(1.0);
    fixc = true;
    for (int e = 0; e < h.E; ++e) fixc = fixc && h.drop[e] == F(0.0);
    for (int e = 0; e < h.E; ++e) {
        const float f = h.rate[e] * (F(1.0) + h.drop[e] * ratio);
        float t = f * DT;
        if (h.hlf) t = t * F(2.0);
        ss[e] = sinTurns(t);
        cc[e] = sinTurns(t + F(0.25));
    }
}

void Voice::block(const int *kn, bool trig, float note, float vel, float *out)
{
    float fd = 0.0f;
    bool fpend = false;
    if (trig && on) fd = xl, fpend = true;
    if (trig) {
        trigger(kn, note, vel);
        if (!(h.ti == KICK || h.ti == SNARE || h.ti == CLAP || h.ti == TOM)) fd = 0.0f, fpend = false;
    }
    for (int i = 0; i < SUB; ++i) out[i] = 0.0f;
    if (!on) return;
    float fst = 0.0f;
    if (!mnq && !fixc) coefs();
    if (mon && h.msw != F(0.0))
        for (float &m : h.minc) m = std::min(m * h.msw, M_INC_MAX);
    float peak = 0.0f, npk = 0.0f;
    for (int i = 0; i < SUB; ++i) {
        const int nn = n;
        float y;
        if (!mnq && h.hlf && (nn & 1))
            y = H_IN * (np[1] + np[2]) - H_OUT * (np[0] + np[3]);
        else if (!mnq) {
            if (nn < h.ilen) {
                float w = sinTurns(((F(nn) + F(0.5)) * recip(F(h.ilen))) * F(0.5));
                w = (w * w) * h.wInj;
                for (int k = 0; k < h.N; ++k) v[k] = v[k] + h.inj[k] * w;
            }
            float flow = 0.0f;
            for (int e = 0; e < h.E; ++e) {
                const int a = h.ea[e], b = h.eb[e];
                const float d = (v[a] - v[b]) * SQ, m = (v[a] + v[b]) * SQ, u = j[e] * h.damp[e];
                const float c = cc[e], s = ss[e];
                const float dn = c * d - s * u;
                j[e] = s * d + c * u;
                v[a] = (m + dn) * SQ;
                v[b] = (m - dn) * SQ;
                if (h.tr[e] > F(0.0)) {
                    const float r = oxsBi(rng);
                    const float dv = v[a] - v[b];
                    const float ad = h.diode[e] ? dv : std::fabs(dv);
                    float ton = h.th[e] * (F(1.0) + h.jit[e] * r);
                    if (h.trans) ton = ton * recip(F(1.0) + F(4.0) * std::fabs(v[0]));
                    if (!cond[e] && ad > ton)
                        cond[e] = 1;
                    else if (cond[e] && ad < h.tl[e])
                        cond[e] = 0;
                    if (cond[e] && ad > h.tl[e]) {
                        float q = std::min(F(0.5) * ad, h.tr[e] * (ad - h.tl[e]));
                        if (dv < F(0.0)) q = F(0.0) - q;
                        v[a] = v[a] - q;
                        v[b] = v[b] + q;
                        flow = flow + q;
                    }
                }
            }
            float o = flow * h.pf;
            for (int k = 0; k < h.N; ++k) {
                v[k] = v[k] * h.sh[k];
                o = o + v[k] * h.pv[k];
            }
            for (int e = 0; e < h.E; ++e) o = o + j[e] * h.pj[e];
            const float hp = (o - dcx) + DC_R * dcy;
            dcx = o, dcy = hp;
            y = (satF(hp * h.sat) * h.nSat) * h.gain;
            npk = std::max(npk, std::fabs(y));
            if (h.hlf) {
                np[0] = np[1], np[1] = np[2], np[2] = np[3], np[3] = y;
                y = np[1];
            }
        } else
            y = 0.0f;
        if (mon) {
            float sq = 0.0f;
            if (h.mosc) {
                float rm = F(1.0);
                for (int k = 0; k < M_OSC; ++k) {
                    float ph = mph[k] + h.minc[k];
                    if (ph >= F(1.0)) ph = ph - F(1.0);
                    mph[k] = ph;
                    sq = ph < F(0.5) ? sq + F(1.0) : sq - F(1.0);
                    if (ph >= F(0.5)) rm = F(0.0) - rm;
                }
                if (h.qg != F(0.0)) sq = (sq + h.qa) * h.qg;
                if (h.rmx != F(0.0)) sq = sq + h.rmx * (F(6.0) * rm - sq);
            }
            if (si < h.ns && nn == h.st[si]) {
                fenv = fenv + h.sg[si];
                if (si == h.ns - 1) menv = menv + h.sfin;
                si += 1;
            }
            float nz;
            if (h.hold == 1)
                nz = oxsBi(mrng);
            else {
                if (hc == 0) mz = oxsBi(mrng);
                nz = mz;
                hc += 1;
                if (hc >= h.hold) hc = 0;
            }
            const float srcv = (menv + fenv) * (h.mgs * sq + h.mgn * nz);
            menv = menv * h.mk;
            fenv = fenv * h.fk;
            const float h1 = h.ha1 * ((mf[1] + srcv) - mf[0]);
            mf[0] = srcv, mf[1] = h1;
            const float h2 = h.ha2 * ((mf[3] + h1) - mf[2]);
            mf[2] = h1, mf[3] = h2;
            const float bo = (h.bb * (srcv - mf[5]) - h.ba1 * mf[6]) - h.ba2 * mf[7];
            mf[5] = mf[4], mf[4] = srcv;
            mf[7] = mf[6], mf[6] = bo;
            float x = h2 * h.hw + bo * h.bw;
            if (h.dw != F(0.0)) x = x + srcv * h.dw;
            if (h.slw != F(0.0)) {
                sly = sly + h.slw * (x - sly);
                x = sly;
            }
            if (h.crush != 1) {
                if (chc == 0) chx = x;
                x = chx;
                chc += 1;
                if (chc >= h.crush) chc = 0;
            }
            y = y * h.ng + x * h.gb;
        }
        y = satF(y * OUT_IN) * OUT_CEIL;
        if (fpend) {
            fd = fd - y;
            fst = fd * F(1.0 / SUB);
            fpend = false;
        }
        if (fst != F(0.0)) {
            fd = fd - fst;
            y = std::min(std::max(y + fd, F(0.0) - OUT_CEIL), OUT_CEIL);
        }
        out[i] = y;
        peak = std::max(peak, std::fabs(y));
        n = nn + 1;
    }
    if (mon && !mnq && n > 4800 && npk < IDLE) mnq = true;
    if (n > 4800 && peak < IDLE && !(mon && si < h.ns)) on = false;
    xl = out[SUB - 1];
}
}
}
