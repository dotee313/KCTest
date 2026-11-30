#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
make_axml.py - توليد AndroidManifest.xml الثنائي (AXML) بدون aapt2.
يُستخدم عندما لا تتوفر أداة aapt2 بمعمارية الجهاز.
المدخل: لا شيء (المواصفات ثابتة لتطبيق JEOLOTX).
المخرج: الملف الذي يُمرَّر كوسيطة أو stdout.
"""
import struct
import sys

NS = "http://schemas.android.com/apk/res/android"

# معرّفات سمات إطار أندرويد (من android.jar / resource map)
ATTR_IDS = {
    "theme": 0x01010000,
    "label": 0x01010001,
    "name": 0x01010003,
    "exported": 0x0101001D,
    "minSdkVersion": 0x0101020C,
    "versionCode": 0x0101021B,
    "versionName": 0x0101021C,
    "targetSdkVersion": 0x01010270,
}

TYPE_STRING = 0x03
TYPE_INT_DEC = 0x10
TYPE_INT_BOOLEAN = 0x12
TYPE_REFERENCE = 0x01


class Pool:
    def __init__(self):
        self.items = []          # (text, resourceId or 0)
        self.index = {}

    def add(self, text, rid=0):
        if text not in self.index:
            self.index[text] = len(self.items)
            self.items.append((text, rid))
        elif rid:
            i = self.index[text]
            text0, rid0 = self.items[i]
            self.items[i] = (text0, rid)
        return self.index[text]

    def attr(self, name):
        return self.add(name, ATTR_IDS.get(name, 0))

    def build(self):
        data = bytearray()
        offsets = []
        for text, _ in self.items:
            offsets.append(len(data))
            enc = text.encode("utf-16le")
            data += struct.pack("<H", len(text)) + enc + b"\x00\x00"
        while len(data) % 4:
            data += b"\x00"
        strings_start = 28 + 4 * len(self.items)
        size = strings_start + len(data)
        head = struct.pack("<HHIIIIII", 0x0001, 28, size,
                           len(self.items), 0, 0, strings_start, 0)
        return head + b"".join(struct.pack("<I", o) for o in offsets) + bytes(data)

    def resource_map(self):
        n = 0
        for i, (_, rid) in enumerate(self.items):
            if rid:
                n = i + 1
        if not n:
            return b""
        ids = [self.items[i][1] for i in range(n)]
        return struct.pack("<HHI", 0x0180, 8, 8 + 4 * n) + b"".join(
            struct.pack("<I", x) for x in ids)


def node(kind, extra):
    return struct.pack("<HHIII", kind, 16, 16 + len(extra), 1, 0xFFFFFFFF) + extra


def start_element(pool, ns, name, attrs):
    # attrs: list of (ns|None, attrName, type, value)
    raw = []
    for ans, aname, typ, val in attrs:
        ni = pool.attr(aname)
        if typ == TYPE_STRING:
            data_val = pool.add(val)
            rawval = data_val
        else:
            data_val = int(val)
            rawval = 0xFFFFFFFF
        a_ns = pool.add(ans) if ans else 0xFFFFFFFF
        raw.append(struct.pack("<III", a_ns, ni, rawval) +
                   struct.pack("<HBB I", 8, 0, typ, data_val))
    ext = struct.pack("<IIHHHHHH", pool.add(ns) if ns else 0xFFFFFFFF,
                      pool.add(name), 20, 20, len(attrs), 0, 0, 0)
    return node(0x0102, ext + b"".join(raw))


def end_element(pool, ns, name):
    return node(0x0103, struct.pack("<II", pool.add(ns) if ns else 0xFFFFFFFF,
                                    pool.add(name)))


def build():
    p = Pool()
    ns_i = p.add(NS)
    prefix_i = p.add("android")

    # أولاً سجّل كل السمات والقيم لترتيب ثابت للمعرفات
    xmlns_start = node(0x0100, struct.pack("<II", prefix_i, ns_i))
    xmlns_end = node(0x0101, struct.pack("<II", prefix_i, ns_i))

    chunks = []
    A = lambda n: NS
    chunks.append(start_element(p, None, "manifest", [
        (None, "package", TYPE_STRING, "com.jeolotx"),
        (A("versionCode"), "versionCode", TYPE_INT_DEC, 4),
        (A("versionName"), "versionName", TYPE_STRING, "1.3"),
    ]))
    chunks.append(start_element(p, None, "uses-sdk", [
        (A("minSdkVersion"), "minSdkVersion", TYPE_INT_DEC, 21),
        (A("targetSdkVersion"), "targetSdkVersion", TYPE_INT_DEC, 33),
    ]))
    chunks.append(end_element(p, None, "uses-sdk"))
    chunks.append(start_element(p, None, "application", [
        (A("label"), "label", TYPE_STRING, "Age of Trade Winds"),
    ]))
    chunks.append(start_element(p, None, "activity", [
        (A("name"), "name", TYPE_STRING, "com.jeolotx.MainActivity"),
        (A("exported"), "exported", TYPE_INT_BOOLEAN, 1),
        (A("label"), "label", TYPE_STRING, "Age of Trade Winds"),
    ]))
    chunks.append(start_element(p, None, "intent-filter", []))
    chunks.append(start_element(p, None, "action", [
        (A("name"), "name", TYPE_STRING, "android.intent.action.MAIN"),
    ]))
    chunks.append(end_element(p, None, "action"))
    chunks.append(start_element(p, None, "category", [
        (A("name"), "name", TYPE_STRING, "android.intent.category.LAUNCHER"),
    ]))
    chunks.append(end_element(p, None, "category"))
    chunks.append(end_element(p, None, "intent-filter"))
    chunks.append(end_element(p, None, "activity"))
    chunks.append(end_element(p, None, "application"))
    chunks.append(end_element(p, None, "manifest"))

    body = p.build() + p.resource_map() + xmlns_start + b"".join(chunks) + xmlns_end
    return struct.pack("<HHI", 0x0003, 8, 8 + len(body)) + body


if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else None
    data = build()
    if out:
        open(out, "wb").write(data)
        print("wrote", out, len(data), "bytes")
    else:
        sys.stdout.buffer.write(data)
