#!/bin/sh
# Publish a fork release to the public "ota" branch that devices poll:
#   https://raw.githubusercontent.com/ocean1791/Pico-page/ota/ota-v2/manifest.json
# Usage: tools/publish_fork_ota.sh BUILD_DIR NOTES_VI.md NOTES_EN.md
# BUILD_DIR must be a release build of a clean checkout tagged v$(cat firmware/version.txt).
set -eu
build=$1; notes_vi=$2; notes_en=$3
root=$(cd "$(dirname "$0")/.." && pwd)
base=https://raw.githubusercontent.com/ocean1791/Pico-page/ota/ota-v2/
work=$(mktemp -d)
git -C "$root" fetch origin ota 2>/dev/null || true
if git -C "$root" rev-parse --verify -q origin/ota >/dev/null; then
    git -C "$root" worktree add "$work/ota" origin/ota
    git -C "$work/ota" checkout -B ota
else
    git -C "$root" worktree add --detach "$work/ota"
    git -C "$work/ota" checkout --orphan ota
    git -C "$work/ota" rm -rfq .
fi
python3 "$root/tools/ota_manifest.py" --image "$build/pico_page_ota7.bin" --full \
    --notes "$notes_en" --notes-hant "$notes_en" --notes-en "$notes_en" --notes-vi "$notes_vi" \
    --base-url "$base" --out "$work/ota/ota-v2"
git -C "$work/ota" add -A ota-v2
git -C "$work/ota" commit -m "Publish firmware $(cat "$root/firmware/version.txt")"
git -C "$work/ota" push origin ota
git -C "$root" worktree remove --force "$work/ota"
