// =============================================================================
//  game.cpp  -  لعبة استراتيجية تفاعلية مبنية مباشرة على محرك JEOLOTX
//  الاسم المعروض: Age of Trade Winds — عصر الرياح التجارية
//  تعمل في الطرفية: أوامر نصية، حفظ/تحميل بإعادة تشغيل الأحداث، خريطة ASCII/PNG.
// =============================================================================
#include "jeolotx.hpp"
#include <cctype>
#include <climits>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <unistd.h>

using namespace gs;

static const char* kTitle    = "Age of Trade Winds";
static const char* kTitleAr  = "عصر الرياح التجارية";

struct Action { int month = 0; std::string cmd; };

struct Game {
    World w;
    int player = 0;
    std::vector<Action> actions;
    bool recording = true;
};

enum Result { READONLY = 0, CHANGED = 1, ERROR = -1 };

static Result runCommand(Game& g, const std::string& line, bool allowRecord);

static std::vector<std::string> tokens(const std::string& s) {
    std::istringstream is(s);
    std::vector<std::string> v;
    std::string x;
    while (is >> x) v.push_back(x);
    return v;
}

static bool parseInt(const std::string& s, int& out) {
    std::istringstream is(s);
    is >> out;
    return !is.fail();
}

static std::string trimLeft(std::string s) {
    size_t i = s.find_first_not_of(" \t\r\n");
    return i == std::string::npos ? std::string() : s.substr(i);
}

static int monthIndex(const World& w) {
    return (w.date.year - w.set.startYear) * 12 + (w.date.month - 1);
}

static Country& pc(Game& g) { return g.w.countries[g.player]; }

// ----------------------------------------------------------------------------
//  أوامر العرض
// ----------------------------------------------------------------------------
static void printHelp() {
    std::cout
        << "═══ أوامر اللعبة ═══════════════════════════════════════════════════\n"
        << "  help                  هذه القائمة\n"
        << "  status                تقرير العالم + دولتك\n"
        << "  me | country          تقرير دولتك\n"
        << "  rank                  ترتيب الدول\n"
        << "  states [country]      ولاياتك (أو ولايات دولة أخرى)\n"
        << "  world                 إحصاءات العالم\n"
        << "  market [id]           أسعار السوق\n"
        << "  news [n]              الأخبار\n"
        << "  ascii [width]         خريطة مصغّرة في الطرفية\n"
        << "  map [file.png]        تصدير خريطة PNG\n"
        << "  next [months]         تقدّم الزمن (شهر أو أشهر)\n"
        << "-- سياسة --\n"
        << "  laws [group]          القوانين (قائمة أو خيارات مجموعة)\n"
        << "  enact <group> <opt>   تمرير قانون\n"
        << "  tree                  شجرة السياسات\n"
        << "  node <id>             بحث عقدة سياسية\n"
        << "  techs                 التقنيات\n"
        << "  research <id>         بدء بحث تقني\n"
        << "  govs | gov <id>       أنظمة الحكم / التغيير\n"
        << "  policies | set <field> <0..4>   الضرائب/الرسوم/الجيش/التعليم\n"
        << "-- اقتصاد --\n"
        << "  buildlist [filter]    قائمة المباني\n"
        << "  build <state> <def> [n]   طلب بناء في ولايتك\n"
        << "-- دبلوماسية وحرب --\n"
        << "  relations             علاقاتك مع الدول\n"
        << "  ally <country>        عرض تحالف\n"
        << "  war <country> [state] إعلان حرب\n"
        << "  wars | peace <id> [win]  الحروب / عقد سلام\n"
        << "  colonize <state>      بدء استعمار ولاية أصلية\n"
        << "-- ملفات --\n"
        << "  save <file> | load <file> | quit\n";
}

