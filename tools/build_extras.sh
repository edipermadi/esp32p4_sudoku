#!/usr/bin/env bash
# Readies a build folder for flashing everything: tools/build_extras.sh BUILD_DIR
#
#   - checks the app fits its slot in partitions.csv (Partition Scheme "Custom" lets
#     the IDE accept up to 16 MB, more than a slot holds)
#   - copies extras/avatars.bin, extras/avatar_tones.bin and extras/sounds.bin into BUILD_DIR and
#     adds them to BUILD_DIR/flash_args at the avatars, avatars_hi and sounds partitions' offsets,
#     so the release files and the web flasher write the avatars and Home > Sounds' loops too
#     (once there, they stay: firmware updates don't touch them)
#
# Safe to run more than once. Used by tools/package_release.sh and make_flasher_site.sh.
set -euo pipefail

build=${1:?build dir}
here=$(cd "$(dirname "$0")/.." && pwd)

python3 - "$build" "$here" <<'PY'
import os, shutil, sys
build, here = sys.argv[1:3]
parts = {}
for line in open(os.path.join(here, "partitions.csv")):
    line = line.split("#")[0].strip()
    if not line:
        continue
    name, typ, sub, off, size = [w.strip() for w in line.split(",")[:5]]
    parts[name] = (int(off, 0), int(size, 0))

app = os.path.getsize(os.path.join(build, "esp32p4_sudoku.ino.bin"))
slot = min(parts[n][1] for n in ("app0", "app1"))
print("app: %d bytes of a %d-byte slot (%d%%)" % (app, slot, app * 100 // slot))
if app > slot:
    sys.exit("the app doesn't fit its slot in partitions.csv")

fa = os.path.join(build, "flash_args")
for name, part in (("avatars.bin", "avatars"), ("avatar_tones.bin", "avatars_hi"), ("sounds.bin", "sounds")):
    av = os.path.join(here, "extras", name)
    off, size = parts[part]
    if os.path.getsize(av) > size:
        sys.exit("extras/%s is bigger than the %s partition" % (name, part))
    shutil.copy(av, os.path.join(build, name))
    lines = open(fa).read().splitlines()
    if not any(l.split()[-1:] == [name] for l in lines):
        lines.append("0x%x %s" % (off, name))
        open(fa, "w").write("\n".join(lines) + "\n")
    print("flash_args: %s @ 0x%x" % (name, off))
PY
