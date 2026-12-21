/* FASCIA against RIFT's own float32 contract (De-Pattern/DN2-Rift, src/dnfw/fascia/live.py): every case of
 * tests/rift_fascia_ref.h (tools/rift/ref_fascia.py + ref_to_header.py: RIFT's 30 audition patches and 40 random
 * ones, half with moving controls) must render the same samples, bit for bit (an FNV-1a hash of the floats). */
#include "../dsp/rift/Fascia.h"
#include "rift_fascia_ref.h"
#include <cstdio>
#include <cstring>
#include <vector>
int main()
{
    int bad = 0, n = 0;
    for (const auto &c : FASCIA_CASES) {
        ++n;
        std::vector<float> got((size_t)c.n, 0.0f);
        rift::fascia::Voice v((uint32_t)c.seed);
        v.noteOn(c.note, c.vel);
        float blk[32];
        for (int i = 0, b = 0; i < c.n; i += 32, ++b) {
            int qq[32];
            std::memcpy(qq, c.q, sizeof qq);
            if (c.mod) {   /* ref_fascia.py's modq: TUNE GEOM MORPH RING SHIFT FOLD CHAR LPG FORM WATR COUP move */
                static const int idx[11] = {10, 11, 16, 19, 18, 21, 23, 22, 17, 30, 14}, step[11] = {0, 5, 3, 7, 2, 4, 6, 3, 9, 5, 2};
                for (int m = 0; m < 11; ++m)
                    qq[idx[m]] = m == 0 ? 64 + (b / 16) % 3 : ((b / 20) % 2 == 0 ? (c.q[idx[m]] + b * step[m]) % 128 : c.q[idx[m]]);
            }
            v.block(qq, blk);
            for (int j = 0; j < 32 && i + j < c.n; ++j) got[(size_t)(i + j)] = blk[j];
            if (v.idle()) break;
        }
        unsigned long long h = 0xcbf29ce484222325ull;
        const unsigned char *p = (const unsigned char *)got.data();
        for (size_t i = 0; i < got.size() * 4; ++i) h = (h ^ p[i]) * 0x100000001b3ull;
        if (h != c.hash) {
            ++bad;
            std::printf("FAIL case %d (seed %d, %s)\n", n - 1, c.seed, rift::fascia::ctlText(0, c.q[0]));
        }
    }
    std::printf(bad ? "FASCIA: %d of %d cases differ from RIFT\n" : "FASCIA: all %d cases match RIFT bit for bit\n", bad ? bad : n, n);
    return bad ? 1 : 0;
}
