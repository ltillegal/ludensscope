#!/usr/bin/env python3
"""Build genre profiles from LudensScopeAnalyze --spectrum output.

Reads the per-file third-octave band JSONL that Tools/AnalyzeFiles.cpp writes,
aggregates the tracks of one folder into a genre (median / p10 / p90 per band),
upsamples the 30 bands onto the display's 512 logarithmic bins and injects the
result into Source/ui/GenreProfiles.h, replacing any profile with the same
identifier and appending it to genreprofiles::all.

Conventions taken from the existing header: every curve is zero-mean over
100 Hz - 10 kHz, and the corridor is the p10-p90 spread of the measured tracks.
"""

import argparse
import json
import math
import os
import re
import sys

BANDS_HZ = [25.0, 31.5, 40.0, 50.0, 63.0, 80.0, 100.0, 125.0, 160.0, 200.0,
            250.0, 315.0, 400.0, 500.0, 630.0, 800.0, 1000.0, 1250.0, 1600.0, 2000.0,
            2500.0, 3150.0, 4000.0, 5000.0, 6300.0, 8000.0, 10000.0, 12500.0, 16000.0, 20000.0]

MIN_HZ, MAX_HZ, BINS = 20.0, 20000.0, 512
ANCHOR_LO, ANCHOR_HI = 100.0, 10000.0

SOURCE_NOTE = ("// Source: Tools/AnalyzeFiles.cpp (LudensScopeAnalyze --spectrum) "
               "and Tools/make_genre_header.py.")


def bin_hz(index):
    return MIN_HZ * (MAX_HZ / MIN_HZ) ** (index / (BINS - 1))


def percentile(values, q):
    ordered = sorted(values)
    if len(ordered) == 1:
        return ordered[0]
    position = (len(ordered) - 1) * q
    low = int(math.floor(position))
    high = min(low + 1, len(ordered) - 1)
    fraction = position - low
    return ordered[low] * (1.0 - fraction) + ordered[high] * fraction


def anchor_indices():
    return [i for i, hz in enumerate(BANDS_HZ) if ANCHOR_LO <= hz <= ANCHOR_HI]


def level_track(bands):
    """Keep the track's own band power.

    The corridor is the spread of real masters, so it has to keep the level
    differences between them: normalising every track first collapses the p10
    and p90 onto each other and the sleeve ends up thinner than the eighteen
    profiles that came before. The zero-mean step below runs on the aggregate
    instead.
    """
    return list(bands)


def upsample(bands):
    out = []
    for i in range(BINS):
        hz = bin_hz(i)
        if hz <= BANDS_HZ[0]:
            out.append(bands[0])
            continue
        if hz >= BANDS_HZ[-1]:
            out.append(bands[-1])
            continue
        j = 0
        while j + 1 < len(BANDS_HZ) and BANDS_HZ[j + 1] < hz:
            j += 1
        f0, f1 = BANDS_HZ[j], BANDS_HZ[j + 1]
        t = (math.log(hz) - math.log(f0)) / (math.log(f1) - math.log(f0))
        out.append(bands[j] * (1.0 - t) + bands[j + 1] * t)
    return out


def zero_mean(curve):
    idx = [i for i in range(BINS) if ANCHOR_LO <= bin_hz(i) <= ANCHOR_HI]
    mean = sum(curve[i] for i in idx) / len(idx)
    return [value - mean for value in curve]


def fmt_curve(curve):
    return ", ".join(f"{value:.2f}f" for value in curve)


def render_block(profile):
    return ("    inline const GenreProfile {ident} {{\n"
            "        \"{title}\", \"{label}\", {count},\n"
            "        {{ {median} }},\n"
            "        {{ {low} }},\n"
            "        {{ {high} }},\n"
            "    }};\n").format(**profile)


def remove_block(text, ident):
    pattern = re.compile(r"\n    inline const GenreProfile " + re.escape(ident) + r" \{.*?\n    \};\n",
                         re.S)
    return pattern.sub("\n", text)


def update_all(text, idents, dropped=()):
    match = re.search(r"(    inline const GenreProfile\* const all\[\] = \{\n)(.*?)(    \};\n)", text, re.S)
    if match is None:
        raise SystemExit("all[] not found in header")
    entries = [line.strip() for line in match.group(2).splitlines() if line.strip()]
    entries = [line for line in entries if line.rstrip(',') != ""]
    dropped = set(dropped)
    entries = [line for line in entries if line[len("&"):].rstrip(",") not in dropped]
    wanted = set(idents)
    present = {line[len("&"):].rstrip(",") for line in entries}
    # Replacing a profile must not move it to the end of the menu: the order in
    # all[] is the order the GENRE menu shows, so replace in place and append
    # only the idents that were not there yet.
    kept = [("&{},".format(line[len("&"):].rstrip(",")) if line[len("&"):].rstrip(",") in wanted
             else line)
            for line in entries]
    appended = ["&{},".format(ident) for ident in idents if ident not in present]
    body = "".join("        {}\n".format(line) for line in kept + appended)
    return text[:match.start()] + match.group(1) + body + match.group(3) + text[match.end():]


