#!/bin/sh
# Fetches original ATI Toy Shop v1.2 (Radeon X1800 technology demo) files and
# extracts Sushi.ati + Audio/SceneIntro.wav into sushi-cpp/data/toy-shop/
# (or the directory passed as $1).
#
# Original files are ATI copyrighted material; this script only automates
# retrieval from a Wayback Machine snapshot. Downloaded assets are not committed
# (data/ is git-ignored); retrieval does not imply redistribution.
set -eu

cd "$(dirname "$0")/.."
OUT=${1:-data/toy-shop}
mkdir -p "$OUT/Audio"

TMP=${TMPDIR:-/tmp}
WORK=$(mktemp -d "$TMP/sushi-toyshop.XXXXXX")
trap 'rm -rf "$WORK"' EXIT

INSTALLER=${SKIP_DOWNLOAD_INSTALLER:-${LOCAL_INSTALLER:-}}
if [ -z "$INSTALLER" ]; then
    INSTALLER="$WORK/ati-demo-toyshop-v1.2.exe"
    URL="https://web.archive.org/web/20140612021633id_/http://www2.ati.com/misc/demos/ati-demo-toyshop-v1.2.exe"

    echo "downloading $URL"
    curl -L --fail --max-time 300 -o "$INSTALLER" "$URL"
else
    echo "using local installer $INSTALLER"
fi

echo "extracting"
mkdir -p "$WORK/x"
if command -v 7z >/dev/null 2>&1; then
    7z x -o"$WORK/x" "$INSTALLER" >/dev/null
elif command -v cabextract >/dev/null 2>&1; then
    cabextract -d "$WORK/x" "$INSTALLER" || true
else
    echo "need 7z (or cabextract) to unpack the installer" >&2
    exit 1
fi

DEMO=$(find "$WORK/x" -maxdepth 4 -iname Sushi.ati -print -quit | sed 's|/Sushi.ati$||' | head -1)
if [ -z "$DEMO" ]; then
    ATI=$(find "$WORK/x" -maxdepth 4 -iname sushi.ati -print -quit)
    [ -n "$ATI" ] || { echo "Sushi.ati not found after extraction" >&2; exit 1; }
    DEMO=$(dirname "$ATI")
fi

SUSHI=$(find "$DEMO" -maxdepth 1 -iname sushi.ati -print -quit)
[ -n "$SUSHI" ] || { echo "Sushi.ati not found in $DEMO" >&2; exit 1; }
cp "$SUSHI" "$OUT/Sushi.ati"

# music: original Toy Shop uses Audio/SceneIntro.wav
MUSIC=$(find "$DEMO" -maxdepth 3 -iname SceneIntro.wav -print -quit)
if [ -n "$MUSIC" ]; then
    cp "$MUSIC" "$OUT/Audio/SceneIntro.wav"
else
    echo "warning: SceneIntro.wav not found; rendering works silently" >&2
fi

echo "assets ready in $OUT"
ls -la "$OUT" "$OUT/Audio" 2>/dev/null || true
