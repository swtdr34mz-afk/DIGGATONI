# profile.json -> steps.txt: index machine note vel hold + 32 SYN values (0..1 of the knob's own range; -1 untouched)
import json, sys
P = sys.argv[1] if len(sys.argv) > 1 else "/mnt/user-data/uploads/MY ELEKTRON DIGITONE II 2026-12-21 10-54/profile.json"
# FM TONE takes its CCs as raw positions: the ratios index their lists (C and A clamped at the end, B in steps of 256
# out of 720, so 3 and up is its last pair 16 : 15), HARM and the offsets have their middle at 63.
def fmtone(sl, raw):
    if sl == 1: return min(raw, 18) / 18
    if sl == 2: return min(raw, 35) / 35
    if sl == 3: return min(raw * 128, 359) / 359
    if sl == 4: return (max(-26, min(26, raw - 63)) + 26) / 52
    if 24 <= sl <= 27: return min(1.0, max(0.0, (raw - 63) / 128 + 0.5))
    return None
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
            sl = slot(k["number"])
            fv = fmtone(sl, raw) if MI[m] == 0 else None
            vals[sl] = fv if fv is not None else (raw - k["lo"]) / max(1, k["hi"] - k["lo"])
        out.write(f'{s["index"]} {MI[m]} {s["note"]} {s["velocity"]} {s["holdS"]:.3f} ' + " ".join(f"{v:.6f}" for v in vals) + "\n")
        n += 1
print(n, "steps")
