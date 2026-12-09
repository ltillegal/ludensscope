#!/bin/sh
# Finish a built standalone app: stamp the Core Audio tap usage text, install
# the app icon and re-sign. Editing Info.plist or Resources breaks the signature,
# so all three steps always go together.
set -eu

app="${1:-}"
plist="$app/Contents/Info.plist"

[ -n "$app" ] || { echo "usage: $0 <LudensScope.app>" >&2; exit 1; }
[ -f "$plist" ] || exit 0

here="$(cd "$(dirname "$0")" && pwd)"
icon="$here/../Source/assets/app-icon.icns"

/usr/libexec/PlistBuddy -c 'Delete :NSAudioCaptureUsageDescription' "$plist" >/dev/null 2>&1 || true
/usr/libexec/PlistBuddy -c 'Add :NSAudioCaptureUsageDescription string LudensScope records the audio this Mac is playing so it can measure it.' "$plist"

if [ -f "$icon" ]; then
  mkdir -p "$app/Contents/Resources"
  cp "$icon" "$app/Contents/Resources/LudensScope.icns"
  /usr/libexec/PlistBuddy -c 'Delete :CFBundleIconFile' "$plist" >/dev/null 2>&1 || true
  /usr/libexec/PlistBuddy -c 'Add :CFBundleIconFile string LudensScope.icns' "$plist"
fi

codesign --force --deep --sign - "$app" >/dev/null
