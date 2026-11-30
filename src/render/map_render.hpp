// =============================================================================
//  map_render.hpp  -  رسم خريطة العالم إلى صورة PNG: تضاريس + تظليل + أنهار
//  + حدود الأقاليم/الولايات + تلوين الدول + عواصمها.
// =============================================================================
#pragma once
#include "png.hpp"
#include "world.hpp"

namespace gs {

struct MapStyle {
    bool countryTint = true;
    bool provinceBorders = false;
    bool stateBorders = true;
    bool rivers = true;
    bool capitals = true;
    float shadeStrength = 0.85f;
    int targetWidth = 1000;
};

inline PngImage renderMap(const World& w, const MapStyle& st = MapStyle()) {
    if (w.W <= 0 || w.H <= 0) return PngImage(1, 1);
    int TW = std::max(16, st.targetWidth);
    int TH = std::max(16, (int)std::round((double)w.H * TW / w.W));
    PngImage img(TW, TH, Color(0x1B, 0x3A, 0x5C));
    float sx = (float)w.W / TW, sy = (float)w.H / TH;

    for (int py = 0; py < TH; ++py) {
        int ty = clampi((int)(py * sy), 0, w.H - 1);
        for (int px = 0; px < TW; ++px) {
            int tx = clampi((int)(px * sx), 0, w.W - 1);
            Terrain terr = (Terrain)w.terrainTile(tx, ty);
            Color c = tdef(terr).color;
            float sh = w.shade(tx, ty) * st.shadeStrength;
            c = Color((int)clampf(c.r * (1.f + sh), 0.f, 255.f),
                      (int)clampf(c.g * (1.f + sh), 0.f, 255.f),
                      (int)clampf(c.b * (1.f + sh), 0.f, 255.f));
            int pid = w.provMap(tx, ty);
            int owner = (pid >= 0 && pid < (int)w.provinces.size()) ? w.provOwner(pid) : -1;
            if (owner >= 0 && st.countryTint && owner < (int)w.countries.size())
                c = c.blend(w.countries[owner].color, 0.28f);
            img.set(px, py, c);
        }
    }

    // الأنهار
    if (st.rivers) {
        for (int py = 0; py < TH; ++py) {
            int ty = clampi((int)(py * sy), 0, w.H - 1);
            for (int px = 0; px < TW; ++px) {
                int tx = clampi((int)(px * sx), 0, w.W - 1);
                if (w.river(tx, ty)) img.set(px, py, Color(0x5C, 0xA9, 0xE0));
            }
        }
    }

    // الحدود: نقلها من شبكة الخلايا إلى بكسلات الصورة
    auto drawEdges = [&](bool byState, const Color& color) {
        for (int py = 0; py < TH; ++py) {
            int ty = clampi((int)(py * sy), 0, w.H - 1);
            for (int px = 0; px < TW; ++px) {
                int tx = clampi((int)(px * sx), 0, w.W - 1);
                int a = w.provMap(tx, ty);
                int rx = clampi(tx + 1, 0, w.W - 1), dy = clampi(ty + 1, 0, w.H - 1);
                int b = w.provMap(rx, ty), d = w.provMap(tx, dy);
                bool edge = false;
                if (byState) {
                    int sa = (a >= 0 && a < (int)w.provinces.size()) ? w.provinces[a].state : -1;
                    int sb = (b >= 0 && b < (int)w.provinces.size()) ? w.provinces[b].state : -1;
                    int sd = (d >= 0 && d < (int)w.provinces.size()) ? w.provinces[d].state : -1;
                    edge = sa != sb || sa != sd;
                } else {
                    edge = a != b || a != d;
                }
                if (edge) img.set(px, py, color);
            }
        }
    };
    if (st.provinceBorders) drawEdges(false, Color(0x2A, 0x2A, 0x28));
    if (st.stateBorders) drawEdges(true, Color(0x14, 0x14, 0x12));

    // العواصم
    if (st.capitals) {
        for (const Country& c : w.countries) {
            if (c.capital < 0 || c.capital >= (int)w.states.size()) continue;
            Vec2 p = w.states[c.capital].center;
            int px = clampi((int)(p.x / sx), 0, TW - 1);
            int py = clampi((int)(p.y / sy), 0, TH - 1);
            img.dot(px, py, 2, Color(0xF7, 0xF0, 0xDA));
        }
    }
    return img;
}

inline bool saveMapPng(const World& w, const std::string& path, const MapStyle& st = MapStyle()) {
    return renderMap(w, st).write(path);
}

}  // namespace gs
