#!/bin/sh
# Fetches original ATI Pipe Dream v1.1 (Radeon 9700 technology demo) files and
# extracts Sushi.ati + Audio/AnimusicIntro.mp3 into sushi-cpp/data/pipedream/
# (or the directory passed as $1).
#
# Original files are ATI / Animusic copyrighted material; this script only
# automates retrieval from a Wayback Machine snapshot. Downloaded assets are not
# committed (data/ is git-ignored); retrieval does not imply redistribution.
set -eu

cd "$(dirname "$0")/.."
OUT=${1:-data/pipedream}
mkdir -p "$OUT/Audio"

TMP=${TMPDIR:-/tmp}
WORK=$(mktemp -d "$TMP/sushi-pipedream.XXXXXX")
trap 'rm -rf "$WORK"' EXIT

INSTALLER=${SKIP_DOWNLOAD_INSTALLER:-${LOCAL_INSTALLER:-}}
if [ -z "$INSTALLER" ]; then
    INSTALLER="$WORK/ATI-9700-PipeDream-Demo-v1.1.exe"
    URL="https://web.archive.org/web/20140612021633id_/http://www2.ati.com/misc/demos/ATI-9700-PipeDream-Demo-v1.1.exe"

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
# Fallback: find Sushi.ati case-insensitively ourselves if sed pattern misses case.
if [ -z "$DEMO" ]; then
    ATI=$(find "$WORK/x" -maxdepth 4 -iname sushi.ati -print -quit)
    [ -n "$ATI" ] || { echo "Sushi.ati not found after extraction" >&2; exit 1; }
    DEMO=$(dirname "$ATI")
fi

SUSHI=$(find "$DEMO" -maxdepth 1 -iname sushi.ati -print -quit)
[ -n "$SUSHI" ] || { echo "Sushi.ati not found in $DEMO" >&2; exit 1; }
cp "$SUSHI" "$OUT/Sushi.ati"

# music: original Pipe Dream uses Audio/AnimusicIntro.mp3
MUSIC=$(find "$DEMO" -maxdepth 3 -iname AnimusicIntro.mp3 -print -quit)
if [ -n "$MUSIC" ]; then
    cp "$MUSIC" "$OUT/Audio/AnimusicIntro.mp3"
else
    echo "warning: AnimusicIntro.mp3 not found; rendering works silently" >&2
fi

echo "assets ready in $OUT"
ls -la "$OUT" "$OUT/Audio" 2>/dev/null || true
