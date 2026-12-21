/* LIGATURE against RIFT's own float32 contract (De-Pattern/DN2-Rift, src/dnfw/ligature/live.py): every factory
 * patch as made and with moved, p-locked settings renders the same samples, bit for bit (tests/rift_ligature_ref.h). */
#include "../dsp/rift/Ligature.h"
#include "rift_ligature_ref.h"
#include <cstdio>
#include <vector>
int main()
{
    int bad = 0, n = 0;
    for (const auto &c : LIG_CASES) {
        ++n;
        rift::ligature::Voice v(c.seed);
        std::vector<float> out((size_t)c.nb * 32);
        for (int b = 0; b < c.nb; ++b) {
            int k[32];
            for (int i = 0; i < 32; ++i) k[i] = c.kn[i];
            if (c.mod) k[1] = 64 + (b / 50) % 5 - 2, k[8] = (c.kn[8] + b) % 128, k[11] = (c.kn[11] + 3 * b) % 128;
            if (b == 0) v.note(c.note, (float)(c.vel < 127 ? c.vel : 127) * (float)(1.0 / 127.0));
            if (b == c.off) v.off();
            v.block(k, out.data() + (size_t)b * 32);
        }
        unsigned long long h = 0xcbf29ce484222325ull;
        const unsigned char *p = (const unsigned char *)out.data();
        for (size_t i = 0; i < out.size() * 4; ++i) h = (h ^ p[i]) * 0x100000001b3ull;
        if (h != c.hash) ++bad, std::printf("FAIL case %d (%s%s)\n", n - 1, rift::ligature::patchName(c.kn[0]), c.mod ? ", moving" : "");
    }
    std::printf(bad ? "LIGATURE: %d of %d cases differ from RIFT\n" : "LIGATURE: all %d cases match RIFT bit for bit\n", bad ? bad : n, n);
    return bad ? 1 : 0;
}
