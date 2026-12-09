#!/bin/sh
# Stamp the Core Audio tap usage text into a built standalone app and re-sign it.
# macOS refuses the tap prompt without the key, and editing Info.plist breaks the
# signature, so the two steps always go together.
set -eu

app="${1:-}"
plist="$app/Contents/Info.plist"

[ -n "$app" ] || { echo "usage: $0 <LudensScope.app>" >&2; exit 1; }
[ -f "$plist" ] || exit 0

/usr/libexec/PlistBuddy -c 'Delete :NSAudioCaptureUsageDescription' "$plist" >/dev/null 2>&1 || true
/usr/libexec/PlistBuddy -c 'Add :NSAudioCaptureUsageDescription string LudensScope records the audio this Mac is playing so it can measure it.' "$plist"
codesign --force --deep --sign - "$app" >/dev/null
