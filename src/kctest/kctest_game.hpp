#pragma once
// =============================================================================
//  kctest_game.hpp — لعبة «KCTest»: محاكاة استراتيجية حتمية بقواعد أصلية
//  تعتمد فقط على أدوات المحرك gs::Rng / gs::Noise / gs::Grid / gs::Color.
//  ملف رأس واحد ليسهل تضمينه من CLI و JNI والاختبارات.
// =============================================================================

#include "types.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace kc {

constexpr int W = 64, H = 40, TILE = 8;
constexpr int PW = W * TILE, PH = H * TILE;  // 512 x 320

enum : int { DEEP = 0, WATER = 1, SAND = 2, GRASS = 3, FOREST = 4, HILL = 5, MOUNT = 6 };
enum : int { NONE = 0, IRON = 1, GOLD = 2, WOOD = 3 };
enum : int { FARM = 1, SAW = 2, MINE = 3, MARKET = 4, BARRACKS = 8, PORT = 16 };
enum : int { INFANTRY = 0, ARCHER = 1, CAVALRY = 2, SHIP = 3 };

struct City {
    int id = -1, tx = 0, ty = 0, owner = 0, pop = 0;
    int buildings = 0, buildType = 0, buildLeft = 0;
    int queueType = -1, queueLeft = 0, hp = 100;
    std::string name;
};
struct Army {
    int id = -1;
    float x = 0, y = 0;
    float tx = 0, ty = 0;
    int owner = 0, kind = INFANTRY;
    float hp = 35.f, maxHp = 35.f;  // قيم مرخّصة؛ الكسر مسموح به للضرر العشري
};
struct Player {
    int color = 0;
    int gold = 0, wood = 0, food = 0, iron = 0, score = 0;
    bool alive = true;
    std::string name;
};
struct Tile {
    unsigned char terrain = GRASS, res = NONE;
    signed char owner = -1;
    short city = -1, army = -1;
};

// سجل مسطّح لواجهة الرسم التراكبية: يُملأ من منظور اللاعب الأزرق فقط.
struct EntityView {
    int type = -1;   // 0 = city, 1 = army
    int id = -1;
    int x = 0, y = 0;      // pixel coords in the 512x320 frame (tile 8px)
    int owner = -1;        // 0 player, 1 red AI, 2 green AI, -1 neutral
    int kind = 0;          // city: building bitmask; army: unit kind
    int hp = 0;
};

namespace detail {

inline std::string lowerAscii(std::string s) {
    for (char& c : s) {
        unsigned char u = (unsigned char)c;
        if (u >= 'A' && u <= 'Z') c = (char)(u - 'A' + 'a');
    }
    return s;
}

// الثوابت العامة ليست كلها قوى للعدد 2 (MINE=3)؛ نخزّن المباني داخلياً كبتات مستقلة.
inline int buildingBit(int type) {
    switch (type) {
        case FARM: return 1;
        case SAW: return 2;
        case MINE: return 4;
        case MARKET: return 8;
        case BARRACKS: return 16;
        case PORT: return 32;
        default: return 0;
    }
}
inline int typeFromBit(int bit) {
    switch (bit) {
        case 1: return FARM;
        case 2: return SAW;
        case 4: return MINE;
        case 8: return MARKET;
        case 16: return BARRACKS;
        case 32: return PORT;
        default: return 0;
    }
}
inline bool hasBuilding(const City& c, int type) { return (c.buildings & buildingBit(type)) != 0; }

inline int parseBuilding(const std::string& raw) {
    std::string s = lowerAscii(raw);
    if (s == "farm" || s == "فلاحة" || s == "مزرعة") return FARM;
    if (s == "saw" || s == "منشرة") return SAW;
    if (s == "mine" || s == "منجم") return MINE;
    if (s == "market" || s == "سوق") return MARKET;
    if (s == "barracks" || s == "ثكنة") return BARRACKS;
    if (s == "port" || s == "ميناء") return PORT;
    return 0;
}
inline int parseUnit(const std::string& raw) {
    std::string s = lowerAscii(raw);
    if (s == "infantry" || s == "جندي" || s == "مشاة") return INFANTRY;
    if (s == "archer" || s == "رام" || s == "نبال") return ARCHER;
    if (s == "cavalry" || s == "فارس") return CAVALRY;
    if (s == "ship" || s == "سفينة") return SHIP;
    return -1;
}
inline const char* terrainName(int t) {
    static const char* n[7] = {"مياه عميقة", "مياه ضحلة", "شاطئ", "سهول", "غابة", "تلال", "جبال"};
    return (t >= 0 && t <= 6) ? n[t] : "مجهول";
}
inline const char* resName(int r) {
    static const char* n[4] = {"لا شيء", "حديد", "ذهب", "خشب"};
    return (r >= 0 && r <= 3) ? n[r] : "مجهول";
}
inline const char* buildingName(int t) {
    switch (t) {
        case FARM: return "مزرعة";
        case SAW: return "منشرة";
        case MINE: return "منجم";
        case MARKET: return "سوق";
        case BARRACKS: return "ثكنة";
        case PORT: return "ميناء";
        default: return "مبنى";
    }
}
inline const char* unitName(int k) {
    static const char* n[4] = {"جندي", "رام", "فارس", "سفينة"};
    return (k >= 0 && k <= 3) ? n[k] : "وحدة";
}
// قيم الوحدات المرخّصة (BD/SQ). السرعة بالخلايا/ثانية، والهجوم ضرر لكل ضربة.
inline float unitMaxHp(int kind) {
    switch (kind) {
        case ARCHER: return 20.f;
        case CAVALRY: return 45.f;
        case SHIP: return 60.f;
        default: return 35.f;  // INFANTRY
    }
}
inline float attackOf(int kind) {
    switch (kind) {
        case ARCHER: return 3.2f;
        case CAVALRY: return 4.5f;
        case SHIP: return 12.f;  // سلوك السفينة كما هو
        default: return 3.5f;    // INFANTRY
    }
}
inline float speedOf(int kind) {
    switch (kind) {
        case ARCHER: return 1.2f;
        case CAVALRY: return 2.2f;
        case SHIP: return 0.9f;
        default: return 1.4f;    // INFANTRY
    }
}
inline unsigned ownerRgb(int o) {
    if (o == 0) return 0x4C8FE0u;
    if (o == 1) return 0xD0534Bu;
    if (o == 2) return 0x5FBF72u;
    return 0xC9B36Bu;
}
inline int argb(int r, int g, int b) {
    return (int)(0xFF000000u | ((unsigned)(r & 255) << 16) |
                 ((unsigned)(g & 255) << 8) | (unsigned)(b & 255));
}
inline int shadeRgb(unsigned rgb, float k) {
    int r = (int)((rgb >> 16) & 255), g = (int)((rgb >> 8) & 255), b = (int)(rgb & 255);
    return argb((int)(r * k), (int)(g * k), (int)(b * k));
}

}  // namespace detail

// =============================================================================
class Game {
public:
    Game() { reset(1337); }
    void reset(unsigned seed);
    void step();
    std::string command(const std::string& cmd);
    std::string stats() const;
    std::string tileInfo(int idx) const;
    std::string about() const;
    int tileAt(int px, int py) const;
    std::array<int, 3> selection() const;
    std::vector<int> frame() const;
    // بيانات طبقة الرسم التراكبية: 4 بايتات لكل خلية، و7 أعداد لكل كيان مرئي.
    std::vector<unsigned char> tileView() const;
    std::vector<int> entities() const;
    bool save(const std::string& path) const;
    bool load(const std::string& path);
    int tick() const { return ticks; }
    int width() const { return PW; }
    int height() const { return PH; }

    int seed = 1337, ticks = 0;
    gs::Grid<Tile> map;
    std::vector<City> cities;
    std::vector<Army> armies;
    std::array<Player, 3> players;
    std::vector<unsigned char> vision;  // W*H
    int selTile = -1, selCity = -1, selArmy = -1;
    void recomputeVision();
    std::string runAI();

private:
    struct Rates { int gold = 0, wood = 0, food = 0, iron = 0; };

    void generateWorld();
    void paintTerritory(int tx, int ty, int owner, int radius, bool overwrite);
    bool spawnNearCity(const City& c, int kind);
    void rebuildIndices();
    void recomputeRates();
    bool affordable(int p, int g, int w, int f, int i) const;
    void pay(int p, int g, int w, int f, int i);
    int tileIndexOf(float x, float y) const;
    bool coastal(int tx, int ty) const;
    bool canEnter(int terrain, bool ship) const;
    int nearestPassable(int tx, int ty, bool ship) const;
    int nextStep(int sx, int sy, int gx, int gy, bool ship);
    void heapPush(int n);
    int heapPop();
    bool heapLess(int a, int b) const;
    void damageAndCapture();
    static int buildGold(int type);
    static int buildWood(int type);
    static int buildIron(int type);
    static int trainGold(int kind);
    static int trainWood(int kind);
    static int trainFood(int kind);
    static int trainIron(int kind);

