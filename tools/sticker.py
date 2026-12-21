# The water-drop sticker (an insider): a die-cut vinyl sticker, white border, glossy blue drop, worn by years on the
# panel (faded print, rubbed spots, scuffs, dirt along the cut edge, dust). Drawn from scratch -> res/drop_sticker.png
import math, random
import cairocffi as cairo
import numpy as np
from PIL import Image, ImageFilter

W, H = 520, 700
cx, cy, R, tip = 260, 430, 150, 70           # the drop: a round bottom (cx, cy, R) and its tip at y = tip
random.seed(77)

def drop(ctx, grow):
    r = R + grow
    t = tip - grow * 1.25
    a = math.radians(38)                     # where the sides leave the circle
    ctx.new_path()
    ctx.move_to(cx, t)
    x1, y1 = cx + r * math.cos(a), cy - r * math.sin(a)
    ctx.curve_to(cx + 0.18 * r, t + 0.55 * (y1 - t), x1 - 0.02 * r, y1 - 0.42 * r, x1, y1)
    ctx.arc(cx, cy, r, -a, math.pi + a)
    x2 = cx - r * math.cos(a)
    ctx.curve_to(x2 + 0.02 * r, y1 - 0.42 * r, cx - 0.18 * r, t + 0.55 * (y1 - t), cx, t)
    ctx.close_path()

surf = cairo.ImageSurface(cairo.FORMAT_ARGB32, W, H)
ctx = cairo.Context(surf)
# the print: the drop
drop(ctx, 0)
g = cairo.LinearGradient(cx - R, tip, cx + R, cy + R)
g.add_color_stop_rgb(0.0, 0.62, 0.88, 0.98)
g.add_color_stop_rgb(0.45, 0.22, 0.62, 0.92)
g.add_color_stop_rgb(1.0, 0.07, 0.36, 0.78)
ctx.set_source(g); ctx.fill_preserve()
ctx.save(); ctx.clip()
rg = cairo.RadialGradient(cx - 40, cy - 40, 10, cx, cy, R * 1.25)          # depth: light inside, deep at the rim
rg.add_color_stop_rgba(0, 0.75, 0.93, 1.0, 0.55)
rg.add_color_stop_rgba(0.6, 0.3, 0.65, 0.95, 0.0)
rg.add_color_stop_rgba(1, 0.02, 0.18, 0.5, 0.55)
ctx.set_source(rg); ctx.paint()
ctx.restore()
# the glints: a long streak up the left, a soft one low right
ctx.save(); drop(ctx, 0); ctx.clip()
ctx.new_path()
ctx.move_to(cx - 30, tip + 70); ctx.curve_to(cx - 95, cy - 120, cx - 120, cy - 40, cx - 108, cy + 10)
ctx.curve_to(cx - 92, cy - 30, cx - 70, cy - 110, cx - 30, tip + 70); ctx.close_path()
ctx.set_source_rgba(1, 1, 1, 0.85); ctx.fill()
rg = cairo.RadialGradient(cx + 70, cy + 80, 4, cx + 70, cy + 80, 55)
rg.add_color_stop_rgba(0, 1, 1, 1, 0.55); rg.add_color_stop_rgba(1, 1, 1, 1, 0)
ctx.set_source(rg); ctx.paint()
ctx.restore()
surf.flush()
a = np.frombuffer(surf.get_data(), np.uint8).reshape(H, W, 4).astype(np.float32)   # BGRA premultiplied
pa = a[..., 3:4] / 255.0
prt = np.where(pa > 0, a[..., :3] / np.maximum(pa, 1e-6), 0)[..., ::-1] / 255.0     # the print, straight RGB
# the vinyl: the drop's outline grown evenly (a die cut 30 px round it), off-white, yellowed by age
dm = Image.fromarray((pa[..., 0] * 255).astype(np.uint8))
for _ in range(3):
    dm = dm.filter(ImageFilter.MaxFilter(21))
