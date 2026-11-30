// =============================================================================
//  data_economy.hpp  -  السلع، الاحتياجات، المهن، الجماعات، المباني والتقنيات
//  أُضيفت هذه البيانات لتشغيل ملفات الاقتصاد والسياسة الأصلية.
// =============================================================================
#pragma once
#include "types.hpp"

namespace gs {

// ----------------------------------------------------------------------------
//  السلع
// ----------------------------------------------------------------------------
enum GoodCat : u8 { GC_FOOD, GC_RAW, GC_INDUSTRIAL, GC_LUXURY, GC_SERVICE, GC_COUNT };

enum GoodId : u8 {
    G_WHEAT = 0, G_RICE, G_VEG, G_FRUIT, G_MEAT, G_FISH, G_SALT,
    G_TIMBER, G_COAL, G_IRON, G_COPPER, G_LEAD, G_SILVER, G_GOLD, G_STONE,
    G_WOOL, G_HORSES, G_COTTON, G_SUGAR, G_TEA, G_COFFEE, G_TOBACCO,
    G_SILK, G_DYE, G_FLAX, G_SPICE, G_RUBBER, G_OIL,
    G_CLOTH, G_CLOTHES, G_FURNITURE, G_TOOLS, G_POTTERY, G_GLASS, G_PAPER,
    G_GUNPOWDER, G_ARMS, G_AMMO, G_LUXURY, G_SERVICES,
    G_COUNT
};

struct GoodDef {
    const char* name;
    float basePrice;
    bool tradable = true;
    GoodCat cat = GC_RAW;
    const char* desc = "";
};

#define GD(n, p, tr, cat, d) {n, p, tr, cat, d}
static const GoodDef kGoods[G_COUNT] = {
    GD("قمح",      1.0f,  true,  GC_FOOD,       "غلال أساسية"),
    GD("أرز",      1.4f,  true,  GC_FOOD,       "غلال رطبة"),
    GD("خضار",     1.2f,  true,  GC_FOOD,       "مؤونة يومية"),
    GD("فواكه",    1.6f,  true,  GC_FOOD,       "مؤونة موسمية"),
    GD("لحم",      2.8f,  true,  GC_FOOD,       "بروتين حيواني"),
    GD("سمك",      2.2f,  true,  GC_FOOD,       "صيد ساحلي"),
    GD("ملح",      0.8f,  true,  GC_RAW,        "مادة حافظة"),
    GD("أخشاب",    1.5f,  true,  GC_RAW,        "مادة بناء"),
    GD("فحم",      1.3f,  true,  GC_RAW,        "وقود"),
    GD("حديد",     3.0f,  true,  GC_RAW,        "معدن أساسي"),
    GD("نحاس",     3.6f,  true,  GC_RAW,        "معدن"),
    GD("رصاص",     2.9f,  true,  GC_RAW,        "معدن ثقيل"),
    GD("فضة",     22.0f,  true,  GC_LUXURY,     "معدن نفيس"),
    GD("ذهب",     65.0f,  true,  GC_LUXURY,     "معدن نفيس"),
    GD("حجارة",    0.9f,  true,  GC_RAW,        "مادة بناء"),
    GD("صوف",      2.4f,  true,  GC_RAW,        "ألياف حيوانية"),
    GD("خيول",    12.0f,  true,  GC_RAW,        "حيوانات نقل وحرب"),
    GD("قطن",      2.6f,  true,  GC_RAW,        "ألياف نباتية"),
    GD("سكر",      2.0f,  true,  GC_FOOD,       "محلى"),
    GD("شاي",      4.5f,  true,  GC_LUXURY,     "مشروب"),
    GD("قهوة",     5.0f,  true,  GC_LUXURY,     "مشروب"),
    GD("تبغ",      4.0f,  true,  GC_LUXURY,     "محصول"),
    GD("حرير",    14.0f,  true,  GC_LUXURY,     "ألياف فاخرة"),
    GD("صبغة",     3.2f,  true,  GC_RAW,        "مواد صباغة"),
    GD("كتان",     2.5f,  true,  GC_RAW,        "ألياف نباتية"),
    GD("توابل",    7.0f,  true,  GC_LUXURY,     "بهارات"),
    GD("مطاط",     6.0f,  true,  GC_RAW,        "مادة صناعية"),
    GD("نفط",      4.8f,  true,  GC_RAW,        "وقود ومادة أولية"),
    GD("قماش",     3.4f,  true,  GC_INDUSTRIAL, "منسوجات"),
    GD("ملابس",    5.0f,  true,  GC_INDUSTRIAL, "حاجة أساسية"),
    GD("أثاث",     7.5f,  true,  GC_INDUSTRIAL, "سلع مصنعة"),
    GD("أدوات",    6.0f,  true,  GC_INDUSTRIAL, "سلع مصنعة"),
    GD("فخار",     2.8f,  true,  GC_INDUSTRIAL, "سلع منزلية"),
    GD("زجاج",     4.2f,  true,  GC_INDUSTRIAL, "سلع مصنعة"),
    GD("ورق",      4.0f,  true,  GC_INDUSTRIAL, "مادة كتابة"),
    GD("بارود",    8.0f,  true,  GC_INDUSTRIAL, "مادة حربية"),
    GD("أسلحة",   20.0f,  true,  GC_INDUSTRIAL, "سلع حربية"),
    GD("ذخيرة",   14.0f,  true,  GC_INDUSTRIAL, "سلع حربية"),
    GD("كماليات", 28.0f,  true,  GC_LUXURY,     "سلع مترفة"),
    GD("خدمات",    3.0f,  true,  GC_SERVICE,    "خدمات محلية"),
};
#undef GD

struct FoodDef { int good; float w; const char* name; };
static const FoodDef kFood[] = {
    {G_WHEAT, 0.30f, "قمح"}, {G_RICE, 0.20f, "أرز"}, {G_VEG, 0.18f, "خضار"},
    {G_FRUIT, 0.10f, "فواكه"}, {G_MEAT, 0.12f, "لحم"}, {G_FISH, 0.10f, "سمك"},
};
static const int NUM_FOOD = (int)(sizeof(kFood) / sizeof(kFood[0]));
constexpr float FOOD_PER_K = 0.22f;

struct NeedDef { int good; float perK; int minWealth; const char* name; };
static const NeedDef kNeeds[] = {
    {G_CLOTHES,   0.030f, 0, "ملابس"},
    {G_SALT,      0.012f, 0, "ملح"},
    {G_FURNITURE, 0.012f, 1, "أثاث"},
    {G_POTTERY,   0.010f, 0, "فخار"},
    {G_COAL,      0.008f, 2, "وقود"},
};
static const int NUM_NEEDS = (int)(sizeof(kNeeds) / sizeof(kNeeds[0]));

// ----------------------------------------------------------------------------
//  المهن وجماعات المصالح
// ----------------------------------------------------------------------------
enum InterestGroup : u8 {
    IG_NOBLES = 0, IG_CLERGY, IG_MILITARY, IG_MERCHANT,
    IG_INTELLECTUALS, IG_WORKERS, IG_PEASANT, IG_ARTISANS, IG_COUNT
};
inline const char* kIgNames[IG_COUNT] = {
    "الأعيان", "رجال الدين", "الجيش", "التجار", "المثقفون", "العمال", "الفلاحون", "الحرفيون"
};

enum Profession : u8 {
    P_PEASANT = 0, P_LABORER, P_ARTISAN, P_CAPITALIST, P_ARISTO, P_SOLDIER, P_OFFICER, P_CLERGY, P_COUNT
};
struct ProfDef {
    const char* name;
    int ig;
    float voteWeight;
    float wage;
    float literacy;
};
static const ProfDef kProfs[P_COUNT] = {
    {"فلاح",   IG_PEASANT,       0.45f, 0.9f, 0.08f},
    {"عامل",   IG_WORKERS,       0.70f, 1.8f, 0.28f},
    {"حرفي",   IG_ARTISANS,      0.65f, 2.0f, 0.35f},
    {"رأسمالي", IG_MERCHANT,     1.60f, 4.0f, 0.75f},
    {"أعيان",  IG_NOBLES,        1.80f, 3.5f, 0.55f},
    {"جندي",   IG_MILITARY,      0.55f, 1.4f, 0.20f},
    {"ضابط",   IG_MILITARY,      1.20f, 3.0f, 0.65f},
    {"رجال دين", IG_CLERGY,      1.10f, 2.2f, 0.60f},
};

// ----------------------------------------------------------------------------
//  المباني
// ----------------------------------------------------------------------------
enum BuildingCat : u8 {
    BC_AGRI, BC_MINE, BC_INDUSTRY, BC_SERVICE, BC_TRADE, BC_CULTURE, BC_GOV, BC_MILITARY, BC_INFRA, BC_COUNT
};
inline const char* kBuildingCatNames[BC_COUNT] = {
    "زراعة", "تعدين", "صناعة", "خدمات", "تجارة", "ثقافة", "إدارة", "عسكرية", "بنية تحتية"
};

struct GoodAmt { int good; float amt; };
struct BuildingDef {
    const char* name;
    const char* desc;
    BuildingCat cat;
    float cost;          // زمن/تكلفة المستوى الواحد
    int deposit = -1;    // سلعة المورد المرتبطة أو -1
    bool arable = false;
    bool coastal = false;
    int minTech = 0;
    int prof = P_PEASANT;
    float jobs = 1.f;    // عمال لكل مستوى
    float special = 0.f; // سعة إضافية (إدارة/ميناء/بنية تحتية...)
    std::vector<GoodAmt> in;
    std::vector<GoodAmt> out;
};

enum BuildingId : u8 {
    B_WHEAT = 0, B_RICE, B_VEG, B_ORCHARD, B_RANCH, B_SHEEP, B_STUD,
    B_COTTON, B_SUGAR, B_TEA, B_COFFEE, B_TOBACCO, B_SILK, B_DYE, B_FLAX, B_SPICE,
    B_LOGGING, B_FISHERY,
    B_IRON_MINE, B_COAL_MINE, B_COPPER_MINE, B_LEAD_MINE, B_GOLD_MINE, B_SILVER_MINE,
    B_QUARRY, B_SALTERN,
    B_TEXTILE, B_CLOTHES, B_FURNITURE, B_TOOLS, B_POTTERY, B_GLASS, B_PAPER,
    B_GUNPOWDER, B_ARMS, B_AMMO,
    B_MARKET, B_TEMPLE, B_BARRACKS, B_ADMIN, B_PORT, B_SHIPYARD, B_STEELWORKS,
    B_LUXURY, B_UNIVERSITY, B_BANK,
    B_COUNT
};

#define BA(g, a) {g, a}
#define BD(...) {__VA_ARGS__}

static const std::vector<BuildingDef>& buildings() {
    static const std::vector<BuildingDef> v = {
        // ---- زراعة ----
        BD("حقول قمح", "زراعة الحبوب", BC_AGRI, 10, -1, true, false, 0, P_PEASANT, 2, 0, {}, {BA(G_WHEAT, 2.0f)}),
        BD("حقول أرز", "زراعة الأرز الرطب", BC_AGRI, 12, -1, true, false, 0, P_PEASANT, 2.2f, 0, {}, {BA(G_RICE, 2.1f)}),
        BD("بساتين خضار", "حدائق السوق", BC_AGRI, 9, -1, true, false, 0, P_PEASANT, 1.8f, 0, {}, {BA(G_VEG, 2.2f)}),
        BD("بساتين فاكهة", "أشجار مثمرة", BC_AGRI, 14, -1, true, false, 0, P_PEASANT, 1.6f, 0, {}, {BA(G_FRUIT, 1.8f)}),
        BD("مراعي", "تربية الماشية", BC_AGRI, 13, -1, true, false, 0, P_PEASANT, 1.5f, 0, {}, {BA(G_MEAT, 1.4f)}),
        BD("قطيع غنم", "صوف ولحم", BC_AGRI, 11, -1, true, false, 0, P_PEASANT, 1.4f, 0, {}, {BA(G_WOOL, 1.5f), BA(G_MEAT, 0.4f)}),
        BD("إسطبل خيول", "تربية الخيول", BC_AGRI, 18, G_HORSES, true, false, 0, P_PEASANT, 2, 0, {}, {BA(G_HORSES, 0.7f)}),
        BD("حقول قطن", "ألياف القطن", BC_AGRI, 12, G_COTTON, true, false, 0, P_PEASANT, 2, 0, {}, {BA(G_COTTON, 1.8f)}),
        BD("مصانع سكر", "قصب السكر", BC_AGRI, 14, G_SUGAR, true, false, 0, P_PEASANT, 2, 0, {}, {BA(G_SUGAR, 1.9f)}),
        BD("مزارع شاي", "شاي الجبال", BC_AGRI, 15, G_TEA, true, false, 0, P_PEASANT, 2, 0, {}, {BA(G_TEA, 1.5f)}),
        BD("مزارع قهوة", "قهوة الأقاليم الحارة", BC_AGRI, 15, G_COFFEE, true, false, 0, P_PEASANT, 2, 0, {}, {BA(G_COFFEE, 1.5f)}),
        BD("حقول تبغ", "تبغ للمعامل", BC_AGRI, 13, G_TOBACCO, true, false, 0, P_PEASANT, 2, 0, {}, {BA(G_TOBACCO, 1.7f)}),
        BD("مزارع حرير", "دود الحرير", BC_AGRI, 17, G_SILK, true, false, 1, P_PEASANT, 2.4f, 0, {}, {BA(G_SILK, 1.2f)}),
        BD("مزارع صبغة", "نباتات الصباغة", BC_AGRI, 11, G_DYE, true, false, 0, P_PEASANT, 1.8f, 0, {}, {BA(G_DYE, 1.6f)}),
        BD("حقول كتان", "ألياف الكتان", BC_AGRI, 11, G_FLAX, true, false, 0, P_PEASANT, 1.8f, 0, {}, {BA(G_FLAX, 1.7f)}),
        BD("مزارع توابل", "بهارات شرقية", BC_AGRI, 16, G_SPICE, true, false, 0, P_PEASANT, 2, 0, {}, {BA(G_SPICE, 1.3f)}),
        BD("محالج أخشاب", "قطع الأخشاب", BC_MINE, 12, G_TIMBER, false, false, 0, P_LABORER, 2, 0, {}, {BA(G_TIMBER, 2.0f)}),
        BD("مصائد سمك", "صيد ساحلي", BC_AGRI, 12, G_FISH, false, true, 0, P_LABORER, 2, 0, {}, {BA(G_FISH, 2.0f)}),
        // ---- تعدين ----
        BD("منجم حديد", "استخراج الحديد", BC_MINE, 24, G_IRON, false, false, 0, P_LABORER, 3, 0, {}, {BA(G_IRON, 1.8f)}),
        BD("منجم فحم", "استخراج الفحم", BC_MINE, 20, G_COAL, false, false, 0, P_LABORER, 3, 0, {}, {BA(G_COAL, 2.2f)}),
        BD("منجم نحاس", "استخراج النحاس", BC_MINE, 22, G_COPPER, false, false, 0, P_LABORER, 3, 0, {}, {BA(G_COPPER, 1.6f)}),
        BD("منجم رصاص", "استخراج الرصاص", BC_MINE, 20, G_LEAD, false, false, 0, P_LABORER, 3, 0, {}, {BA(G_LEAD, 1.6f)}),
        BD("منجم ذهب", "استخراج الذهب", BC_MINE, 30, G_GOLD, false, false, 0, P_LABORER, 3, 0, {}, {BA(G_GOLD, 0.6f)}),
        BD("منجم فضة", "استخراج الفضة", BC_MINE, 26, G_SILVER, false, false, 0, P_LABORER, 3, 0, {}, {BA(G_SILVER, 0.9f)}),
        BD("مقلع حجارة", "حجارة البناء", BC_MINE, 14, G_STONE, false, false, 0, P_LABORER, 3, 0, {}, {BA(G_STONE, 2.4f)}),
        BD("ملاحة", "إنتاج الملح", BC_MINE, 13, G_SALT, false, true, 0, P_LABORER, 2, 0, {}, {BA(G_SALT, 2.2f)}),
        // ---- صناعة ----
        BD("مغزل", "غزل القطن والصوف", BC_INDUSTRY, 18, -1, false, false, 1, P_ARTISAN, 3, 0,
           {BA(G_COTTON, 1.f), BA(G_WOOL, 0.3f)}, {BA(G_CLOTH, 2.0f)}),
        BD("ورشة ملابس", "خياطة الملابس", BC_INDUSTRY, 20, -1, false, false, 1, P_ARTISAN, 3, 0,
           {BA(G_CLOTH, 1.4f)}, {BA(G_CLOTHES, 1.8f)}),
        BD("ورشة أثاث", "نجارة الأثاث", BC_INDUSTRY, 22, -1, false, false, 1, P_ARTISAN, 3, 0,
           {BA(G_TIMBER, 1.5f)}, {BA(G_FURNITURE, 1.6f)}),
        BD("ورشة أدوات", "أدوات معدنية", BC_INDUSTRY, 24, -1, false, false, 2, P_ARTISAN, 3, 0,
           {BA(G_IRON, 1.2f), BA(G_COAL, 0.5f)}, {BA(G_TOOLS, 1.7f)}),
        BD("معمل فخار", "أواني فخارية", BC_INDUSTRY, 15, -1, false, false, 0, P_ARTISAN, 2.5f, 0,
           {BA(G_STONE, 0.8f)}, {BA(G_POTTERY, 2.0f)}),
        BD("معمل زجاج", "زجاج وأواني", BC_INDUSTRY, 22, -1, false, false, 2, P_ARTISAN, 2.5f, 0,
           {BA(G_STONE, 1.0f), BA(G_COAL, 0.6f)}, {BA(G_GLASS, 1.6f)}),
        BD("مطبعة", "ورق وكتابة", BC_INDUSTRY, 20, -1, false, false, 2, P_ARTISAN, 2.5f, 0,
           {BA(G_TIMBER, 1.2f), BA(G_FLAX, 0.4f)}, {BA(G_PAPER, 1.8f)}),
        BD("مصنع بارود", "بارود للأسلحة", BC_INDUSTRY, 28, -1, false, false, 3, P_ARTISAN, 3, 0,
           {BA(G_SALT, 0.8f), BA(G_COAL, 0.5f)}, {BA(G_GUNPOWDER, 1.4f)}),
        BD("مصنع أسلحة", "أسلحة نارية", BC_INDUSTRY, 32, -1, false, false, 3, P_ARTISAN, 3.5f, 0,
           {BA(G_IRON, 1.4f), BA(G_GUNPOWDER, 0.6f)}, {BA(G_ARMS, 1.2f)}),
        BD("مصنع ذخيرة", "ذخيرة للجيش", BC_INDUSTRY, 26, -1, false, false, 3, P_ARTISAN, 3, 0,
           {BA(G_LEAD, 1.0f), BA(G_GUNPOWDER, 0.5f)}, {BA(G_AMMO, 1.5f)}),
        BD("مصنع صلب", "حديد إلى صلب", BC_INDUSTRY, 36, -1, false, false, 3, P_ARTISAN, 4, 0,
           {BA(G_IRON, 1.5f), BA(G_COAL, 1.5f)}, {BA(G_TOOLS, 1.8f), BA(G_ARMS, 0.4f)}),
        BD("دار كماليات", "سلع مترفة", BC_INDUSTRY, 34, -1, false, false, 3, P_ARTISAN, 3, 0,
           {BA(G_SILK, 0.6f), BA(G_GLASS, 0.5f), BA(G_SPICE, 0.3f)}, {BA(G_LUXURY, 1.2f)}),
        // ---- خدمات وبنية ----
        BD("سوق", "سوق محلية منظمة", BC_TRADE, 18, -1, false, false, 0, P_CAPITALIST, 2, 4, {}, {BA(G_SERVICES, 1.6f)}),
        BD("معبد", "مركز ديني واجتماعي", BC_CULTURE, 16, -1, false, false, 0, P_CLERGY, 2, 1, {}, {BA(G_SERVICES, 1.0f)}),
        BD("ثكنة", "معسكر للجند", BC_MILITARY, 26, -1, false, false, 0, P_SOLDIER, 3, 6, {BA(G_WHEAT, 0.4f)}, {BA(G_SERVICES, 0.4f)}),
        BD("ديوان حكومي", "إدارة الولاية", BC_GOV, 20, -1, false, false, 0, P_OFFICER, 2, 8, {}, {BA(G_SERVICES, 1.2f)}),
        BD("ميناء", "مرسى وتجارة بحرية", BC_TRADE, 28, -1, false, true, 1, P_LABORER, 3, 9, {}, {BA(G_SERVICES, 1.8f)}),
        BD("ترسانة", "بناء السفن", BC_INDUSTRY, 34, -1, false, true, 2, P_ARTISAN, 4, 0,
           {BA(G_TIMBER, 2.0f), BA(G_IRON, 0.6f)}, {BA(G_SERVICES, 2.2f)}),
        BD("جامعة", "تعليم وبحث", BC_CULTURE, 46, -1, false, false, 3, P_OFFICER, 4, 3,
           {BA(G_PAPER, 0.8f)}, {BA(G_SERVICES, 2.4f)}),
        BD("مصرف", "ائتمان واستثمار", BC_SERVICE, 42, -1, false, false, 3, P_CAPITALIST, 3, 5,
           {BA(G_PAPER, 0.4f)}, {BA(G_SERVICES, 2.0f)}),
    };
    return v;
}
#undef BD
#undef BA

// ----------------------------------------------------------------------------
//  التقنيات
// ----------------------------------------------------------------------------
struct TechDef {
    const char* name;
    const char* desc;
    float cost;
    int prereq;
    int era;
    Mods fx;
};

static const std::vector<TechDef>& techs() {
    static const std::vector<TechDef> v = {
        {"مكاييل ومقاييس", "توحيد القياس في الأسواق", 60, -1, 0, M({{MK_TRADE, 0.02f}})},
        {"طرق مرصوفة", "طرق أفضل بين الأقاليم", 65, -1, 0, M({{MK_INFRA, 0.03f}})},
        {"محاريث حديدية", "تحسين إنتاج الحقول", 70, -1, 0, M({{MK_OUTPUT, 0.02f}})},
        {"سجلات مكتوبة", "ديوان محاسبة منظم", 75, -1, 0, M({{MK_BUREAU, 0.03f}})},
        {"صباغة النسيج", "ألوان ثابتة للأقمشة", 80, -1, 0, M({{MK_OUTPUT, 0.02f}})},
        {"قوافل منظمة", "تجارة برية منتظمة", 85, 0, 0, M({{MK_TRADE, 0.03f}})},
        {"مطاحن مائية", "طاقة الماء في الصناعة", 90, 2, 0, M({{MK_OUTPUT, 0.03f}})},
        {"بوصلة", "ملاحة أدق", 95, 5, 0, M({{MK_COLONIZE, 0.04f}})},
        {"ورق رخيص", "انتشار الكتابة", 100, 3, 0, M({{MK_LITERACY, 0.02f}})},
        {"مدارس أولية", "تعليم الأطفال", 110, 8, 0, M({{MK_LITERACY, 0.03f}})},
        {"أفران أفضل", "صهر الحديد بكفاءة", 120, 6, 1, M({{MK_OUTPUT, 0.03f}})},
        {"سفن شراعية سريعة", "أسطول تجاري أسرع", 130, 7, 1, M({{MK_TRADE, 0.04f}, {MK_COLONIZE, 0.03f}})},
        {"قوانين تجارية", "عقود موثقة", 140, 5, 1, M({{MK_INVEST, 0.03f}})},
        {"صحافة", "نشر الأخبار والأفكار", 150, 9, 1, M({{MK_RESEARCH, 0.04f}, {MK_RADICAL, 0.02f}})},
        {"تطعيم", "وقاية من الأمراض", 155, 9, 1, M({{MK_POPGROWTH, 0.004f}})},
        {"محرك بخاري", "آلات بخارية في المصانع", 180, 10, 1, M({{MK_OUTPUT, 0.05f}})},
        {"سكك حديدية", "نقل بري سريع", 195, 15, 1, M({{MK_INFRA, 0.06f}, {MK_TRADE, 0.03f}})},
        {"مصارف حديثة", "ائتمان منظم", 190, 12, 1, M({{MK_INVEST, 0.05f}})},
        {"بندقية ملساء", "تسليح المشاة", 185, 10, 1, M({{MK_MILITARY, 0.04f}})},
        {"خرائط فلكية", "ملاحة عبر المحيطات", 200, 11, 1, M({{MK_COLONIZE, 0.06f}})},
        {"إحصاء سكاني", "بيانات دقيقة للدولة", 210, 13, 2, M({{MK_BUREAU, 0.05f}, {MK_TAX, 0.02f}})},
        {"ميكانيكا النسيج", "أنوال آلية", 225, 15, 2, M({{MK_OUTPUT, 0.06f}})},
        {"تلغراف", "اتصال سريع", 240, 16, 2, M({{MK_BUREAU, 0.06f}, {MK_INFRA, 0.04f}})},
        {"طب حديث", "نظافة ومستشفيات", 235, 14, 2, M({{MK_POPGROWTH, 0.008f}})},
        {"مدفعية ميدانية", "مدافع متحركة", 250, 18, 2, M({{MK_MILITARY, 0.06f}, {MK_DEFENSE, 0.03f}})},
        {"شركات مساهمة", "رؤوس أموال كبرى", 260, 17, 2, M({{MK_INVEST, 0.07f}})},
        {"محاريث بخارية", "زراعة ميكانيكية", 275, 21, 2, M({{MK_OUTPUT, 0.06f}, {MK_LANDUSE, 0.04f}})},
        {"طباعة آلية", "كتابة وطباعة سريعة", 280, 13, 2, M({{MK_RESEARCH, 0.06f}})},
        {"سفن مدرعة", "سفن حربية مدرعة", 300, 19, 3, M({{MK_DEFENSE, 0.05f}, {MK_COLONIZE, 0.04f}})},
        {"كهرباء", "إنارة وطاقة جديدة", 320, 22, 3, M({{MK_OUTPUT, 0.08f}, {MK_INFRA, 0.05f}})},
        {"هندسة الجسور", "جسور حديدية", 330, 16, 3, M({{MK_INFRA, 0.07f}})},
        {"بكتريولوجيا", "فهم الأمراض", 340, 23, 3, M({{MK_POPGROWTH, 0.012f}})},
        {"ترسانة صناعية", "إنتاج أسلحة بالجملة", 355, 24, 3, M({{MK_MILITARY, 0.08f}})},
        {"محرك احتراق", "آلات أصغر وأقوى", 380, 29, 4, M({{MK_OUTPUT, 0.10f}, {MK_INFRA, 0.06f}})},
        {"شبكات مالية", "أسواق مترابطة", 390, 25, 4, M({{MK_TRADE, 0.08f}, {MK_INVEST, 0.08f}})},
        {"إدارة حديثة", "دولة مؤسسية", 400, 20, 4, M({{MK_BUREAU, 0.10f}, {MK_TAX, 0.04f}})},
        {"طيران", "مراقبة ونقل جوي", 430, 33, 4, M({{MK_MILITARY, 0.08f}, {MK_RESEARCH, 0.06f}})},
    };
    return v;
}

}  // namespace gs
