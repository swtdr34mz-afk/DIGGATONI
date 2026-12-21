#include "dsp/Transient.h"
#include <cstdio>
#include <cstdlib>
/* synth <type> <out.raw> [seed] [notone]: 48 kHz float mono */
int main(int c, char **v)
{
    td::TransientPlayer p; p.prepare(48000.0f); p.start(atoi(v[1]), c > 3 ? (uint32_t)atol(v[3]) : 0x1234567u);
    FILE *f = fopen(v[2], "wb");
    for (int i = 0; i < 48000 / 4; ++i) { float x = p.tick(); fwrite(&x, 4, 1, f); }
    fclose(f);
}
