/* SPDX-License-Identifier: AGPL-3.0-or-later (a port of RIFT's CONTOUR; used in DIGGATONI with the author's permission)
 * CONTOUR by de_patterning (RIFT firmware for the Digitone II, De-Pattern/DN2-Rift, src/dnfw/contour/live.py): wave
 * terrain synthesis. A point orbits over one of eight surfaces (SURF, blended by MORPH); its height is the sample.
 * Page 1 ORBIT: TUNE RATIO SIZX SIZY CNTX CNTY ROT DRFT; page 2 LAND: SURF MORPH WARP FOLD FM FDBK GRIT LEV.
 * Operation for operation in float32 (tests/rift_contour_test, bit for bit). 48 kHz, blocks of 32. */
#pragma once

namespace rift
{
namespace contour
{
constexpr int BLOCK = 32;
const char *ctlName(int i);   /* 16 controls */
int ctlDefault(int i);
const char *surfName(int knob);

class Voice
{
  public:
    void noteOn();
    void block(const int *k, float note, bool trig, float *out);   /* k: the 16 controls, 0..127 */

  private:
    bool on = false, rs = false;
    float px = 0, py = 0, pd = 0, z = 0, hold = 0, gc = 0, dcx = 0, dcy = 0, zm = 0, st = 0, zlo = 0, zhi = 0;
};
}
}
