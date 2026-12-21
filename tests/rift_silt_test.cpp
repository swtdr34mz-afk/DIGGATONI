/* SILT against RIFT's own float32 contract (De-Pattern/DN2-Rift, src/dnfw/silt/live.py): every case of
 * tests/rift_silt_ref.h (tools/rift/ref_silt.py: every material with every gesture, and random panels) renders the
 * same samples, bit for bit (an FNV-1a hash of the floats). */
#include "../dsp/rift/Silt.h"
#include "rift_silt_ref.h"
#include <cstdio>
#include <memory>
#include <vector>
int main()
{
    int bad = 0, n = 0;
    auto v = std::make_unique<rift::silt::Voice>();
    for (const auto &c : SILT_CASES) {
        ++n;
        std::vector<float> out((size_t)c.nb * 32);
        v->reset(c.seed, 120.0f);
        v->note(c.P, c.note, c.vel);
        for (int b = 0; b < c.nb; ++b) v->block(c.P, out.data() + (size_t)b * 32, b == c.off);
        unsigned long long h = 0xcbf29ce484222325ull;
        const unsigned char *p = (const unsigned char *)out.data();
        for (size_t i = 0; i < out.size() * 4; ++i) h = (h ^ p[i]) * 0x100000001b3ull;
        if (h != c.hash) {
            ++bad;
            std::printf("FAIL case %d (%s %s)\n", n - 1, rift::silt::ctlText(24, (int)c.P[24] * 32 + 16), "");
        }
    }
    std::printf(bad ? "SILT: %d of %d cases differ from RIFT\n" : "SILT: all %d cases match RIFT bit for bit\n", bad ? bad : n, n);
    return bad ? 1 : 0;
}