    static constexpr const char* kSavePath = "kctest_save.txt";

    std::array<Rates, 3> rates_{};
    bool ratesDirty_ = true;
    gs::Grid<int> pg_, pf_, pp_;
    gs::Grid<unsigned char> pclosed_;
    std::vector<int> heap_;
    std::vector<float> dmg_;  // ضرر عشري مرخّص (3.2 / 3.5 / 4.5)
};

// -----------------------------------------------------------------------------
//  توليد العالم: تضاريس، موارد، مدن، وجيوش ابتدائية
// -----------------------------------------------------------------------------
void Game::reset(unsigned sd) {
    seed = (int)sd;
    ticks = 0;
    map.init(W, H);
    cities.clear();
    armies.clear();
    for (int p = 0; p < 3; ++p) {
        players[p] = Player();
        players[p].color = p;
        players[p].gold = 500;
        players[p].wood = 320;
        players[p].food = 260;
        players[p].iron = 140;
        players[p].score = 0;
        players[p].alive = true;
    }
    players[0].name = "الزرقاء";
    players[1].name = "الحمراء";
    players[2].name = "الخضراء";
    selTile = selCity = selArmy = -1;
    ratesDirty_ = true;
    pg_.init(W, H, 0);
    pf_.init(W, H, 0);
    pp_.init(W, H, -1);
    pclosed_.init(W, H, 0);
    heap_.clear();
    heap_.reserve(1024);
    dmg_.clear();
    generateWorld();
    recomputeVision();
}

bool Game::canEnter(int terrain, bool ship) const {
    if (ship) return terrain == WATER || terrain == DEEP;
    return terrain == SAND || terrain == GRASS || terrain == FOREST || terrain == HILL;
}

void Game::paintTerritory(int tx, int ty, int owner, int radius, bool overwrite) {
    for (int dy = -radius; dy <= radius; ++dy) {
        for (int dx = -radius; dx <= radius; ++dx) {
            int x = tx + dx, y = ty + dy;
            if (!map.in(x, y) || dx * dx + dy * dy > radius * radius) continue;
            Tile& t = map(x, y);
            if (!canEnter(t.terrain, false)) continue;
            if (overwrite || t.owner < 0) t.owner = (signed char)owner;
        }
    }
}

bool Game::spawnNearCity(const City& c, int kind) {
    if (c.owner < 0 || c.owner > 2 || kind < INFANTRY || kind > SHIP) return false;
    bool ship = kind == SHIP;
    for (int r = 0; r <= 4; ++r) {
        std::vector<int> opts;
        for (int dy = -r; dy <= r; ++dy) {
            for (int dx = -r; dx <= r; ++dx) {
                if (r > 0 && std::max(std::abs(dx), std::abs(dy)) != r) continue;
                int x = c.tx + dx, y = c.ty + dy;
                if (!map.in(x, y)) continue;
                int ti = y * W + x;
                if (map.d[ti].army >= 0) continue;
                if (!canEnter(map.d[ti].terrain, ship)) continue;
                if (ship && r > 2) continue;
                opts.push_back(ti);
            }
        }
        if (opts.empty()) continue;
        float q = gs::hashf(c.id, (int)armies.size(), seed + 55) * (float)opts.size();
        int pick = opts[(size_t)q % opts.size()];
        Army a;
        a.id = (int)armies.size();
        a.x = (float)(pick % W) + 0.5f;
        a.y = (float)(pick / W) + 0.5f;
        a.tx = a.x;
        a.ty = a.y;
        a.owner = c.owner;
        a.kind = kind;
        a.hp = a.maxHp = detail::unitMaxHp(kind);
        armies.push_back(a);
        map.d[pick].army = (short)a.id;
        ratesDirty_ = true;
        return true;
    }
    return false;
}

void Game::rebuildIndices() {
    for (Tile& t : map.d) { t.city = -1; t.army = -1; }
    for (size_t i = 0; i < cities.size(); ++i) {
        const City& c = cities[i];
        if (map.in(c.tx, c.ty)) map(c.tx, c.ty).city = (short)i;
    }
    for (size_t i = 0; i < armies.size(); ++i) {
        int ti = tileIndexOf(armies[i].x, armies[i].y);
        if (ti >= 0 && ti < W * H) map.d[ti].army = (short)i;
    }
}

void Game::generateWorld() {
    const int N = W * H;
    gs::Noise elevation((unsigned long long)(unsigned)seed);
    gs::Noise moisture((unsigned long long)(unsigned)seed + 4242ULL);
    gs::Rng rng((unsigned long long)(unsigned)seed * 0x9E3779B9ULL + 77ULL);

    std::vector<float> h((size_t)N);
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            float nx = x / 8.0f, ny = y / 8.0f;
            float base = elevation.fbm(nx * 0.62f, ny * 0.62f, 4);
            float ridge = elevation.ridged(nx * 1.30f + 13.0f, ny * 1.30f + 7.0f, 3);
            float wet = moisture.fbm(nx * 0.45f + 31.0f, ny * 0.45f + 19.0f, 3);
            float e = base * 0.68f + wet * 0.17f + ridge * 0.15f;
            int edge = std::min(std::min(x, y), std::min(W - 1 - x, H - 1 - y));
            if (edge < 2) e -= 0.38f;
            else if (edge < 4) e -= 0.13f;
            h[(size_t)(y * W + x)] = e;
        }
    }
    // gs::Noise::perlin يُخرج قيماً تقريبية في [-0.5, 0.5]؛ العتبات مضبوطة عليه.
    auto terrainFor = [](float e) -> int {
        if (e < -0.22f) return DEEP;
        if (e < -0.03f) return WATER;
        if (e < 0.01f) return SAND;
        if (e < 0.115f) return GRASS;
        if (e < 0.15f) return FOREST;
        if (e < 0.18f) return HILL;
        return MOUNT;
    };
    for (int i = 0; i < N; ++i) map.d[i].terrain = (unsigned char)terrainFor(h[i]);

    // بحيرة صالحة للملاحة في الوسط، محمية من رفع مستوى الأرض لاحقاً.
    std::vector<unsigned char> protect((size_t)N, 0);
    int lx = rng.irange(20, 44), ly = rng.irange(13, 27);
    for (int dy = -5; dy <= 5; ++dy) {
        for (int dx = -6; dx <= 6; ++dx) {
            int x = lx + dx, y = ly + dy;
            if (!map.in(x, y)) continue;
            float d = (dx * dx) / 36.0f + (dy * dy) / 25.0f;
            if (d < 1.0f) {
                int i = y * W + x;
                map.d[i].terrain = (unsigned char)(d < 0.28f ? DEEP : WATER);
                protect[i] = 1;
            }
        }
    }
    // نضمن أرضاً يابسة كافية (أكثر من 55% من الخريطة).
    auto landCount = [&]() {
        int c = 0;
        for (const Tile& t : map.d) if (t.terrain >= SAND && t.terrain <= HILL) ++c;
        return c;
    };
    if (landCount() < (int)(N * 0.58f)) {
        std::vector<std::pair<float, int>> cand;
        for (int i = 0; i < N; ++i) {
            int x = i % W, y = i / W;
            int edge = std::min(std::min(x, y), std::min(W - 1 - x, H - 1 - y));
            if (edge < 3 || protect[i]) continue;
            if (map.d[i].terrain == WATER) cand.emplace_back(h[i], i);
        }
        std::sort(cand.begin(), cand.end(), [](const std::pair<float, int>& a,
                                               const std::pair<float, int>& b) {
            if (a.first != b.first) return a.first > b.first;
            return a.second < b.second;
        });
        int need = (int)(N * 0.58f) - landCount();
        for (const auto& kv : cand) {
            if (need <= 0) break;
            map.d[kv.second].terrain = SAND;
            --need;
        }
    }

    // الموارد: حديد قرب الجبال، ذهب نادر، خشب في الغابات.
    int ironN = 0, goldN = 0, woodN = 0;
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            Tile& t = map(x, y);
            float r1 = gs::hashf(x, y, seed + 101);
            float r2 = gs::hashf(x, y, seed + 202);
            t.res = NONE;
            if (t.terrain == FOREST && r1 < 0.32f) t.res = WOOD;
            else if ((t.terrain == HILL || t.terrain == MOUNT) && r1 < 0.30f) t.res = IRON;
            if ((t.terrain == HILL || t.terrain == MOUNT) && r2 < 0.075f) t.res = GOLD;
            if (t.res == IRON) ++ironN;
            if (t.res == GOLD) ++goldN;
            if (t.res == WOOD) ++woodN;
        }
    }
    auto fallbackRes = [&](int want) {
        for (int i = 0; i < N; ++i) {
            Tile& t = map.d[i];
            bool ok = (want == WOOD) ? (t.terrain == FOREST)
                                     : (t.terrain == HILL || t.terrain == MOUNT);
            if (ok && t.res == NONE) { t.res = (unsigned char)want; return; }
        }
    };
    if (ironN == 0) fallbackRes(IRON);
    if (goldN == 0) fallbackRes(GOLD);
    if (woodN == 0) fallbackRes(WOOD);

    auto placeCity = [&](int owner, const std::string& name, int x0, int x1, int y0, int y1) {
        float best = -1e9f;
        int bx = -1, by = -1;
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                if (!map.in(x, y)) continue;
                int ti = y * W + x;
                int tr = map.d[ti].terrain;
                if (!(tr == GRASS || tr == FOREST || tr == SAND || tr == HILL)) continue;
                if (protect[ti]) continue;
                float s = (tr == GRASS ? 3.f : tr == FOREST ? 2.f : tr == SAND ? 1.f : 0.f);
                for (const City& c : cities)
                    s += std::min(12.f, std::hypot((float)(x - c.tx), (float)(y - c.ty))) * 0.25f;
                s += gs::hashf(x, y, seed + 909) * 0.5f;
                if (s > best) { best = s; bx = x; by = y; }
            }
        }
        if (bx < 0) { bx = W / 2; by = H / 2; }
        City c;
        c.id = (int)cities.size();
        c.tx = bx; c.ty = by; c.owner = owner;
        c.pop = owner < 0 ? 5 : 12;
        c.hp = owner < 0 ? 65 : 100;
        c.name = name;
        cities.push_back(c);
        map(bx, by).city = (short)c.id;
        if (owner >= 0) paintTerritory(bx, by, owner, 3, true);
    };

    placeCity(0, "زَهرة الريح", 4, 22, 3, 18);
    placeCity(1, "قلعة الحجر", 42, 60, 22, 36);
    placeCity(2, "مرسى القمر", 32, 52, 5, 20);

    static const char* neutralNames[5] = {"أطلال النخيل", "برج الضباب", "دير الرياح",
                                          "خربة السفر", "نبع الغبار"};
    for (int k = 0; k < 5; ++k) {
        float best = -1e9f;
        int bx = -1, by = -1;
        for (int y = 3; y < H - 3; ++y) {
            for (int x = 3; x < W - 3; ++x) {
                int ti = y * W + x;
                int tr = map.d[ti].terrain;
                if (!(tr == GRASS || tr == FOREST || tr == SAND || tr == HILL)) continue;
                if (protect[ti]) continue;
                bool ok = true;
                for (const City& c : cities)
                    if (std::hypot((float)(x - c.tx), (float)(y - c.ty)) < 7.f) { ok = false; break; }
                if (!ok) continue;
                float s = gs::hashf(x, y, seed + 1300 + k) * 10.f;
                for (const City& c : cities)
                    s += std::min(15.f, std::hypot((float)(x - c.tx), (float)(y - c.ty))) * 0.2f;
                if (s > best) { best = s; bx = x; by = y; }
            }
        }
        if (bx >= 0) placeCity(-1, neutralNames[k], bx, bx, by, by);
    }

    rebuildIndices();
    spawnNearCity(cities[0], INFANTRY);
    spawnNearCity(cities[0], INFANTRY);
    spawnNearCity(cities[0], ARCHER);
    spawnNearCity(cities[1], INFANTRY);
    spawnNearCity(cities[1], INFANTRY);
    spawnNearCity(cities[2], INFANTRY);
    spawnNearCity(cities[2], INFANTRY);
}

