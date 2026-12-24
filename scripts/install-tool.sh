#!/bin/sh
# Copy one recognizer onto an N-Gage MMC and move every other .mdl out of recogs.
# Usage: scripts/install-tool.sh "/Volumes/NO NAME" ngprobe

set -eu

if [ "$#" -ne 2 ]; then
    echo "usage: $0 <card-mount> <tool-name>" >&2
    echo "example: $0 \"/Volumes/NO NAME\" nguser" >&2
    exit 1
fi

card=$1
tool=$2
root=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
src="$root/plugins/$tool.mdl"

if [ ! -f "$src" ]; then
    echo "missing plugin: $src" >&2
    exit 1
fi

if [ ! -d "$card" ]; then
    echo "card is not mounted: $card" >&2
    exit 1
fi

mkdir -p "$card/system/recogs" "$card/system/disabled"

for mdl in "$card/system/recogs"/*.mdl; do
    [ -e "$mdl" ] || continue
    base=$(basename "$mdl")
    mv "$mdl" "$card/system/disabled/$base"
done

cp "$src" "$card/system/recogs/$tool.mdl"
rm -f "$card/system/recogs"/._* "$card/system/disabled"/._*

echo "installed $tool.mdl"
echo "other recognizers are in system/disabled"
ls -l "$card/system/recogs"
