// =============================================================================
//  mapgen.hpp  -  توليد الخرائط: الارتفاعات، المناخ، الأنهار، التضاريس،
//  الأقاليم (Voronoi مع تنعيم لويد)، الموارد، والولايات.
//  أبعاد الخريطة يحددها المستخدم في GenSettings.
// =============================================================================
#pragma once
#include "world.hpp"

namespace gs {

inline bool isSeaTerrain(Terrain t) { return t == Terrain::DeepSea || t == Terrain::Sea; }

// ----------------------------------------------------------------------------
//  مجموعة بذور مع شبكة دلاء للبحث السريع عن الأقرب
// ----------------------------------------------------------------------------
struct SeedSet {
    std::vector<Vec2> pts;
    float cell = 16;
    int gw = 1, gh = 1;
    std::vector<std::vector<int>> buckets;

    void build(const std::vector<Vec2>& p, float cellSize, int W, int H) {
        pts = p;
        cell = std::max(4.f, cellSize);
        gw = (int)std::ceil(W / cell) + 1;
        gh = (int)std::ceil(H / cell) + 1;
        buckets.assign((size_t)gw * gh, {});
        for (int i = 0; i < (int)pts.size(); ++i) {
            int bx = clampi((int)(pts[i].x / cell), 0, gw - 1);
            int by = clampi((int)(pts[i].y / cell), 0, gh - 1);
            buckets[(size_t)by * gw + bx].push_back(i);
        }
    }
    int nearest(float x, float y) const {
        int bx = clampi((int)(x / cell), 0, gw - 1);
        int by = clampi((int)(y / cell), 0, gh - 1);
        int best = -1;
        float bd = 1e30f;
        int maxR = std::max(gw, gh);
        for (int r = 0; r <= maxR; ++r) {
            for (int yy = by - r; yy <= by + r; ++yy) {
                if (yy < 0 || yy >= gh) continue;
                for (int xx = bx - r; xx <= bx + r; ++xx) {
                    if (xx < 0 || xx >= gw) continue;
                    if (r > 0 && std::abs(yy - by) != r && std::abs(xx - bx) != r) continue;
                    for (int id : buckets[(size_t)yy * gw + xx]) {
                        float dx = pts[id].x - x, dy = pts[id].y - y;
                        float d = dx * dx + dy * dy;
                        if (d < bd) { bd = d; best = id; }
                    }
                }
            }
            if (best >= 0 && bd <= (r * cell) * (r * cell)) break;
        }
        return best;
    }
};

class MapGen {
public:
    using Progress = std::function<void(float, const char*)>;
    explicit MapGen(World& world) : w(world) {}

    void run(Progress prog = nullptr) {
        auto step = [&](float f, const char* t) { if (prog) prog(f, t); };
        const GenSettings& s = w.set;
        w.W = clampi(s.width, 128, 2048);
        w.H = clampi(s.height, 64, 1024);
        w.rng.reseed(s.seed);
        w.noise = Noise(s.seed * 7919ULL + 13ULL);
        W = w.W; H = w.H;
        step(0.02f, "توليد الارتفاعات"); genHeight();
        step(0.12f, "حساب المناخ"); genClimate();
        step(0.20f, "حفر الأنهار"); genRivers();
        step(0.28f, "تصنيف التضاريس"); classifyTerrain();
        step(0.36f, "تقسيم الأقاليم"); makeProvinces();
        step(0.58f, "حساب خصائص الأقاليم"); computeProvinceStats();
        step(0.66f, "توزيع الموارد"); placeDeposits();
        step(0.74f, "تشكيل الولايات"); makeStates();
        step(0.82f, "تظليل التضاريس"); computeShade();
        step(0.86f, "اكتمل توليد الخريطة");
    }

private:
    World& w;
    int W = 0, H = 0;
    Grid<u8> lakeMask;
    std::vector<char> provIsSea;

    // ------------------------------------------------------------------------
    //  1) الارتفاعات
    // ------------------------------------------------------------------------
    struct Blob { float x, y, rx, ry; };

