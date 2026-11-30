// =============================================================================
//  world.hpp  -  نموذج بيانات العالم: الأقاليم، الولايات، الدول، الأسواق، التحالفات
// =============================================================================
#pragma once
#include "arabic.hpp"
#include "data_culture.hpp"
#include "data_economy.hpp"
#include "data_politics.hpp"

namespace gs {

// ----------------------------------------------------------------------------
//  التضاريس
// ----------------------------------------------------------------------------
enum class Terrain : u8 {
    DeepSea, Sea, Lake, Plains, Grassland, Forest, Jungle, Desert, Savanna, Steppe, Hills,
    Mountains, Tundra, Snow, Marsh, Highland, Count
};

struct TerrainDef {
    const char* name;
    Color color;     // اللون على الخريطة (أسلوب مرسوم)
    float arable;    // صلاحية الزراعة 0..1
    bool water;
    int cls;         // صنف التسمية: 0 ساحل 1 جبل 2 صحراء 3 سهل 4 غابة 5 دلتا
    float density;   // كثافة السكان
};

static const TerrainDef kTerrains[(int)Terrain::Count] = {
    {"المحيط", Color(0x1B, 0x3A, 0x5C), 0, true, 0, 0},
    {"بحر", Color(0x2A, 0x5B, 0x84), 0, true, 0, 0},
    {"بحيرة", Color(0x3C, 0x7A, 0xA6), 0, true, 0, 0},
    {"سهول", Color(0xA8, 0xB8, 0x6B), 0.9f, false, 3, 1.0f},
    {"مراعٍ", Color(0x8F, 0xB0, 0x5E), 0.75f, false, 3, 0.8f},
    {"غابات", Color(0x4E, 0x77, 0x44), 0.25f, false, 4, 0.4f},
    {"أدغال", Color(0x2F, 0x6B, 0x3A), 0.3f, false, 4, 0.3f},
    {"صحراء", Color(0xD6, 0xB8, 0x7A), 0.05f, false, 2, 0.1f},
    {"سافانا", Color(0xBF, 0xA8, 0x5A), 0.5f, false, 3, 0.45f},
    {"سهوب", Color(0xB5, 0xA9, 0x6C), 0.4f, false, 3, 0.35f},
    {"تلال", Color(0x8E, 0x8A, 0x5A), 0.35f, false, 1, 0.5f},
    {"جبال", Color(0x7E, 0x77, 0x6E), 0.05f, false, 1, 0.1f},
    {"تندرا", Color(0x9E, 0xA8, 0x9A), 0.08f, false, 1, 0.08f},
    {"ثلوج", Color(0xE6, 0xEC, 0xF0), 0.0f, false, 1, 0.02f},
    {"مستنقعات", Color(0x5E, 0x7A, 0x5C), 0.2f, false, 5, 0.25f},
    {"مرتفعات", Color(0x98, 0x8E, 0x6E), 0.3f, false, 1, 0.4f},
};

inline const TerrainDef& tdef(Terrain t) { return kTerrains[(int)t]; }

// ----------------------------------------------------------------------------
//  العلم (مواصفات تُرسم إجرائياً)
// ----------------------------------------------------------------------------
enum class FlagKind : u8 { Country, Alliance, Colony, Protectorate, Autonomous, Vassal, Breakaway, Native };

struct FlagSpec {
    FlagPattern pattern = FlagPattern::HStripes3;
    Color c[4];
    Symbol emblem = Symbol::Sun;
    bool hasEmblem = true;
    u8 emblemPos = 0;  // 0 مركز، 1 ركن علوي (قرب السارية)، 2 سارية، 3 يمين
    float emblemScale = 0.5f;
    Color emblemColor;
    FlagKind kind = FlagKind::Country;
    // علم الدولة المتبوعة: يعرض كركن
    bool hasCanton = false;
    FlagPattern cantonPattern = FlagPattern::HStripes2;
    Color canton[3];
    Symbol cantonSymbol = Symbol::Star;
    bool border = false;
    Color borderColor;
    u32 seed = 0;
};

// ----------------------------------------------------------------------------
//  السكان والمباني
// ----------------------------------------------------------------------------
struct Pop {
    int culture = 0;
    int religion = 0;
    int prof = P_PEASANT;
    float size = 0;
    float wealth = 1.f;     // مستوى المعيشة 0..5
    float literacy = 0.1f;
    float radical = 0.f;    // الراديكالية 0..100
    float loyal = 50.f;
    double income = 0;
    bool native = false;    // سكان أصليون غير مندمجين
};

struct Building {
    int def = 0;
    int level = 1;
    int owner = -1;        // دولة مستثمرة أجنبية (-1 محلي)
    float employed = 0;
    float efficiency = 1.f;
    double profit = 0;     // آخر شهر
    double revenue = 0;
    double cost = 0;
    double cash = 0;
    float built = 0;       // تقدم بناء المستوى الجديد
    int queued = 0;
};

struct Deposit {
    int good;
    float amount;  // عدد المستويات الممكنة
};

// ----------------------------------------------------------------------------
//  الإقليم (Province) والولاية (State)
// ----------------------------------------------------------------------------
struct Province {
    int id = 0;
    std::string name;
    Vec2 center;
    int minx = 0, miny = 0, maxx = 0, maxy = 0;
    int tiles = 0;
    Terrain terrain = Terrain::Plains;
    bool sea = false;
    bool coastal = false;
    bool river = false;
    float elevation = 0, temperature = 0, moisture = 0;
    float arable = 0;
    int state = -1;
    int seaLink = -1;   // إقليم بحري مجاور للميناء
    std::vector<int> neighbors;
    std::vector<Deposit> deposits;
    int culture = 0;
    int religion = 0;
};

struct State {
    int id = 0;
    std::string name;
    std::vector<int> provinces;
    std::vector<int> neighbors;
    int owner = -1;
    int originalOwner = -1;
    int homeCulture = 0;
    int homeReligion = 0;
    Vec2 center;
    int capitalProv = -1;
    bool coastal = false;
    int market = -1;
    float arable = 0;
    float infra = 1.f;        // البنية التحتية المتاحة
    float infraUsed = 0;
    std::vector<Pop> pops;
    std::vector<Building> buildings;
    std::array<float, G_COUNT> deposits;   // مجموع مستويات الموارد
    std::array<float, G_COUNT> usedDeposit;
    float arableUsed = 0;
    // الاستعمار
    int colonizer = -1;
    float colonyProgress = 0;
    bool native = false;        // أصلية: غير مملوكة
    int nativeCulture = 0;
    bool colony = false;        // مستعمرة تابعة لدولة
    float unrest = 0;
    float literacy = 0;
    float sol = 1.f;            // مستوى المعيشة
    double gdp = 0;
    double popTotal = 0;
    bool occupied = false;
    int occupier = -1;
    int autonomy = 0;           // 0 كاملة سيطرة .. 100 مستقلة فعلياً
    int unrestTimer = 0;
    State() { deposits.fill(0.f); usedDeposit.fill(0.f); }
};

// ----------------------------------------------------------------------------
//  الدولة والتحالف والسوق
// ----------------------------------------------------------------------------
enum class SubjectType : u8 { None, Colony, Protectorate, Vassal, Autonomous, Puppet };
inline const char* kSubjectNames[] = {"مستقلة", "مستعمرة", "محمية", "تابعة", "حكم ذاتي", "دمية"};

struct Country {
    int id = 0;
    std::string tag;
    std::string name;
    std::string adj;
    std::string ruler;
    Color color;
    FlagSpec flag;
    int gov = GOV_KINGDOM;
    std::array<int, LG_COUNT> laws;
    std::vector<int> states;
    int capital = -1;
    int culture = 0;
    int religion = 0;
    bool alive = true;
    bool ai = true;
    bool colonialPower = false;
    // الموارد
    double treasury = 1000;
    double debt = 0;
    double income = 0, expense = 0;
    float authority = 50;
    float legitimacy = 50;
    float stability = 50;
    float prestige = 10;
    float bureaucracy = 30;
    float innovation = 0;
    float literacy = 0.1f;
    int taxLevel = 2;       // 0..4
    int tariffLevel = 1;    // 0..4
    int militarySpend = 2;  // 0..4
    int eduSpend = 2;
    std::vector<char> techDone;
    std::vector<char> treeDone;
    int researching = -1;
    float researchProgress = 0;
    std::array<float, IG_COUNT> igPower;
    std::array<float, IG_COUNT> igApproval;
    Mods mods;
    // العلاقات
    int overlord = -1;
    SubjectType subjectType = SubjectType::None;
    std::vector<int> subjects;
    int alliance = -1;
    // الإحصاءات
    double gdp = 0;
    double popTotal = 0;
    double armyStrength = 0;
    float colonizeProgressRate = 0;
    int activeColonies = 0;
    double tradeIncome = 0;
    double investIncome = 0;
    double tariffIncome = 0;
    double taxIncome = 0;
    double buildingBudget = 0;
    std::vector<int> colonizing;   // ولايات قيد الاستعمار
    std::vector<int> claims;
    int tradeCapacity = 0;
    int tradeUsed = 0;
    double investPool = 0;
    std::array<float, G_COUNT> importVol, exportVol;
    Country() {
        laws.fill(0);
        igPower.fill(0.f);
        igApproval.fill(0.f);
        importVol.fill(0.f);
        exportVol.fill(0.f);
    }
};

struct Alliance {
    int id = 0;
    std::string name;
    int leader = -1;
    std::vector<int> members;
    FlagSpec flag;
    Date founded;
    bool active = true;
    int type = 0;  // 0 دفاعي 1 هجومي 2 تجاري
};

struct Market {
    int id = 0;
    int centerState = -1;
    int owner = -1;
    std::vector<int> states;
    std::array<float, G_COUNT> price, stock, supply, demand, balance, imports, exports;
    float tradeCapacity = 0;
    float tradeUsed = 0;
    float prosperity = 0;
    Market() {
        price.fill(0.f); stock.fill(0.f); supply.fill(0.f); demand.fill(0.f);
        balance.fill(0.f); imports.fill(0.f); exports.fill(0.f);
    }
};

struct TradeRoute {
    int id = 0;
    int from = -1;   // سوق المصدّر
    int to = -1;     // سوق المستورد
    int good = 0;
    float volume = 0;
    float target = 10;
    int owner = -1;
    double profit = 0;
    bool active = true;
    bool autoRoute = true;
};

struct War {
    int id = 0;
    std::vector<int> attackers, defenders;
    int targetState = -1;
    float score = 0;   // موجب لصالح المهاجم
    Date start;
    bool active = true;
    std::string name;
};

enum DiploFlag : u8 { DF_TRADE = 1, DF_EMBARGO = 2, DF_NONAGG = 4, DF_GUARANTEE = 8, DF_ACCESS = 16, DF_RIVAL = 32 };

// ----------------------------------------------------------------------------
//  إعدادات توليد العالم (يحددها المستخدم)
// ----------------------------------------------------------------------------
struct GenSettings {
    int width = 512;            // أبعاد الخريطة بالبكسل (خلايا)
    int height = 256;
    int landProvinces = 700;
    int seaProvinces = 220;
    float landFraction = 0.36f;
    int countries = 22;
    float unclaimed = 0.22f;
    int continents = 4;
    int provincesPerState = 7;
    int cultureCount = 10;
    float mountains = 0.5f;
    u64 seed = 777;
    int startYear = 1836;
    int colonialPowers = 5;
};

struct Notification {
    Date date;
    std::string text;
    int country = -1;
    int state = -1;
    int kind = 0;   // 0 عام 1 تجارة 2 استعمار 3 سياسة 4 حرب 5 دبلوماسية
};

// ----------------------------------------------------------------------------
//  العالم
// ----------------------------------------------------------------------------
struct World {
    GenSettings set;
    Rng rng;
    Noise noise;
    int W = 0, H = 0;
    Grid<float> height, moisture, temperature;
    Grid<int> provMap;
    Grid<u8> terrainTile;  // Terrain
    Grid<u8> river;
    Grid<float> shade;     // تظليل التضاريس
    std::vector<Province> provinces;
    std::vector<State> states;
    std::vector<Country> countries;
    std::vector<Market> markets;
    std::vector<TradeRoute> routes;
    std::vector<Alliance> alliances;
    std::vector<War> wars;
    std::vector<std::vector<i16>> relations;
    std::vector<std::vector<u8>> diplo;
    std::vector<Color> cultureColors;
    std::vector<int> cultureOwnerHint;
    std::vector<int> cultureCenters;   // ثقافة -> مركز
    Date date;
    int player = -1;
    int speed = 1;
    bool paused = true;
    u32 politicalVersion = 1;     // يزيد عند تغير الملكية لتحديث الخريطة
    u32 economyVersion = 1;
    std::deque<Notification> news;
    int nextRouteId = 1;
    int nextWarId = 1;
    int nextAllianceId = 1;
    double globalGdp = 0;
    std::vector<int> stateLandmass;

