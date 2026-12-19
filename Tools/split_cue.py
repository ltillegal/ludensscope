#!/usr/bin/env python3
"""Split an image + CUE sheet into per-track FLAC files with ffmpeg.

The calibration corpus needs per-track spectra: a whole album image measures
the average of the album, and a reference track has to be a track.

Usage:
    split_cue.py [--ffmpeg PATH] [--out DIR] album.cue [more.cue ...]

Layout: OUT/<album artist>/<album>/<NN> - <title>.flac, which keeps albums
that share a title apart and sorts correctly. The cue encoding is tried as
UTF-8, then CP1251 (Russian rips), then Mac Roman.
"""

import argparse
import os
import re
import subprocess
import sys

ENCODINGS = ("utf-8-sig", "cp1251", "mac_roman")


def read_cue(path):
    data = open(path, "rb").read()
    for encoding in ENCODINGS:
        try:
            return data.decode(encoding)
        except UnicodeDecodeError:
            continue
    return data.decode("latin-1")


def parse_cue(text):
    album_title = ""
    album_artist = ""
    files = []
    current = None
    track = None

    for raw in text.splitlines():
        line = raw.strip()

        if not line:
            continue

        match = re.match(r'FILE\s+"(.+?)"\s+\w+', line, re.I)
        if match:
            current = {"file": match.group(1), "tracks": []}
            files.append(current)
            track = None
            continue

        match = re.match(r'TRACK\s+(\d+)\s+AUDIO', line, re.I)
        if match:
            track = {"number": int(match.group(1)), "title": "",
                     "performer": "", "index01": None}
            if current is not None:
                current["tracks"].append(track)
            else:
                current = {"file": None, "tracks": [track]}
                files.append(current)
            continue

        if track is None:
            match = re.match(r'TITLE\s+"(.*)"', line, re.I)
            if match:
                album_title = match.group(1)
            match = re.match(r'PERFORMER\s+"(.*)"', line, re.I)
            if match:
                album_artist = match.group(1)
            continue

        match = re.match(r'TITLE\s+"(.*)"', line, re.I)
        if match and not track["title"]:
            track["title"] = match.group(1)
            continue

        match = re.match(r'PERFORMER\s+"(.*)"', line, re.I)
        if match and not track["performer"]:
            track["performer"] = match.group(1)
            continue

        match = re.match(r'INDEX\s+01\s+(\d+):(\d+):(\d+)', line, re.I)
        if match:
            frames = int(match.group(1)) * 60 * 75 + int(match.group(2)) * 75 + int(match.group(3))
            track["index01"] = frames

    return album_artist, album_title, files


def seconds(frames):
    return frames / 75.0


def safe(name):
    name = re.sub(r'[\\/:*?"<>|]+', "_", name).strip().strip(".")
    return name or "untitled"


def probe_duration(ffmpeg, image):
    ffprobe = os.path.join(os.path.dirname(ffmpeg), "ffprobe")
    if not os.path.exists(ffprobe):
        ffprobe = "ffprobe"
    result = subprocess.run([ffprobe, "-v", "error", "-show_entries", "format=duration",
                             "-of", "default=nw=1:nk=1", image],
                            capture_output=True, text=True)
    try:
        return float(result.stdout.strip())
    except ValueError:
        return None


def split_one(cue_path, out_dir, ffmpeg):
    text = read_cue(cue_path)
    album_artist, album_title, files = parse_cue(text)
    folder = os.path.join(out_dir, safe(album_artist or "Unknown Artist"),
                          safe(album_title or os.path.splitext(os.path.basename(cue_path))[0]))
    os.makedirs(folder, exist_ok=True)
    made = []

    for entry in files:
        if not entry.get("file") or not entry["tracks"]:
            continue

        image = os.path.join(os.path.dirname(cue_path), entry["file"])
        if not os.path.exists(image):
            print("missing image: {} (from {})".format(image, cue_path), file=sys.stderr)
            continue

        total = probe_duration(ffmpeg, image)
        starts = [seconds(t["index01"]) if t["index01"] is not None else None
                  for t in entry["tracks"]]

        for position, track in enumerate(entry["tracks"]):
            start = starts[position]

            if start is None:
                print("no INDEX 01: {} track {}".format(cue_path, track["number"]), file=sys.stderr)
                continue

            end = starts[position + 1] if position + 1 < len(starts) else total

            if end is None:
                print("cannot tell where track {} ends in {}".format(track["number"], cue_path),
                      file=sys.stderr)
                continue

            name = "{:02d} - {}.flac".format(track["number"], safe(track["title"] or "Track"))
            target = os.path.join(folder, name)
            command = [ffmpeg, "-v", "error", "-y", "-ss", "{:.3f}".format(start),
                       "-t", "{:.3f}".format(max(0.0, end - start)), "-i", image,
                       "-c:a", "flac", "-compression_level", "5",
                       "-map_metadata", "-1", target]
            result = subprocess.run(command, capture_output=True, text=True)

            if result.returncode != 0:
                print("ffmpeg failed for {}: {}".format(target, result.stderr.strip()), file=sys.stderr)
                continue

            made.append(target)

    print("{}: {} tracks".format(cue_path, len(made)))
    return made


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ffmpeg", default="/opt/homebrew/bin/ffmpeg")
    parser.add_argument("--out", required=True)
    parser.add_argument("cues", nargs="+")
    args = parser.parse_args()

    for cue in args.cues:
        split_one(cue, args.out, args.ffmpeg)


if __name__ == "__main__":
    main()
