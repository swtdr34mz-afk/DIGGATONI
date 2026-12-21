import json, math, sys, statistics as st, collections
import os
P = os.environ.get("DN2_PROFILE", "/mnt/user-data/uploads/MY ELEKTRON DIGITONE II 2026-12-21 10-54/profile.json")
d = json.load(open(P)); S = {s["index"]: s for s in d["steps"]}
ours = {}
for l in open(sys.argv[1] if len(sys.argv) > 1 else "ours.txt"):
    f = l.split(); ours[int(f[0])] = dict(peak=float(f[1]), rms=float(f[2]), f0=float(f[3]), cent=float(f[5]), att=float(f[6]), dec=float(f[7]), sus=float(f[9]), h=[float(x) for x in f[10:26]])
MN = ["FM TONE", "FM DRUM", "WAVETONE", "SWARMER"]
def hdist(a, b):
    a = a[:10]; b = b[:10]; ma, mb = max(a), max(b)
    return st.mean(abs(max(x - ma, -60) - max(y - mb, -60)) for x, y in zip(a, b))
res = collections.defaultdict(lambda: collections.defaultdict(list)); worst = collections.defaultdict(list)
for i, o in ours.items():
    s = S[i]; a = s["analysis"]; m = s["machine"]
    r = res[m]
    r["lvl"].append(o["rms"] - a["rmsDb"])
    if a.get("f0Hz", 0) > 20 and o["f0"] > 20: r["cents"].append(abs(1200 * math.log2(o["f0"] / a["f0Hz"])))
    if a.get("centroidHz", 0) > 20 and o["cent"] > 20:
        c = abs(math.log2(o["cent"] / a["centroidHz"])); r["cent"].append(c); worst[m].append((c, s["name"]))
    r["harm"].append(hdist(o["h"], a["harmonicsDb"]))
for m in MN:
    r = res[m]
    lv = r["lvl"]; med = st.median(lv)
    print(f"{m:9s} n={len(lv):4d}  level off {med:+5.1f} dB (spread {st.pstdev([x-med for x in lv]):4.1f})  pitch err med {st.median(r['cents']) if r['cents'] else 0:6.0f} c  centroid err med {st.median(r['cent']):.2f} oct  harm dist {st.median(r['harm']):5.1f} dB")
if len(sys.argv) > 2:
    m = sys.argv[2]
    for c, n in sorted(worst[m])[-15:]: print(f"   {c:.2f}  {n}")
