#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 swtdr34mz (DIGGATONI)
# The DIGGATONI wordmark, drawn like a psychedelic ink print: bold letters, their inside filled with wavy hatching,
# their edges traced over and over in pink, teal, lime, ochre and violet with a slight misregistration, short hairy
# ticks along the outline, and a rigatoni beside them drawn the same way. Writes res/logo.png (transparent).
#   python3 tools/logo.py [out.png] [--preview preview.png]
import math, random, sys
import cairocffi as cairo
from fontTools.ttLib import TTFont
from fontTools.pens.recordingPen import RecordingPen

OUT = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith("--") else "res/logo.png"
PREVIEW = sys.argv[sys.argv.index("--preview") + 1] if "--preview" in sys.argv else None
TEXT, W, H = "DIGGATONI", 1840, 340
rnd = random.Random(23)
K = 2.6   # line weight: the mark is shown small (about 60 units high), so every line drawn that much heavier

PINK, TEAL, LIME, OCHRE, VIOLET, ORANGE, BLUE = (0.86, 0.38, 0.78), (0.24, 0.80, 0.76), (0.48, 0.86, 0.22), (0.86, 0.64, 0.18), \
    (0.50, 0.22, 0.86), (0.93, 0.47, 0.25), (0.13, 0.36, 0.78)


def flatten(rec, scale, ox, oy, step=6.0):
    """the glyph's contours as point lists (curves cut into short pieces)"""
    polys, cur, last = [], [], (0, 0)
    def P(p): return (ox + p[0] * scale, oy - p[1] * scale)
    for op, args in rec.value:
        if op == "moveTo":
            cur = [P(args[0])]; last = args[0]
        elif op == "lineTo":
            a, b = P(last), P(args[0])
            n = max(1, int(math.dist(a, b) / step))
            cur += [(a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n) for i in range(1, n + 1)]
            last = args[0]
        elif op in ("qCurveTo", "curveTo"):
            pts = [last] + list(args)
            if op == "qCurveTo" and len(pts) > 3:   # implied on-curve points between off-curve ones
                seq = [pts[0]]
                for i in range(1, len(pts) - 2):
                    seq += [pts[i], ((pts[i][0] + pts[i + 1][0]) / 2, (pts[i][1] + pts[i + 1][1]) / 2)]
                seq += pts[-2:]
                segs = [seq[i:i + 3] for i in range(0, len(seq) - 1, 2)]
            elif op == "qCurveTo":
                segs = [pts]
            else:
                segs = [pts]
            for s in segs:
                a = P(s[0]); b = P(s[-1])
                n = max(2, int(math.dist(a, b) / step) + 2)
                for i in range(1, n + 1):
                    t = i / n
                    if len(s) == 3:
                        x = (1 - t) ** 2 * s[0][0] + 2 * (1 - t) * t * s[1][0] + t * t * s[2][0]
                        y = (1 - t) ** 2 * s[0][1] + 2 * (1 - t) * t * s[1][1] + t * t * s[2][1]
                    else:
                        x = (1 - t) ** 3 * s[0][0] + 3 * (1 - t) ** 2 * t * s[1][0] + 3 * (1 - t) * t * t * s[2][0] + t ** 3 * s[3][0]
                        y = (1 - t) ** 3 * s[0][1] + 3 * (1 - t) ** 2 * t * s[1][1] + 3 * (1 - t) * t * t * s[2][1] + t ** 3 * s[3][1]
                    cur.append(P((x, y)))
            last = args[-1]
        elif op in ("closePath", "endPath"):
            if len(cur) > 2: polys.append(cur)
            cur = []
    return polys


def wobble(poly, amp, freq, seed):
    """the line as a hand draws it: a slow wobble along it"""
    r = random.Random(seed)
    ph1, ph2 = r.random() * 6.3, r.random() * 6.3
    out = []
    for i, (x, y) in enumerate(poly):
        t = i * freq
        out.append((x + amp * math.sin(t + ph1) + r.uniform(-0.35, 0.35), y + amp * math.cos(t * 1.3 + ph2) + r.uniform(-0.35, 0.35)))
    return out


def path(ctx, polys):
    for p in polys:
        ctx.move_to(*p[0])
        for q in p[1:]: ctx.line_to(*q)
        ctx.close_path()


