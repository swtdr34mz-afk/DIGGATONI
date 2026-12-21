# profile.json -> steps.txt: index machine note vel hold + 32 SYN values (0..1 of the knob's own range; -1 untouched)
import json, sys
P = sys.argv[1] if len(sys.argv) > 1 else "/mnt/user-data/uploads/MY ELEKTRON DIGITONE II 2026-12-21 08-45/profile.json"
# stepped knobs: the DN2 takes their CC as the step index (FM TONE RATIO C 19, A 36, B 36x36 B1:B2 pairs - B to be confirmed)
STEPS = {(0, 1): 19, (0, 2): 36, (0, 3): 36 * 36}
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
        vals = [-1.0] * 32
        for k, raw in zip(dev[m]["knobs"], s["knobs_raw"].values()):
            n_ = STEPS.get((MI[m], slot(k["number"])))
            vals[slot(k["number"])] = min(raw, n_ - 1) / (n_ - 1) if n_ else (raw - k["lo"]) / max(1, k["hi"] - k["lo"])
        out.write(f'{s["index"]} {MI[m]} {s["note"]} {s["velocity"]} {s["holdS"]:.3f} ' + " ".join(f"{v:.4f}" for v in vals) + "\n")
        n += 1
print(n, "steps")