static void printStates(const Game& g, int cid) {
    if (cid < 0 || cid >= (int)g.w.countries.size()) { std::cout << "✗ دولة غير صالحة\n"; return; }
    const Country& c = g.w.countries[cid];
    std::cout << "── ولايات " << c.name << " (" << c.states.size() << ") ─────────────────────────\n";
    std::cout << " id  الولاية              السكان      الناتج   أفضل مبنى        ربح/شهر\n";
    for (int sid : c.states) {
        const State& s = g.w.states[sid];
        double profit = 0;
        int best = -1;
        if (s.market >= 0 && s.market < (int)g.w.markets.size())
            best = eco::bestBuildingFor(g.w, s, g.w.markets[s.market], &profit);
        std::string nm = fitCell(s.name, 20);
        std::cout << std::right << std::setw(3) << sid << "  " << nm << "  "
                  << std::setw(9) << (long long)s.popTotal << "  "
                  << std::setw(8) << (long long)s.gdp << "  "
                  << std::left << std::setw(16) << (best >= 0 ? buildings()[best].name : "—")
                  << "  " << std::fixed << std::setprecision(1) << profit << "\n";
    }
}

static void printAsciiMap(const Game& g, int width) {
    int W = clampi(width, 30, 160);
    int H = std::max(12, W / 2);
    std::cout << "خريطة " << g.w.W << "×" << g.w.H << " (حرف = دولة، # = أرض أصلية، . = بحر)\n";
    for (int py = 0; py < H; ++py) {
        int ty = clampi((int)((double)py * g.w.H / H), 0, g.w.H - 1);
        for (int px = 0; px < W; ++px) {
            int tx = clampi((int)((double)px * g.w.W / W), 0, g.w.W - 1);
            int p = g.w.provMap(tx, ty);
            if (p < 0 || p >= (int)g.w.provinces.size()) { std::cout << ' '; continue; }
            int own = g.w.provOwner(p);
            if (own < 0) { std::cout << '#'; continue; }
            const Country& c = g.w.countries[own];
            char ch = c.tag.empty() ? '?' : c.tag[0];
            std::cout << (own == g.player ? (char)std::tolower((unsigned char)ch) : ch);
        }
        std::cout << "\n";
    }
}

static void printMarket(const World& w, int id) {
    const Market& m = w.markets[id];
    std::cout << "── سوق " << id << " — "
              << (m.owner >= 0 ? w.countries[m.owner].name : "سوق حرة")
              << " ────────────────────────\n";
    std::cout << "السعة: " << (int)m.tradeCapacity << "   الازدهار: "
              << std::fixed << std::setprecision(2) << m.prosperity << "\n";
    std::vector<int> goods;
    for (int g = 0; g < G_COUNT; ++g)
        if (kGoods[g].tradable && m.price[g] > 0) goods.push_back(g);
    std::stable_sort(goods.begin(), goods.end(), [&](int a, int b) {
        return std::fabs(m.balance[a]) > std::fabs(m.balance[b]);
    });
    for (size_t i = 0; i < std::min<size_t>(12, goods.size()); ++i) {
        int g = goods[i];
        std::cout << std::left << std::setw(12) << kGoods[g].name
                  << "السعر " << std::right << std::setw(6) << std::fixed << std::setprecision(2) << m.price[g]
                  << "  عرض " << std::setw(6) << std::setprecision(1) << m.supply[g]
                  << "  طلب " << std::setw(6) << m.demand[g]
                  << "  الرصيد " << std::setw(6) << ar::signedNum(m.balance[g], 1) << "\n";
    }
}

static void printPolicies(Game& g) {
    const Country& c = pc(g);
    std::cout << "الضرائب: " << c.taxLevel << "/4   الرسوم الجمركية: " << c.tariffLevel
              << "/4   الإنفاق العسكري: " << c.militarySpend << "/4   التعليم: " << c.eduSpend
              << "/4\n";
    std::cout << "السلطة: " << (int)c.authority << "   الشرعية: " << (int)c.legitimacy
              << "   الاستقرار: " << (int)c.stability << "   الابتكار: " << (int)c.innovation << "\n";
}

