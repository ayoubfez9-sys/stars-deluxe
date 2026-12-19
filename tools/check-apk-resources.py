#!/usr/bin/env python3
"""check-apk-resources.py APK: every app resource id the code uses must exist in the APK.

beta.30's re-upload (19 Dec) had code compiled against another branch's resource table: it asked
for 12 strings its resources.arsc didn't have (the Welcome text among them) and Android closed the
app on open. The ids are compiled into the dex as 0x7fTTEEEE constants, so: read the table with
aapt2, scan the dex for constants inside each type's id range (plus a small margin past its last
entry), and fail on any that the table lacks. The constants come from dexdump's disassembly
(const instructions only: a byte scan of the dex finds look-alike numbers everywhere).
"""
import glob
import os
import re
import subprocess
import sys
import tempfile
import zipfile

MARGIN = 0x40


def tool(name: str) -> str:
    sdk = os.environ.get("ANDROID_HOME", os.path.expanduser("~/Library/Android/sdk"))
    tools = sorted(glob.glob(os.path.join(sdk, "build-tools", "*", name)))
    if not tools:
        sys.exit(f"check-apk-resources: no {name} under $ANDROID_HOME/build-tools")
    return tools[-1]


def table(apk: str) -> dict:
    out = subprocess.run([tool("aapt2"), "dump", "resources", apk], check=True,
                         capture_output=True, text=True).stdout
    ids = {}
    for line in out.splitlines():
        parts = line.split()
        if len(parts) >= 3 and parts[0] == "resource" and parts[1].startswith("0x7f"):
            ids[int(parts[1], 16)] = parts[2]
    return ids


def main() -> int:
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    apk = sys.argv[1]
    ids = table(apk)
    if not ids:
        sys.exit("check-apk-resources: no app resources found in " + apk)
    ranges = {}
    for i in ids:
        t = i >> 16
        lo, hi = ranges.get(t, (i, i))
        ranges[t] = (min(lo, i), max(hi, i))
    z = zipfile.ZipFile(apk)
    missing = set()
    const = re.compile(r"\|[0-9a-f]{4}: const(?:/high16)? v\d+, .*// #(7f[0-9a-f]{6})$")
    with tempfile.TemporaryDirectory() as tmp:
        for name in z.namelist():
            if not (name.startswith("classes") and name.endswith(".dex")):
                continue
            path = os.path.join(tmp, os.path.basename(name))
            with open(path, "wb") as f:
                f.write(z.read(name))
            dump = subprocess.run([tool("dexdump"), "-d", path], check=True,
                                  capture_output=True, text=True, errors="replace").stdout
            for line in dump.splitlines():
                m = const.search(line)
                if not m:
                    continue
                x = int(m.group(1), 16)
                r = ranges.get(x >> 16)
                if r and r[0] <= x <= r[1] + MARGIN and x not in ids:
                    missing.add(x)
    if missing:
        shown = ", ".join(hex(m) for m in sorted(missing)[:12])
        print(f"check-apk-resources: {apk}: the code uses {len(missing)} resource id(s) the APK "
              f"doesn't have ({shown}): stale compiled code? Rebuild clean.", file=sys.stderr)
        return 1
    print(f"check-apk-resources: {len(ids)} resources, every id the code uses is there")
    return 0


if __name__ == "__main__":
    sys.exit(main())
