# WAVETONE's PRIM table from a Digitone II measured with C0PYC4T: the WAVE 1 sweep (all 128 values, PD centred, C3)
# -> dsp/Dn2Prim.h: per WAVE value the first 32 harmonics' levels (dB against the loudest), -90 where only noise
import json, sys
P = sys.argv[1] if len(sys.argv) > 1 else "/mnt/user-data/uploads/MY ELEKTRON DIGITONE II 2026-12-21 10-54/profile.json"
d = json.load(open(P))
rows = {}
rms = {}
for s in d["steps"]:
    if s.get("machine") == "WAVETONE" and s["test"] == "machine_knob" and s["name"].startswith("WAVETONE  WAVE 1 "):
        h = s["analysis"]["harmonicsDb"][:32]
        m = max(h)
        rows[s["knobs_raw"]["wave_1"]] = [max(x - m, -90.0) for x in h]
        rms[s["knobs_raw"]["wave_1"]] = s["analysis"]["rmsDb"]
assert len(rows) == 128, len(rows)
# a little smoothing along WAVE (the measurement's own jitter, +-1..3 dB on the quiet harmonics), never across a jump
sm = {}
for w in range(128):
    sm[w] = [round((rows[max(0, w - 1)][i] + 2 * rows[w][i] + rows[min(127, w + 1)][i]) / 4, 1) if rows[w][i] > -60 else rows[w][i] for i in range(32)]
with open("dsp/Dn2Prim.h", "w") as f:
    f.write("/* SPDX-License-Identifier: MPL-2.0\n * Copyright (C) 2026 swtdr34mz (DIGGATONI) */\n")
    f.write("/* WAVETONE's PRIM table, measured: for each WAVE value (0..127) the levels of harmonics 1..32 in dB against the\n")
    f.write(" * loudest (-90: below the noise). From a Digitone II recorded with C0PYC4T (tools/dn2/prim_table.py). */\n#pragma once\n")
    f.write("namespace td {\nstatic const float DN2_PRIM_DB[128][32] = {\n")
    for w in range(128):
        f.write("    {" + ", ".join(f"{x:.1f}f" for x in sm[w]) + "},\n")
    f.write("};\n/* each WAVE value's level (dB) against WAVE 0, as measured */\nstatic const float DN2_PRIM_LEVEL[128] = {")
    f.write(", ".join(f"{rms[w] - rms[0]:.1f}f" for w in range(128)) + "};\n}\n")
print("ok")