int Game::tileIndexOf(float x, float y) const {
    if (!std::isfinite(x) || !std::isfinite(y)) return -1;
    int tx = (int)std::floor(x), ty = (int)std::floor(y);
    if (!map.in(tx, ty)) return -1;
    return ty * W + tx;
}

bool Game::coastal(int tx, int ty) const {
    static const int dx[4] = {1, -1, 0, 0};
    static const int dy[4] = {0, 0, 1, -1};
    for (int d = 0; d < 4; ++d) {
        int x = tx + dx[d], y = ty + dy[d];
        if (map.in(x, y) && map(x, y).terrain <= WATER) return true;
    }
    return false;
}

int Game::nearestPassable(int tx, int ty, bool ship) const {
    if (!map.in(tx, ty)) return -1;
    for (int r = 0; r <= 6; ++r) {
        for (int dy = -r; dy <= r; ++dy) {
            for (int dx = -r; dx <= r; ++dx) {
                if (r > 0 && std::max(std::abs(dx), std::abs(dy)) != r) continue;
                int x = tx + dx, y = ty + dy;
                if (!map.in(x, y)) continue;
                if (canEnter(map(x, y).terrain, ship)) return y * W + x;
            }
        }
    }
    return -1;
}

void Game::recomputeRates() {
    for (int p = 0; p < 3; ++p) rates_[p] = Rates();
    for (const City& c : cities) {
        if (c.owner < 0 || c.owner > 2) continue;
        Rates& r = rates_[c.owner];
        r.gold += 1 + c.pop / 20;
        r.food += 1 + c.pop / 8;
        if (detail::hasBuilding(c, FARM)) r.food += 3;
        if (detail::hasBuilding(c, SAW)) r.wood += 3;
        if (detail::hasBuilding(c, MINE)) { r.iron += 2; r.gold += 1; }
        if (detail::hasBuilding(c, MARKET)) r.gold += 4;
        if (detail::hasBuilding(c, PORT)) { r.gold += 2; r.food += 1; }
    }
    for (const Army& a : armies) {
        if (a.owner < 0 || a.owner > 2) continue;
        Rates& r = rates_[a.owner];
        r.food -= 1;
        r.gold -= (a.kind == SHIP) ? 2 : 1;
    }
    ratesDirty_ = false;
}

bool Game::affordable(int p, int g, int w, int f, int i) const {
    if (p < 0 || p > 2) return false;
    const Player& pl = players[p];
    return pl.gold >= g && pl.wood >= w && pl.food >= f && pl.iron >= i;
}
void Game::pay(int p, int g, int w, int f, int i) {
    if (p < 0 || p > 2) return;
    Player& pl = players[p];
    pl.gold -= g; pl.wood -= w; pl.food -= f; pl.iron -= i;
    pl.gold = std::max(0, pl.gold); pl.wood = std::max(0, pl.wood);
    pl.food = std::max(0, pl.food); pl.iron = std::max(0, pl.iron);
}

// تكاليف المباني المرخّصة (BD/SQ).
int Game::buildGold(int type) {
    switch (type) {
        case FARM: return 20;
        case SAW: return 30;
        case MINE: return 40;
        case MARKET: return 100;
        case BARRACKS: return 80;
        case PORT: return 120;
        default: return 0;
    }
}
int Game::buildWood(int type) {
    switch (type) {
        case FARM: return 30;
        case SAW: return 10;
        case MINE: return 40;
        case MARKET: return 60;
        case BARRACKS: return 80;
        case PORT: return 120;
        default: return 0;
    }
}
int Game::buildIron(int type) {
    return (type == BARRACKS || type == PORT) ? 20 : 0;
}
// تكاليف التدريب المرخّصة؛ السفينة تحتفظ بتكلفتها وسلوكها السابق.
int Game::trainGold(int kind) {
    switch (kind) {
        case ARCHER: return 40;
        case CAVALRY: return 90;
        case SHIP: return 110;
        default: return 60;  // INFANTRY
    }
}
int Game::trainWood(int kind) { return kind == SHIP ? 50 : 0; }
int Game::trainFood(int kind) {
    switch (kind) {
        case ARCHER: return 30;
        case CAVALRY: return 40;
        case SHIP: return 20;
        default: return 30;  // INFANTRY
    }
}
int Game::trainIron(int kind) { (void)kind; return 0; }