    void genHeight() {
        const GenSettings& s = w.set;
        w.height.init(W, H, 0.f);
        std::vector<Blob> blobs;
        for (int i = 0; i < std::max(1, s.continents); ++i) {
            for (int tries = 0; tries < 40; ++tries) {
                Blob b{w.rng.range(0.14f, 0.86f), w.rng.range(0.22f, 0.78f), w.rng.range(0.10f, 0.20f), w.rng.range(0.12f, 0.24f)};
                bool ok = true;
                for (auto& o : blobs) {
                    float dx = (b.x - o.x), dy = (b.y - o.y);
                    if (std::sqrt(dx * dx + dy * dy) < (b.rx + o.rx) * 0.9f) { ok = false; break; }
                }
                if (ok || tries == 39) { blobs.push_back(b); break; }
            }
        }
        int islands = s.continents * 3;
        for (int i = 0; i < islands; ++i)
            blobs.push_back({w.rng.range(0.08f, 0.92f), w.rng.range(0.15f, 0.85f), w.rng.range(0.03f, 0.07f), w.rng.range(0.03f, 0.07f)});

        for (int y = 0; y < H; ++y) {
            float ny = (float)y / H;
            for (int x = 0; x < W; ++x) {
                float nx = (float)x / W;
                float wx = nx + 0.10f * w.noise.fbm(nx * 3.f + 11.f, ny * 3.f, 3);
                float wy = ny + 0.10f * w.noise.fbm(nx * 3.f, ny * 3.f + 29.f, 3);
                float c = 0;
                for (const Blob& b : blobs) {
                    float dx = (wx - b.x) / b.rx, dy = (wy - b.y) / b.ry;
                    float d = std::sqrt(dx * dx + dy * dy);
                    c = std::max(c, 1.f - smoothstep(0.35f, 1.25f, d));
                }
                float base = w.noise.fbm(wx * 5.f + 3.f, wy * 5.f + 7.f, 6) * 0.5f + 0.5f;
                float mount = w.noise.ridged(wx * 4.f + 7.f, wy * 4.f + 3.f, 4);
                float h = c * 0.58f + base * 0.34f + mount * s.mountains * 0.35f * smoothstep(0.25f, 0.7f, c);
                float ex = std::min(nx, 1.f - nx), ey = std::min(ny, 1.f - ny);
                float fade = smoothstep(0.f, 0.05f, ex) * smoothstep(0.f, 0.05f, ey);
                h = h * fade - (1.f - fade) * 0.25f;
                w.height(x, y) = h;
            }
        }
        // مستوى البحر عبر النسبة المئوية لتحقيق نسبة اليابسة المطلوبة
        std::vector<float> v = w.height.d;
        size_t idx = (size_t)((1.f - clampf(s.landFraction, 0.1f, 0.8f)) * (v.size() - 1));
        std::nth_element(v.begin(), v.begin() + idx, v.end());
        float level = v[idx];
        float maxH = 1e-6f;
        for (float& h : w.height.d) {
            h -= level;
            maxH = std::max(maxH, h);
        }
        for (float& h : w.height.d) if (h > 0) h = std::min(1.f, h / maxH);
        recomputeSeaDepth();
        detectLakes();
    }

    void recomputeSeaDepth() {
        // العمق = -(المسافة النسبية إلى أقرب يابسة) تقريباً بواسطة تمرير ثنائي
        Grid<float> dist(W, H, 1e6f);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
                if (w.height(x, y) > 0) dist(x, y) = 0;
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                float d = dist(x, y);
                if (x > 0) d = std::min(d, dist(x - 1, y) + 1.f);
                if (y > 0) d = std::min(d, dist(x, y - 1) + 1.f);
                if (x > 0 && y > 0) d = std::min(d, dist(x - 1, y - 1) + 1.414f);
                if (x + 1 < W && y > 0) d = std::min(d, dist(x + 1, y - 1) + 1.414f);
                dist(x, y) = d;
            }
        for (int y = H - 1; y >= 0; --y)
            for (int x = W - 1; x >= 0; --x) {
                float d = dist(x, y);
                if (x + 1 < W) d = std::min(d, dist(x + 1, y) + 1.f);
                if (y + 1 < H) d = std::min(d, dist(x, y + 1) + 1.f);
                if (x + 1 < W && y + 1 < H) d = std::min(d, dist(x + 1, y + 1) + 1.414f);
                if (x > 0 && y + 1 < H) d = std::min(d, dist(x - 1, y + 1) + 1.414f);
                dist(x, y) = d;
            }
        float scale = std::max(8.f, std::min(W, H) * 0.12f);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
                if (w.height(x, y) <= 0) {
                    float depth = clampf(dist(x, y) / scale, 0.f, 1.f);
                    depth = depth * 0.8f + 0.2f * (w.noise.fbm(x * 0.02f, y * 0.02f, 3) * 0.5f + 0.5f);
                    w.height(x, y) = -std::max(0.02f, depth);
                }
    }