dm = dm.filter(ImageFilter.GaussianBlur(6))
mask = np.clip((np.asarray(dm, np.float32) / 255.0 - 0.5) * 6 + 0.5, 0, 1)
yy, xx = np.mgrid[0:H, 0:W]
vinyl = np.dstack([0.95 - 0.09 * yy / H, 0.94 - 0.09 * yy / H, 0.90 - 0.10 * yy / H])
rgb = vinyl * (1 - pa) + prt * pa
alpha = mask[..., None]
rng = np.random.default_rng(5)
# years: the print fades and yellows a little (sun from the left), the vinyl too
lum = rgb.mean(axis=2, keepdims=True)
rgb = rgb * 0.82 + lum * 0.18
rgb = rgb * np.array([1.0, 0.985, 0.94]) + 0.025
# the cut edge: dirt that collected along it (distance to the outside, blurred mask)
m = Image.fromarray((mask * 255).astype(np.uint8))
inner = np.asarray(m.filter(ImageFilter.MinFilter(5)).filter(ImageFilter.GaussianBlur(2.5)), np.float32) / 255.0
edge = np.clip(1.0 - inner, 0, 1) * mask
grime = edge[..., None] * np.array([0.30, 0.29, 0.26])
rgb = rgb * (1 - 0.35 * edge[..., None]) + grime * 0.2
# rubbed spots and scuffs: lighter, the ink worn to the vinyl underneath
wear = np.zeros((H, W), np.float32)
img = Image.new("L", (W, H), 0)
from PIL import ImageDraw
d = ImageDraw.Draw(img)
for _ in range(70):                                          # fine scratches, mostly one way (a hand wiping)
    x0, y0 = rng.uniform(60, W - 60), rng.uniform(60, H - 40)
    L = rng.uniform(15, 90); ang = rng.normal(-0.35, 0.25)
    d.line([(x0, y0), (x0 + L * math.cos(ang), y0 + L * math.sin(ang))], fill=int(rng.uniform(60, 170)), width=1)
for _ in range(6):                                           # rubbed spots
    x0, y0 = rng.uniform(140, W - 140), rng.uniform(160, H - 120)
    r = rng.uniform(6, 20)
    d.polygon([(x0 + r * math.cos(t) * rng.uniform(0.5, 1.1), y0 + 0.6 * r * math.sin(t) * rng.uniform(0.5, 1.1)) for t in np.linspace(0, 6.28, 9)], fill=int(rng.uniform(30, 80)))
wear = np.asarray(img.filter(ImageFilter.GaussianBlur(1.2)), np.float32) / 255.0
noise = rng.random((H, W)).astype(np.float32)
wear = np.clip(wear * (0.6 + 0.8 * noise), 0, 1)
rgb = rgb + (np.array([0.92, 0.91, 0.87]) - rgb) * wear[..., None] * 0.55
# the vinyl's grain and the panel's texture through it, and dust
grain = (rng.random((H, W)) - 0.5) * 0.05
rgb = rgb + grain[..., None]
dust = (rng.random((H, W)) < 0.0012).astype(np.float32)
dust = np.asarray(Image.fromarray((dust * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.7)), np.float32) / 255.0
rgb = rgb * (1 - 0.5 * dust[..., None]) + 0.55 * dust[..., None] * 0.5
# a faint fingerprint's gloss loss
fp = np.exp(-(((xx - 330) / 70.0) ** 2 + ((yy - 520) / 50.0) ** 2))
rings = 0.5 + 0.5 * np.sin(np.hypot(xx - 330, (yy - 520) * 1.3) * 0.9)
rgb = rgb * (1 - 0.025 * (fp * rings)[..., None])
# the edge's alpha: a hair soft, a few nicks
alpha_out = mask.copy()
nick = np.asarray(Image.fromarray((mask * 255).astype(np.uint8)).filter(ImageFilter.MinFilter(3)), np.float32) / 255.0
nicks = (rng.random((H, W)) < 0.25) & (mask > 0) & (nick < 0.5)
alpha_out[nicks] *= 0.4
out = np.dstack([np.clip(rgb, 0, 1) * 255, alpha_out * 255]).astype(np.uint8)
Image.fromarray(out, "RGBA").save("res/drop_sticker.png")
print("res/drop_sticker.png", out.shape)
