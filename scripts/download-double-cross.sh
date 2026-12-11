#!/bin/sh
# Fetches original ATI Double Cross v1.4 (Radeon technology demo) files and
# extracts Sushi.ati, Logo2.tga and Audio/SceneIntro.mp3 into
# sushi-cpp/data/double-cross/.
#
# The original files are ATI's and are NOT in this repository; this script only
# automates retrieval from a Wayback Machine snapshot. Nothing downloaded is
# committed (data/ is git-ignored).
set -eu

cd "$(dirname "$0")/.."
OUT=${1:-data/double-cross}
mkdir -p "$OUT/Audio"

TMP=${TMPDIR:-/tmp}
WORK=$(mktemp -d "$TMP/sushi-double-cross.XXXXXX")
trap 'rm -rf "$WORK"' EXIT

INSTALLER="$WORK/ATI-Demo-DoubleCross-v1.4.exe"
URL="https://web.archive.org/web/20140612021633id_/http://www2.ati.com/misc/demos/ATI-Demo-DoubleCross-v1.4.exe"

echo "downloading $URL"
curl -L --fail --max-time 300 -o "$INSTALLER" "$URL"

echo "extracting"
mkdir -p "$WORK/x"
if command -v 7z >/dev/null 2>&1; then
    7z x -o"$WORK/x" "$INSTALLER" >/dev/null
elif command -v cabextract >/dev/null 2>&1; then
    # The installer embeds a CAB; find its offset. Without 7z, let cabextract scan.
    cabextract -d "$WORK/x" "$INSTALLER" || true
else
    echo "need 7z (or cabextract) to unpack the InstallShield/CAB archive" >&2
    exit 1
fi

DEMO=$(find "$WORK/x" -maxdepth 3 -iname Sushi.ati -print -quit | sed 's|/Sushi.ati$||')
[ -n "$DEMO" ] || { echo "Sushi.ati not found after extraction" >&2; exit 1; }

cp "$DEMO/Sushi.ati" "$OUT/Sushi.ati"
[ ! -f "$DEMO/Logo2.tga" ] || cp "$DEMO/Logo2.tga" "$OUT/Logo2.tga"
[ ! -f "$DEMO/Audio/SceneIntro.mp3" ] || cp "$DEMO/Audio/SceneIntro.mp3" "$OUT/Audio/SceneIntro.mp3"

echo "assets ready in $OUT"
ls -la "$OUT" "$OUT/Audio" 2>/dev/null || true
