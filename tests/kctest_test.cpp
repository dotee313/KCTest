// =============================================================================
//  kctest_test.cpp — اختبارات مستقلة لطبقة لعبة KCTest
//  g++ -std=c++17 -O2 -I K/src -I K/src/core -I K/src/render -I K/src/kctest \
//      K/tests/kctest_test.cpp -o /tmp/kctest_test && /tmp/kctest_test
// =============================================================================
#include "kctest_game.hpp"

#include <cmath>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

static int failures = 0;

static void check(bool ok, const std::string& label) {
    if (ok) std::cout << "PASS: " << label << '\n';
    else { std::cerr << "FAIL: " << label << '\n'; ++failures; }
}

static std::uint64_t hashFrame(const std::vector<int>& f) {
    std::uint64_t h = 1469598103934665603ULL;
    for (int v : f) {
        std::uint32_t u = (std::uint32_t)v;
        for (int b = 0; b < 4; ++b) {
            h ^= (u >> (8 * b)) & 255u;
            h *= 1099511628211ULL;
        }
    }
    return h;
}

static std::uint64_t hashMap(const kc::Game& g) {
    std::uint64_t h = 88172645463325252ULL;
    for (const kc::Tile& t : g.map.d) {
        h ^= std::uint64_t(t.terrain) + 1;
        h *= 1099511628211ULL;
        h ^= std::uint64_t(t.res) + 3;
        h *= 1099511628211ULL;
        h ^= std::uint64_t(t.owner) + 5;
        h *= 1099511628211ULL;
        h ^= std::uint64_t(t.city) + 7;
        h *= 1099511628211ULL;
        h ^= std::uint64_t(t.army) + 9;
        h *= 1099511628211ULL;
    }
    return h;
}

static bool hasArabicError(const std::string& s) { return s.find("خطأ") != std::string::npos; }

