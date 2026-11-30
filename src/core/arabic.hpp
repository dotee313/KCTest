// =============================================================================
//  arabic.hpp  -  أدوات عرض الأرقام والنصوص العربية
//  الملف الأصلي كان مطلوباً من world.hpp دون أن يرفق مع الأرشيف.
// =============================================================================
#pragma once
#include "types.hpp"

namespace gs {
namespace ar {

inline const char* kArabicDigits[10] = {"٠", "١", "٢", "٣", "٤", "٥", "٦", "٧", "٨", "٩"};

inline std::string digits(const std::string& s) {
    std::string out;
    for (char c : s) out += (c >= '0' && c <= '9') ? kArabicDigits[c - '0'] : std::string(1, c);
    return out;
}

inline std::string num(double v, int decimals = 0) {
    std::ostringstream os;
    os << std::fixed << std::setprecision(std::max(0, decimals)) << v;
    return digits(os.str());
}

inline std::string signedNum(double v, int decimals = 0) {
    std::string s = num(std::fabs(v), decimals);
    if (v > 1e-9) return "+" + s;
    if (v < -1e-9) return "−" + s;
    return s;
}

inline std::string compact(double v) {
    if (std::fabs(v) >= 1e9) return num(v / 1e9, 1) + " مليار";
    if (std::fabs(v) >= 1e6) return num(v / 1e6, 1) + " مليون";
    if (std::fabs(v) >= 1e3) return num(v / 1e3, 1) + " ألف";
    return num(v, 0);
}

inline std::string percent(float v, int decimals = 1) { return num(v * 100.f, decimals) + "٪"; }

inline const char* kMonths[12] = {
    "يناير", "فبراير", "مارس", "أبريل", "مايو", "يونيو",
    "يوليو", "أغسطس", "سبتمبر", "أكتوبر", "نوفمبر", "ديسمبر"
};

inline std::string dateText(const Date& d) {
    return num(d.day) + " " + kMonths[clampi(d.month - 1, 0, 11)] + " " + num(d.year);
}

}  // namespace ar
}  // namespace gs
