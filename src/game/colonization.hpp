// =============================================================================
//  colonization.hpp  -  الاستعمار: ولايات أصلية، تقدم، تأسيس مستعمرة
// =============================================================================
#pragma once
#include "diplomacy.hpp"

namespace gs {
namespace col {

inline bool colonizable(const World& w, int c, int s) {
    if (s < 0 || s >= (int)w.states.size() || c < 0 || c >= (int)w.countries.size()) return false;
    const State& st = w.states[s];
    if (!st.native || st.owner >= 0 || st.colonizer >= 0) return false;
    const Country& co = w.countries[c];
    if (!co.alive || co.mods[MK_COLONIZE] <= -0.5f) return false;
    if (std::find(co.colonizing.begin(), co.colonizing.end(), s) != co.colonizing.end()) return false;
    bool neighbor = false;
    for (int n : st.neighbors)
        if (n >= 0 && n < (int)w.states.size() && w.states[n].owner == c) { neighbor = true; break; }
    if (neighbor) return true;
    if (st.coastal && co.colonialPower) return true;
    return false;
}

inline bool startColony(World& w, int c, int s) {
    if (!colonizable(w, c, s)) return false;
    Country& co = w.countries[c];
    State& st = w.states[s];
    double cost = 120.0 + st.provinces.size() * 35.0;
    if (co.treasury < cost) return false;
    co.treasury -= cost;
    co.colonizing.push_back(s);
    st.colonizer = c;
    st.colonyProgress = std::max(1.f, st.colonyProgress);
    w.notify(co.name + " تبدأ استعمار «" + st.name + "»", c, s, 2);
    return true;
}

inline void finishColony(World& w, int c, int s) {
    Country& co = w.countries[c];
    State& st = w.states[s];
    st.owner = c;
    st.originalOwner = c;
    st.native = false;
    st.colony = true;
    st.colonizer = c;
    st.colonyProgress = 100.f;
    st.unrest = std::max(st.unrest, 25.f);
    co.states.push_back(s);
    co.activeColonies++;
    co.prestige = clampf(co.prestige + 2.f, 0.f, 999.f);
    co.colonizing.erase(std::remove(co.colonizing.begin(), co.colonizing.end(), s), co.colonizing.end());
    if (st.market < 0 && co.capital >= 0 && w.states[co.capital].market >= 0)
        st.market = w.states[co.capital].market;
    eco::rebuildMarketMembership(w);
    w.notify(co.name + " تؤسس مستعمرة في «" + st.name + "»", c, s, 2);
}

inline void tickColonizationMonthly(World& w) {
    for (Country& c : w.countries) {
        if (!c.alive || c.colonizing.empty()) continue;
        std::vector<int> done;
        float base = 0.45f + c.colonizeProgressRate + c.mods[MK_COLONIZE] * 0.6f;
        for (int sid : c.colonizing) {
            if (sid < 0 || sid >= (int)w.states.size()) continue;
            State& s = w.states[sid];
            float infra = s.coastal ? 1.0f : 0.8f;
            float unrestDrag = 1.f - clampf(s.unrest / 200.f, 0.f, 0.5f);
            s.colonyProgress += base * infra * unrestDrag * w.rng.range(0.85f, 1.15f);
            s.unrest = clampf(s.unrest + 0.4f, 0.f, 100.f);
            if (s.colonyProgress >= 100.f) done.push_back(sid);
        }
        for (int sid : done) finishColony(w, c.id, sid);
    }
    // تهدئة الاضطرابات في المستعمرات القائمة
    for (State& s : w.states) {
        if (!s.colony) continue;
        s.unrest = clampf(s.unrest - 0.25f - s.infra * 0.02f, 0.f, 100.f);
        if (s.unrest > 70.f && w.rng.chance(0.02f)) {
            w.notify("اضطراب في مستعمرة «" + s.name + "»", s.owner, s.id, 2);
            if (s.owner >= 0 && s.owner < (int)w.countries.size())
                w.countries[s.owner].stability = clampf(w.countries[s.owner].stability - 2.f, 0.f, 100.f);
        }
    }
}

}  // namespace col
}  // namespace gs