int main() {
    // 1) الحتمية: نفس البذرة ونفس الأوامر تعطي نفس الإطار والإحصاء.
    kc::Game a, b;
    a.reset(1337);
    b.reset(1337);
    const char* cmds[] = {"build farm 0", "train infantry 0", "move 0 12 12", "status"};
    for (const char* c : cmds) {
        std::string ra = a.command(c), rb = b.command(c);
        check(ra == rb, std::string("استجابة متطابقة للأمر: ") + c);
    }
    for (int i = 0; i < 40; ++i) { a.step(); b.step(); }
    check(hashFrame(a.frame()) == hashFrame(b.frame()), " الإطار متطابق لنفس البذرة");
    check(a.stats() == b.stats(), "الإحصاء متطابق لنفس البذرة");
    check(a.tick() == 40 && b.tick() == 40, "عدد النبضات متطابق");

    // 2) أبعاد الإطار وتحويل الإحداثيات.
    check(a.frame().size() == (size_t)kc::PW * kc::PH, "حجم الإطار 512x320");
    bool roundTrip = true;
    int probes[][2] = {{0, 0}, {7, 9}, {31, 19}, {63, 39}};
    for (auto& p : probes) {
        int px = p[0] * kc::TILE + 3, py = p[1] * kc::TILE + 5;
        if (a.tileAt(px, py) != p[1] * kc::W + p[0]) roundTrip = false;
    }
    check(roundTrip, "تحويل بكسل -> خلية صحيح");
    check(a.tileAt(-1, 4) == -1 && a.tileAt(kc::PW, 4) == -1 &&
          a.tileAt(4, kc::PH) == -1, "الإحداثيات الخارجية تعطي -1");

    // 3) أوامر البناء والتدريب والحركة والاستيطان.
    kc::Game g;
    g.reset(2024);
    int goldBefore = g.players[0].gold;
    std::string rBuild = g.command("build farm 0");
    check(rBuild.find("تم بدء بناء") != std::string::npos && g.cities[0].buildType == kc::FARM &&
          g.cities[0].buildLeft == 8 && g.players[0].gold < goldBefore,
          "بناء المزرعة يخصم الموارد ويبدأ المؤقت");
    for (int i = 0; i < 8; ++i) g.step();
    check(kc::detail::hasBuilding(g.cities[0], kc::FARM), "اكتمل بناء المزرعة بعد 8 نبضات");

    std::string rTrain = g.command("train infantry 0");
    check(rTrain.find("تم إدراج") != std::string::npos && g.cities[0].queueType == kc::INFANTRY &&
          g.cities[0].queueLeft == 10, "تدريب الجندي يدخل صف التدريب");
    size_t ownBefore = 0;
    for (const kc::Army& ar : g.armies) if (ar.owner == 0) ++ownBefore;
    for (int i = 0; i < 10; ++i) g.step();
    size_t ownAfter = 0;
    for (const kc::Army& ar : g.armies) if (ar.owner == 0) ++ownAfter;
    check(ownAfter > ownBefore && g.cities[0].queueType == -1, "اكتمل التدريب وظهرت وحدة جديدة");

    int armyId = -1;
    for (size_t i = 0; i < g.armies.size(); ++i)
        if (g.armies[i].owner == 0) { armyId = (int)i; break; }
    int target = -1;
    for (int ti = 0; ti < kc::W * kc::H && target < 0; ++ti) {
        int x = ti % kc::W, y = ti / kc::W;
        if (g.map.d[ti].terrain == kc::GRASS &&
            std::abs(x - (int)g.armies[armyId].x) + std::abs(y - (int)g.armies[armyId].y) > 4)
            target = ti;
    }
    if (target >= 0) {
        int tx = target % kc::W, ty = target / kc::W;
        float d0 = std::hypot(g.armies[armyId].x - tx, g.armies[armyId].y - ty);
        std::string rMove = g.command("move " + std::to_string(armyId) + " " +
                                      std::to_string(tx) + " " + std::to_string(ty));
        check(rMove.find("تم إصدار") != std::string::npos &&
              std::fabs(g.armies[armyId].tx - (tx + 0.5f)) < 0.001f,
              "أمر التحرك يضبط الهدف");
        for (int i = 0; i < 12; ++i) g.step();
        float d1 = std::hypot(g.armies[armyId].x - tx, g.armies[armyId].y - ty);
        check(d1 < d0, "الوحدة تحركت نحو الهدف");
    } else {
        check(false, "لم يتم العثور على هدف بري صالح");
    }

    int neutral = -1;
    for (size_t i = 0; i < g.cities.size(); ++i)
        if (g.cities[i].owner == -1) { neutral = (int)i; break; }
    if (neutral >= 0) {
        int cx = g.cities[neutral].tx, cy = g.cities[neutral].ty;
        int nti = -1;
        for (int dy = -1; dy <= 1 && nti < 0; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                int x = cx + dx, y = cy + dy;
                if (g.map.in(x, y) && (dx || dy)) { nti = y * kc::W + x; break; }
            }
        std::string bad = g.command("colonize " + std::to_string(cx) + " " + std::to_string(cy));
        check(hasArabicError(bad), "استيطان غير مجاور للإقليم يرفض بأمان");
        if (nti >= 0) g.map.d[nti].owner = 0;
        std::string ok = g.command("colonize " + std::to_string(cx) + " " + std::to_string(cy));
        check(ok.find("تم تأسيس") != std::string::npos && g.cities[neutral].owner == 0,
              "الاستيطان يحوّل المستوطنة المهجورة إلى مدينة");
    } else {
        check(false, "لا توجد مستوطنة مهجورة للاختبار");
    }

    const char* invalid[] = {"xyz", "build farm 999", "build castle 0", "train dragon 0",
                             "select 999999", "move 999 1 1", "speed 9", "restart"};
    bool safe = true;
    for (const char* c : invalid) {
        std::string r = g.command(c);
        if (!hasArabicError(r)) safe = false;
    }
    check(safe, "الأوامر غير الصالحة تُعيد خطأ عربياً دون انهيار");
    check(g.command("pause").find("إيقاف") != std::string::npos &&
          g.command("resume").find("استئناف") != std::string::npos &&
          g.command("speed 2").find("السرعة") != std::string::npos,
          "أوامر الإيقاف والاستئناف والسرعة مقبولة");

    // 4) الحفظ والتحميل صيغة KC1 بمسار صريح (كما سيفعل JNI).
    kc::Game s;
    s.reset(4242);
    s.command("build farm 0");
    for (int i = 0; i < 20; ++i) s.step();
    std::string path = "/tmp/kctest_test_save.txt";
    std::string saved = s.command("save " + path);
    check(saved.find("تم الحفظ بنجاح") != std::string::npos, "أمر save <path> ينجح");
    kc::Game t;
    t.reset(1);
    std::string loaded = t.command("load " + path);
    check(loaded.find("تم التحميل بنجاح") != std::string::npos, "أمر load <path> ينجح");
    check(s.tick() == t.tick() && s.stats() == t.stats(), "التحميل يستعيد الإحصاء والنبضة");
    check(hashMap(s) == hashMap(t), "التحميل يستعيد الخريطة بنفس البتات");
    check(hashFrame(s.frame()) == hashFrame(t.frame()), "التحميل يستعيد الإطار");
    kc::Game corrupt;
    corrupt.reset(7);
    check(!corrupt.load("/tmp/kctest_test_missing_file.txt"), "ملف مفقود يرفضه التحميل");

    // 5) الضباب يخفي وحدات العدو خارج الرؤية.
    kc::Game v;
    v.reset(1337);
    int enemyId = -1;
    for (size_t i = 0; i < v.armies.size(); ++i)
        if (v.armies[i].owner == 1) { enemyId = (int)i; break; }
    int farTile = -1, nearTile = -1;
    for (int ti = 0; ti < kc::W * kc::H; ++ti) {
        int x = ti % kc::W, y = ti / kc::W;
        int tr = v.map.d[ti].terrain;
        if (tr != kc::GRASS && tr != kc::FOREST && tr != kc::SAND) continue;
        if (farTile < 0 && !v.vision[ti] && x > 40) farTile = ti;
        if (nearTile < 0 && v.vision[ti] &&
            std::abs(x - v.cities[0].tx) + std::abs(y - v.cities[0].ty) <= 3) nearTile = ti;
    }
    if (enemyId >= 0 && farTile >= 0 && nearTile >= 0) {
        auto place = [&](int ti) {
            v.armies[enemyId].x = (float)(ti % kc::W) + 0.5f;
            v.armies[enemyId].y = (float)(ti / kc::W) + 0.5f;
            v.armies[enemyId].tx = v.armies[enemyId].x;
            v.armies[enemyId].ty = v.armies[enemyId].y;
        };
        place(farTile);
        v.recomputeVision();
        check(v.vision[farTile] == 0, "الخلية البعيدة مظللة");
        auto hidden = v.frame();
        place(nearTile);
        v.recomputeVision();
        check(v.vision[nearTile] == 1, "الخلية القريبة مرئية");
        auto visible = v.frame();
        check(hashFrame(hidden) != hashFrame(visible), "وحدة العدو تظهر فقط داخل الرؤية");
    } else {
        check(false, "لم يتم إعداد اختبار الضباب");
    }

    std::cout << (failures == 0 ? "تم اجتياز جميع اختبارات KCTest بنجاح.\n"
                                : "فشل بعض اختبارات KCTest.\n");
    return failures == 0 ? 0 : 1;
}