// -----------------------------------------------------------------------------
//  إيجاد المسار: A* مع مصفوفات معاد استخدامها (لا تخصيص لكل عقدة)
// -----------------------------------------------------------------------------
bool Game::heapLess(int a, int b) const {
    if (pf_.d[a] != pf_.d[b]) return pf_.d[a] < pf_.d[b];
    return a < b;  // كسر التعادل حسب الفهرس لضمان الحتمية
}
void Game::heapPush(int n) {
    heap_.push_back(n);
    size_t i = heap_.size() - 1;
    while (i > 0) {
        size_t p = (i - 1) / 2;
        if (!heapLess(heap_[i], heap_[p])) break;
        std::swap(heap_[i], heap_[p]);
        i = p;
    }
}
int Game::heapPop() {
    int top = heap_[0];
    int last = heap_.back();
    heap_.pop_back();
    if (!heap_.empty()) {
        size_t i = 0;
        while (true) {
            size_t l = 2 * i + 1;
            if (l >= heap_.size()) break;
            size_t r = l + 1;
            size_t c = (r < heap_.size() && heapLess(heap_[r], heap_[l])) ? r : l;
            if (!heapLess(heap_[c], last)) break;
            heap_[i] = heap_[c];
            i = c;
        }
        heap_[i] = last;
    }
    return top;
}

