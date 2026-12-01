#!/usr/bin/env bash
# Rebuild site/assets/preview-themes.{mp4,webm} from seven theme renders.
#
# Usage: scripts/make-theme-preview.sh [dir-with-theme-renders]
# The directory must contain theme-0-2x.png ... theme-6-2x.png (the UI snapshot
# test writes them) and defaults to docs/.
set -euo pipefail

src="${1:-docs}"
out="$(cd "$(dirname "$0")/.." && pwd)/site/assets"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

frames=(0 1 2 3 4 5 6 0)   # back to Blue so the loop closes
dur=1.4
fade=0.25

args=()
for i in "${frames[@]}"; do
  args+=(-loop 1 -t "$dur" -i "$src/theme-$i-2x.png")
done

filter=""
for idx in "${!frames[@]}"; do
  filter+="[$idx:v]scale=848:560,setsar=1,fps=12,format=yuv420p[v$idx];"
done

last="v0"
offset=0
for idx in $(seq 1 $((${#frames[@]} - 1))); do
  offset=$(awk -v o="$offset" -v d="$dur" -v f="$fade" 'BEGIN { print o + d - f }')
  filter+="[$last][v$idx]xfade=transition=fade:duration=$fade:offset=$offset[x$idx];"
  last="x$idx"
done
filter="${filter%;}"

ffmpeg -hide_banner -loglevel error -y "${args[@]}" -filter_complex "$filter" -map "[$last]" \
  -c:v libx264 -preset slow -crf 23 -pix_fmt yuv420p -movflags +faststart -an "$tmp/p.mp4"
ffmpeg -hide_banner -loglevel error -y -i "$tmp/p.mp4" \
  -c:v libvpx-vp9 -crf 34 -b:v 0 -row-mt 1 -speed 2 -an "$tmp/p.webm"

cp "$tmp/p.mp4" "$out/preview-themes.mp4"
cp "$tmp/p.webm" "$out/preview-themes.webm"
printf 'wrote %s (%s bytes) and %s (%s bytes)\n' \
  "$out/preview-themes.mp4" "$(stat -c%s "$out/preview-themes.mp4")" \
  "$out/preview-themes.webm" "$(stat -c%s "$out/preview-themes.webm")"