    World() : rng(1), noise(1) {}

    void notify(const std::string& text, int country = -1, int state = -1, int kind = 0) {
        Notification n;
        n.date = date; n.text = text; n.country = country; n.state = state; n.kind = kind;
        news.push_front(n);
        while (news.size() > 200) news.pop_back();
    }

    int provOwner(int p) const {
        if (p < 0 || provinces[p].sea) return -1;
        int s = provinces[p].state;
        return s < 0 ? -1 : states[s].owner;
    }
    int stateOwner(int s) const { return s < 0 ? -1 : states[s].owner; }

    short getRelation(int a, int b) const { return relations[a][b]; }
    void addRelation(int a, int b, int d) {
        if (a == b) return;
        relations[a][b] = (i16)clampi(relations[a][b] + d, -200, 200);
        relations[b][a] = (i16)clampi(relations[b][a] + d, -200, 200);
    }
    bool hasFlag(int a, int b, DiploFlag f) const { return diplo[a][b] & f; }
    void setFlag(int a, int b, DiploFlag f, bool on) {
        if (on) { diplo[a][b] |= f; if (f != DF_GUARANTEE) diplo[b][a] |= f; }
        else { diplo[a][b] &= (u8)~f; if (f != DF_GUARANTEE) diplo[b][a] &= (u8)~f; }
    }