int Game::nextStep(int sx, int sy, int gx, int gy, bool ship) {
    if (!map.in(sx, sy) || !map.in(gx, gy)) return -1;
    int start = sy * W + sx;
    int goal = gy * W + gx;
    if (start == goal) return -1;
    if (!canEnter(map.d[goal].terrain, ship)) {
        goal = nearestPassable(gx, gy, ship);
        if (goal < 0 || goal == start) return -1;
    }
    const int N = W * H;
    for (int i = 0; i < N; ++i) {
        pg_.d[i] = INT_MAX;
        pf_.d[i] = INT_MAX;
        pp_.d[i] = -1;
        pclosed_.d[i] = 0;
    }
    heap_.clear();
    int gtx = goal % W, gty = goal / W;
    auto heuristic = [&](int x, int y) {
        int dx = std::abs(x - gtx), dy = std::abs(y - gty);
        return 10 * std::max(dx, dy) + 4 * std::min(dx, dy);
    };
    pg_.d[start] = 0;
    pf_.d[start] = heuristic(sx, sy);
    heapPush(start);
    bool found = false;
    int expanded = 0;
    static const int dx8[8] = {1, -1, 0, 0, 1, 1, -1, -1};
    static const int dy8[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    while (!heap_.empty() && expanded++ < 700) {
        int cur = heapPop();
        if (pclosed_.d[cur]) continue;
        pclosed_.d[cur] = 1;
        if (cur == goal) { found = true; break; }
        int cx = cur % W, cy = cur / W;
        for (int d = 0; d < 8; ++d) {
            int nx = cx + dx8[d], ny = cy + dy8[d];
            if (!map.in(nx, ny)) continue;
            if (!canEnter(map(nx, ny).terrain, ship)) continue;
            if (d >= 4 && (!canEnter(map(cx + dx8[d], cy).terrain, ship) ||
                           !canEnter(map(cx, cy + dy8[d]).terrain, ship))) continue;
            int ni = ny * W + nx;
            if (pclosed_.d[ni]) continue;
            int cost = (d >= 4) ? 14 : 10;
            if (ship) { if (map(nx, ny).terrain == DEEP) cost += 3; }
            else if (map(nx, ny).terrain == FOREST) cost += 3;
            else if (map(nx, ny).terrain == HILL) cost += 4;
            int ng = pg_.d[cur] + cost;
            if (ng < pg_.d[ni]) {
                pg_.d[ni] = ng;
                pp_.d[ni] = cur;
                pf_.d[ni] = ng + heuristic(nx, ny);
                heapPush(ni);
            }
        }
    }
    if (!found && pp_.d[goal] < 0) return -1;
    int n = goal, guard = 0;
    while (pp_.d[n] >= 0 && pp_.d[n] != start && guard++ < N) n = pp_.d[n];
    return (pp_.d[n] == start) ? n : -1;
}

void Game::recomputeVision() {
    vision.assign((size_t)W * H, 0);
    auto mark = [&](int cx, int cy, int radius) {
        for (int dy = -radius; dy <= radius; ++dy) {
            for (int dx = -radius; dx <= radius; ++dx) {
                if (dx * dx + dy * dy > radius * radius) continue;
                int x = cx + dx, y = cy + dy;
                if (map.in(x, y)) vision[(size_t)(y * W + x)] = 1;
            }
        }
    };
    for (const City& c : cities) {
        if (c.owner != 0) continue;
        mark(c.tx, c.ty, 7);
        if (c.buildings != 0) mark(c.tx, c.ty, 3);
    }
    for (const Army& a : armies) {
        if (a.owner != 0) continue;
        int ti = tileIndexOf(a.x, a.y);
        if (ti >= 0) mark(ti % W, ti / W, 5);
    }
}

// -----------------------------------------------------------------------------
//  بيانات الطبقة المراكبة: تعكس فقط ما يراه اللاعب الأزرق (نفس قواعد recomputeVision)
// -----------------------------------------------------------------------------
std::vector<unsigned char> Game::tileView() const {
    std::vector<unsigned char> out((size_t)W * H * 4, 0);
    const bool haveVision = vision.size() == (size_t)W * H;
    for (int i = 0; i < W * H; ++i) {
        const Tile& t = map.d[(size_t)i];
        unsigned char* p = &out[(size_t)i * 4];
        p[0] = t.terrain;
        p[1] = t.res;
        int own = (int)t.owner;
        p[2] = (unsigned char)(own < 0 ? 255 : own);
        p[3] = (unsigned char)(haveVision && vision[(size_t)i] ? 1 : 0);
    }
    return out;
}

std::vector<int> Game::entities() const {
    std::vector<int> out;
    out.reserve((cities.size() + armies.size()) * 7);
    const bool haveVision = vision.size() == (size_t)W * H;
    auto visible = [&](int ti, int owner) -> bool {
        return owner == 0 || (haveVision && vision[(size_t)ti] != 0);
    };
    for (const City& c : cities) {
        if (!map.in(c.tx, c.ty)) continue;
        int ti = c.ty * W + c.tx;
        if (!visible(ti, c.owner)) continue;
        const int rec[7] = {0, c.id, c.tx * TILE + TILE / 2, c.ty * TILE + TILE / 2,
                            c.owner, c.buildings, c.hp};
        out.insert(out.end(), rec, rec + 7);
    }
    for (const Army& a : armies) {
        if (a.hp <= 0) continue;
        int ti = tileIndexOf(a.x, a.y);
        if (ti < 0) continue;
        if (!visible(ti, a.owner)) continue;
        const int x = gs::clampi((int)std::lround((double)a.x * TILE), 0, PW - 1);
        const int y = gs::clampi((int)std::lround((double)a.y * TILE), 0, PH - 1);
        const int rec[7] = {1, a.id, x, y, a.owner, a.kind,
                            (int)std::lround((double)a.hp)};
        out.insert(out.end(), rec, rec + 7);
    }
    return out;
}

// -----------------------------------------------------------------------------
//  محاكاة بخطوة ثابتة: 1 نبضة = 0.25 ثانية، 4 نبضات = يوم، 30 يوماً = شهر
// -----------------------------------------------------------------------------
void Game::damageAndCapture() {
    for (size_t i = 0; i < armies.size(); ++i) {
        if (dmg_[i] <= 0) continue;
        armies[i].hp -= dmg_[i];
        if (armies[i].hp < 0) armies[i].hp = 0;
    }
    std::vector<int> touched;
    for (size_t i = 0; i < armies.size(); ++i) {
        const Army& a = armies[i];
        if (a.hp <= 0 || a.owner < 0 || a.owner > 2) continue;
        int ti = tileIndexOf(a.x, a.y);
        if (ti < 0 || ti >= W * H) continue;
        int ci = map.d[ti].city;
        if (ci < 0 || ci >= (int)cities.size()) continue;
        if (std::find(touched.begin(), touched.end(), ci) != touched.end()) continue;
        City& c = cities[ci];
        if (c.owner < 0) {
            c.owner = a.owner;
            c.hp = 100;
            paintTerritory(c.tx, c.ty, a.owner, 2, true);
            players[a.owner].score += 30;
            touched.push_back(ci);
            ratesDirty_ = true;
        } else if (c.owner != a.owner) {
            c.hp -= 14;
            if (c.hp <= 0) {
                c.owner = a.owner;
                c.hp = 100;
                paintTerritory(c.tx, c.ty, a.owner, 2, true);
                players[a.owner].score += 60;
                touched.push_back(ci);
                ratesDirty_ = true;
            }
        }
    }
}

void Game::step() {
    ++ticks;
    if (ratesDirty_) recomputeRates();

    // الاقتصاد: دخل المدن والمباني مطروحاً منه نفقة الجيوش.
    for (int p = 0; p < 3; ++p) {
        Player& pl = players[p];
        const Rates& r = rates_[p];
        pl.gold += r.gold; pl.wood += r.wood;
        pl.food += r.food; pl.iron += r.iron;
        pl.gold = std::max(0, pl.gold);
        pl.wood = std::max(0, pl.wood);
        pl.food = std::max(0, pl.food);
        pl.iron = std::max(0, pl.iron);
        pl.score += std::max(0, r.gold / 2);
    }

    // مؤقتات البناء والتدريب.
    for (City& c : cities) {
        if (c.owner < 0 || c.owner > 2) continue;
        if (c.buildLeft > 0) {
            --c.buildLeft;
            if (c.buildLeft == 0) {
                c.buildings |= detail::buildingBit(c.buildType);
                c.buildType = 0;
                ratesDirty_ = true;
            }
        }
        if (c.queueLeft > 0) {
            --c.queueLeft;
            if (c.queueLeft == 0) {
                spawnNearCity(c, c.queueType);
                c.queueType = -1;
            }
        }
    }

    // بعد أي توليد للوحدات نعيد ضبط مصفوفة الضرر لتطابق عدد الجيوش.
    dmg_.assign(armies.size(), 0);
    for (size_t i = 0; i < armies.size(); ++i) {
        int o = armies[i].owner;
        if (o >= 0 && o <= 2 && players[o].food == 0) dmg_[i] += 4;  // مجاعة
    }

    // حركة الجيوش خطوة واحدة نحو الهدف باستخدام A*.
    for (Army& a : armies) {
        if (a.hp <= 0) continue;
        if (!std::isfinite(a.tx) || !std::isfinite(a.ty)) { a.tx = a.x; a.ty = a.y; }
        int gx = gs::clampi((int)std::floor(a.tx + 0.5f), 0, W - 1);
        int gy = gs::clampi((int)std::floor(a.ty + 0.5f), 0, H - 1);
        bool ship = a.kind == SHIP;
        int here = tileIndexOf(a.x, a.y);
        if (here < 0) { a.x = (float)gx + 0.5f; a.y = (float)gy + 0.5f; here = gy * W + gx; }
        float destX = a.tx, destY = a.ty;
        if (here != gy * W + gx) {
            int step = nextStep(here % W, here / W, gx, gy, ship);
            if (step >= 0) {
                destX = (float)(step % W) + 0.5f;
                destY = (float)(step / W) + 0.5f;
            } else {
                destX = a.x; destY = a.y;
            }
        }
        float dx = destX - a.x, dy = destY - a.y;
        float dist = std::sqrt(dx * dx + dy * dy);
        if (dist > 0.0001f) {
            // السرعة المرخّصة بالخلايا/ثانية، والنبضة = 0.25 ثانية.
            float move = std::min(detail::speedOf(a.kind) * 0.25f, dist);
            a.x += dx / dist * move;
            a.y += dy / dist * move;
        }
    }
    rebuildIndices();

    // القتال: وحدتان متعاديتان في نفس الخلية تتبادلان الضرر في آنٍ واحد.
    for (size_t i = 0; i < armies.size(); ++i) {
        if (armies[i].hp <= 0) continue;
        int ti = tileIndexOf(armies[i].x, armies[i].y);
        for (size_t j = i + 1; j < armies.size(); ++j) {
            if (armies[j].hp <= 0 || armies[i].owner == armies[j].owner) continue;
            if (tileIndexOf(armies[j].x, armies[j].y) != ti) continue;
            dmg_[i] += detail::attackOf(armies[j].kind);
            dmg_[j] += detail::attackOf(armies[i].kind);
        }
    }
    damageAndCapture();
    size_t before = armies.size();
    armies.erase(std::remove_if(armies.begin(), armies.end(),
                                [](const Army& a) { return a.hp <= 0; }), armies.end());
    if (armies.size() != before) ratesDirty_ = true;
    rebuildIndices();

    if (ticks % 8 == 0) runAI();

    for (int p = 0; p < 3; ++p) {
        if (!players[p].alive) continue;
        bool any = false;
        for (const City& c : cities) if (c.owner == p) { any = true; break; }
        if (!any) players[p].alive = false;
    }
    if (ratesDirty_) recomputeRates();
    rebuildIndices();
    recomputeVision();
}

std::string Game::runAI() {
    gs::Rng rng((unsigned long long)(unsigned)seed + (unsigned long long)ticks + 987654321ULL);
    for (int p = 1; p < 3; ++p) {
        if (!players[p].alive) continue;
        std::vector<int> mine;
        for (size_t i = 0; i < cities.size(); ++i)
            if (cities[i].owner == p) mine.push_back((int)i);
        if (mine.empty()) continue;

        for (int ci : mine) {
            City& c = cities[ci];
            if (c.buildLeft == 0 && c.buildType == 0) {
                int want = 0;
                if (!detail::hasBuilding(c, FARM)) want = FARM;
                else if (!detail::hasBuilding(c, SAW)) want = SAW;
                else if (!detail::hasBuilding(c, MINE)) want = MINE;
                else if (!detail::hasBuilding(c, BARRACKS)) want = BARRACKS;
                else if (coastal(c.tx, c.ty) && !detail::hasBuilding(c, PORT)) want = PORT;
                else if (!detail::hasBuilding(c, MARKET)) want = MARKET;
                if (want && affordable(p, buildGold(want), buildWood(want), 0, buildIron(want))) {
                    pay(p, buildGold(want), buildWood(want), 0, buildIron(want));
                    c.buildType = want;
                    c.buildLeft = 8;
                }
            }
            if (c.queueLeft == 0 && c.queueType < 0) {
                int kind = INFANTRY;
                if (detail::hasBuilding(c, BARRACKS) && rng.chance(0.45f)) kind = ARCHER;
                if (coastal(c.tx, c.ty) && detail::hasBuilding(c, PORT) && rng.chance(0.25f))
                    kind = SHIP;
                if (rng.chance(0.18f)) kind = CAVALRY;
                if (affordable(p, trainGold(kind), trainWood(kind), trainFood(kind), trainIron(kind))) {
                    pay(p, trainGold(kind), trainWood(kind), trainFood(kind), trainIron(kind));
                    c.queueType = kind;
                    c.queueLeft = 10;
                }
            }
        }

        // هجوم نحو أقرب مدينة معادية، أو دفاع عند اقتراب عدو من مدينتنا.
        for (Army& a : armies) {
            if (a.owner != p || a.hp <= 0) continue;
            bool ship = a.kind == SHIP;
            int bestCity = -1, bestDist = INT_MAX;
            for (const City& c : cities) {
                if (c.owner == p || c.owner < 0) continue;
                int d = std::abs(c.tx - (int)a.x) + std::abs(c.ty - (int)a.y);
                if (d < bestDist) { bestDist = d; bestCity = (int)(&c - cities.data()); }
            }
            bool defend = false;
            for (const City& c : cities) {
                if (c.owner != p) continue;
                for (const Army& e : armies) {
                    if (e.owner == p || e.hp <= 0) continue;
                    if (std::abs(c.tx - (int)e.x) + std::abs(c.ty - (int)e.y) <= 6) {
                        a.tx = (float)e.x;
                        a.ty = (float)e.y;
                        defend = true;
                        break;
                    }
                }
                if (defend) break;
            }
            if (defend) continue;
            if (bestCity >= 0) {
                const City& target = cities[bestCity];
                int ti = nearestPassable(target.tx, target.ty, ship);
                if (ti >= 0) {
                    a.tx = (float)(ti % W) + 0.5f;
                    a.ty = (float)(ti / W) + 0.5f;
                }
            } else {
                // لا توجد مدن معادية: نستقر قرب مدينتنا.
                const City& home = cities[mine[0]];
                a.tx = (float)home.tx + 0.5f;
                a.ty = (float)home.ty + 0.5f;
            }
        }
    }
    return "تم تنفيذ خطط اللاعبين المنافسين";
}

// -----------------------------------------------------------------------------
//  الأوامر النصية (إنجليزية أو عربية، غير حساسة لحالة الحروف)
// -----------------------------------------------------------------------------
std::string Game::command(const std::string& raw) {
    std::string s = gs::trim(raw);
    if (s.empty()) return "خطأ: أمر فارغ.";
    std::istringstream is(s);
    std::string a;
    is >> a;
    std::string la = detail::lowerAscii(a);

    if (la == "help" || a == "مساعدة")
        return "الأوامر: help, status, select <خلية>, build <farm|saw|mine|market|barracks|port> <مدينة>, "
               "train <infantry|archer|cavalry|ship> <مدينة>, move <جيش> <س> <ص>, colonize <س> <ص>, "
               "save [مسار], load [مسار], restart <بذرة>, pause, resume, speed <1..4>";
    if (la == "status" || a == "الحالة" || a == "وضع") return stats();
    if (la == "pause" || a == "إيقاف") return "تم الإيقاف مؤقتاً (تتحكم الواجهة في ذلك).";
    if (la == "resume" || a == "استئناف") return "تم الاستئناف.";
    if (la == "speed") {
        int sp = 0;
        if (!(is >> sp) || sp < 1 || sp > 4) return "خطأ: السرعة يجب أن تكون من 1 إلى 4.";
        return "تم ضبط السرعة إلى " + std::to_string(sp) + ".";
    }
    if (la == "restart" || a == "إعادة") {
        long long sd = 0;
        if (!(is >> sd)) return "خطأ: يجب إعطاء بذرة صحيحة.";
        reset((unsigned)sd);
        return "تم إعادة بدء اللعبة بالبذرة " + std::to_string(sd) + ".";
    }
    if (la == "save" || a == "حفظ") {
        std::string p = kSavePath;
        if (is >> p) p = gs::trim(p);
        if (p.empty()) p = kSavePath;
        return save(p) ? ("تم الحفظ بنجاح: " + p) : ("خطأ: فشل الحفظ في " + p);
    }
    if (la == "load" || a == "تحميل") {
        std::string p = kSavePath;
        if (is >> p) p = gs::trim(p);
        if (p.empty()) p = kSavePath;
        return load(p) ? ("تم التحميل بنجاح: " + p) : ("خطأ: فشل التحميل من " + p);
    }
    if (la == "select" || a == "حدد") {
        int idx = -1;
        if (!(is >> idx) || idx < 0 || idx >= W * H) return "خطأ: فهرس الخلية خارج الحدود.";
        selTile = idx;
        selCity = selArmy = -1;
        if (map.d[idx].city >= 0 && map.d[idx].city < (short)cities.size()) selCity = map.d[idx].city;
        if (map.d[idx].army >= 0 && map.d[idx].army < (short)armies.size()) selArmy = map.d[idx].army;
        return tileInfo(idx);
    }
    if (la == "build" || a == "ابن" || a == "بناء") {
        std::string ts;
        int cid = -1;
        if (!(is >> ts >> cid)) return "خطأ: الصيغة: build <نوع المبنى> <رقم المدينة>.";
        int type = detail::parseBuilding(ts);
        if (!type) return "خطأ: نوع المبنى غير معروف.";
        if (cid < 0 || cid >= (int)cities.size()) return "خطأ: رقم المدينة خارج الحدود.";
        City& c = cities[cid];
        if (c.owner != 0) return "خطأ: هذه المدينة ليست لك.";
        if (c.buildLeft > 0 || c.buildType != 0) return "خطأ: المدينة مشغولة بالبناء.";
        if (detail::hasBuilding(c, type)) return "خطأ: هذا المبنى موجود أصلاً.";
        if (type == PORT && !coastal(c.tx, c.ty)) return "خطأ: الميناء يحتاج مدينة ساحلية.";
        int g = buildGold(type), w = buildWood(type), f = 0, i = buildIron(type);
        if (!affordable(0, g, w, f, i)) return "خطأ: موارد غير كافية للبناء.";
        pay(0, g, w, f, i);
        c.buildType = type;
        c.buildLeft = 8;
        return "تم بدء بناء " + std::string(detail::buildingName(type)) + " في المدينة " +
               std::to_string(cid) + ".";
    }
    if (la == "train" || a == "درب" || a == "تدريب") {
        std::string ts;
        int cid = -1;
        if (!(is >> ts >> cid)) return "خطأ: الصيغة: train <نوع الوحدة> <رقم المدينة>.";
        int kind = detail::parseUnit(ts);
        if (kind < 0) return "خطأ: نوع الوحدة غير معروف.";
        if (cid < 0 || cid >= (int)cities.size()) return "خطأ: رقم المدينة خارج الحدود.";
        City& c = cities[cid];
        if (c.owner != 0) return "خطأ: هذه المدينة ليست لك.";
        if (c.queueType >= 0 || c.queueLeft > 0) return "خطأ: المدينة تدرب وحدة بالفعل.";
        if (kind == SHIP && !coastal(c.tx, c.ty)) return "خطأ: السفينة تحتاج مدينة ساحلية.";
        int g = trainGold(kind), w = trainWood(kind), f = trainFood(kind), i = trainIron(kind);
        if (!affordable(0, g, w, f, i)) return "خطأ: موارد غير كافية للتدريب.";
        pay(0, g, w, f, i);
        c.queueType = kind;
        c.queueLeft = 10;
        return "تم إدراج " + std::string(detail::unitName(kind)) + " في صف التدريب.";
    }
    if (la == "move" || a == "تحرك") {
        int aid = -1, tx = -1, ty = -1;
        if (!(is >> aid >> tx >> ty)) return "خطأ: الصيغة: move <رقم الجيش> <س> <ص>.";
        if (aid < 0 || aid >= (int)armies.size()) return "خطأ: رقم الجيش خارج الحدود.";
        Army& army = armies[aid];
        if (army.owner != 0) return "خطأ: هذه الوحدة ليست لك.";
        if (!map.in(tx, ty)) return "خطأ: الإحداثيات خارج الخريطة.";
        if (!canEnter(map(tx, ty).terrain, army.kind == SHIP))
            return "خطأ: لا يمكن لهذه الوحدة دخول تلك الخلية.";
        army.tx = (float)tx + 0.5f;
        army.ty = (float)ty + 0.5f;
        return "تم إصدار أمر التحرك للوحدة " + std::to_string(aid) + ".";
    }
    if (la == "colonize" || a == "استوطن" || a == "تأسيس") {
        int tx = -1, ty = -1;
        if (!(is >> tx >> ty)) return "خطأ: الصيغة: colonize <س> <ص>.";
        if (!map.in(tx, ty)) return "خطأ: الإحداثيات خارج الخريطة.";
        int ti = ty * W + tx;
        int ci = map.d[ti].city;
        if (ci < 0 || ci >= (int)cities.size() || cities[ci].owner != -1)
            return "خطأ: لا توجد مستوطنة مهجورة في هذه الخلية.";
        bool adjacent = false;
        for (int dy = -1; dy <= 1 && !adjacent; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                int x = tx + dx, y = ty + dy;
                if (map.in(x, y) && map(x, y).owner == 0) { adjacent = true; break; }
            }
        }
        if (!adjacent) return "خطأ: المستوطنة غير مجاورة لأراضيك.";
        if (!affordable(0, 220, 0, 80, 0)) return "خطأ: الاستيطان يحتاج 220 ذهباً و80 غذاءً.";
        pay(0, 220, 0, 80, 0);
        City& c = cities[ci];
        c.owner = 0;
        c.hp = 100;
        c.pop = 6;
        paintTerritory(tx, ty, 0, 2, true);
        players[0].score += 30;
        ratesDirty_ = true;
        return "تم تأسيس مدينة جديدة في " + c.name + ".";
    }
    return "خطأ: أمر غير معروف. اكتب help لعرض الأوامر.";
}

