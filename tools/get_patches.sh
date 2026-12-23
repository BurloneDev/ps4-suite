#!/bin/sh
# Descarga la base de parches y genera assets/patches.bin. No se guarda en el
# repositorio porque su proyecto de origen no indica una licencia.
set -eu
cd "$(dirname "$0")/.."
url=https://github.com/illusion0001/PS4-PS5-Game-Patch/releases/latest/download/patch1.zip
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
curl -fsSL -o "$tmp/patch1.zip" "$url"
unzip -q "$tmp/patch1.zip" 'patches/xml/*' -d "$tmp"
python3 tools/make_bundle.py "$tmp/patches/xml" assets/patches.bin
cp "$tmp/patches/xml/build.txt" assets/patches-version.txt
cat assets/patches-version.txt