def ink(ctx, polys, col, width, alpha=1.0):
    ctx.set_source_rgba(*col, alpha); ctx.set_line_width(width)
    ctx.set_line_join(cairo.LINE_JOIN_ROUND); ctx.set_line_cap(cairo.LINE_CAP_ROUND)
    path(ctx, polys); ctx.stroke()


def hatch(ctx, polys, bbox, seed):
    """inside: wavy lines like the cover's sea and fur, two colours, some dots"""
    r = random.Random(seed)
    x0, y0, x1, y1 = bbox
    ctx.save(); path(ctx, polys); ctx.set_fill_rule(cairo.FILL_RULE_EVEN_ODD); ctx.clip()
    ctx.set_source_rgba(0.07, 0.05, 0.12, 0.92); ctx.paint()
    y, k = y0 - 10, 0
    while y < y1 + 10:
        col = (TEAL, BLUE, VIOLET)[k % 3]
        ctx.set_source_rgba(*col, 0.85); ctx.set_line_width((2.2 if col != BLUE else 3.0) * K)
        ph = r.random() * 6.3
        ctx.move_to(x0 - 10, y)
        x = x0 - 10
        while x < x1 + 10:
            x += 4
            ctx.line_to(x, y + 3.2 * K * 0.7 * math.sin(x * 0.11 / K * 1.5 + ph) + 1.2 * math.sin(x * 0.37 + ph * 2))
        ctx.stroke()
        y += r.uniform(6.5, 9.5) * K * 0.8; k += 1
    for _ in range(int((x1 - x0) * (y1 - y0) / (260 * K * K))):
        ctx.set_source_rgba(*(LIME if r.random() < 0.6 else OCHRE), 0.9)
        ctx.arc(r.uniform(x0, x1), r.uniform(y0, y1), r.uniform(1.0, 2.2) * K, 0, 6.3); ctx.fill()
    ctx.restore()


def fur(ctx, polys, seed):
    """short ticks pointing out of the outline, like the cover's hairy edges"""
    r = random.Random(seed)
    ctx.set_line_cap(cairo.LINE_CAP_ROUND)
    for p in polys:
        for i in range(0, len(p), 3):
            if r.random() < 0.75: continue
            a, b = p[i], p[(i + 1) % len(p)]
            dx, dy = b[0] - a[0], b[1] - a[1]
            n = math.hypot(dx, dy) or 1
            nx, ny = dy / n, -dx / n
            L = r.uniform(3, 9) * K * 0.8
            ctx.set_source_rgba(*(VIOLET if r.random() < 0.7 else PINK), 0.9); ctx.set_line_width(r.uniform(1.0, 1.8) * K)
            ctx.move_to(a[0] + nx * 1.5, a[1] + ny * 1.5); ctx.line_to(a[0] + nx * L, a[1] + ny * L); ctx.stroke()


def trace(ctx, polys, seed):
    """the outline drawn over and over: the misregistered colours of a screen print"""
    passes = [(VIOLET, 7.0, (2.6, 2.4)), (PINK, 3.2, (-1.6, -1.2)), (TEAL, 2.4, (1.2, -1.6)), (LIME, 1.8, (-0.8, 1.4)),
              (OCHRE, 1.4, (0.6, 0.4)), (ORANGE, 1.0, (-0.4, -0.3))]
    for j, (col, w, (ox, oy)) in enumerate(passes):
        ps = [[(x + ox * K, y + oy * K) for x, y in wobble(p, 1.1 + 0.3 * j, 0.09 + 0.02 * j, seed * 31 + j * 7 + k)] for k, p in enumerate(polys)]
        ink(ctx, ps, col, w * K * 0.75, 0.95)