// -----------------------------------------------------------------------------
//  الحفظ والتحميل (صيغة نصية KC1 بإصدار مُتحقَّق منه مع فحص الأحجام والحدود)
// -----------------------------------------------------------------------------
bool Game::save(const std::string& path) const {
    std::ofstream f(path);
    if (!f) return false;
    f << "KC1\nseed " << seed << "\nticks " << ticks << "\n";
    f << "players 3\n";
    for (int p = 0; p < 3; ++p) {
        const Player& pl = players[p];
        f << pl.color << ' ' << pl.gold << ' ' << pl.wood << ' ' << pl.food << ' '
          << pl.iron << ' ' << pl.score << ' ' << (pl.alive ? 1 : 0) << ' ' << pl.name << '\n';
    }
    f << "cities " << cities.size() << '\n';
    for (const City& c : cities) {
        f << c.id << ' ' << c.tx << ' ' << c.ty << ' ' << c.owner << ' ' << c.pop << ' '
          << c.buildings << ' ' << c.buildType << ' ' << c.buildLeft << ' ' << c.queueType << ' '
          << c.queueLeft << ' ' << c.hp << ' ' << c.name << '\n';
    }
    f << "armies " << armies.size() << '\n';
    f << std::setprecision(9);
    for (const Army& a : armies) {
        f << a.id << ' ' << a.x << ' ' << a.y << ' ' << a.tx << ' ' << a.ty << ' '
          << a.owner << ' ' << a.kind << ' ' << a.hp << ' ' << a.maxHp << '\n';
    }
    f << "map " << (W * H) << '\n';
    for (const Tile& t : map.d) {
        f << (int)t.terrain << ' ' << (int)t.res << ' ' << (int)t.owner << ' '
          << (int)t.city << ' ' << (int)t.army << '\n';
    }
    f << "selection " << selTile << ' ' << selCity << ' ' << selArmy << '\n';
    return f.good();
}

