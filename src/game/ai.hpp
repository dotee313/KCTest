// =============================================================================
//  ai.hpp  -  قراريات بسيطة لكن متماسكة للدول غير اللاعب
//  تستخدم نفس دوال اللاعب: القوانين، الشجرة، البناء، الاستعمار، الدبلوماسية.
// =============================================================================
#pragma once
#include "colonization.hpp"

namespace gs {
namespace ai {

inline void maybeEnactLaw(World& w, Country& c) {
    if (c.authority < 90.f || !w.rng.chance(0.22f)) return;
    std::vector<std::pair<int, int>> options;
    for (int g = 0; g < LG_COUNT; ++g)
        for (int o = 0; o < (int)lawGroups()[g].options.size(); ++o)
            if (!pol::lawBlockReason(c, g, o) && o != c.laws[g]) options.push_back({g, o});
    if (options.empty()) return;
    auto pick = options[(size_t)w.rng.irange(0, (int)options.size() - 1)];
    pol::enactLaw(w, c, pick.first, pick.second);
}

inline void maybeResearch(World& w, Country& c) {
    if (c.researching >= 0) return;
    if (w.rng.chance(0.35f)) {
        int n = w.rng.irange(0, (int)politicalTree().size() - 1);
        if (!pol::nodeBlockReason(c, n)) pol::researchNode(w, c, n);
    }
    int t = pol::bestTechToResearch(c, w.rng);
    if (t >= 0) pol::startResearch(c, t);
}

inline void maybeBuild(World& w, Country& c) {
    if (c.treasury < 400.f || c.states.empty() || !w.rng.chance(0.45f)) return;
    std::vector<int> candidates;
    for (int sid : c.states) {
        const State& s = w.states[sid];
        if (s.native || s.market < 0) continue;
        double profit = 0;
        if (eco::bestBuildingFor(w, s, w.markets[s.market], &profit) >= 0 && profit > 10.0) candidates.push_back(sid);
    }
    if (candidates.empty()) return;
    int sid = candidates[(size_t)w.rng.irange(0, (int)candidates.size() - 1)];
    State& s = w.states[sid];
    int def = eco::bestBuildingFor(w, s, w.markets[s.market], nullptr);
    if (def < 0) return;
    double cost = eco::buildCost(w, s, def);
    if (c.treasury < cost) return;
    double budget = cost;
    if (eco::queueBuilding(w, s, def, -1, &budget)) c.treasury -= cost;
}

inline void maybeColonize(World& w, Country& c) {
    if (!c.colonialPower || c.treasury < 500.f || !w.rng.chance(0.18f)) return;
    std::vector<int> options;
    for (int sid : c.colonizing) (void)sid;
    for (size_t i = 0; i < w.states.size(); ++i)
        if (col::colonizable(w, c.id, (int)i)) options.push_back((int)i);
    if (options.empty()) return;
    int sid = options[(size_t)w.rng.irange(0, (int)options.size() - 1)];
    col::startColony(w, c.id, sid);
}

inline void maybeDiplomacy(World& w, Country& c) {
    if (!w.rng.chance(0.04f)) return;
    int other = w.rng.irange(0, (int)w.countries.size() - 1);
    if (other == c.id || other < 0) return;
    if (w.getRelation(c.id, other) > 55 && c.alliance < 0 && w.countries[other].alliance < 0)
        dip::proposeAlliance(w, c.id, other, w.rng.irange(0, 2));
    else if (w.getRelation(c.id, other) < -120 && !w.atWar(c.id, other) && c.armyStrength > w.countries[other].armyStrength * 1.25)
        dip::declareWar(w, c.id, other, -1, "توتر حدودي");
}

inline void tunePolicies(World& w, Country& c) {
    if (!w.rng.chance(0.10f)) return;
    if (c.debt > c.gdp * 0.5 && c.taxLevel < 4) ++c.taxLevel;
    else if (c.treasury > 3000 && c.taxLevel > 1) --c.taxLevel;
    if (w.isAtWar(c.id)) c.militarySpend = std::min(4, c.militarySpend + 1);
    else if (c.militarySpend > 2 && w.rng.chance(0.4f)) --c.militarySpend;
    if (c.literacy < 0.2f && c.eduSpend < 4 && w.rng.chance(0.3f)) ++c.eduSpend;
}

inline void tickCountry(World& w, Country& c) {
    if (!c.alive || !c.ai || c.id == w.player) return;
    tunePolicies(w, c);
    maybeResearch(w, c);
    maybeEnactLaw(w, c);
    maybeBuild(w, c);
    maybeColonize(w, c);
    maybeDiplomacy(w, c);
}

inline void tickAI(World& w) {
    for (Country& c : w.countries) tickCountry(w, c);
}

}  // namespace ai
}  // namespace gs
