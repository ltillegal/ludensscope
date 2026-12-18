#!/usr/bin/env bash
#
# Package the Linux build as a .deb.
#
#   scripts/package-linux.sh <version> [output-dir] [build-dir]
#
# The Debian Architecture field and the file name follow the machine this runs
# on, so the arm64 CI job produces LudensScope-linux-arm64.deb with
# "Architecture: arm64" while the x86_64 job keeps LudensScope-linux.deb with
# "Architecture: amd64". Hardcoding either one made the other package
# uninstallable ("wrong architecture"), which is why this lives in a script
# that both the release and the build workflow exercise.
set -euo pipefail

VERSION="${1:?usage: package-linux.sh <version> [output-dir] [build-dir]}"
OUT_DIR="${2:-.}"
BUILD_DIR="${3:-build}"

case "$(uname -m)" in
  x86_64 | amd64) DEB_ARCH=amd64 ;;
  aarch64 | arm64) DEB_ARCH=arm64 ;;
  *)
    echo "package-linux.sh: unsupported machine $(uname -m)" >&2
    exit 1
    ;;
esac

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO_ROOT"

ARTEFACTS="$BUILD_DIR/LudensScope_artefacts/Release"

for artefact in "$ARTEFACTS/VST3/LudensScope.vst3" \
                "$ARTEFACTS/CLAP/LudensScope.clap" \
                "$ARTEFACTS/Standalone/LudensScope"; do
  if [[ ! -e "$artefact" ]]; then
    echo "package-linux.sh: missing $artefact (build first)" >&2
    exit 1
  fi
done

# Same trap as on macOS: the VST3 binary writes its version into moduleinfo.json
# when it is built, so a stale plug-in target inside a fresh package is visible
# to every host that lists the plug-in version.
MODULE_VERSION=$(grep -o '"Version"[[:space:]]*:[[:space:]]*"[^"]*"' \
                    "$ARTEFACTS/VST3/LudensScope.vst3/Contents/Resources/moduleinfo.json" 2>/dev/null \
                    | head -n 1 | sed 's/.*"\([^"]*\)"$/\1/')
if [[ "$MODULE_VERSION" != "$VERSION" ]]; then
  echo "package-linux.sh: VST3 moduleinfo says version '$MODULE_VERSION' but this package is '$VERSION'" >&2
  echo "                  build all targets, not just Standalone" >&2
  exit 1
fi

if [[ "$DEB_ARCH" == "arm64" ]]; then
  DEB_NAME="LudensScope-linux-arm64.deb"
else
  DEB_NAME="LudensScope-linux.deb"
fi

rm -rf pkgroot
mkdir -p pkgroot/DEBIAN pkgroot/usr/lib/vst3 pkgroot/usr/lib/clap \
         pkgroot/usr/bin pkgroot/usr/share/applications \
         pkgroot/usr/share/icons/hicolor/256x256/apps

cp -R "$ARTEFACTS/VST3/LudensScope.vst3" pkgroot/usr/lib/vst3/
cp -R "$ARTEFACTS/CLAP/LudensScope.clap" pkgroot/usr/lib/clap/
install -Dm755 "$ARTEFACTS/Standalone/LudensScope" pkgroot/usr/bin/ludensscope
install -Dm644 Source/assets/app-icon-256.png \
        pkgroot/usr/share/icons/hicolor/256x256/apps/ludensscope.png

cat > pkgroot/usr/share/applications/ludensscope.desktop <<'DESKTOP'
[Desktop Entry]
Name=LudensScope
Comment=Stereo audio analyzer
Exec=ludensscope
Icon=ludensscope
Terminal=false
Type=Application
Categories=AudioVideo;Audio;
DESKTOP

cat > pkgroot/DEBIAN/control <<CONTROL
Package: ludensscope
Version: ${VERSION}
Section: sound
Priority: optional
Architecture: ${DEB_ARCH}
Maintainer: ltillegal <alek.ludens@gmail.com>
Depends: libasound2 | libasound2t64, libcurl4 | libcurl4t64, libfontconfig1, libfreetype6, libstdc++6, libx11-6, libxext6, libxinerama1, libxrandr2, libxrender1, libgl1
Description: Stereo audio analyzer (VST3, CLAP, standalone)
 Spectrum, BS.1770 loudness, true peak, ORIG/REF reference, gain staging and VU.
CONTROL

mkdir -p "$OUT_DIR"
if command -v dpkg-deb >/dev/null 2>&1; then
  dpkg-deb --build --root-owner-group pkgroot "$OUT_DIR/$DEB_NAME"
  dpkg-deb -f "$OUT_DIR/$DEB_NAME" Package Version Architecture
else
  # Arch and friends ship no dpkg, and a .deb is just an ar archive of
  # debian-binary, control.tar.xz and data.tar.xz. Building it by hand keeps
  # the local packaging flow identical to the one CI runs.
  tmp_dir="$(mktemp -d)"
  printf '2.0\n' > "$tmp_dir/debian-binary"
  ( cd pkgroot/DEBIAN && tar -cJf "$tmp_dir/control.tar.xz" . )
  tar -cJf "$tmp_dir/data.tar.xz" --exclude=./DEBIAN -C pkgroot .
  rm -f "$OUT_DIR/$DEB_NAME"
  ar rcs "$OUT_DIR/$DEB_NAME" \
     "$tmp_dir/debian-binary" "$tmp_dir/control.tar.xz" "$tmp_dir/data.tar.xz"
  rm -rf "$tmp_dir"
  echo "$OUT_DIR/$DEB_NAME ($DEB_ARCH, ar fallback - no dpkg-deb here)"
fi
