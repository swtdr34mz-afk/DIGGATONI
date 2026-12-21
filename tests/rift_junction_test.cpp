/* JUNCTION against RIFT's own float32 contract (De-Pattern/DN2-Rift, src/dnfw/junction/live.py): every type at its
 * start and with its layer, random panels, a retrig that cuts a sounding voice: bit for bit (tests/rift_junction_ref.h). */
#include "../dsp/rift/Junction.h"
#include "rift_junction_ref.h"
#include <cstdio>
#include <vector>
int main()
{
    int bad = 0, n = 0;
    for (const auto &c : JNC_CASES) {
        ++n;
        rift::junction::Voice v(c.slot);
        std::vector<float> out((size_t)c.nb * 32);
        for (int b = 0; b < c.nb; ++b) v.block(c.kn, b == 0 || b == c.retrig, c.note, c.vel, out.data() + (size_t)b * 32);
        unsigned long long h = 0xcbf29ce484222325ull;
        const unsigned char *p = (const unsigned char *)out.data();
        for (size_t i = 0; i < out.size() * 4; ++i) h = (h ^ p[i]) * 0x100000001b3ull;
        if (h != c.hash) ++bad, std::printf("FAIL case %d (%s)\n", n - 1, rift::junction::ctlText(0, c.kn[0]));
    }
    std::printf(bad ? "JUNCTION: %d of %d cases differ from RIFT\n" : "JUNCTION: all %d cases match RIFT bit for bit\n", bad ? bad : n, n);
    return bad ? 1 : 0;
}
