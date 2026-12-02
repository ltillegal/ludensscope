#!/usr/bin/env python3
"""Rebuild the Open Graph cards (1200x630) from the current UI render.

Usage: scripts/make-og.py [screenshot] [output-dir]

The screenshot defaults to docs/main-2x.png (or site/assets/ui-preview.jpg), the
cards are written as site/assets/og-en.png and og-ru.png.
"""

import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "site" / "assets"

SANS_BOLD = "/usr/share/fonts/liberation/LiberationSans-Bold.ttf"
SANS = "/usr/share/fonts/liberation/LiberationSans-Regular.ttf"
MONO = "/usr/share/fonts/TTF/JetBrainsMonoNerdFont-Regular.ttf"
FALLBACK = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"

W, H = 1200, 630
BG_TOP = (2, 24, 32)
BG_BOTTOM = (1, 12, 18)
GRID = (255, 255, 255, 7)
ACCENT = (123, 238, 255)
TEXT = (234, 248, 251)
SOFT = (207, 232, 240)
MUTE = (127, 154, 166)
DARK = (4, 20, 26)

CARDS = {
    "og-en.png": {
        "headline": ("See what ", "you hear."),
        "subtitle": ["Spectrum · BS.1770 LUFS", "Reference A–D · VU · 7 themes"],
        "badge": "PRO €19 · Lite free",
    },
    "og-ru.png": {
        "headline": ("Увидеть ", "звук."),
        "subtitle": ["Спектр · BS.1770 LUFS", "Референс A–D · VU · 7 тем"],
        "badge": "PRO 19 € · Lite бесплатно",
    },
}


def font(path, size):
    try:
        return ImageFont.truetype(path, size)
    except OSError:
        return ImageFont.truetype(FALLBACK, size)


def background():
    im = Image.new("RGB", (W, H), BG_TOP)
    draw = ImageDraw.Draw(im, "RGBA")

    for y in range(H):
        t = y / (H - 1)
        draw.line([(0, y), (W, y)],
                  fill=tuple(round(a + (b - a) * t) for a, b in zip(BG_TOP, BG_BOTTOM)))

    for x in range(0, W, 60):
        draw.line([(x, 0), (x, H)], fill=GRID)
    for y in range(0, H, 60):
        draw.line([(0, y), (W, y)], fill=GRID)

    return im


def letter_spaced(draw, xy, text, fnt, fill, spacing):
    x, y = xy
    for ch in text:
        draw.text((x, y), ch, font=fnt, fill=fill)
        x += draw.textlength(ch, font=fnt) + spacing


def make_card(spec, screenshot):
    im = background()
    draw = ImageDraw.Draw(im, "RGBA")

    # Window screenshot on the right, bleeding off the edge, with a soft shadow.
    shot_w = 700
    shot_h = round(shot_w * screenshot.height / screenshot.width)
    shot = screenshot.resize((shot_w, shot_h), Image.LANCZOS)

    radius = 12
    mask = Image.new("L", (shot_w, shot_h), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, shot_w - 1, shot_h - 1], radius, fill=255)

    shadow = Image.new("RGBA", (shot_w + 80, shot_h + 80), (0, 0, 0, 0))
    ImageDraw.Draw(shadow).rounded_rectangle([40, 40, 40 + shot_w, 40 + shot_h],
                                             radius + 4, fill=(0, 0, 0, 150))
    shadow = shadow.filter(ImageFilter.GaussianBlur(18))

    sx, sy = 600, 104
    im.paste(shadow, (sx - 40 + 6, sy - 40 + 14), shadow)
    im.paste(shot, (sx, sy), mask)

    # Logo and wordmark.
    logo = Image.open(OUT / "logo.png").convert("RGBA").resize((46, 46), Image.LANCZOS)
    im.paste(logo, (66, 54), logo)
    draw.text((122, 58), "LudensScope", font=font(SANS_BOLD, 27), fill=TEXT)

    # Headline in two colours.
    head_font = font(SANS_BOLD, 56)
    left, accent = spec["headline"]
    x = 66
    draw.text((x, 148), left, font=head_font, fill=TEXT)
    x += draw.textlength(left, font=head_font)
    draw.text((x, 148), accent, font=head_font, fill=ACCENT)

    # Subtitle.
    sub_font = font(SANS, 27)
    for i, line in enumerate(spec["subtitle"]):
        draw.text((66, 240 + i * 38), line, font=sub_font, fill=SOFT)

    # Price badge.
    badge_font = font(SANS_BOLD, 27)
    text_w = draw.textlength(spec["badge"], font=badge_font)
    draw.rounded_rectangle([66, 332, 66 + text_w + 56, 392], 15, fill=ACCENT)
    draw.text((66 + 28, 344), spec["badge"], font=badge_font, fill=DARK)

    # Formats line.
    letter_spaced(draw, (66, 566), "VST3 · AU · CLAP · AAX · STANDALONE",
                  font(MONO, 15), MUTE, 2.4)

    return im


def main():
    shot_path = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "docs" / "main-2x.png"

    if not shot_path.exists():
        shot_path = OUT / "ui-preview.jpg"

    screenshot = Image.open(shot_path).convert("RGB")

    for name, spec in CARDS.items():
        card = make_card(spec, screenshot)
        card.save(OUT / name, optimize=True)
        print("wrote", OUT / name, card.size)


if __name__ == "__main__":
    main()
