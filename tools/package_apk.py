#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""package_apk.py - تجميع APK (zip) مع محاذاة ملفات .so على 4096 بايت."""
import os
import struct
import sys
import zipfile


def write_aligned(apk, files):
    """files: list of (zip_path, disk_path).

    - .so entries: STORED and 4096-byte aligned (zipalign -p 4096).
    - resources.arsc: STORED and 4-byte aligned (required since Android 11).
    """
    with zipfile.ZipFile(apk, "w") as z:
        for name, path in files:
            zi = zipfile.ZipInfo(name, date_time=(2026, 1, 1, 0, 0, 0))
            raw = open(path, "rb").read()
            stored = name.endswith(".so") or name == "resources.arsc"
            zi.compress_type = zipfile.ZIP_STORED if stored else zipfile.ZIP_DEFLATED
            zi.external_attr = (0o644 & 0xFFFF) << 16
            align = 4096 if name.endswith(".so") else (4 if name == "resources.arsc" else None)
            if align:
                # Local header = 30 bytes + UTF-8 filename + extra field.
                pos = z.fp.tell() + 30 + len(name.encode("utf-8"))
                pad = (-pos) % align
                if align == 4096 and pad < 4:
                    pad += align
                if pad >= 4:
                    # 0xD935 is the standard Android zipalign extra field.
                    zi.extra = struct.pack("<HH", 0xD935, pad - 4) + b"\0" * (pad - 4)
            z.writestr(zi, raw)


if __name__ == "__main__":
    apk = sys.argv[1]
    manifest = sys.argv[2]
    dex = sys.argv[3]
    libdir = sys.argv[4]
    extra = sys.argv[5:]  # optional additional files path:name pairs
    files = [
        ("AndroidManifest.xml", manifest),
        ("classes.dex", dex),
    ]
    if os.path.isdir(libdir):
        for abi in sorted(os.listdir(libdir)):
            d = os.path.join(libdir, abi)
            if not os.path.isdir(d):
                continue
            for f in sorted(os.listdir(d)):
                if f.endswith(".so"):
                    files.append(("lib/%s/%s" % (abi, f), os.path.join(d, f)))
    for spec in extra:
        zp, dp = spec.split("=", 1)
        files.append((zp, dp))
    write_aligned(apk, files)
    print("packed", apk, os.path.getsize(apk), "bytes,", len(files), "entries")
