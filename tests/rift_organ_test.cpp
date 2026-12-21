/* ORGAN against RIFT's own float32 contract (De-Pattern/DN2-Rift, src/dnfw/organ/live.py): every stop, and pages 3
 * and 4 anywhere, with a second note that steals the voice: the same samples, bit for bit (tests/rift_organ_ref.h). */
#include "../dsp/rift/Organ.h"
#include "rift_organ_ref.h"
#include <cstdio>
#include <vector>
int main()
{
    int bad = 0, n = 0;
    for (const auto &c : ORG_CASES) {
        ++n;
        rift::organ::Voice v(c.slot);
        std::vector<float> out((size_t)c.nb * 32);
        for (int b = 0; b < c.nb; ++b)
            v.block(c.kn, b == 0 || b == c.retrig, b == 0 ? c.note : c.note2, b == 0 ? c.vel : c.vel2, out.data() + (size_t)b * 32);
        unsigned long long h = 0xcbf29ce484222325ull;
        const unsigned char *p = (const unsigned char *)out.data();
        for (size_t i = 0; i < out.size() * 4; ++i) h = (h ^ p[i]) * 0x100000001b3ull;
        if (h != c.hash) ++bad, std::printf("FAIL case %d (%s)\n", n - 1, rift::organ::stopName(c.kn[0]));
    }
    std::printf(bad ? "ORGAN: %d of %d cases differ from RIFT\n" : "ORGAN: all %d cases match RIFT bit for bit\n", bad ? bad : n, n);
    return bad ? 1 : 0;
}
