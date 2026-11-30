// =============================================================================
//  simulation.hpp  -  حلقة الزمن: يوم/شهر/سنة تربط كل الأنظمة معاً
// =============================================================================
#pragma once
#include "ai.hpp"

namespace gs {

inline int daysInMonth(int year, int month) {
    static const int d[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2) {
        bool leap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
        return leap ? 29 : 28;
    }
    return d[clampi(month - 1, 0, 11)];
}

class Simulator {
public:
    using Log = std::function<void(const char*)>;
    explicit Simulator(World& world, Log log = nullptr) : w(world), log_(std::move(log)) {}

    void advanceDay() {
        if (w.paused) return;
        if (++w.date.day > daysInMonth(w.date.year, w.date.month)) {
            w.date.day = 1;
            advanceMonth();
        }
    }

    void advanceMonth() {
        pol::tickPoliticsMonthly(w);
        eco::tickEconomyMonthly(w);
        dip::tickDiplomacyMonthly(w);
        col::tickColonizationMonthly(w);
        ai::tickAI(w);
        if (w.date.month == 12) advanceYear();
        w.date.nextMonth();
        if (log_) log_(("شهر جديد: " + w.date.shortText()).c_str());
    }

    void advanceYear() {
        for (Country& c : w.countries) {
            c.prestige = clampf(c.prestige * 0.98f, 0.f, 999.f);
            if (c.colonizing.empty()) c.activeColonies = 0;
        }
    }

    void runMonths(int months) {
        for (int i = 0; i < months; ++i) advanceMonth();
    }

    void runYears(int years) {
        runMonths(std::max(0, years) * 12);
    }

    // تشغيل يومي مع السرعة (1..4)
    void tickDays(int days) {
        for (int i = 0; i < days; ++i) {
            for (int s = 0; s < std::max(1, w.speed); ++s) advanceDay();
        }
    }

private:
    World& w;
    Log log_;
};

}  // namespace gs
