// =============================================================================
//  data_culture.hpp  -  الثقافات والأديان وأسماء الحكام (عالم خيالي)
// =============================================================================
#pragma once
#include "types.hpp"

namespace gs {

struct CultureDef {
    const char* name;
    const char* adj;
    Color color;
    int family;
};

inline const std::vector<CultureDef>& cultures() {
    static const std::vector<CultureDef> v = {
        {"الصحراويون", "صحراوي", Color(0xD9, 0xA5, 0x4B), 0},
        {"أهل الوادي", "وادي", Color(0x4F, 0x96, 0xA8), 1},
        {"سكان الهضاب", "هضبي", Color(0x9A, 0x6F, 0xB5), 1},
        {"أهل السواحل", "ساحلي", Color(0x3E, 0x8D, 0xC7), 2},
        {"بناة الجبال", "جبلي", Color(0x8C, 0x8C, 0x96), 3},
        {"أهل البساتين", "بستاني", Color(0x6E, 0xA8, 0x5A), 4},
        {"رحّال الشمال", "شمالي", Color(0xA8, 0xB9, 0xA0), 5},
        {"أهل الدلتا", "دلتاوي", Color(0x45, 0xA0, 0x8A), 2},
        {"سكان الغابات", "غابي", Color(0x5B, 0x7D, 0x3E), 4},
        {"أهل المدن الحرة", "مدني", Color(0xC4, 0x7A, 0x7A), 6},
        {"قبائل الشرق", "شرقي", Color(0xD1, 0x6F, 0x5C), 0},
        {"أهل الجزر", "جزري", Color(0x5C, 0x9E, 0xD1), 2},
    };
    return v;
}

inline const char* kReligions[] = {
    "الديانة القديمة", "عبادة النور", "طريقة الوادي", "مذهب الجبال", "الإيمان الموحد", "الطبيعيون"
};

inline const char* kCultureFamilyNames[] = {"صحراوي", "وادي", "ساحلي", "جبلي", "زراعي", "شمالي", "مدني"};

inline std::string rulerGivenName(int culture, Rng& rng) {
    static const char* a[] = {"أرك", "سي", "مِه", "دار", "زُن", "بَر", "نُور", "كا", "تِـ", "سُل"};
    static const char* b[] = {"مان", "دين", "راز", "كاش", "ويد", "تاش", "مير", "سات", "خان", "ليم"};
    int c = clampi(culture, 0, (int)cultures().size() - 1);
    std::string s = a[(c + rng.irange(0, 9)) % 10];
    s += b[rng.irange(0, 9)];
    if (rng.chance(0.3f)) s += " بن " + std::string(a[rng.irange(0, 9)]);
    return s;
}

inline std::string placeName(int culture, Rng& rng) {
    static const char* head[] = {"أر", "بل", "كار", "مَر", "سَر", "دُن", "تِي", "زَه", "قَر", "نُو", "هَر", "شا"};
    static const char* mid[] = {"", "ا", "ي", "و"};
    static const char* tail[] = {"سان", "دور", "كاش", "ميرة", "ثان", "باد", "رود", "ناث", "قاد", "سيل", "وان", "دين"};
    int c = clampi(culture, 0, (int)cultures().size() - 1);
    std::string s = head[(c * 3 + rng.irange(0, 11)) % 12];
    s += mid[rng.irange(0, 3)];
    s += tail[rng.irange(0, 11)];
    return s;
}

inline std::string countryName(int culture, Rng& rng) {
    return placeName(culture, rng) + (rng.chance(0.5f) ? "ستان" : (rng.chance(0.5f) ? "ية" : ""));
}

inline Color cultureColor(int id, int count) {
    const auto& cs = cultures();
    if (count <= 0) count = (int)cs.size();
    if (id < 0) return Color(0x77, 0x77, 0x77);
    if (id < (int)cs.size()) return cs[id].color;
    return Color((u8)(40 + (id * 67) % 200), (u8)(40 + (id * 113) % 200), (u8)(40 + (id * 181) % 200));
}

}  // namespace gs
