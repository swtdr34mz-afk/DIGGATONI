# profile.json -> steps.txt: index machine note vel hold + 32 SYN values (0..1 of the knob's own range; -1 untouched)
import json, sys
P = sys.argv[1] if len(sys.argv) > 1 else "/mnt/user-data/uploads/MY ELEKTRON DIGITONE II 2026-12-21 10-54/profile.json"
# FM TONE's ratios are high-resolution parameters: the DN2 takes no usable value from their CC (manual, appendix C).
# What the recording shows at C0PYC4T's resting CC (3 and up): C 1, A 1, B1 16 and B2 16 (B's partials sit at 16x the
# note, and B2 adds 16x harmonics). So the ratio sweeps are left out, and every other step plays those ratios.
REST = {1: 3 / 18, 2: 3 / 35, 3: 1.0}
d = json.load(open(P))
MI = {"FM TONE": 0, "FM DRUM": 1, "WAVETONE": 2, "SWARMER": 3}
dev = {m["name"]: m for m in d["device"]["machines"]}
def slot(cc):
    for base, s0 in ((40, 0), (48, 8), (56, 16), (70, 24)):
        if base <= cc < base + 8: return s0 + cc - base
with open("steps.txt", "w") as out:
    n = 0
    for s in d["steps"]:
        m = s.get("machine")
        if not m or "knobs_raw" not in s or s["analysis"].get("silent"): continue
        if m == "FM TONE" and " RATIO " in s["name"]: continue
        vals = [-1.0] * 32
        for k, raw in zip(dev[m]["knobs"], s["knobs_raw"].values()):
            sl = slot(k["number"])
            vals[sl] = REST[sl] if (MI[m] == 0 and sl in REST) else (raw - k["lo"]) / max(1, k["hi"] - k["lo"])
        out.write(f'{s["index"]} {MI[m]} {s["note"]} {s["velocity"]} {s["holdS"]:.3f} ' + " ".join(f"{v:.4f}" for v in vals) + "\n")
        n += 1
print(n, "steps")
