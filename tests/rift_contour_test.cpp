/* CONTOUR against RIFT's own float32 contract (De-Pattern/DN2-Rift, src/dnfw/contour/live.py): every surface, random
 * panels, the feedback below and above B3 (the rescue): the same samples, bit for bit (tests/rift_contour_ref.h). */
#include "../dsp/rift/Contour.h"
#include "rift_contour_ref.h"
#include <cstdio>
#include <vector>
int main()
{
    int bad = 0, n = 0;
    for (const auto &c : CTR_CASES) {
        ++n;
        rift::contour::Voice v;
        std::vector<float> out((size_t)c.nb * 32);
        for (int b = 0; b < c.nb; ++b) v.block(c.k, c.note, b == 0 || b == c.retrig, out.data() + (size_t)b * 32);
        unsigned long long h = 0xcbf29ce484222325ull;
        const unsigned char *p = (const unsigned char *)out.data();
        for (size_t i = 0; i < out.size() * 4; ++i) h = (h ^ p[i]) * 0x100000001b3ull;
        if (h != c.hash) ++bad, std::printf("FAIL case %d (%s)\n", n - 1, rift::contour::surfName(c.k[8]));
    }
    std::printf(bad ? "CONTOUR: %d of %d cases differ from RIFT\n" : "CONTOUR: all %d cases match RIFT bit for bit\n", bad ? bad : n, n);
    return bad ? 1 : 0;
}