    void detectLakes() {
        lakeMask.init(W, H, 0);
        Grid<int> comp(W, H, -1);
        int nc = 0;
        std::vector<int> sizes;
        std::vector<char> touches;
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                if (w.height(x, y) > 0 || comp(x, y) >= 0) continue;
                std::vector<std::pair<int, int>> st;
                st.push_back({x, y});
                comp(x, y) = nc;
                int sz = 0;
                bool edge = false;
                while (!st.empty()) {
                    auto [cx, cy] = st.back();
                    st.pop_back();
                    ++sz;
                    if (cx == 0 || cy == 0 || cx == W - 1 || cy == H - 1) edge = true;
                    static const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
                    for (int k = 0; k < 4; ++k) {
                        int nx = cx + dx[k], ny = cy + dy[k];
                        if (!w.height.in(nx, ny) || comp(nx, ny) >= 0 || w.height(nx, ny) > 0) continue;
                        comp(nx, ny) = nc;
                        st.push_back({nx, ny});
                    }
                }
                sizes.push_back(sz);
                touches.push_back(edge);
                ++nc;
            }
        int maxLake = std::max(40, (int)(W * H * 0.004f));
        // أكبر مكوّن مائي يعتبر محيطاً دائماً
        int biggest = 0;
        for (int i = 0; i < nc; ++i) if (sizes[i] > sizes[biggest]) biggest = i;
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                int c = comp(x, y);
                if (c < 0) continue;
                if (c != biggest && !touches[c] && sizes[c] < maxLake) {
                    lakeMask(x, y) = 1;
                    w.height(x, y) = 0.015f;
                }
            }
    }

    // ------------------------------------------------------------------------
    //  2) المناخ
    // ------------------------------------------------------------------------
    void genClimate() {
        w.temperature.init(W, H, 0.f);
        w.moisture.init(W, H, 0.f);
        for (int y = 0; y < H; ++y) {
            float ny = (float)y / H;
            float lat = std::fabs(ny - 0.5f) * 2.f;
            bool trade = lat < 0.38f;  // رياح تجارية شرقية في المنطقة الاستوائية
            float m = 0.5f;
            std::vector<float> swept(W, 0.f);
            for (int i = 0; i < W; ++i) {
                int x = trade ? W - 1 - i : i;
                float h = w.height(x, y);
                if (h <= 0 && !lakeMask(x, y)) {
                    m = std::min(1.f, m + 0.025f);
                    swept[x] = 1.f;
                } else {
                    float drop = m * (0.008f + std::max(0.f, h) * 0.06f);
                    m = std::max(0.04f, m - drop);
                    swept[x] = m;
                }
            }
            for (int x = 0; x < W; ++x) {
                float nx = (float)x / W;
                float h = w.height(x, y);
                float t = 1.f - std::pow(lat, 1.4f) * 1.05f - std::max(0.f, h) * 0.42f + w.noise.fbm(nx * 8.f, ny * 8.f, 3) * 0.06f;
                w.temperature(x, y) = clampf(t, 0.f, 1.f);
                float eq = 1.f - smoothstep(0.f, 0.55f, lat);
                float mo = swept[x] * 0.55f + (w.noise.fbm(nx * 6.f + 40.f, ny * 6.f, 4) * 0.5f + 0.5f) * 0.30f + eq * 0.18f;
                w.moisture(x, y) = clampf(mo, 0.f, 1.f);
            }
        }
    }

    // ------------------------------------------------------------------------
    //  3) الأنهار (تجميع التدفق نحو الأدنى)
    // ------------------------------------------------------------------------
    void genRivers() {
        w.river.init(W, H, 0);
        std::vector<int> order;
        order.reserve((size_t)W * H / 2);
        Grid<float> hj(W, H, 0.f);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                hj(x, y) = w.height(x, y) + hashf(x, y, 5) * 0.002f;
                if (w.height(x, y) > 0 && !lakeMask(x, y)) order.push_back(y * W + x);
            }
        std::sort(order.begin(), order.end(), [&](int a, int b) { return hj.d[a] > hj.d[b]; });
        std::vector<float> flow((size_t)W * H, 1.f);
        for (int idx : order) {
            int x = idx % W, y = idx / W;
            float best = hj(x, y);
            int bx = -1, by = -1;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    if (!dx && !dy) continue;
                    int nx = x + dx, ny = y + dy;
                    if (!w.height.in(nx, ny)) continue;
                    float hv = hj(nx, ny);
                    if (hv < best) { best = hv; bx = nx; by = ny; }
                }
            if (bx >= 0) flow[(size_t)by * W + bx] += flow[idx];
        }
        float thr = std::max(30.f, W * H * 0.00045f);
        for (int idx : order) {
            float f = flow[idx];
            if (f >= thr * 4.f) w.river.d[idx] = 2;
            else if (f >= thr) w.river.d[idx] = 1;
        }
    }

    // ------------------------------------------------------------------------
    //  4) التضاريس لكل بلاطة
    // ------------------------------------------------------------------------
    void classifyTerrain() {
        w.terrainTile.init(W, H, (u8)Terrain::Plains);
        std::vector<float> landH;
        for (float h : w.height.d) if (h > 0) landH.push_back(h);
        std::sort(landH.begin(), landH.end());
        auto q = [&](float f) { return landH.empty() ? 0.5f : landH[(size_t)(f * (landH.size() - 1))]; };
        float hillT = q(0.62f), highT = q(0.80f), mountT = q(0.90f);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                float h = w.height(x, y);
                float t = w.temperature(x, y), m = w.moisture(x, y);
                Terrain tt;
                if (lakeMask(x, y)) tt = Terrain::Lake;
                else if (h <= 0) tt = h < -0.45f ? Terrain::DeepSea : Terrain::Sea;
                else {
                    float n = w.noise.fbm(x * 0.05f, y * 0.05f, 3) * 0.5f + 0.5f;
                    if (h > mountT) tt = (t < 0.22f) ? Terrain::Snow : Terrain::Mountains;
                    else if (t < 0.10f) tt = Terrain::Snow;
                    else if (t < 0.22f) tt = Terrain::Tundra;
                    else if (h > highT) tt = (m > 0.45f) ? Terrain::Hills : Terrain::Highland;
                    else if (h > hillT) tt = (m > 0.40f) ? Terrain::Hills : Terrain::Highland;
                    else if (t > 0.68f) {
                        if (m > 0.62f) tt = Terrain::Jungle;
                        else if (m > 0.38f) tt = Terrain::Savanna;
                        else tt = Terrain::Desert;
                    } else if (m < 0.20f) tt = (t > 0.45f) ? Terrain::Desert : Terrain::Steppe;
                    else if (m < 0.36f) tt = Terrain::Steppe;
                    else if (m > 0.80f && h < 0.12f) tt = Terrain::Marsh;
                    else if (m > 0.62f) tt = (n > 0.35f) ? Terrain::Forest : Terrain::Plains;
                    else tt = (n > 0.5f) ? Terrain::Grassland : Terrain::Plains;
                }
                w.terrainTile(x, y) = (u8)tt;
            }
    }

    bool tileIsSea(int x, int y) const {
        Terrain t = (Terrain)w.terrainTile(x, y);
        return isSeaTerrain(t);
    }

    // ------------------------------------------------------------------------
    //  5) الأقاليم
    // ------------------------------------------------------------------------
    std::vector<Vec2> jitterSeeds(bool sea, int count, float& cellOut) {
        long long area = 0;
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
                if (tileIsSea(x, y) == sea) ++area;
        count = std::max(1, count);
        float cell = std::sqrt((float)area / count);
        cellOut = cell;
        std::vector<Vec2> pts;
        for (float cy = 0; cy < H; cy += cell)
            for (float cx = 0; cx < W; cx += cell) {
                for (int tries = 0; tries < 3; ++tries) {
                    float px = cx + w.rng.f() * cell, py = cy + w.rng.f() * cell;
                    int ix = (int)px, iy = (int)py;
                    if (ix >= W || iy >= H) continue;
                    if (tileIsSea(ix, iy) == sea) { pts.push_back(Vec2(px, py)); break; }
                }
            }
        if (pts.empty()) pts.push_back(Vec2(W * 0.5f, H * 0.5f));
        return pts;
    }

    void assignTiles(const SeedSet& land, const SeedSet& sea, float warpL, float warpS, int seaBase) {
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                bool isSea = tileIsSea(x, y);
                const SeedSet& ss = isSea ? sea : land;
                float warp = isSea ? warpS : warpL;
                float wx = x + warp * w.noise.perlin(x * 0.035f + 100.f, y * 0.035f);
                float wy = y + warp * w.noise.perlin(x * 0.035f, y * 0.035f + 200.f);
                int id = ss.nearest(wx, wy);
                if (id < 0) id = 0;
                w.provMap(x, y) = isSea ? seaBase + id : id;
            }
    }

    void makeProvinces() {
        const GenSettings& s = w.set;
        w.provMap.init(W, H, 0);
        float cellL = 0, cellS = 0;
        std::vector<Vec2> ls = jitterSeeds(false, s.landProvinces, cellL);
        std::vector<Vec2> ss = jitterSeeds(true, s.seaProvinces, cellS);
        SeedSet landSet, seaSet;
        landSet.build(ls, cellL, W, H);
        seaSet.build(ss, cellS, W, H);
        int seaBase = (int)ls.size();
        float warpL = cellL * 0.38f, warpS = cellS * 0.30f;
        assignTiles(landSet, seaSet, warpL, warpS, seaBase);
        // تنعيم لويد مرتين
        for (int it = 0; it < 2; ++it) {
            int total = seaBase + (int)ss.size();
            std::vector<double> sx(total, 0), sy(total, 0);
            std::vector<int> cnt(total, 0);
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x) {
                    int id = w.provMap(x, y);
                    sx[id] += x; sy[id] += y; cnt[id]++;
                }
            for (int i = 0; i < total; ++i) {
                if (!cnt[i]) continue;
                int cx = (int)(sx[i] / cnt[i]), cy = (int)(sy[i] / cnt[i]);
                bool isSeaSeed = i >= seaBase;
                cx = clampi(cx, 0, W - 1); cy = clampi(cy, 0, H - 1);
                if (tileIsSea(cx, cy) != isSeaSeed) continue;
                if (isSeaSeed) ss[i - seaBase] = Vec2((float)cx, (float)cy);
                else ls[i] = Vec2((float)cx, (float)cy);
            }
            landSet.build(ls, cellL, W, H);
            seaSet.build(ss, cellS, W, H);
            assignTiles(landSet, seaSet, warpL, warpS, seaBase);
        }
        provIsSea.assign(seaBase + ss.size(), 0);
        for (size_t i = seaBase; i < provIsSea.size(); ++i) provIsSea[i] = 1;
        fixFragments(cellL * cellL * 0.10f);
        compactProvinces();
    }

    void fixFragments(float minNewArea) {
        static const int dx4[4] = {1, -1, 0, 0}, dy4[4] = {0, 0, 1, -1};
        Grid<int> label(W, H, -1);
        struct Comp { int prov; int size; std::vector<int> tiles; };
        std::vector<Comp> comps;
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                if (label(x, y) >= 0) continue;
                int pid = w.provMap(x, y);
                Comp c; c.prov = pid; c.size = 0;
                std::vector<int> st;
                st.push_back(y * W + x);
                label(x, y) = (int)comps.size();
                while (!st.empty()) {
                    int idx = st.back(); st.pop_back();
                    c.tiles.push_back(idx);
                    ++c.size;
                    int cx = idx % W, cy = idx / W;
                    for (int k = 0; k < 4; ++k) {
                        int nx = cx + dx4[k], ny = cy + dy4[k];
                        if (!w.provMap.in(nx, ny) || label(nx, ny) >= 0 || w.provMap(nx, ny) != pid) continue;
                        label(nx, ny) = (int)comps.size();
                        st.push_back(ny * W + nx);
                    }
                }
                comps.push_back(std::move(c));
            }
        std::map<int, int> largest;
        for (int i = 0; i < (int)comps.size(); ++i) {
            auto it = largest.find(comps[i].prov);
            if (it == largest.end() || comps[i].size > comps[it->second].size) largest[comps[i].prov] = i;
        }
        for (int i = 0; i < (int)comps.size(); ++i) {
            Comp& c = comps[i];
            if (largest[c.prov] == i) continue;
            std::map<int, int> votes;
            for (int idx : c.tiles) {
                int cx = idx % W, cy = idx / W;
                bool sea = tileIsSea(cx, cy);
                for (int k = 0; k < 4; ++k) {
                    int nx = cx + dx4[k], ny = cy + dy4[k];
                    if (!w.provMap.in(nx, ny)) continue;
                    int q = w.provMap(nx, ny);
                    if (q != c.prov && tileIsSea(nx, ny) == sea) votes[q]++;
                }
            }
            int bestP = -1, bestV = 0;
            for (auto& kv : votes) if (kv.second > bestV) { bestV = kv.second; bestP = kv.first; }
            if (bestP >= 0 && (c.size < minNewArea || votes.size() > 0) && c.size < minNewArea * 3.f) {
                for (int idx : c.tiles) w.provMap.d[idx] = bestP;
            } else if (bestP >= 0 && c.size < minNewArea) {
                for (int idx : c.tiles) w.provMap.d[idx] = bestP;
            } else {
                int nid = (int)provIsSea.size();
                provIsSea.push_back(provIsSea[c.prov]);
                for (int idx : c.tiles) w.provMap.d[idx] = nid;
            }
        }
    }

    void compactProvinces() {
        int total = (int)provIsSea.size();
        std::vector<int> cnt(total, 0);
        for (int id : w.provMap.d) cnt[id]++;
        // دمج الأقاليم الصغيرة جداً
        int minTiles = 5;
        for (int pass = 0; pass < 2; ++pass) {
            std::vector<std::map<int, int>> nb(total);
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x) {
                    int a = w.provMap(x, y);
                    if (cnt[a] >= minTiles) continue;
                    static const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
                    for (int k = 0; k < 4; ++k) {
                        int nx = x + dx[k], ny = y + dy[k];
                        if (!w.provMap.in(nx, ny)) continue;
                        int b = w.provMap(nx, ny);
                        if (b != a && provIsSea[b] == provIsSea[a]) nb[a][b]++;
                    }
                }
            std::vector<int> remap(total);
            for (int i = 0; i < total; ++i) remap[i] = i;
            for (int i = 0; i < total; ++i) {
                if (cnt[i] == 0 || cnt[i] >= minTiles) continue;
                int best = -1, bv = 0;
                for (auto& kv : nb[i]) if (kv.second > bv) { bv = kv.second; best = kv.first; }
                if (best >= 0) remap[i] = best;
            }
            for (int& id : w.provMap.d) id = remap[id];
            std::fill(cnt.begin(), cnt.end(), 0);
            for (int id : w.provMap.d) cnt[id]++;
        }
        std::vector<int> newId(total, -1);
        int n = 0;
        // اليابسة أولاً ثم البحر
        for (int pass = 0; pass < 2; ++pass)
            for (int i = 0; i < total; ++i)
                if (cnt[i] > 0 && (int)provIsSea[i] == pass) newId[i] = n++;
        for (int& id : w.provMap.d) id = newId[id];
        w.provinces.assign(n, Province());
        for (int i = 0; i < total; ++i)
            if (newId[i] >= 0) {
                w.provinces[newId[i]].id = newId[i];
                w.provinces[newId[i]].sea = provIsSea[i] != 0;
            }
    }

    // ------------------------------------------------------------------------
    //  خصائص الأقاليم
    // ------------------------------------------------------------------------
    void computeProvinceStats() {
        int P = (int)w.provinces.size();
        std::vector<double> sx(P, 0), sy(P, 0), sh(P, 0), st(P, 0), sm(P, 0), rv(P, 0);
        std::vector<std::array<int, (int)Terrain::Count>> tc(P);
        for (auto& a : tc) a.fill(0);
        for (auto& p : w.provinces) { p.minx = W; p.miny = H; p.maxx = 0; p.maxy = 0; p.tiles = 0; }
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                int id = w.provMap(x, y);
                Province& p = w.provinces[id];
                p.tiles++;
                sx[id] += x; sy[id] += y;
                sh[id] += w.height(x, y);
                st[id] += w.temperature(x, y);
                sm[id] += w.moisture(x, y);
                if (w.river(x, y)) rv[id] += 1;
                tc[id][w.terrainTile(x, y)]++;
                p.minx = std::min(p.minx, x); p.maxx = std::max(p.maxx, x);
                p.miny = std::min(p.miny, y); p.maxy = std::max(p.maxy, y);
            }
        for (int i = 0; i < P; ++i) {
            Province& p = w.provinces[i];
            double n = std::max(1, p.tiles);
            p.center = Vec2((float)(sx[i] / n), (float)(sy[i] / n));
            p.elevation = (float)(sh[i] / n);
            p.temperature = (float)(st[i] / n);
            p.moisture = (float)(sm[i] / n);
            p.river = rv[i] / n > 0.04;
            int best = 0, bc = -1;
            for (int t = 0; t < (int)Terrain::Count; ++t) {
                if (p.sea != isSeaTerrain((Terrain)t) && !(p.sea == false && (Terrain)t == Terrain::Lake)) {
                    if (!(p.sea == false && !isSeaTerrain((Terrain)t))) continue;
                }
                if (tc[i][t] > bc) { bc = tc[i][t]; best = t; }
            }
            p.terrain = (Terrain)best;
            if (p.sea) p.terrain = p.elevation < -0.45f ? Terrain::DeepSea : Terrain::Sea;
            if (p.terrain == Terrain::Lake) p.terrain = Terrain::Plains;
            // تأكد أن مركز الإقليم داخله (للتسميات)
            int cx = clampi((int)p.center.x, 0, W - 1), cy = clampi((int)p.center.y, 0, H - 1);
            if (w.provMap(cx, cy) != i) {
                float bd = 1e9f;
                for (int y = p.miny; y <= p.maxy; y += 2)
                    for (int x = p.minx; x <= p.maxx; x += 2)
                        if (w.provMap(x, y) == i) {
                            float d = Vec2((float)x, (float)y).dist(p.center);
                            if (d < bd) { bd = d; p.center = Vec2((float)x, (float)y); }
                        }
            }
        }
        // الجيران
        std::vector<std::set<int>> nb(P);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                int a = w.provMap(x, y);
                if (x + 1 < W) { int b = w.provMap(x + 1, y); if (a != b) { nb[a].insert(b); nb[b].insert(a); } }
                if (y + 1 < H) { int b = w.provMap(x, y + 1); if (a != b) { nb[a].insert(b); nb[b].insert(a); } }
            }
        for (int i = 0; i < P; ++i) {
            w.provinces[i].neighbors.assign(nb[i].begin(), nb[i].end());
            Province& p = w.provinces[i];
            if (!p.sea) {
                float bestDepth = 0;
                for (int n : p.neighbors) {
                    if (w.provinces[n].sea) {
                        p.coastal = true;
                        if (p.seaLink < 0 || w.provinces[n].tiles > bestDepth) { p.seaLink = n; bestDepth = (float)w.provinces[n].tiles; }
                    }
                }
            }
        }
    }

    // ------------------------------------------------------------------------
    //  6) الموارد
    // ------------------------------------------------------------------------
    void addDep(Province& p, int good, float amt) {
        for (auto& d : p.deposits) if (d.good == good) { d.amount += amt; return; }
        p.deposits.push_back({good, amt});
    }

    void placeDeposits() {
        long long landTiles = 0;
        int landProvs = 0;
        for (auto& p : w.provinces) if (!p.sea) { landTiles += p.tiles; ++landProvs; }
        float avgTiles = landProvs ? (float)landTiles / landProvs : 100.f;
        for (Province& p : w.provinces) {
            if (p.sea) {
                if (p.elevation > -0.55f) addDep(p, G_FISH, w.rng.range(4.f, 12.f) * p.tiles / avgTiles);
                if (w.rng.chance(0.05f) && p.elevation > -0.5f) addDep(p, G_OIL, w.rng.range(3.f, 9.f));
                continue;
            }
            float scale = clampf(p.tiles / avgTiles, 0.3f, 2.5f);
            const TerrainDef& td = tdef(p.terrain);
            float arable = td.arable * 22.f * scale * (p.river ? 1.25f : 1.f);
            p.arable = arable;
            Rng& r = w.rng;
            float t = p.temperature, m = p.moisture;
            auto roll = [&](float chance, int good, float lo, float hi) {
                if (r.chance(chance)) addDep(p, good, r.range(lo, hi) * scale);
            };
            switch (p.terrain) {
                case Terrain::Hills: case Terrain::Highland: case Terrain::Mountains:
                    roll(0.40f, G_IRON, 4, 14); roll(0.30f, G_COAL, 4, 14); roll(0.22f, G_COPPER, 3, 10);
                    roll(0.16f, G_LEAD, 3, 9); roll(0.10f, G_SILVER, 2, 6); roll(0.06f, G_GOLD, 1, 4);
                    roll(0.35f, G_STONE, 4, 12); roll(0.35f, G_WOOL, 3, 9);
                    if (t > 0.45f && m > 0.45f) roll(0.30f, G_TEA, 3, 8);
                    if (t > 0.55f) roll(0.30f, G_COFFEE, 3, 8);
                    break;
                case Terrain::Desert:
                    roll(0.25f, G_OIL, 3, 12); roll(0.25f, G_SALT, 3, 8); roll(0.07f, G_GOLD, 1, 3);
                    roll(0.20f, G_STONE, 3, 8); roll(0.15f, G_SPICE, 2, 5);
                    break;
                case Terrain::Forest:
                    roll(0.95f, G_TIMBER, 6, 16); roll(0.15f, G_DYE, 2, 5);
                    break;
                case Terrain::Jungle:
                    roll(0.9f, G_TIMBER, 5, 14); roll(0.35f, G_RUBBER, 3, 9); roll(0.30f, G_SPICE, 3, 8);
                    roll(0.25f, G_DYE, 2, 6); roll(0.35f, G_SUGAR, 3, 8);
                    break;
                case Terrain::Savanna:
                    roll(0.40f, G_COTTON, 3, 9); roll(0.35f, G_SUGAR, 3, 9); roll(0.30f, G_COFFEE, 3, 8);
                    roll(0.25f, G_HORSES, 2, 5);
                    break;
                case Terrain::Plains:
                    roll(0.35f, G_COTTON, 3, 9); roll(0.30f, G_TOBACCO, 3, 8); roll(0.25f, G_FLAX, 3, 8);
                    roll(0.20f, G_SILK, 2, 6); roll(0.18f, G_DYE, 2, 6); roll(0.20f, G_SUGAR, 2, 7);
                    break;
                case Terrain::Grassland: case Terrain::Steppe:
                    roll(0.45f, G_HORSES, 2, 6); roll(0.40f, G_WOOL, 3, 9); roll(0.20f, G_FLAX, 2, 6);
                    roll(0.12f, G_IRON, 2, 6);
                    break;
                case Terrain::Marsh:
                    roll(0.40f, G_RICE, 0, 0); roll(0.25f, G_TIMBER, 3, 8);
                    break;
                case Terrain::Tundra: case Terrain::Snow:
                    roll(0.20f, G_COAL, 2, 7); roll(0.15f, G_OIL, 2, 7); roll(0.15f, G_IRON, 2, 6);
                    roll(0.40f, G_TIMBER, 2, 7);
                    break;
                default: break;
            }
            if (p.coastal) {
                addDep(p, G_FISH, r.range(3.f, 9.f) * scale);
                roll(0.18f, G_SALT, 2, 6);
            }
            if (p.river) roll(0.25f, G_RICE, 0, 0);
            for (auto it = p.deposits.begin(); it != p.deposits.end();)
                it = (it->amount <= 0.01f) ? p.deposits.erase(it) : it + 1;
        }
    }

    // ------------------------------------------------------------------------
    //  7) الولايات: تجميع الأقاليم البرية
    // ------------------------------------------------------------------------
    void makeStates() {
        int P = (int)w.provinces.size();
        std::vector<int> comp(P, -1);
        int nc = 0;
        for (int i = 0; i < P; ++i) {
            if (w.provinces[i].sea || comp[i] >= 0) continue;
            std::vector<int> st{i};
            comp[i] = nc;
            while (!st.empty()) {
                int c = st.back(); st.pop_back();
                for (int n : w.provinces[c].neighbors)
                    if (!w.provinces[n].sea && comp[n] < 0) { comp[n] = nc; st.push_back(n); }
            }
            ++nc;
        }
        std::vector<std::vector<int>> members(nc);
        for (int i = 0; i < P; ++i) if (comp[i] >= 0) members[comp[i]].push_back(i);
        int perState = std::max(2, w.set.provincesPerState);
        w.states.clear();
        for (int c = 0; c < nc; ++c) {
            auto& mem = members[c];
            int n = (int)mem.size();
            int k = std::max(1, (n + perState / 2) / perState);
            // أبعد نقطة متتالية لاختيار بذور الولايات
            std::vector<int> seeds;
            seeds.push_back(mem[w.rng.irange(0, n - 1)]);
            while ((int)seeds.size() < k) {
                int best = -1;
                float bd = -1;
                for (int p : mem) {
                    float md = 1e9f;
                    for (int s : seeds) md = std::min(md, w.provinces[p].center.dist(w.provinces[s].center));
                    if (md > bd) { bd = md; best = p; }
                }
                seeds.push_back(best);
            }
            int base = (int)w.states.size();
            for (int i = 0; i < k; ++i) { State s; s.id = base + i; w.states.push_back(s); }
            using Item = std::tuple<float, int, int>;
            std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq;
            for (int i = 0; i < k; ++i) pq.push({0.f, seeds[i], base + i});
            while (!pq.empty()) {
                auto [cost, p, sid] = pq.top();
                pq.pop();
                if (w.provinces[p].state >= 0) continue;
                w.provinces[p].state = sid;
                w.states[sid].provinces.push_back(p);
                for (int nb : w.provinces[p].neighbors) {
                    if (w.provinces[nb].sea || w.provinces[nb].state >= 0) continue;
                    float step = w.provinces[p].center.dist(w.provinces[nb].center) * w.rng.range(0.85f, 1.35f);
                    pq.push({cost + step, nb, sid});
                }
            }
        }
        // خصائص الولايات
        for (State& s : w.states) {
            Vec2 c;
            float ar = 0;
            for (int p : s.provinces) {
                c += w.provinces[p].center;
                ar += w.provinces[p].arable;
                if (w.provinces[p].coastal) s.coastal = true;
                for (auto& d : w.provinces[p].deposits) s.deposits[d.good] += d.amount;
            }
            c = c / (float)std::max<size_t>(1, s.provinces.size());
            s.center = c;
            s.arable = ar;
            float bd = 1e9f;
            for (int p : s.provinces) {
                float d = w.provinces[p].center.dist(c);
                if (d < bd) { bd = d; s.capitalProv = p; }
            }
        }
        for (State& s : w.states) {
            std::set<int> nb;
            for (int p : s.provinces)
                for (int n : w.provinces[p].neighbors) {
                    if (w.provinces[n].sea) continue;
                    int o = w.provinces[n].state;
                    if (o >= 0 && o != s.id) nb.insert(o);
                }
            s.neighbors.assign(nb.begin(), nb.end());
        }
    }

    // ------------------------------------------------------------------------
    //  تظليل التضاريس (إضاءة من الشمال الغربي)
    // ------------------------------------------------------------------------
    void computeShade() {
        w.shade.init(W, H, 0.f);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                float h00 = w.height.clampAt(x - 1, y - 1), h11 = w.height.clampAt(x + 1, y + 1);
                float h10 = w.height.clampAt(x + 1, y - 1), h01 = w.height.clampAt(x - 1, y + 1);
                float slope = ((h00 - h11) + 0.5f * (h01 - h10)) * 5.f;
                if (w.height(x, y) <= 0) slope *= 0.15f;
                w.shade(x, y) = clampf(slope, -0.45f, 0.45f);
            }
    }
};

}  // namespace gs
