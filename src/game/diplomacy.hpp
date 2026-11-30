// =============================================================================
//  diplomacy.hpp  -  العلاقات، التحالفات، الحروب والسلام
//  أُضيفت كاملةً: الملفات الأصلية كانت تستخدم w.atWar/hasFlag دون نظام يحركها.
// =============================================================================
#pragma once
#include "init.hpp"

namespace gs {
namespace dip {

inline const char* allianceBlockReason(const World& w, int a, int b) {
    if (a < 0 || b < 0 || a == b || a >= (int)w.countries.size() || b >= (int)w.countries.size()) return "طرف غير صالح";
    if (!w.countries[a].alive || !w.countries[b].alive) return "دولة غير قائمة";
    if (w.countries[a].alliance >= 0 && w.countries[a].alliance == w.countries[b].alliance) return "حليف بالفعل";
    if (w.atWar(a, b)) return "في حرب";
    if (w.getRelation(a, b) < 40) return "علاقات غير كافية";
    return nullptr;
}

inline bool proposeAlliance(World& w, int a, int b, int type = 0) {
    if (allianceBlockReason(w, a, b)) return false;
    Alliance al;
    al.id = w.nextAllianceId++;
    al.name = w.countries[a].name + " - " + w.countries[b].name;
    al.leader = a;
    al.members = {a, b};
    al.flag = makeFlag(w.rng, w.countries[a].color.blend(w.countries[b].color, 0.5f));
    al.flag.kind = FlagKind::Alliance;
    al.founded = w.date;
    al.type = type;
    w.alliances.push_back(al);
    w.countries[a].alliance = al.id;
    w.countries[b].alliance = al.id;
    w.addRelation(a, b, 25);
    w.notify(w.countries[a].name + " و" + w.countries[b].name + " تتحالفان", a, -1, 5);
    return true;
}

inline void breakAlliance(World& w, int allianceId) {
    for (Country& c : w.countries) if (c.alliance == allianceId) c.alliance = -1;
    for (Alliance& a : w.alliances) if (a.id == allianceId) a.active = false;
    w.notify("انحل تحالف", -1, -1, 5);
}

inline const char* warBlockReason(const World& w, int a, int b, int targetState) {
    if (a < 0 || b < 0 || a == b) return "طرف غير صالح";
    if (a >= (int)w.countries.size() || b >= (int)w.countries.size()) return "طرف غير صالح";
    if (!w.countries[a].alive || !w.countries[b].alive) return "دولة غير قائمة";
    if (w.atWar(a, b)) return "حرب قائمة";
    if (w.allied(a, b)) return "حليف";
    if (targetState >= 0 && (targetState >= (int)w.states.size() || w.states[targetState].owner != b)) return "ولاية غير صحيحة";
    return nullptr;
}

inline bool declareWar(World& w, int attacker, int defender, int targetState = -1, const char* cause = nullptr) {
    if (warBlockReason(w, attacker, defender, targetState)) return false;
    War war;
    war.id = w.nextWarId++;
    war.attackers.push_back(attacker);
    war.defenders.push_back(defender);
    war.targetState = targetState;
    war.start = w.date;
    war.name = w.countries[attacker].name + " ضد " + w.countries[defender].name;
    w.wars.push_back(war);
    w.addRelation(attacker, defender, -80);
    w.setFlag(attacker, defender, DF_RIVAL, true);
    w.countries[attacker].stability = clampf(w.countries[attacker].stability - 4.f, 0.f, 100.f);
    w.countries[defender].stability = clampf(w.countries[defender].stability - 6.f, 0.f, 100.f);
    std::string n = w.countries[attacker].name + " تُعلن الحرب على " + w.countries[defender].name;
    if (cause) n += " («" + std::string(cause) + "»)";
    w.notify(n, attacker, targetState, 4);
    return true;
}

inline void makePeace(World& w, int warId, bool attackerVictory = false) {
    for (War& war : w.wars) {
        if (war.id != warId || !war.active) continue;
        war.active = false;
        for (int a : war.attackers)
            for (int d : war.defenders) {
                w.addRelation(a, d, attackerVictory ? 20 : -10);
                w.setFlag(a, d, DF_RIVAL, false);
            }
        if (attackerVictory && war.targetState >= 0 && war.targetState < (int)w.states.size() && !war.attackers.empty()) {
            int winner = war.attackers[0];
            int loser = war.defenders.empty() ? -1 : war.defenders[0];
            State& s = w.states[war.targetState];
            if (loser >= 0) {
                auto it = std::find(w.countries[loser].states.begin(), w.countries[loser].states.end(), war.targetState);
                if (it != w.countries[loser].states.end()) w.countries[loser].states.erase(it);
            }
            s.owner = winner;
            s.originalOwner = winner;
            s.occupied = false;
            s.occupier = -1;
            w.countries[winner].states.push_back(war.targetState);
            w.notify(w.countries[winner].name + " تضم «" + s.name + "» بعد الحرب", winner, war.targetState, 4);
        }
        w.notify("انتهت الحرب: " + war.name, -1, -1, 4);
        return;
    }
}

// تطور الحرب: القوة العسكرية + الاستيلاء على الولاية المستهدفة
inline void tickWarsMonthly(World& w) {
    for (War& war : w.wars) {
        if (!war.active) continue;
        double atk = 0, def = 0;
        for (int a : war.attackers) atk += w.countries[a].armyStrength * w.rng.range(0.85f, 1.15f);
        for (int d : war.defenders) def += w.countries[d].armyStrength * w.rng.range(0.85f, 1.15f);
        war.score += (float)((atk - def) * 0.0008 + w.rng.range(-1.5f, 1.5f));
        if (war.targetState >= 0 && war.targetState < (int)w.states.size()) {
            State& s = w.states[war.targetState];
            if (!war.attackers.empty()) {
                s.occupied = atk > def * 1.2;
                s.occupier = s.occupied ? war.attackers[0] : -1;
                if (s.occupied) war.score += 1.6f;
            }
        }
        if (war.score >= 35.f) makePeace(w, war.id, true);
        else if (war.score <= -35.f) makePeace(w, war.id, false);
    }
}

inline void tickRelationsMonthly(World& w) {
    int C = (int)w.countries.size();
    for (int a = 0; a < C; ++a)
        for (int b = a + 1; b < C; ++b) {
            int r = w.relations[a][b];
            int drift = r > 0 ? -1 : (r < 0 ? 1 : 0);
            if (w.rng.chance(0.08f)) drift += w.rng.irange(-2, 2);
            w.relations[a][b] = w.relations[b][a] = (i16)clampi(r + drift, -200, 200);
        }
    for (const Alliance& al : w.alliances) {
        if (!al.active) continue;
        for (size_t i = 0; i < al.members.size(); ++i)
            for (size_t j = i + 1; j < al.members.size(); ++j)
                w.addRelation(al.members[i], al.members[j], 1);
    }
}

inline void tickDiplomacyMonthly(World& w) {
    tickRelationsMonthly(w);
    tickWarsMonthly(w);
}

}  // namespace dip
}  // namespace gs
