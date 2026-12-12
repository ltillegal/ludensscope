#!/usr/bin/env python3
"""Draw the calibrated genre profiles side by side.

Reads Source/ui/GenreProfiles.h, converts every median to the display domain
exactly as GenreSleeve/SpectrumView draw it (-3 dB/oct band-to-bin correction,
one anchor over 100 Hz-10 kHz, ~1/3-octave smoothing, 4.5 dB minimum half
width) and writes docs/genre-curves.png: the sleeves on the left, the
difference from POP on the right, which is where the profiles actually differ.

    python3 Tools/plot_genre_curves.py            # from the repo root
"""
import re, math
from PIL import Image, ImageDraw, ImageFont

txt = open("Source/ui/GenreProfiles.h", encoding="utf-8").read()
parts = re.split(r"inline const GenreProfile (\w+) \{", txt)
profiles = {}
for i in range(1, len(parts), 2):
    name = parts[i]
    body = parts[i+1]
    arrs = re.findall(r"\{([^{}]+)\}", body)[:3]
    med, low, high = [[float(x.strip().rstrip("f")) for x in a.split(",") if x.strip()] for a in arrs]
    profiles[name] = (med, low, high)

BINS = 512
def hz(i): return 20.0 * (20000.0 / 20.0) ** (i / (BINS - 1))
def corr(f): return -10.0 * math.log10(f / 1000.0)

def smooth(curve, radius=20):
    src = list(curve)
    out = []
    for i in range(BINS):
        a = max(0, i - radius)
        b = min(BINS - 1, i + radius)
        out.append(sum(src[a:b + 1]) / (b - a + 1))
    return out

def display(profile):
    """Same steps as drawGenreSleeve: band power -> display domain, one anchor, smoothing."""
    med, low, high = profile
    m = smooth([med[i] + corr(hz(i)) for i in range(BINS)])
    l = smooth([low[i] + corr(hz(i)) for i in range(BINS)])
    h = smooth([high[i] + corr(hz(i)) for i in range(BINS)])
    idx = [i for i in range(BINS) if 100.0 <= hz(i) <= 10000.0]
    off = sum(m[i] for i in idx) / len(idx)
    l = [min(l[i], m[i] - 4.5) for i in range(BINS)]
    h = [max(h[i], m[i] + 4.5) for i in range(BINS)]
    return ([v - off for v in m], [v - off for v in l], [v - off for v in h])

order = [("pop", "POP", (255, 214, 102)),
         ("hip_hop", "HIP-HOP", (170, 170, 175)),
         ("drill", "DRILL", (90, 220, 255)),
         ("phonk", "PHONK", (255, 120, 190)),
         ("hyperpop", "HYPERPOP", (140, 255, 170)),
         ("slap", "SLAP HOUSE", (255, 170, 90)),
         ("speech", "SPEECH", (200, 160, 255)),
         ("lofi", "LO-FI", (230, 190, 120)),
         ("chillhop", "CHILLHOP", (170, 220, 200))]

curves = {key: display(profiles[key]) for key, _, _ in order}

W, H = 1720, 880
BG = (14, 34, 40)
GRID = (30, 60, 68)
FG = (210, 230, 235)
img = Image.new("RGB", (W, H), BG)
d = ImageDraw.Draw(img)
try:
    font = ImageFont.truetype("/usr/share/fonts/TTF/DejaVuSans.ttf", 17)
    small = ImageFont.truetype("/usr/share/fonts/TTF/DejaVuSans.ttf", 14)
    title = ImageFont.truetype("/usr/share/fonts/TTF/DejaVuSans.ttf", 20)
except Exception:
    font = small = title = ImageFont.load_default()

panels = [(60, 90, 780, 760), (900, 90, 1620, 760)]

def xmap(left, right, i):
    t = math.log(hz(i) / 20.0) / math.log(1000.0)
    return left + t * (right - left)

def ymap(top, bottom, v, lo, hi):
    return bottom - (v - lo) / (hi - lo) * (bottom - top)

labels = [20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000]

# --- panel 1: the sleeves in display space
left, top, right, bottom = panels[0]
allv = []
for key, _, _ in order:
    med, low, high = curves[key]
    allv += [min(low), max(high)]
lo, hi = math.floor(min(allv)), math.ceil(max(allv))
for f in range(int(lo), int(hi) + 1, 6):
    y = ymap(top, bottom, f, lo, hi)
    d.line([(left, y), (right, y)], fill=GRID)
    d.text((left - 42, y - 8), f"{f}", fill=FG, font=small)
for f in labels:
    x = left + math.log(f / 20.0) / math.log(1000.0) * (right - left)
    d.line([(x, top), (x, bottom)], fill=GRID)
    d.text((x - 14, bottom + 8), f"{f}", fill=FG, font=small)
d.rectangle([left, top, right, bottom], outline=(60, 100, 110))
d.text((left, top - 30), "genre sleeves, display space (dB, anchored 100 Hz-10 kHz)", fill=FG, font=title)

for key, name, color in order:
    med, low, high = curves[key]
    # corridor of the two new shine
    if key in ("drill", "hyperpop"):
        upper = [(xmap(left, right, i), ymap(top, bottom, high[i], lo, hi)) for i in range(0, BINS, 2)]
        lower = [(xmap(left, right, i), ymap(top, bottom, low[i], lo, hi)) for i in range(0, BINS, 2)][::-1]
        overlay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        od = ImageDraw.Draw(overlay)
        od.polygon(upper + lower, fill=color + (36,))
        img.paste(Image.alpha_composite(img.convert("RGBA"), overlay).convert("RGB"), (0, 0))
        d = ImageDraw.Draw(img)
    d.line([(xmap(left, right, i), ymap(top, bottom, med[i], lo, hi)) for i in range(0, BINS, 2)],
           fill=color, width=3)

lx = left + 20
for key, name, color in order:
    d.line([(lx, top + 22 + 26 * order.index((key, name, color))), (lx + 34, top + 22 + 26 * order.index((key, name, color)))],
           fill=color, width=4)
    d.text((lx + 44, top + 14 + 26 * order.index((key, name, color))), name, fill=FG, font=font)

# --- panel 2: deviation from POP, which is what makes the difference readable
left, top, right, bottom = panels[1]
base = curves["pop"][0]
devs = {key: [curves[key][0][i] - base[i] for i in range(BINS)] for key, _, _ in order}
lim = 12.0
for f in range(-12, 13, 3):
    y = ymap(top, bottom, f, -lim, lim)
    d.line([(left, y), (right, y)], fill=GRID)
    d.text((left - 40, y - 8), f"{f:+d}", fill=FG, font=small)
for f in labels:
    x = left + math.log(f / 20.0) / math.log(1000.0) * (right - left)
    d.line([(x, top), (x, bottom)], fill=GRID)
    d.text((x - 14, bottom + 8), f"{f}", fill=FG, font=small)
d.line([(left, ymap(top, bottom, 0, -lim, lim)), (right, ymap(top, bottom, 0, -lim, lim))], fill=(120, 150, 160), width=1)
d.rectangle([left, top, right, bottom], outline=(60, 100, 110))
d.text((left, top - 30), "difference from POP (dB, >0 = brighter than pop)", fill=FG, font=title)

for key, name, color in order:
    if key == "pop":
        continue
    d.line([(xmap(left, right, i), ymap(top, bottom, devs[key][i], -lim, lim)) for i in range(0, BINS, 2)],
           fill=color, width=3)

img.save("docs/genre-curves.png")
print("wrote docs/genre-curves.png")
