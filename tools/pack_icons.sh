#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Package the artwork and the two independent launcher folders offline.
set -euo pipefail
kappdata=$(realpath "${1:?Pass the path to KodeOS/tools/kappdata.py}")
cd "$(dirname "$0")/.."
mkdir -p build
work=$(mktemp -d "$PWD/build/icons.XXXXXXXX")
echo "Unpacked assets for review: $work"
mkdir "$work/appdata"
cp appdata/{icon.svg,icon.png,app.json} "$work/appdata/"
cp docs/ICON.md "$work/README.md"
python3 - <<'PY'
from pathlib import Path
import json
from PIL import Image
src = Path('appdata')
if json.loads((src / 'app.json').read_text()).get('icon') != 'icon.png':
    raise SystemExit('app.json must select icon.png')
with Image.open(src / 'icon.png') as im:
    if im.format != 'PNG' or im.size != (1024, 1024) or im.mode != 'RGB' or 'transparency' in im.info:
        raise SystemExit('Expected an opaque RGB 1024 x 1024 cover')
    im.verify()
PY
for side in 128 64; do
    dest="$work/launcher-$side/dot_reader"
    digest=$(python3 "$kappdata" build "$work/appdata" "$dest" --icon-size "$side")
    test "$digest" = "$(python3 "$kappdata" digest "$dest")"
    python3 - "$dest" "$side" <<'PY'
import json, sys
from pathlib import Path
dest, side = Path(sys.argv[1]), int(sys.argv[2])
data = (dest / 'icon.k64').read_bytes()
metadata = json.loads(Path('appdata/app.json').read_text())
if json.loads((dest / 'app.json').read_text()) != dict(metadata, icon='icon.k64'):
    raise SystemExit('Launcher metadata mismatch')
if len(data) != 3*side**2 or data[2*side**2:] != b'\xff'*side**2:
    raise SystemExit('Unexpected launcher icon size or alpha')
print(f'{side} px launcher icon checked, {len(data)} bytes')
PY
done
if [[ ${2:-} == --screenshots ]]; then
    mkdir "$work/screenshots"
    frames=(home popular theme-mint qwerty themes)
    for i in "${!frames[@]}"; do
        frame=${frames[i]}
        convert "build-sim/$frame.ppm" -strip "PNG24:$work/screenshots/0$((i+1))-$frame.png"
    done
fi
(
    cd "$work"
    find . -type f ! -name SHA256SUMS.txt -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS.txt
    zip -q -r dot-browser-icons.zip .
    unzip -tq dot-browser-icons.zip
    mv dot-browser-icons.zip ../dot-browser-icons.zip
)
echo 'Created build/dot-browser-icons.zip'
