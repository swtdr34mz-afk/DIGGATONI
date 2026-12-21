/* SPDX-License-Identifier: AGPL-3.0-or-later (RIFT's arithmetic; used in DIGGATONI with the author's permission)
 * The DSP-way arithmetic RIFT's engines share (De-Pattern/DN2-Rift): fascia/live.py's exp2, sin/cos polynomials,
 * recip/rsqrt seeds, tanh rational; organ/live.py's sinf/cosf/tanf. Every value a float, one rounding an operation:
 * include only in files built without FMA contraction. */
#pragma once
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace rift
{
namespace rmath
{
inline float F(double x) { return (float)x; }
inline const float EXP2_C[6] = {F(1.0), F(0.6931513547897339), F(0.2401641458272934), F(0.05580046772956848),
                         F(0.009016658179461956), F(0.0018671966390684247)};
inline const float SIN_C[5] = {F(1.0), F(-0.16666658222675323), F(0.0083330562338233), F(-0.0001980914967134595),
                        F(2.6050893211504444e-06)};
inline const float COS_C[6] = {F(1.0), F(-0.5), F(0.04166664555668831), F(-0.0013888493413105607), F(2.4767618015175685e-05),
                        F(-2.6198048885817116e-07)};
inline const float EXPM1_C[6] = {F(1.0), F(1.0 / 2), F(1.0 / 6), F(1.0 / 24), F(1.0 / 120), F(1.0 / 720)};
inline const float TANH_N[4] = {F(135135.0 / 135135.0), F(17325.0 / 135135.0), F(378.0 / 135135.0), F(1.0 / 135135.0)};
inline const float TANH_D[4] = {F(135135.0 / 135135.0), F(62370.0 / 135135.0), F(3150.0 / 135135.0), F(28.0 / 135135.0)};
inline const float TANH_TOP = F(4.97);

inline uint32_t bits(float x) { uint32_t u; std::memcpy(&u, &x, 4); return u; }
inline float fromBits(uint32_t u) { float x; std::memcpy(&x, &u, 4); return x; }

inline float exp2f_(float x)
{
    x = std::min(std::max(x, F(-100.0)), F(100.0));
    const float i = std::floor(x), f = x - i;
    float p = EXP2_C[5];
    for (int c = 4; c >= 0; --c) p = p * f + EXP2_C[c];
    return std::ldexp(p, (int)i);
}
inline float sinp(float h)
{
    const float h2 = h * h;
    float p = SIN_C[4];
    for (int c = 3; c >= 0; --c) p = p * h2 + SIN_C[c];
    return p * h;
}
inline float cosp(float h)
{
    const float h2 = h * h;
    float p = COS_C[5];
    for (int c = 4; c >= 0; --c) p = p * h2 + COS_C[c];
    return p;
}
inline float expm1_(float y)
{
    float p = EXPM1_C[5];
    for (int c = 4; c >= 0; --c) p = p * y + EXPM1_C[c];
    return p * y;
}
inline float recip(float x)
{
    float r = fromBits(0x7EF311C7u - bits(x));
    for (int i = 0; i < 3; ++i) r = r * (F(2.0) - x * r);
    return r;
}
inline float rsqrt(float x)
{
    float r = fromBits(0x5F3759DFu - (bits(x) >> 1));
    const float hx = x * F(0.5);
    for (int i = 0; i < 3; ++i) r = r * (F(1.5) - (r * r) * hx);
    return r;
}
inline float sqrt_(float x) { return x > 0.0f ? x * rsqrt(std::max(x, F(1e-30))) : 0.0f; }
inline float tanh_r(float x)
{
    x = std::min(std::max(x, -TANH_TOP), TANH_TOP);
    const float x2 = x * x;
    float n = TANH_N[3], d = TANH_D[3];
    for (int c = 2; c >= 0; --c) n = n * x2 + TANH_N[c];
    for (int c = 2; c >= 0; --c) d = d * x2 + TANH_D[c];
    return (x * n) * recip(d);
}
inline float frac(float x) { return x - std::floor(x); }

inline float floorf_(float x) { return std::floor(x); }
/* organ/live.py's (Ravel's rv_math.h) exp2: a degree-6 polynomial on the fraction, 2^n by the exponent's bits */
inline float oexp2f(float x)
{
    if (x < F(-126.0)) return 0.0f;
    if (x > F(127.0)) x = F(127.0);
    const float n = std::floor(x), f = x - n;
    float p = F(0.000218775048);
    p = p * f + F(0.00123878215);
    p = p * f + F(0.00968458045);
    p = p * f + F(0.0554804263);
    p = p * f + F(0.240230502);
    p = p * f + F(0.693146929);
    p = p * f + F(1.0);
    const uint32_t b = (uint32_t)((int)n + 127) << 23;
    float sc;
    std::memcpy(&sc, &b, 4);
    return p * sc;
}
inline float oexpf(float x) { return oexp2f(x * F(1.44269504088896)); }
inline float oclampf(float x, float lo, float hi) { return (x > lo && x < hi) ? x : (x > lo ? hi : lo); }
inline const float ODT = 1.0f / 48000.0f;
/* organ/live.py's generator: xorshift32 (13, 17, 5; a zero state reads as 0x2545F491), bipolar, and as 0..1 */
inline uint32_t oxs32(uint32_t s)
{
    uint32_t x = s ? s : 0x2545F491u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return x;
}
inline float oxsBi(uint32_t &st)
{
    st = oxs32(st);
    return (float)(int32_t)st * (float)(1.0 / 2147483648.0);
}
/* organ/live.py's sqrt: a seed from the bits, three Newton steps with FASCIA's recip */
inline float osqrtf(float x)
{
    if (x <= 0.0f) return 0.0f;
    uint32_t u;
    std::memcpy(&u, &x, 4);
    const uint32_t yb = 0x1FBD1DF5u + (u >> 1);
    float y;
    std::memcpy(&y, &yb, 4);
    for (int i = 0; i < 3; ++i) y = F(0.5) * (y + x * recip(y));
    return y;
}
/* digidrum/live.py's leaves */
inline float ddSat(float x)
{
    if (x >= 3.0f) return 1.0f;
    if (x <= -3.0f) return -1.0f;
    const float x2 = x * x;
    return (x * (27.0f + x2)) * recip(27.0f + 9.0f * x2);
}
inline float ddDecay(float t) { return oexpf(0.0f - recip(t * 48000.0f)); }
inline float ddT60(float t) { return oexpf(0.0f - F(6.9078) * recip(t * 48000.0f)); }
inline float wrap1(float x) { return x >= 1.0f ? x - 1.0f : x; }
inline float noteHz(float n) { return F(440.0) * oexp2f((n - F(69.0)) * (1.0f / 12.0f)); }
/* organ/live.py's sine: a turn's range reduction, then an odd polynomial on a quarter */
inline float sinHalf(float x)
{
    const float x2 = x * x;
    float p = F(-2.50521084e-8);
    p = p * x2 + F(2.75573192e-6);
    p = p * x2 - F(1.98412698e-4);
    p = p * x2 + F(8.33333333e-3);
    p = p * x2 - F(1.66666667e-1);
    return x + (x * x2) * p;
}
inline float sinR(float r)
{
    if (r > F(0.25)) r = F(0.5) - r;
    else if (r < F(-0.25)) r = F(-0.5) - r;
    return sinHalf(r * F(6.28318530717958647692));
}
inline float sinf_(float x)
{
    const float k = std::floor(x * F(0.159154943) + F(0.5));
    const float r = (x - k * F(6.28125)) - k * F(1.93530718e-3);
    return sinR(r * F(0.159154943));
}
inline float sinTurns(float ph) { return sinR(ph - std::floor(ph + F(0.5))); }
inline float cosf_(float x) { return sinf_(x + F(1.57079633)); }
inline float tanf_(float x)
{
    float c = cosf_(x);
    if (std::fabs(c) < F(1e-7)) c = c < 0.0f ? F(-1e-7) : F(1e-7);
    return sinf_(x) * recip(c);
}
}
}