    bool atWar(int a, int b) const {
        if (a < 0 || b < 0) return false;
        for (const War& w : wars) {
            if (!w.active) continue;
            bool aa = contains(w.attackers, a), ad = contains(w.defenders, a);
            bool ba = contains(w.attackers, b), bd = contains(w.defenders, b);
            if ((aa && bd) || (ad && ba)) return true;
        }
        return false;
    }
    bool isAtWar(int a) const {
        for (const War& w : wars)
            if (w.active && (contains(w.attackers, a) || contains(w.defenders, a))) return true;
        return false;
    }
    bool allied(int a, int b) const {
        return a >= 0 && b >= 0 && countries[a].alliance >= 0 && countries[a].alliance == countries[b].alliance;
    }
    // السيد الأعلى لسلسلة التبعية
    int topOverlord(int c) const {
        int guard = 0;
        while (c >= 0 && countries[c].overlord >= 0 && guard++ < 8) c = countries[c].overlord;
        return c;
    }

    Vec2 stateCenter(int s) const { return states[s].center; }

    const Country& pc() const { return countries[player]; }
    Country& pc() { return countries[player]; }
};

// حاجيات عامة
inline int countryPopRank(const World& w, int c) {
    int rank = 1;
    for (const Country& o : w.countries)
        if (o.alive && o.popTotal > w.countries[c].popTotal) ++rank;
    return rank;
}

}  // namespace gs