def collect(jsonl_path, wanted):
    """wanted: {genre: folder}; returns {genre: [bands, ...]}"""
    tracks = {genre: [] for genre in wanted}
    skipped = 0
    with open(jsonl_path, "r", encoding="utf-8") as stream:
        for line in stream:
            line = line.strip()
            if not line:
                continue
            record = json.loads(line)
            bands = record.get("bands") or []
            if len(bands) != len(BANDS_HZ):
                skipped += 1
                continue
            folder = os.path.basename(os.path.dirname(record["path"]))
            for genre, wanted_folder in wanted.items():
                if folder == wanted_folder:
                    tracks[genre].append(level_track(bands))
    if skipped:
        print("skipped {} malformed rows".format(skipped))
    return tracks


def build_profile(ident, title, label, tracks):
    count = len(tracks)
    if count == 0:
        raise SystemExit("no tracks for genre " + ident)
    medians, lows, highs = [], [], []
    for band in range(len(BANDS_HZ)):
        values = [track[band] for track in tracks]
        medians.append(percentile(values, 0.5))
        lows.append(percentile(values, 0.10))
        highs.append(percentile(values, 0.90))
    # One offset for all three curves, taken from the median: normalising the
    # corridor separately would slide p10 up towards the median and shrink the
    # sleeve by exactly the mean corridor width.
    median = upsample(medians)
    offset = zero_mean(median)
    shift = offset[0] - median[0]
    median = [value + shift for value in median]
    low = [value + shift for value in upsample(lows)]
    high = [value + shift for value in upsample(highs)]
    low = [min(lo, med - 1.5) for lo, med in zip(low, median)]
    high = [max(hi, med + 1.5) for hi, med in zip(high, median)]
    return {"ident": ident, "title": title, "label": label, "count": count,
            "median": fmt_curve(median), "low": fmt_curve(low), "high": fmt_curve(high)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--spectrum", help="JSONL from LudensScopeAnalyze --spectrum")
    parser.add_argument("--header", default="Source/ui/GenreProfiles.h")
    parser.add_argument("--genre", action="append", default=[],
                        metavar="TITLE=IDENT=LABEL=FOLDER",
                        help="e.g. DRILL=drill=drill=drill_uk")
    parser.add_argument("--drop", action="append", default=[], metavar="IDENT",
                        help="remove a profile and its entry from all[]")
    args = parser.parse_args()

    specs = []
    for raw in args.genre:
        parts = raw.split("=")
        if len(parts) != 4:
            raise SystemExit("bad --genre %r, need TITLE=IDENT=LABEL=FOLDER" % raw)
        specs.append(parts)
    if not specs and not args.drop:
        raise SystemExit("at least one --genre or --drop is required")
    if specs and not args.spectrum:
        raise SystemExit("--spectrum is required with --genre")

    wanted = {ident: folder for _, ident, _, folder in specs}
    tracks = collect(args.spectrum, wanted) if wanted else {}

    with open(args.header, "r", encoding="utf-8") as stream:
        text = stream.read()

    blocks = []
    idents = []
    for title, ident, label, folder in specs:
        profile = build_profile(ident, title, label, tracks[ident])
        blocks.append(render_block(profile))
        idents.append(ident)
        print("{:<10s} n={:<3d} median 100 Hz..20 kHz = {:+.1f} .. {:+.1f} dB".format(
            label, profile["count"],
            float(profile["median"].split(",")[6].strip().rstrip("f")),
            float(profile["median"].split(",")[-1].strip().rstrip("f"))))

    for ident in idents:
        text = remove_block(text, ident)
    for ident in args.drop:
        text = remove_block(text, ident)

    marker = "    inline const GenreProfile* const all[] = {"
    if marker not in text:
        raise SystemExit("all[] marker not found")
    text = text.replace(marker, "".join(blocks) + "\n" + marker)

    text = update_all(text, idents, args.drop)

    lines = text.splitlines(keepends=True)
    if len(lines) > 1 and lines[1].startswith("// Источник:"):
        lines[1] = SOURCE_NOTE + "\n"
    with open(args.header, "w", encoding="utf-8") as stream:
        stream.write("".join(lines))
    print("wrote", args.header)


if __name__ == "__main__":
    main()
