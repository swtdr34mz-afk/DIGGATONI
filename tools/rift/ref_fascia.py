# Reference renders of RIFT's FASCIA contract (live.py) for tests/rift_fascia_test.cpp.
# PYTHONPATH=<DN2-Rift>/src:<DN2-Rift>/scripts python tools/rift/ref_fascia.py OUT.bin
# File: int32 count; per case: int32 32 controls, float32 note, vel, int32 seed, int32 mod, int32 nsamples, samples.
# mod 1: some controls move every block (modq below, the same formula as the test).
import struct, sys
import numpy as np
from dnfw.fascia import live as L, model as M
import fascia_audition as A
out = open(sys.argv[1], "wb")
cases = []
for i, (name, (p, evs, secs, trem)) in enumerate(A.PATCHES.items()):
    q = [L.clamp_ctl(p.get(k, d)) for k, d in M.INTERNAL.items()]
    t0, note, vel = evs[0][:3]
    cases.append((q, note, vel, i + 1, 0, 1.0))
rng = np.random.default_rng(7)
for i in range(40):        # random patches: every exciter, body, click, stage; half of them moving
    q = [int(x) for x in rng.integers(0, 128, 32)]
    for k in ("SHIFT", "RING", "FORM", "WATR", "FOLD", "CHAR", "CLIK", "BUZZ", "FDBK", "ATK", "TZFM", "MORPH"):
        if rng.random() < 0.5:
            q[list(M.INTERNAL).index(k)] = 64 if k == "SHIFT" else 0
    cases.append((q, float(rng.integers(30, 90)), float(rng.uniform(0.2, 1.0)), 100 + i, i % 2, 0.8))
MOVE = {"TUNE": 0, "GEOM": 5, "MORPH": 3, "RING": 7, "SHIFT": 2, "FOLD": 4, "CHAR": 6, "LPG": 3, "FORM": 9, "WATR": 5, "COUP": 2}
def modq(q, b):
    q = list(q)
    for k, st in MOVE.items():
        j = list(M.INTERNAL).index(k)
        q[j] = 64 + (b // 16) % 3 if k == "TUNE" else ((q[j] + b * st) % 128 if (b // 20) % 2 == 0 else q[j])
    return q
out.write(struct.pack("<i", len(cases)))
for q, note, vel, seed, mod, secs in cases:
    ctl = (lambda b, q=q: {**dict(zip(M.INTERNAL, modq(q, b))), "_internal": True}) if mod else {**dict(zip(M.INTERNAL, q)), "_internal": True}
    x = L.render_voice(ctl, note, vel, secs, seed=seed)
    n = int(secs * L.RATE)
    x = np.concatenate([x, np.zeros(n - len(x), np.float32)]).astype("<f4")
    out.write(struct.pack("<32i", *q) + struct.pack("<ffiii", note, vel, seed, mod, n) + x.tobytes())
print(len(cases), "cases")
