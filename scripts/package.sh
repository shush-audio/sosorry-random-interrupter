#!/usr/bin/env bash
# Package built SoSorry artifacts into dist/ zips. Run from the repo root
# after `cmake --build build`.
set -euo pipefail
cd "$(dirname "$0")/.."

VER=$(sed -n 's/^#define PLUG_VERSION_STR "\(.*\)"/\1/p' config.h)
OUT=build/out
DIST=dist
mkdir -p "$DIST"

case "$(uname -s)" in
  Linux)
    PLAT=linux-x86_64
    (cd "$OUT" && zip -qr "../../$DIST/SoSorry-$VER-$PLAT-vst3.zip" SoSorry.vst3)
    (cd "$OUT" && zip -qr "../../$DIST/SoSorry-$VER-$PLAT-clap.zip" SoSorry.clap SoSorry.clap.resources)
    (cd "$OUT" && zip -qr "../../$DIST/SoSorry-$VER-$PLAT-app.zip" SoSorry SoSorry.resources)
    ;;
  Darwin)
    PLAT=macos
    (cd "$OUT" && zip -qr "../../$DIST/SoSorry-$VER-$PLAT-vst3.zip" SoSorry.vst3)
    (cd "$OUT" && zip -qr "../../$DIST/SoSorry-$VER-$PLAT-clap.zip" SoSorry.clap)
    (cd "$OUT" && zip -qr "../../$DIST/SoSorry-$VER-$PLAT-app.zip" SoSorry.app)
    ;;
  MINGW*|MSYS*|CYGWIN*)
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/package-windows.ps1 -BuildDirectory build-windows
    ;;
  *)
    echo "unsupported platform: $(uname -s)" >&2
    exit 1
    ;;
esac

echo "packaged:"
ls -la "$DIST"