// ----------------------------------------------------------------------------
//  الحفظ والتحميل (تسجيل الأوامر + إعادة تشغيلها بنفس البذرة)
// ----------------------------------------------------------------------------
static void saveGame(Game& g, const std::string& path) {
    std::ofstream f(path);
    if (!f) { std::cout << "✗ تعذّر فتح الملف للكتابة\n"; return; }
    const GenSettings& s = g.w.set;
    f << "JEOLOTXSAVE 1\n"
      << "seed " << s.seed << "\nwidth " << s.width << "\nheight " << s.height << "\n"
      << "landProvinces " << s.landProvinces << "\nseaProvinces " << s.seaProvinces << "\n"
      << "landFraction " << s.landFraction << "\ncountries " << s.countries << "\n"
      << "unclaimed " << s.unclaimed << "\ncontinents " << s.continents << "\n"
      << "provincesPerState " << s.provincesPerState << "\ncultureCount " << s.cultureCount << "\n"
      << "mountains " << s.mountains << "\nstartYear " << s.startYear << "\n"
      << "colonialPowers " << s.colonialPowers << "\nplayer " << g.player << "\n"
      << "month " << monthIndex(g.w) << "\n";
    for (const Action& a : g.actions) f << "action " << a.month << " " << a.cmd << "\n";
    f << "END\n";
    std::cout << "✓ حُفظت اللعبة في " << path << " (" << g.actions.size() << " قراراً)\n";
}

static void loadGame(Game& g, const std::string& path) {
    std::ifstream f(path);
    if (!f) { std::cout << "✗ الملف غير موجود\n"; return; }
    std::string head;
    std::getline(f, head);
    if (head.rfind("JEOLOTXSAVE", 0) != 0) { std::cout << "✗ صيغة ملف غير صالحة\n"; return; }

    Game ng;
    int targetMonth = 0;
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream is(line);
        std::string k;
        if (!(is >> k)) continue;
        if (k == "END") break;
        if (k == "action") {
            int m = 0;
            is >> m;
            std::string cmd;
            std::getline(is, cmd);
            ng.actions.push_back({m, trimLeft(cmd)});
            continue;
        }
        if (k == "player") is >> ng.player;
        else if (k == "month") is >> targetMonth;
        else if (k == "seed") is >> ng.w.set.seed;
        else if (k == "width") is >> ng.w.set.width;
        else if (k == "height") is >> ng.w.set.height;
        else if (k == "landProvinces") is >> ng.w.set.landProvinces;
        else if (k == "seaProvinces") is >> ng.w.set.seaProvinces;
        else if (k == "landFraction") is >> ng.w.set.landFraction;
        else if (k == "countries") is >> ng.w.set.countries;
        else if (k == "unclaimed") is >> ng.w.set.unclaimed;
        else if (k == "continents") is >> ng.w.set.continents;
        else if (k == "provincesPerState") is >> ng.w.set.provincesPerState;
        else if (k == "cultureCount") is >> ng.w.set.cultureCount;
        else if (k == "mountains") is >> ng.w.set.mountains;
        else if (k == "startYear") is >> ng.w.set.startYear;
        else if (k == "colonialPowers") is >> ng.w.set.colonialPowers;
    }

    std::cout << "جارٍ إعادة بناء العالم...\n";
    initWorld(ng.w);
    ng.player = clampi(ng.player, 0, std::max(0, (int)ng.w.countries.size() - 1));
    ng.recording = false;

    // إعادة تشغيل الأحداث بصمت لضمان تطابق الحالة تماماً
    std::ostringstream sink;
    std::streambuf* old = std::cout.rdbuf(sink.rdbuf());
    std::stable_sort(ng.actions.begin(), ng.actions.end(),
                     [](const Action& a, const Action& b) { return a.month < b.month; });
    int cur = 0;
    for (const Action& a : ng.actions) {
        while (cur < a.month) { Simulator(ng.w).runMonths(1); ++cur; }
        runCommand(ng, a.cmd, false);  // declared below
    }
    while (cur < targetMonth) { Simulator(ng.w).runMonths(1); ++cur; }
    std::cout.rdbuf(old);
    ng.recording = true;
    g = ng;
    std::cout << "✓ تم تحميل اللعبة: " << ar::dateText(g.w.date) << "، " << g.actions.size() << " قراراً.\n";
}

