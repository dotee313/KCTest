// =============================================================================
//  png.hpp  -  كاتب PNG صغير بدون اعتماديات خارجية (زليب بكتل غير مضغوطة)
//  يسمح للمحرك بإخراج خرائط مرئية من وضع التشغيلwithout واجهة رسومية.
// =============================================================================
#pragma once
#include "types.hpp"
#include <fstream>

namespace gs {

inline u32 crc32Bytes(const u8* data, size_t len) {
    static u32 table[256];
    static bool init = false;
    if (!init) {
        for (u32 i = 0; i < 256; ++i) {
            u32 c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? (0xEDB88320U ^ (c >> 1)) : (c >> 1);
            table[i] = c;
        }
        init = true;
    }
    u32 c = 0xFFFFFFFFU;
    for (size_t i = 0; i < len; ++i) c = table[(c ^ data[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFU;
}

inline void putBE32(std::vector<u8>& v, u32 x) {
    v.push_back((u8)(x >> 24)); v.push_back((u8)(x >> 16));
    v.push_back((u8)(x >> 8));  v.push_back((u8)x);
}

class PngImage {
public:
    int w = 0, h = 0;
    std::vector<u8> rgb;

    PngImage() = default;
    PngImage(int ww, int hh, const Color& c = Color()) { init(ww, hh, c); }

    void init(int ww, int hh, const Color& c = Color()) {
        w = std::max(1, ww); h = std::max(1, hh);
        rgb.assign((size_t)w * h * 3, 0);
        if (c.r || c.g || c.b) fill(c);
    }
    void fill(const Color& c) {
        for (size_t i = 0; i < rgb.size(); i += 3) {
            rgb[i] = c.r; rgb[i + 1] = c.g; rgb[i + 2] = c.b;
        }
    }
    void set(int x, int y, const Color& c) {
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        size_t i = ((size_t)y * w + x) * 3;
        rgb[i] = c.r; rgb[i + 1] = c.g; rgb[i + 2] = c.b;
    }
    Color get(int x, int y) const {
        if (x < 0 || y < 0 || x >= w || y >= h) return Color();
        size_t i = ((size_t)y * w + x) * 3;
        return Color(rgb[i], rgb[i + 1], rgb[i + 2]);
    }
    void dot(int cx, int cy, int radius, const Color& c) {
        for (int dy = -radius; dy <= radius; ++dy)
            for (int dx = -radius; dx <= radius; ++dx)
                if (dx * dx + dy * dy <= radius * radius) set(cx + dx, cy + dy, c);
    }

    bool write(const std::string& path) const {
        std::vector<u8> raw;
        raw.reserve((size_t)(w * 3 + 1) * h);
        for (int y = 0; y < h; ++y) {
            raw.push_back(0);  // filter: none
            const u8* row = &rgb[(size_t)y * w * 3];
            raw.insert(raw.end(), row, row + (size_t)w * 3);
        }

        std::vector<u8> z;
        z.push_back(0x78); z.push_back(0x01);  // zlib, no compression
        size_t pos = 0;
        while (pos < raw.size()) {
            size_t n = std::min<size_t>(65535, raw.size() - pos);
            bool last = pos + n == raw.size();
            z.push_back((u8)(last ? 1 : 0));
            z.push_back((u8)(n & 0xFF)); z.push_back((u8)((n >> 8) & 0xFF));
            z.push_back((u8)(~n & 0xFF)); z.push_back((u8)((~n >> 8) & 0xFF));
            z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n);
            pos += n;
        }
        u32 a = 1, b = 0;
        for (u8 v : raw) { a += v; b += a; }
        putBE32(z, (b << 16) | a);

        std::vector<u8> out;
        static const u8 sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
        out.insert(out.end(), sig, sig + 8);
        appendChunk(out, "IHDR", [&] {
            std::vector<u8> v;
            putBE32(v, (u32)w); putBE32(v, (u32)h);
            v.push_back(8); v.push_back(2); v.push_back(0); v.push_back(0); v.push_back(0);
            return v;
        }());
        appendChunk(out, "IDAT", z);
        appendChunk(out, "IEND", {});

        std::ofstream f(path, std::ios::binary);
        if (!f) return false;
        f.write((const char*)out.data(), (std::streamsize)out.size());
        return f.good();
    }

private:
    static void appendChunk(std::vector<u8>& out, const char* type, const std::vector<u8>& data) {
        putBE32(out, (u32)data.size());
        size_t start = out.size();
        out.insert(out.end(), type, type + 4);
        out.insert(out.end(), data.begin(), data.end());
        u32 c = crc32Bytes(&out[start], out.size() - start);
        putBE32(out, c);
    }
};

}  // namespace gs