def rigatoni(cx, cy, w, h, ang):
    """a rigatoni: a slightly bent tube, its ends as ellipses, ridges along it"""
    ca, sa = math.cos(ang), math.sin(ang)
    def T(x, y): return (cx + x * ca - y * sa, cy + x * sa + y * ca)
    body, n = [], 40
    for i in range(n + 1):   # top edge, left to right, with a little bend
        x = -w / 2 + w * i / n; body.append(T(x, -h / 2 + 6 * math.sin(math.pi * i / n)))
    for i in range(20):      # right end
        a = -math.pi / 2 + math.pi * i / 19; body.append(T(w / 2 + 0.28 * h * math.cos(a), h / 2 * math.sin(a) + 6 * 0))
    for i in range(n + 1):   # bottom edge, right to left
        x = w / 2 - w * i / n; body.append(T(x, h / 2 + 6 * math.sin(math.pi * (n - i) / n)))
    for i in range(20):      # left end (the far side of the opening)
        a = math.pi / 2 + math.pi * i / 19; body.append(T(-w / 2 + 0.28 * h * math.cos(a), h / 2 * math.sin(a)))
    hole = [T(-w / 2 + 0.2 * h * math.cos(2 * math.pi * i / 30), 0.33 * h * math.sin(2 * math.pi * i / 30)) for i in range(30)]
    ridges = []
    for k in range(1, 7):
        y = -h / 2 + h * k / 7
        ridges.append([T(-w / 2 + 0.28 * h * math.cos(math.asin(max(-1, min(1, 2 * y / h)))) + 6, y + 6 * math.sin(math.pi * i / 20) * 0 + 4 * math.sin(math.pi * i / 20)) if i == 0 else
                       T(-w / 2 + w * i / 20, y + 6 * math.sin(math.pi * i / 20)) for i in range(21)])
    return body, hole, ridges


def main():
    font = TTFont("fonts/FiraSans-Bold.ttf")
    gs, cmap = font.getGlyphSet(), font.getBestCmap()
    upm = font["head"].unitsPerEm
    scale = 255.0 / upm
    x, base = 34.0, 272.0
    surf = cairo.ImageSurface(cairo.FORMAT_ARGB32, W, H)
    ctx = cairo.Context(surf)
    letters = []
    for i, ch in enumerate(TEXT):
        g = cmap[ord(ch)]
        rec = RecordingPen(); gs[g].draw(rec)
        polys = flatten(rec, scale, x, base)
        # each letter a little off its line and turned, as cut by hand
        cx0 = x + gs[g].width * scale / 2
        a, dy = rnd.uniform(-0.05, 0.05), rnd.uniform(-9, 9)
        polys = [[(cx0 + (px - cx0) * math.cos(a) - (py - 170) * math.sin(a), 170 + (px - cx0) * math.sin(a) + (py - 170) * math.cos(a) + dy)
                  for px, py in q] for q in polys]
        xs = [p[0] for q in polys for p in q]; ys = [p[1] for q in polys for p in q]
        letters.append((polys, (min(xs), min(ys), max(xs), max(ys))))
        x += gs[g].width * scale + 14.0
    for i, (polys, bb) in enumerate(letters):
        hatch(ctx, polys, bb, 100 + i)
    for i, (polys, bb) in enumerate(letters):
        fur(ctx, polys, 200 + i)
        trace(ctx, polys, 300 + i)
    # the rigatoni, after the name
    body, hole, ridges = rigatoni(x + 150, 168, 200, 104, -0.42)
    bx = [p[0] for p in body]; by = [p[1] for p in body]
    ctx.save(); path(ctx, [body]); ctx.clip()
    ctx.set_source_rgba(0.86, 0.64, 0.18, 0.95); ctx.paint()   # ochre pasta
    for k, rr in enumerate(ridges):
        ink(ctx, [rr], ORANGE if k % 2 else (0.55, 0.30, 0.08), 3.0 * K * 0.8)
    for _ in range(90):
        ctx.set_source_rgba(*LIME, 0.6); ctx.arc(rnd.uniform(min(bx), max(bx)), rnd.uniform(min(by), max(by)), 1.4, 0, 6.3); ctx.fill()
    ctx.restore()
    ctx.save(); path(ctx, [hole]); ctx.set_source_rgba(0.20, 0.06, 0.32, 1.0); ctx.fill(); ctx.restore()
    fur(ctx, [body], 400)
    trace(ctx, [body], 401)
    trace(ctx, [hole], 402)
    surf.write_to_png(OUT)
    if PREVIEW:
        bg = cairo.ImageSurface(cairo.FORMAT_ARGB32, W, H)
        c2 = cairo.Context(bg); c2.set_source_rgb(0.03, 0.03, 0.04); c2.paint(); c2.set_source_surface(surf); c2.paint()
        bg.write_to_png(PREVIEW)


if __name__ == "__main__":
    main()