// ----------------------------------------------------------------------------
//  تنفيذ الأوامر
// ----------------------------------------------------------------------------
static Result runCommand(Game& g, const std::string& line, bool allowRecord) {
    std::vector<std::string> t = tokens(line);
    if (t.empty()) return READONLY;
    const std::string& cmd = t[0];
    auto arg = [&](int i) -> std::string { return i < (int)t.size() ? t[i] : std::string(); };
    auto num = [&](int i) -> int { int v = 0; return (i < (int)t.size() && parseInt(t[i], v)) ? v : INT_MIN; };
    auto fail = [&](const std::string& m) -> Result { std::cout << "✗ " << m << "\n"; return ERROR; };
    auto rec = [&]() { if (allowRecord && g.recording) g.actions.push_back({monthIndex(g.w), line}); };
    World& w = g.w;
    Country& me = pc(g);

    if (cmd == "help" || cmd == "?") { printHelp(); return READONLY; }
    if (cmd == "title") { std::cout << kTitle << " — " << kTitleAr << "\n"; return READONLY; }
    if (cmd == "quit" || cmd == "exit") return READONLY;
    if (cmd == "status") {
        std::cout << worldReport(w) << "\n" << countryTable(w, 8) << "\n" << countryReport(w, g.player);
        printPolicies(g);
        return READONLY;
    }
    if (cmd == "me" || cmd == "country") { std::cout << countryReport(w, g.player); printPolicies(g); return READONLY; }
    if (cmd == "world") { std::cout << worldReport(w); return READONLY; }
    if (cmd == "rank") { std::cout << countryTable(w, 30); return READONLY; }
    if (cmd == "states") {
        int cid = (t.size() > 1) ? num(1) : g.player;
        if (cid == INT_MIN) return fail("رقم دولة غير صالح");
        printStates(g, cid);
        return READONLY;
    }
    if (cmd == "market") {
        int id = (t.size() > 1) ? num(1) : (me.capital >= 0 ? w.states[me.capital].market : 0);
        if (id == INT_MIN || id < 0 || id >= (int)w.markets.size()) return fail("سوق غير صالح");
        printMarket(w, id);
        return READONLY;
    }
    if (cmd == "news") {
        int n = (t.size() > 1) ? num(1) : 10;
        if (n == INT_MIN || n < 1) return fail("عدد غير صالح");
        std::cout << newsReport(w, (size_t)n);
        return READONLY;
    }
    if (cmd == "ascii") { printAsciiMap(g, t.size() > 1 ? num(1) : 72); return READONLY; }
    if (cmd == "map") {
        std::string path = t.size() > 1 ? line.substr(line.find_first_of(" \t") + 1) : "game_map.png";
        MapStyle st; st.targetWidth = 900;
        if (!saveMapPng(w, path, st)) return fail("تعذّر كتابة الصورة");
        std::cout << "✓ كُتبت الخريطة: " << path << "\n";
        return READONLY;
    }
    if (cmd == "next") {
        int n = (t.size() > 1) ? num(1) : 1;
        if (n == INT_MIN || n < 1 || n > 360) return fail("عدد الأشهر يجب أن يكون بين 1 و360");
        Simulator(w).runMonths(n);
        std::cout << "✓ تقدّم الزمن إلى " << ar::dateText(w.date) << "\n";
        return CHANGED;  // لا يُسجّل: الزمن يُستنتج من عدد الأشهر عند التحميل
    }
    if (cmd == "save") {
        if (t.size() < 2) return fail("الاستخدام: save <file>");
        saveGame(g, arg(1));
        return READONLY;
    }
    if (cmd == "load") {
        if (t.size() < 2) return fail("الاستخدام: load <file>");
        loadGame(g, arg(1));
        return READONLY;
    }

    // ---------------- سياسة ----------------
    if (cmd == "laws") {
        const auto& groups = lawGroups();
        if (t.size() < 2) {
            std::cout << "── مجموعات القوانين ────────────────────────────────────\n";
            for (size_t i = 0; i < groups.size(); ++i)
                std::cout << std::setw(2) << i << "  " << std::left << std::setw(20) << groups[i].name
                          << "الحالي: " << groups[i].options[clampi(me.laws[i], 0, (int)groups[i].options.size() - 1)].name << "\n";
            return READONLY;
        }
        int gi = num(1);
        if (gi == INT_MIN || gi < 0 || gi >= (int)groups.size()) return fail("مجموعة غير صالحة");
        std::cout << "── " << groups[gi].name << " ──────────────────────────────────\n";
        for (size_t o = 0; o < groups[gi].options.size(); ++o) {
            const char* why = pol::lawBlockReason(me, gi, (int)o);
            std::cout << std::setw(2) << o << "  " << std::left << std::setw(26) << groups[gi].options[o].name
                      << (me.laws[gi] == (int)o ? "[مفعّل] " : "")
                      << (why ? why : "متاح") << "\n";
        }
        return READONLY;
    }
    if (cmd == "enact") {
        int gi = num(1), oi = num(2);
        if (gi == INT_MIN || oi == INT_MIN) return fail("الاستخدام: enact <group> <option>");
        if (gi < 0 || gi >= LG_COUNT || oi < 0 || oi >= (int)lawGroups()[gi].options.size())
            return fail("رقم غير صالح");
        if (const char* why = pol::lawBlockReason(me, gi, oi)) return fail(why);
        if (!pol::enactLaw(w, me, gi, oi)) return fail("تعذّر تمرير القانون");
        rec();
        std::cout << "✓ سُنّ قانون: " << lawGroups()[gi].options[oi].name << "\n";
        return CHANGED;
    }
    if (cmd == "tree") {
        const auto& tree = politicalTree();
        std::cout << "── شجرة السياسات ────────────────────────────────────────\n";
        for (int b = 0; b < BR_COUNT; ++b) {
            std::cout << kBranchNames[b] << "\n";
            for (int k = 0; k < TIERS; ++k) {
                int id = TN(b, k);
                const char* why = pol::nodeBlockReason(me, id);
                std::cout << "  " << std::setw(2) << id << "  " << std::left << std::setw(26) << tree[id].name
                          << (me.treeDone[id] ? "[منجز] " : (why ? why : "متاح")) << "\n";
            }
        }
        return READONLY;
    }
    if (cmd == "node") {
        int id = num(1);
        if (id == INT_MIN) return fail("الاستخدام: node <id>");
        if (id < 0 || id >= TREE_NODES) return fail("عقدة غير صالحة");
        if (const char* why = pol::nodeBlockReason(me, id)) return fail(why);
        if (!pol::researchNode(w, me, id)) return fail("تعذّر بحث العقدة");
        rec();
        std::cout << "✓ أُنجزت العقدة: " << politicalTree()[id].name << "\n";
        return CHANGED;
    }
    if (cmd == "techs") {
        std::cout << "── التقنيات ──────────────────────────────────────────────\n";
        for (size_t i = 0; i < techs().size(); ++i) {
            const char* stt = me.techDone[i] ? "منجز" : (me.researching == (int)i ? "قيد البحث" :
                              (pol::techBlockReason(me, (int)i) ? "مغلق" : "متاح"));
            std::cout << std::setw(2) << i << "  " << std::left << std::setw(24) << techs()[i].name
                      << "تكلفة " << std::setw(3) << (int)techs()[i].cost << "  " << stt << "\n";
        }
        return READONLY;
    }
    if (cmd == "research") {
        int id = num(1);
        if (id == INT_MIN) return fail("الاستخدام: research <id>");
        if (id < 0 || id >= (int)techs().size()) return fail("تقنية غير صالحة");
        if (me.researching >= 0) return fail("يوجد بحث جارٍ بالفعل");
        if (!pol::startResearch(me, id)) return fail("لا يمكن بدء هذا البحث");
        rec();
        std::cout << "✓ بدأ البحث: " << techs()[id].name << "\n";
        return CHANGED;
    }
    if (cmd == "govs") {
        std::cout << "── أنظمة الحكم ───────────────────────────────────────────\n";
        for (int i = 0; i < GOV_COUNT; ++i)
            std::cout << std::setw(2) << i << "  " << std::left << std::setw(24) << kGovs[i].name
                      << (me.gov == i ? "[الحالي]" : (pol::govBlockReason(me, i) ? "" : "متاح")) << "\n";
        return READONLY;
    }
    if (cmd == "gov") {
        int id = num(1);
        if (id == INT_MIN || id < 0 || id >= GOV_COUNT) return fail("نظام غير صالح");
        if (const char* why = pol::govBlockReason(me, id)) return fail(why);
        if (!pol::changeGovernment(w, me, id)) return fail("تعذّر تغيير النظام");
        rec();
        std::cout << "✓ النظام الجديد: " << kGovs[id].name << "\n";
        return CHANGED;
    }
    if (cmd == "policies") { printPolicies(g); return READONLY; }
    if (cmd == "set") {
        if (t.size() < 3) return fail("الاستخدام: set <tax|tariff|mil|edu> <0..4>");
        int v = num(2);
        if (v == INT_MIN || v < 0 || v > 4) return fail("القيمة يجب أن تكون 0..4");
        const std::string& f = t[1];
        if (f == "tax") me.taxLevel = v;
        else if (f == "tariff") me.tariffLevel = v;
        else if (f == "mil") me.militarySpend = v;
        else if (f == "edu") me.eduSpend = v;
        else return fail("حقل غير معروف");
        rec();
        std::cout << "✓ تم التحديث: " << f << " = " << v << "\n";
        return CHANGED;
    }

    // ---------------- اقتصاد ----------------
    if (cmd == "buildlist") {
        std::string filter = t.size() > 1 ? t[1] : std::string();
        const auto& bs = buildings();
        std::cout << "── المباني ────────────────────────────────────────────────\n";
        for (size_t i = 0; i < bs.size(); ++i) {
            if (!filter.empty() && std::string(bs[i].name).find(filter) == std::string::npos &&
                std::string(kBuildingCatNames[bs[i].cat]).find(filter) == std::string::npos) continue;
            std::cout << std::setw(2) << i << "  " << std::left << std::setw(18) << bs[i].name
                      << std::setw(10) << kBuildingCatNames[bs[i].cat]
                      << "تكلفة " << std::setw(3) << (int)bs[i].cost
                      << "  عمال " << bs[i].jobs << "\n";
        }
        return READONLY;
    }
    if (cmd == "build") {
        int sid = num(1), def = num(2), levels = (t.size() > 3 ? num(3) : 1);
        if (sid == INT_MIN || def == INT_MIN || levels == INT_MIN) return fail("الاستخدام: build <state> <def> [n]");
        if (sid < 0 || sid >= (int)w.states.size()) return fail("ولاية غير صالحة");
        State& s = w.states[sid];
        if (s.owner != g.player) return fail("هذه الولاية ليست لك");
        if (def < 0 || def >= B_COUNT) return fail("مبنى غير صالح");
        if (levels < 1 || levels > 50) return fail("عدد المستويات غير صالح");
        double initial = me.treasury, budget = initial;
        int made = 0;
        for (int i = 0; i < levels; ++i) {
            if (!eco::queueBuilding(w, s, def, -1, &budget)) break;
            ++made;
        }
        if (!made) return fail("لا توجد سعة أو تكلفة كافية");
        me.treasury -= initial - budget;
        rec();
        std::cout << "✓ طُلب " << made << " مستوى من «" << buildings()[def].name << "» في " << s.name
                  << "، التكلفة " << std::fixed << std::setprecision(1) << (initial - budget) << "\n";
        return CHANGED;
    }

    // ---------------- دبلوماسية وحرب ----------------
    if (cmd == "relations") {
        std::cout << "── علاقات " << me.name << " ────────────────────────────────\n";
        for (const Country& c : w.countries) {
            if (!c.alive || c.id == g.player) continue;
            std::cout << std::setw(2) << c.id << "  " << std::left << std::setw(20) << c.name
                      << "علاقة " << std::setw(5) << std::right << w.getRelation(g.player, c.id)
                      << "  " << (w.allied(g.player, c.id) ? "حليف" : (w.atWar(g.player, c.id) ? "عدو" : "—")) << "\n";
        }
        return READONLY;
    }
    if (cmd == "ally") {
        int id = num(1);
        if (id == INT_MIN || id < 0 || id >= (int)w.countries.size()) return fail("دولة غير صالحة");
        if (const char* why = dip::allianceBlockReason(w, g.player, id)) return fail(why);
        if (!dip::proposeAlliance(w, g.player, id)) return fail("تعذّر التحالف");
        rec();
        std::cout << "✓ تحالف جديد مع " << w.countries[id].name << "\n";
        return CHANGED;
    }
    if (cmd == "war") {
        int id = num(1), st = (t.size() > 2 ? num(2) : -1);
        if (id == INT_MIN || id < 0 || id >= (int)w.countries.size()) return fail("دولة غير صالحة");
        if (st == INT_MIN) st = -1;
        if (const char* why = dip::warBlockReason(w, g.player, id, st)) return fail(why);
        if (!dip::declareWar(w, g.player, id, st, "نزاع حدودي")) return fail("تعذّر إعلان الحرب");
        rec();
        std::cout << "✓ حرب ضد " << w.countries[id].name << "\n";
        return CHANGED;
    }
    if (cmd == "wars") {
        std::cout << "── الحروب ─────────────────────────────────────────────────\n";
        for (const War& x : w.wars) {
            if (!x.active) continue;
            std::cout << "#" << x.id << "  " << x.name << "  النقاط: " << std::fixed
                      << std::setprecision(1) << x.score << "  الهدف: " << x.targetState << "\n";
        }
        return READONLY;
    }
    if (cmd == "peace") {
        int id = num(1);
        bool win = (t.size() > 2 && (t[2] == "win" || t[2] == "1"));
        if (id == INT_MIN) return fail("الاستخدام: peace <warId> [win]");
        bool found = false;
        for (const War& x : w.wars) if (x.active && x.id == id) found = true;
        if (!found) return fail("حرب غير صالحة");
        dip::makePeace(w, id, win);
        rec();
        std::cout << "✓ عُقد سلام" << (win ? " مع انتصارك" : "") << "\n";
        return CHANGED;
    }
    if (cmd == "colonize") {
        int sid = num(1);
        if (sid == INT_MIN || sid < 0 || sid >= (int)w.states.size()) return fail("ولاية غير صالحة");
        if (!col::colonizable(w, g.player, sid)) return fail("لا يمكن استعمار هذه الولاية");
        if (!col::startColony(w, g.player, sid)) return fail("تكلفة الاستعمار غير متوفرة");
        rec();
        std::cout << "✓ بدأ استعمار " << w.states[sid].name << "\n";
        return CHANGED;
    }

    std::cout << "أمر غير معروف: " << cmd << "  (اكتب help)\n";
    return ERROR;
}
