// =============================================================================
//  report.hpp  -  تقارير نصية عربية عن حالة العالم والدول والأسواق
// =============================================================================
#pragma once
#include "simulation.hpp"
#include "arabic.hpp"

namespace gs {

inline std::string worldReport(const World& w) {
    std::ostringstream o;
    double pop = 0;
    for (const State& s : w.states) pop += s.popTotal;
    int colonies = 0, wars = 0;
    for (const State& s : w.states) if (s.colony) ++colonies;
    for (const War& x : w.wars) if (x.active) ++wars;
    o << "════════════════════════════════════════════════════════════\n";
    o << "  JEOLOTX ENGINE — تقرير العالم\n";
    o << "════════════════════════════════════════════════════════════\n";
    o << "التاريخ: " << ar::dateText(w.date) << "     البذرة: " << w.set.seed << "\n";
    o << "الخريطة: " << w.W << "×" << w.H << "     أقاليم: " << w.provinces.size()
      << "     ولايات: " << w.states.size() << "     دول: " << w.countries.size() << "\n";
    o << "السكان: " << ar::compact(pop) << "     الناتج العالمي: " << ar::compact(w.globalGdp) << "\n";
    o << "أسواق: " << w.markets.size() << "     طرق تجارية: " << w.routes.size()
      << "     مستعمرات: " << colonies << "     حروب جارية: " << wars << "\n";
    return o.str();
}

// عدد حروف UTF-8 (كل بايت تابع لا يُحسب حرفاً مستقلاً)
inline size_t utf8Len(const std::string& s) {
    size_t n = 0;
    for (unsigned char c : s) if ((c & 0xC0) != 0x80) ++n;
    return n;
}

// قصّ-/حشو آمن للجداول العربية: لا يقطع تسلسل UTF-8 ولا يفيض عند الطرح
inline std::string fitCell(const std::string& in, size_t width) {
    size_t len = utf8Len(in);
    if (len <= width) return in + std::string(width - len, ' ');
    std::string out;
    size_t cols = 0;
    for (size_t i = 0; i < in.size() && cols + 1 < width;) {
        unsigned char c = (unsigned char)in[i];
        size_t n = (c >= 0xF0) ? 4 : (c >= 0xE0) ? 3 : (c >= 0xC0) ? 2 : 1;
        out.append(in, i, std::min(n, in.size() - i));
        i += n;
        ++cols;
    }
    out += "…";
    while (utf8Len(out) < width) out += ' ';
    return out;
}

inline std::string countryTable(const World& w, size_t limit = 12) {
    std::vector<int> ids(w.countries.size());
    std::iota(ids.begin(), ids.end(), 0);
    std::stable_sort(ids.begin(), ids.end(), [&](int a, int b) {
        return w.countries[a].gdp > w.countries[b].gdp;
    });
    std::ostringstream o;
    o << "┌────────────────────────┬───────┬────────────┬────────────┬────────┐\n";
    o << "│ الدولة                 │ السمة │ الناتج     │ السكان     │ الشرعية│\n";
    o << "├────────────────────────┼───────┼────────────┼────────────┼────────┤\n";
    size_t rows = 0;
    for (size_t k = 0; k < std::min(limit, ids.size()); ++k) {
        const Country& c = w.countries[ids[k]];
        if (!c.alive) continue;
        o << "│ " << fitCell(c.name, 22)
          << " │ " << fitCell(c.tag, 5)
          << " │ " << fitCell(ar::compact(c.gdp), 10)
          << " │ " << fitCell(ar::compact(c.popTotal), 10)
          << " │ " << fitCell(ar::num(c.legitimacy, 0), 6) << " │\n";
        ++rows;
    }
    if (rows == 0) o << "│ " << fitCell("(لا توجد دول)", 22) << " │       │            │            │        │\n";
    o << "└────────────────────────┴───────┴────────────┴────────────┴────────┘\n";
    return o.str();
}

inline std::string countryReport(const World& w, int id) {
    if (id < 0 || id >= (int)w.countries.size()) return "دولة غير صالحة\n";
    const Country& c = w.countries[id];
    std::ostringstream o;
    o << "── " << c.name << " [" << c.tag << "] ─────────────────────────────\n";
    o << "نظام الحكم: " << kGovs[c.gov].name << "     الحاكم: " << c.ruler << "\n";
    o << "الولايات: " << c.states.size() << "     الخزينة: " << ar::compact(c.treasury)
      << "     الدين: " << ar::compact(c.debt) << "\n";
    o << "الدخل: " << ar::compact(c.income) << "     المصروف: " << ar::compact(c.expense)
      << "     التجارة: " << ar::compact(c.tradeIncome) << "\n";
    o << "السلطة: " << ar::num(c.authority, 0) << "     الاستقرار: " << ar::num(c.stability, 0)
      << "     الهيبة: " << ar::num(c.prestige, 0) << "\n";
    o << "الابتكار: " << ar::num(c.innovation, 0) << "     التقنيات: " << pol::techCount(c)
      << "     محللون: " << c.researching << "\n";
    o << "الجماعات: ";
    for (int i = 0; i < IG_COUNT; ++i)
        o << kIgNames[i] << " " << ar::num(c.igPower[i] * 100.f, 0) << "٪  ";
    o << "\n";
    return o.str();
}

inline std::string marketReport(const World& w, size_t limit = 3) {
    std::ostringstream o;
    for (size_t mi = 0; mi < std::min(limit, w.markets.size()); ++mi) {
        const Market& m = w.markets[mi];
        o << "سوق " << m.id << " — " << (m.owner >= 0 ? w.countries[m.owner].name : "حرة")
          << "     سعة: " << ar::num(m.tradeCapacity, 0)
          << "     الازدهار: " << ar::num(m.prosperity, 2) << "\n";
        std::vector<int> gs;
        for (int g = 0; g < G_COUNT; ++g) if (kGoods[g].tradable && m.price[g] > 0) gs.push_back(g);
        std::stable_sort(gs.begin(), gs.end(), [&](int a, int b) {
            return std::fabs(m.balance[a]) > std::fabs(m.balance[b]);
        });
        for (size_t k = 0; k < std::min<size_t>(6, gs.size()); ++k) {
            int g = gs[k];
            o << "  " << kGoods[g].name << ": " << ar::num(m.price[g], 2)
              << "  (عرض " << ar::num(m.supply[g], 1) << " / طلب " << ar::num(m.demand[g], 1)
              << ", الرصيد " << ar::signedNum(m.balance[g], 1) << ")\n";
        }
    }
    return o.str();
}

inline std::string newsReport(const World& w, size_t limit = 10) {
    std::ostringstream o;
    o << "── الأخبار ───────────────────────────────────────────\n";
    size_t n = 0;
    for (const Notification& x : w.news) {
        if (n++ >= limit) break;
        o << "[" << x.date.shortText() << "] " << x.text << "\n";
    }
    return o.str();
}

}  // namespace gs