bool Game::load(const std::string& path) {
    std::ifstream f(path);
    if (!f) return false;
    auto nextLine = [&](std::string& out) -> bool {
        if (!std::getline(f, out)) return false;
        out = gs::trim(out);
        return true;
    };
    std::string line;
    if (!nextLine(line) || line != "KC1") return false;
    int nseed = 0, nticks = 0;
    auto keyInt = [&](const char* key, int& out) -> bool {
        if (!nextLine(line)) return false;
        std::istringstream s(line);
        std::string k;
        if (!(s >> k >> out) || k != key || out < 0) return false;
        return true;
    };
    if (!keyInt("seed", nseed) || !keyInt("ticks", nticks)) return false;

    std::array<Player, 3> nplayers;
    int nplayersCount = 0;
    if (!keyInt("players", nplayersCount) || nplayersCount != 3) return false;
    for (int p = 0; p < 3; ++p) {
        if (!std::getline(f, line)) return false;
        std::istringstream s(line);
        Player pl;
        int alive = 0;
        if (!(s >> pl.color >> pl.gold >> pl.wood >> pl.food >> pl.iron >> pl.score >> alive))
            return false;
        std::getline(s, pl.name);
        pl.name = gs::trim(pl.name);
        if (pl.name.empty()) pl.name = "غير معروف";
        if (pl.color < 0 || pl.color > 2) return false;
        pl.alive = alive != 0;
        pl.gold = std::max(0, pl.gold); pl.wood = std::max(0, pl.wood);
        pl.food = std::max(0, pl.food); pl.iron = std::max(0, pl.iron);
        nplayers[p] = pl;
    }

    int ncity = 0, narmy = 0;
    if (!keyInt("cities", ncity) || ncity < 0 || ncity > 1000) return false;
    std::vector<City> ncities;
    ncities.reserve((size_t)ncity);
    for (int i = 0; i < ncity; ++i) {
        if (!std::getline(f, line)) return false;
        std::istringstream s(line);
        City c;
        if (!(s >> c.id >> c.tx >> c.ty >> c.owner >> c.pop >> c.buildings >> c.buildType >>
              c.buildLeft >> c.queueType >> c.queueLeft >> c.hp)) return false;
        std::getline(s, c.name);
        c.name = gs::trim(c.name);
        if (c.name.empty()) c.name = "مدينة";
        if (c.id < 0 || c.id >= ncity || !map.in(c.tx, c.ty) || c.owner < -1 || c.owner > 2 ||
            c.pop < 0 || c.pop > 100000 || c.buildings < 0 || c.buildings > 63 ||
            c.buildLeft < 0 || c.buildLeft > 8 || c.queueType < -1 || c.queueType > 3 ||
            c.queueLeft < 0 || c.queueLeft > 10 || c.hp < 1 || c.hp > 100000)
            return false;
        if (c.buildType != 0 && detail::buildingBit(c.buildType) == 0) return false;
        c.id = i;
        ncities.push_back(c);
    }
    if (!keyInt("armies", narmy) || narmy < 0 || narmy > 1000) return false;
    std::vector<Army> narmies;
    narmies.reserve((size_t)narmy);
    for (int i = 0; i < narmy; ++i) {
        if (!std::getline(f, line)) return false;
        std::istringstream s(line);
        Army a;
        if (!(s >> a.id >> a.x >> a.y >> a.tx >> a.ty >> a.owner >> a.kind >> a.hp >> a.maxHp))
            return false;
        if (!std::isfinite(a.x) || !std::isfinite(a.y) || !std::isfinite(a.tx) ||
            !std::isfinite(a.ty) || a.x < 0 || a.x > W || a.y < 0 || a.y > H ||
            a.tx < 0 || a.tx > W || a.ty < 0 || a.ty > H || a.owner < 0 || a.owner > 2 ||
            a.kind < INFANTRY || a.kind > SHIP || a.maxHp < 1 || a.maxHp > 100000 ||
            a.hp < 0 || a.hp > a.maxHp) return false;
        a.id = i;
        narmies.push_back(a);
    }
    int mapN = 0;
    if (!keyInt("map", mapN) || mapN != W * H) return false;
    gs::Grid<Tile> nmap;
    nmap.init(W, H);
    for (int i = 0; i < mapN; ++i) {
        if (!std::getline(f, line)) return false;
        std::istringstream s(line);
        int ter = 0, res = 0, own = 0, ci = 0, ai = 0;
        if (!(s >> ter >> res >> own >> ci >> ai)) return false;
        if (ter < DEEP || ter > MOUNT || res < NONE || res > WOOD || own < -1 || own > 2 ||
            ci < -1 || ci >= ncity || ai < -1 || ai >= narmy) return false;
        nmap.d[i].terrain = (unsigned char)ter;
        nmap.d[i].res = (unsigned char)res;
        nmap.d[i].owner = (signed char)own;
    }
    if (!nextLine(line)) return false;
    std::istringstream ss(line);
    int nst = -1, nsc = -1, nsa = -1;
    std::string sk;
    if (!(ss >> sk >> nst >> nsc >> nsa) || sk != "selection") return false;
    if (nst < 0 || nst >= W * H) nst = -1;
    if (nsc < 0 || nsc >= ncity) nsc = -1;
    if (nsa < 0 || nsa >= narmy) nsa = -1;

    seed = nseed; ticks = nticks;
    players = nplayers;
    cities = std::move(ncities);
    armies = std::move(narmies);
    map = std::move(nmap);
    selTile = nst; selCity = nsc; selArmy = nsa;
    ratesDirty_ = true;
    rebuildIndices();
    if (ratesDirty_) recomputeRates();
    recomputeVision();
    return true;
}

// -----------------------------------------------------------------------------
//  النصوص العربية وإحداثيات العرض
// -----------------------------------------------------------------------------
int Game::tileAt(int px, int py) const {
    if (px < 0 || py < 0 || px >= PW || py >= PH) return -1;
    return (py / TILE) * W + (px / TILE);
}

std::array<int, 3> Game::selection() const { return {selTile, selCity, selArmy}; }

std::string Game::tileInfo(int idx) const {
    if (idx < 0 || idx >= W * H) return "خطأ: فهرس الخلية خارج الحدود.";
    const Tile& t = map.d[idx];
    int x = idx % W, y = idx / W;
    const char* owner = t.owner < 0 ? "محايد" : (t.owner == 0 ? "الزرقاء" : (t.owner == 1 ? "الحمراء" : "الخضراء"));
    std::ostringstream o;
    o << "الخلية " << idx << " (" << x << ',' << y << "): " << detail::terrainName(t.terrain)
      << " | المورد: " << detail::resName(t.res) << " | المالك: " << owner << " | المدينة: ";
    if (t.city >= 0 && t.city < (short)cities.size()) o << cities[t.city].name; else o << "لا شيء";
    o << " | الجيش: ";
    if (t.army >= 0 && t.army < (short)armies.size())
        o << '#' << t.army << ' ' << detail::unitName(armies[t.army].kind)
          << " (" << armies[t.army].hp << '/' << armies[t.army].maxHp << ')';
    else o << "لا شيء";
    return o.str();
}

std::string Game::stats() const {
    int days = ticks / 4, months = ticks / 30;
    gs::Date d;
    d.year = 1836 + months / 12;
    d.month = months % 12 + 1;
    d.day = ticks % 4 + 1;
    std::ostringstream o;
    o << "=== KCTest: لوحة القيادة ===\n";
    o << "التاريخ: " << d.shortText() << " | اليوم " << days << " | النبضة " << ticks << '\n';
    for (int p = 0; p < 3; ++p) {
        const Player& pl = players[p];
        int nc = 0, na = 0;
        for (const City& c : cities) if (c.owner == p) ++nc;
        for (const Army& a : armies) if (a.owner == p) ++na;
        o << pl.name << '(' << (p + 1) << "): ذهب " << pl.gold << " خشب " << pl.wood
          << " غذاء " << pl.food << " حديد " << pl.iron << " نقاط " << pl.score
          << " مدن " << nc << " جيوش " << na << (pl.alive ? "" : " [مُقصى]") << '\n';
    }
    o << "المحدد: ";
    if (selTile >= 0 && selTile < W * H) o << "خلية " << selTile; else o << "لا شيء";
    o << " | إجمالي الجيوش " << armies.size() << '\n';
    if (!players[0].alive) o << "النتيجة: خسارة\n";
    else if (!players[1].alive && !players[2].alive) o << "النتيجة: فوز\n";
    else o << "النتيجة: مستمرة\n";
    return o.str();
}

