#!/bin/bash
# Baut das Release-Zip: dist/AdventureMod-<Version aus mod.toml>.zip
#   Werkzeuge/paket.sh [Bauordner]      (Vorgabe: build)
# Fehlt die DLL im Bauordner, wird zuerst mit der Linux-Toolchain gebaut.
# Inhalt: mods/adventuremod/{mod.toml,config.toml,bin/adventuremod.dll}, Strukturen/ (ohne _autosave),
#         LIESMICH.txt, LICENSE, THIRD_PARTY_NOTICES.md
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT="$PWD"
BAU="${1:-build}"
VERSION="$(sed -n 's/^version *= *"\(.*\)".*/\1/p' mod.toml | head -n1)"
[ -n "$VERSION" ] || { echo "Version in mod.toml nicht gefunden" >&2; exit 1; }
DLL="$BAU/adventuremod/bin/adventuremod.dll"

if [ ! -f "$DLL" ]; then
  echo "== DLL fehlt, es wird gebaut =="
  cmake -S . -B "$BAU" -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake -DCMAKE_BUILD_TYPE=Release
  cmake --build "$BAU" -j"$(nproc 2>/dev/null || echo 2)"
fi
[ -f "$DLL" ] || { echo "DLL nicht gefunden: $DLL" >&2; exit 1; }

STAGE="$(mktemp -d)"
trap 'rm -rf "$STAGE"' EXIT
mkdir -p "$STAGE/mods/adventuremod/bin" dist
cp mod.toml config.toml "$STAGE/mods/adventuremod/"
cp "$DLL" "$STAGE/mods/adventuremod/bin/"
cp -r Strukturen "$STAGE/Strukturen"
rm -rf "$STAGE/Strukturen/_autosave"
rm -f "$STAGE"/Strukturen/platzierungen_*.txt
find "$STAGE/Strukturen" \( -name '*.orig.cub' -o -name '__pycache__' -o -name '*.pyc' \) -prune -exec rm -rf {} +
sed "s/@VERSION@/$VERSION/" Werkzeuge/LIESMICH_Release.txt > "$STAGE/LIESMICH.txt"
cp LICENSE THIRD_PARTY_NOTICES.md "$STAGE/"

OUT="$ROOT/dist/AdventureMod-$VERSION.zip"
rm -f "$OUT"
( cd "$STAGE" && zip -q -r -X "$OUT" mods Strukturen LIESMICH.txt LICENSE THIRD_PARTY_NOTICES.md )
echo "Fertig: $OUT ($(du -h "$OUT" | cut -f1))"
