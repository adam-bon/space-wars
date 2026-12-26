#!/usr/bin/env bash
# Builds the web version of Space Wars into docs/ (served by GitHub Pages).
#   ./build.sh        the live game, in docs/
#   ./build.sh test   the test site, in docs/test/
#   ./build.sh 2.0    version 2.0, in docs/2.0/
# Needs Emscripten (emcc) on the PATH.
set -euo pipefail
cd "$(dirname "$0")"

OUT=docs
EXTRA=
if [ "${1:-}" = test ] || [ "${1:-}" = 2.0 ]; then
  OUT="docs/$1"
  EXTRA=-sSINGLE_FILE=1   # all in index.html, so a refresh always gets the latest
fi
mkdir -p "$OUT/Resources"

# The two computers in a co-op game have to be running the same code, so the page
# gets a number that changes whenever any of it does.
BUILD=$(cat src/*.c lib/*.c lib/*.h web/*.js web/*.html | sha256sum | cut -c1-10)
sed "s/%BUILD%/$BUILD/" web/shell.html > build_shell.html

# The game's main() is renamed so lib/swingame_web.c can wrap it.
emcc -c src/SpaceWars.c -o build_spacewars.o -Ilib -std=c99 -O2 -Dmain=spacewars_main
emcc build_spacewars.o lib/swingame_web.c lib/coop.c lib/tuning.c $EXTRA \
  -Ilib -std=c99 -O2 \
  -sASYNCIFY -sASYNCIFY_STACK_SIZE=65536 \
  -sFORCE_FILESYSTEM=1 \
  -sDEFAULT_LIBRARY_FUNCS_TO_INCLUDE='$stringToUTF8,$UTF8ToString' \
  -sALLOW_MEMORY_GROWTH=1 -sTOTAL_STACK=1048576 -sMINIFY_HTML=0 \
  --pre-js web/sg_runtime.js \
  --pre-js web/coop.js \
  --shell-file build_shell.html \
  -o "$OUT/index.html"

# Game assets, with lower-case file names (Windows didn't care about case;
# web servers do), plus a manifest so the page can preload them.
rm -rf "$OUT/Resources"
for kind in images fonts sounds; do
  mkdir -p "$OUT/Resources/$kind"
  for f in Resources/$kind/*; do
    cp "$f" "$OUT/Resources/$kind/$(basename "$f" | tr 'A-Z' 'a-z')"
  done
done
# The version changes whenever a file does. The page adds it to every address, so
# that browsers can't mix files they saved earlier with new ones.
python3 - "$OUT/Resources" > "$OUT/Resources/manifest.json" <<'EOF'
import hashlib, json, os, sys
root = sys.argv[1]
manifest = {k: sorted(os.listdir(os.path.join(root, k))) for k in ("images", "fonts", "sounds")}
digest = hashlib.sha256()
for kind, names in manifest.items():
    for name in names:
        digest.update(name.encode())
        with open(os.path.join(root, kind, name), "rb") as f:
            digest.update(f.read())
print(json.dumps({"version": digest.hexdigest()[:12], **manifest}, indent=1))
EOF
cp high_scores.dat "$OUT/high_scores.dat"
cp web/vendor/peerjs.min.js "$OUT/peerjs.min.js"   # only gets loaded for co-op
touch "$OUT/.nojekyll"

if [ "$OUT" = docs ]; then
  # Offline play. Last, because it lists and hashes everything above.
  python3 web/make_offline.py "$OUT"
fi
rm -f build_spacewars.o build_shell.html
echo "Built $OUT/"
