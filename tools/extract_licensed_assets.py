#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""استخراج صور الأصول المرخّصة من ملفات js_txt إلى assets/sprites.

الاستخدام:
  python3 tools/extract_licensed_assets.py /path/to/js_txt.zip
"""
import base64
import os
import re
import sys
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "assets", "sprites")

# (اسم الملف داخل ZIP, اسم المتغير, بادئة الاسم الناتج)
SOURCES = [
    ("js_txt/icons-png.txt", "ICONPNG", "icon"),
    ("js_txt/trees-png.txt", "TREEPNG", "tree"),
    ("js_txt/ore-png.txt", "OREPNG", "ore"),
]

DATA_URI = re.compile(r"data:image/png;base64,([A-Za-z0-9+/=]+)")
ENTRY = re.compile(r"([A-Za-z_$][\w$]*)\s*:\s*'([^']*)'")


def extract_member(zf, name, var, prefix):
    if name not in zf.namelist():
        print("missing:", name)
        return 0
    text = zf.read(name).decode("utf-8", "replace")
    start = text.find(var)
    if start < 0:
        print("variable not found:", var, "in", name)
        return 0
    # نأخذ أول كتلة {...} بعد اسم المتغير
    b = text.find("{", start)
    e = text.find("};", b)
    block = text[b:e if e > b else len(text)]
    count = 0
    for key, value in ENTRY.findall(block):
        m = DATA_URI.search(value)
        if not m:
            continue
        raw = base64.b64decode(m.group(1))
        if not raw.startswith(b"\x89PNG\r\n\x1a\n"):
            continue
        dest = os.path.join(OUT, "%s_%s.png" % (prefix, key))
        with open(dest, "wb") as f:
            f.write(raw)
        print("%-28s %7d bytes" % (os.path.basename(dest), len(raw)))
        count += 1
    return count


def main():
    if len(sys.argv) < 2:
        print("usage: extract_licensed_assets.py <js_txt.zip>")
        return 1
    os.makedirs(OUT, exist_ok=True)
    total = 0
    with zipfile.ZipFile(sys.argv[1]) as zf:
        for name, var, prefix in SOURCES:
            total += extract_member(zf, name, var, prefix)
    print("extracted %d PNG files to %s" % (total, OUT))
    return 0 if total else 1


if __name__ == "__main__":
    sys.exit(main())