std::string Game::about() const {
    return "KCTest: لعبة استراتيجية فورية ثنائية الأبعاد بقواعد أصلية. "
           "أنشئ المباني ودرّب الجيوش واستوطن الأطلال المهجورة، "
           "وحاول القضاء على المدن المنافسة قبل أن تُقصى. "
           "كل نبضة = 0.25 ثانية، والبذرة تتحكم في التضاريس والأحداث.";
}

// -----------------------------------------------------------------------------
//  الرسم: بكسل فني أصلي مرسوم برمجياً (بدون صور خارجية)
// -----------------------------------------------------------------------------
std::vector<int> Game::frame() const {
    std::vector<int> out((size_t)PW * PH, (int)0xFF000000u);
    auto put = [&](int x, int y, int c) {
        if (x >= 0 && y >= 0 && x < PW && y < PH) out[(size_t)y * PW + x] = c;
    };
    auto blendTo = [](int col, unsigned rgb, float k) -> int {
        int r = (int)(((col >> 16) & 255) * (1.f - k) + ((rgb >> 16) & 255) * k);
        int g = (int)(((col >> 8) & 255) * (1.f - k) + ((rgb >> 8) & 255) * k);
        int b = (int)(((col) & 255) * (1.f - k) + ((rgb) & 255) * k);
        return detail::argb(r, g, b);
    };
    bool haveVision = vision.size() == (size_t)W * H;

    for (int ty = 0; ty < H; ++ty) {
        for (int tx = 0; tx < W; ++tx) {
            int ti = ty * W + tx;
            const Tile& t = map.d[ti];
            bool seen = haveVision && vision[ti] != 0;
            int base = 0;
            switch (t.terrain) {
                case DEEP: base = detail::argb(16, 32, 70); break;
                case WATER: base = detail::argb(34, 74, 122); break;
                case SAND: base = detail::argb(198, 180, 126); break;
                case GRASS: base = detail::argb(78, 128, 70); break;
                case FOREST: base = detail::argb(46, 96, 54); break;
                case HILL: base = detail::argb(122, 116, 82); break;
                default: base = detail::argb(108, 104, 100); break;
            }
            for (int ly = 0; ly < TILE; ++ly) {
                for (int lx = 0; lx < TILE; ++lx) {
                    int px = tx * TILE + lx, py = ty * TILE + ly;
                    float noise = gs::hashf(px, py, seed);
                    int adj = 0;
                    if (t.terrain == DEEP) {
                        if (((py + ticks / 3 + tx * 3) % 9) == 0) adj = 14;
                    } else if (t.terrain == WATER) {
                        if (((px + py * 2 + ticks / 2) % 11) < 2) adj = 18;
                    } else if (t.terrain == SAND) {
                        if (noise < 0.12f) adj = 22;
                        else if (noise > 0.94f) adj = -18;
                    } else if (t.terrain == GRASS) {
                        if (noise < 0.16f) adj = 18;
                    } else if (t.terrain == FOREST) {
                        for (int k = 0; k < 2; ++k) {
                            int tpx = 2 + (int)(gs::hashf(tx, ty, seed + 11 + k) * 4.f);
                            int tpy = 2 + (int)(gs::hashf(tx, ty, seed + 21 + k) * 4.f);
                            int md = std::abs(lx - tpx) + std::abs(ly - tpy);
                            if (md <= 2) adj = -22;
                            if (md == 0) adj = 10;
                        }
                    } else if (t.terrain == HILL) {
                        adj = (lx - ly) * 2;
                    } else {
                        adj = (lx - ly) * 3;
                        if (ly < 2 && noise > 0.45f) adj += 45;
                    }
                    int r = gs::clampi(((base >> 16) & 255) + adj, 0, 255);
                    int g = gs::clampi(((base >> 8) & 255) + adj, 0, 255);
                    int b = gs::clampi((base & 255) + adj, 0, 255);
                    int col = detail::argb(r, g, b);
                    if (t.owner >= 0 && t.owner < 3) col = blendTo(col, detail::ownerRgb(t.owner), 0.16f);
                    else if (t.owner == -1 && t.city >= 0) col = blendTo(col, 0xC9B36Bu, 0.12f);
                    if (!seen) {
                        col = detail::argb((int)(((col >> 16) & 255) * 0.45f),
                                           (int)(((col >> 8) & 255) * 0.45f),
                                           (int)((col & 255) * 0.45f));
                    }
                    put(px, py, col);
                }
            }
        }
    }

    for (const City& c : cities) {
        if (!map.in(c.tx, c.ty)) continue;
        int ti = c.ty * W + c.tx;
        bool seen = haveVision && vision[ti] != 0;
        if (c.owner > 0 && !seen) continue;  // لا نكشف مدن العدو في الضباب
        unsigned oc = (c.owner < 0) ? 0x9A9A9Au : detail::ownerRgb(c.owner);  // أطلال رمادية
        int cx = c.tx * TILE + 4, cy = c.ty * TILE + 4;
        for (int dy = -3; dy <= 3; ++dy) {
            for (int dx = -3; dx <= 3; ++dx) {
                int col;
                if (std::abs(dx) == 3 || std::abs(dy) == 3) col = detail::shadeRgb(oc, 0.75f);
                else if (std::abs(dx) <= 1 && std::abs(dy) <= 1) col = blendTo((int)oc, 0xFFF0D0u, 0.55f);
                else col = detail::shadeRgb(oc, 0.50f);
                put(cx + dx, cy + dy, col);
            }
        }
        put(cx, cy - 6, detail::argb(235, 235, 215));
        put(cx, cy - 5, detail::argb(235, 235, 215));
        put(cx + 1, cy - 6, (int)oc);
        put(cx + 1, cy - 5, (int)oc);
        put(cx + 2, cy - 5, (int)oc);
        static const int bx[6] = {-4, 4, -4, 4, 0, 0};
        static const int by[6] = {-3, -3, 3, 3, 4, -4};
        static const unsigned bc[6] = {0x8FD45Bu, 0x9B6B42u, 0xB9C2CCu, 0xE7C24Bu, 0xC05242u, 0x4FA0D5u};
        for (int bit = 0; bit < 6; ++bit)
            if (c.buildings & (1 << bit)) put(cx + bx[bit], cy + by[bit], (int)bc[bit]);
        if (c.buildLeft > 0) put(cx + 3, cy + 3, detail::argb(255, 240, 120));
    }

    for (const Army& a : armies) {
        if (a.hp <= 0) continue;
        int ti = tileIndexOf(a.x, a.y);
        if (ti < 0) continue;
        bool seen = haveVision && vision[ti] != 0;
        if (a.owner > 0 && !seen) continue;  // لا نكشف وحدات العدو في الضباب
        unsigned oc = detail::ownerRgb(a.owner);
        int cx = (int)(a.x * TILE), cy = (int)(a.y * TILE);
        for (int dy = -2; dy <= 2; ++dy) {
            for (int dx = -2; dx <= 2; ++dx) {
                bool border = std::abs(dx) == 2 || std::abs(dy) == 2;
                put(cx + dx, cy + dy, border ? detail::shadeRgb(oc, 0.55f)
                                             : blendTo((int)oc, 0xFFFFFFu, 0.22f));
            }
        }
        int white = detail::argb(250, 250, 235);
        switch (a.kind) {
            case INFANTRY:
                put(cx, cy - 1, white); put(cx, cy, white); put(cx, cy + 1, white); break;
            case ARCHER:
                put(cx - 1, cy, white); put(cx, cy - 1, white);
                put(cx + 1, cy, white); put(cx, cy + 1, white); break;
            case CAVALRY:
                put(cx - 1, cy + 1, white); put(cx, cy, white);
                put(cx + 1, cy - 1, white); put(cx + 1, cy + 1, white); break;
            case SHIP:
                put(cx, cy - 1, white); put(cx, cy, white);
                put(cx - 1, cy + 1, white); put(cx, cy + 1, white); put(cx + 1, cy + 1, white); break;
        }
        int hpw = gs::clampi((int)(4.f * a.hp / std::max(1.f, a.maxHp)), 1, 4);
        int hc = (a.hp * 2.f > a.maxHp) ? detail::argb(90, 220, 110)
               : (a.hp * 4.f > a.maxHp) ? detail::argb(240, 200, 80)
                                        : detail::argb(220, 80, 70);
        for (int k = 0; k < hpw; ++k) put(cx - 2 + k, cy + 3, hc);
    }
    return out;
}


}  // namespace kc
