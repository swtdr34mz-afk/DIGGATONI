/* SPDX-License-Identifier: MPL-2.0 */
/* FM TONE alone, for the comparison against a reference: fmrender out.raw seconds hz algo rc ra rb1 rb2 harm dtun fdbk mix
 * aatk adec aend alev batk bdec bend blev ka kb1 kb2 (knobs 0..1, harm -26..26) - 48 kHz float mono */
#include "../../dsp/FmTone.h"
#include <cstdio>
#include <cstdlib>
int main(int, char **v)
{
    auto f = [&](int i) { return (float)std::atof(v[i]); };
    td::FmKnobs k;
    k.algo = std::atoi(v[4]);
    for (int i = 0; i < 4; ++i) k.ratio[i] = f(5 + i);
    k.harm = f(9), k.dtun = f(10), k.fdbk = f(11), k.mix = f(12);
    for (int g = 0; g < 2; ++g) k.atk[g] = f(13 + 4 * g), k.dec[g] = f(14 + 4 * g), k.end[g] = f(15 + 4 * g), k.lev[g] = f(16 + 4 * g);
    k.key[0] = f(21), k.key[1] = f(22), k.key[2] = f(23);
    td::FmTone t;
    t.prepare(48000.0f);
    const uint32_t r[4] = {};
    t.start(1, r);
    FILE *o = std::fopen(v[1], "wb");
    for (int i = 0; i < (int)(f(2) * 48000); ++i) { const float x = t.tick(k, f(3), true, 120.0f); std::fwrite(&x, 4, 1, o); }
    std::fclose(o);
}
