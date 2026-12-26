"""Adds the offline and install files to a built site.

Usage: python3 web/make_offline.py docs

Copies the web app manifest and icons in, then writes sw.js with the list of
files to save and a version made from their contents. Run it last, because it
has to see every other file. build.sh does that for you.
"""
import hashlib
import json
import shutil
import sys
from pathlib import Path

web = Path(__file__).resolve().parent
site = Path(sys.argv[1])

shutil.copy(web / "app.webmanifest", site / "app.webmanifest")
shutil.rmtree(site / "icons", ignore_errors=True)
shutil.copytree(web / "icons", site / "icons")

files = sorted(
    p.relative_to(site).as_posix()
    for p in site.rglob("*")
    if p.is_file() and p.name != "sw.js" and not p.name.startswith(".")
    and p.relative_to(site).parts[0] not in ("test", "2.0")  # the test site and version 2.0 aren't part of this game
)

template = (web / "sw.js").read_text(encoding="utf-8")
digest = hashlib.sha256(template.encode())
for name in files:
    digest.update(name.encode())
    digest.update((site / name).read_bytes())
version = digest.hexdigest()[:12]

# './' is the address people actually open; it serves index.html.
listed = json.dumps(["./"] + files, indent=2)
output = template.replace("__VERSION__", version).replace("__FILES__", listed)
(site / "sw.js").write_text(output, encoding="utf-8", newline="\n")
print(f"Offline copy: {len(files)} files, version {version}")
