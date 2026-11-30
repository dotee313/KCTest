// =============================================================================
//  politics.hpp  -  منطق السياسة: القوانين، الشجرة السياسية، نظام الحكم،
//  جماعات المصالح، الشرعية والاستقرار، والابتكار.
// =============================================================================
#pragma once
#include "world.hpp"

namespace gs {
namespace pol {

inline const TreeNode& node(int i) { return politicalTree()[i]; }
inline const LawDef& law(int group, int opt) {
    const auto& g = lawGroups()[group];
    return g.options[clampi(opt, 0, (int)g.options.size() - 1)];
}

inline void ensureVectors(Country& c) {
    if (c.techDone.size() != techs().size()) c.techDone.assign(techs().size(), 0);
    if (c.treeDone.size() != politicalTree().size()) c.treeDone.assign(politicalTree().size(), 0);
}

// تعليم عقدة وكل متطلباتها كمنجزة
inline void grantNode(Country& c, int n) {
    if (n < 0) return;
    ensureVectors(c);
    if (c.treeDone[n]) return;
    c.treeDone[n] = 1;
    for (int p : node(n).prereq) grantNode(c, p);
}

inline void grantTech(Country& c, int t) {
    if (t < 0) return;
    ensureVectors(c);
    if (c.techDone[t]) return;
    c.techDone[t] = 1;
    int pre = techs()[t].prereq;
    if (pre >= 0) grantTech(c, pre);
}

inline int techCount(const Country& c) {
    int n = 0;
    for (char d : c.techDone) n += d ? 1 : 0;
    return n;
}
inline bool hasTech(const Country& c, int t) { return t >= 0 && t < (int)c.techDone.size() && c.techDone[t]; }
inline bool hasNode(const Country& c, int n) { return n < 0 || (n < (int)c.treeDone.size() && c.treeDone[n]); }

inline int techLevel(const Country& c) {
    int n = techCount(c);
    return n < 6 ? 0 : (n < 14 ? 1 : (n < 22 ? 2 : (n < 28 ? 3 : 4)));
}

// ----------------------------------------------------------------------------
//  حساب مجموع المعدِّلات
// ----------------------------------------------------------------------------
inline Mods computeMods(const Country& c) {
    Mods m;
    m += kGovs[c.gov].fx;
    for (int g = 0; g < LG_COUNT; ++g) m += law(g, c.laws[g]).fx;
    for (int i = 0; i < (int)c.treeDone.size(); ++i) if (c.treeDone[i]) m += node(i).fx;
    for (int i = 0; i < (int)c.techDone.size(); ++i) if (c.techDone[i]) m += techs()[i].fx;
    // أثر مستوى الضرائب والإنفاق
    m[MK_STABILITY] += (2 - c.taxLevel) * 1.0f;
    m[MK_TAX] += (c.taxLevel - 2) * 0.10f;
    m[MK_MILITARY] += (c.militarySpend - 2) * 0.06f;
    m[MK_LITERACY] += (c.eduSpend - 2) * 0.01f;
    return m;
}

// ----------------------------------------------------------------------------
//  موقف الجماعة من قانون
// ----------------------------------------------------------------------------
inline float igLawAttitude(int ig, const LawDef& l) {
    float dist = 0;
    for (int a = 0; a < AX_COUNT; ++a) dist += std::fabs((float)l.axes[a] - (float)kIgIdeal[ig][a]);
    return clampf((4.f - dist) / 4.f, -1.f, 1.f);
}

inline float igApprovalFromLaws(const Country& c, int ig) {
    float s = 0;
    for (int g = 0; g < LG_COUNT; ++g) s += igLawAttitude(ig, law(g, c.laws[g]));
    return s / LG_COUNT * 100.f;
}

// ----------------------------------------------------------------------------
//  جماعات المصالح
// ----------------------------------------------------------------------------
inline void updateInterestGroups(World& w, Country& c) {
    std::array<double, IG_COUNT> pw;
    pw.fill(0.0);
    double sol = 0, pop = 0;
    for (int sid : c.states) {
        for (const Pop& p : w.states[sid].pops) {
            const ProfDef& pd = kProfs[p.prof];
            pw[pd.ig] += p.size * pd.voteWeight * (0.4 + p.wealth * 0.3);
            sol += p.wealth * p.size;
            pop += p.size;
        }
    }
    double tot = 0;
    for (double v : pw) tot += v;
    float avgSol = pop > 0 ? (float)(sol / pop) : 1.f;
    for (int i = 0; i < IG_COUNT; ++i) {
        float popShare = tot > 0 ? (float)(pw[i] / tot) : 0.125f;
        c.igPower[i] = 0.5f * kGovs[c.gov].igPower[i] + 0.5f * popShare;
        float app = igApprovalFromLaws(c, i) + (avgSol - 2.5f) * 6.f + (c.stability - 50.f) * 0.2f;
        if (i == IG_MILITARY && c.militarySpend >= 3) app += 8.f;
        if (i == IG_MERCHANT && c.tariffLevel <= 1) app += 6.f;
        if (i == IG_PEASANT && c.taxLevel >= 3) app -= 10.f;
        c.igApproval[i] = lerpf(c.igApproval[i], clampf(app, -100.f, 100.f), 0.35f);
    }
    float nrm = 0;
    for (float v : c.igPower) nrm += v;
    if (nrm > 0) for (float& v : c.igPower) v /= nrm;
}

inline float weightedApproval(const Country& c) {
    float s = 0;
    for (int i = 0; i < IG_COUNT; ++i) s += c.igApproval[i] * c.igPower[i];
    return s;
}

// ----------------------------------------------------------------------------
//  تغيير قانون
// ----------------------------------------------------------------------------
inline float lawChangeCost(const Country& c, int group, int opt) {
    int delta = std::abs(opt - c.laws[group]);
    return 25.f + 20.f * delta;
}

inline const char* lawBlockReason(const Country& c, int group, int opt) {
    const auto& g = lawGroups()[group];
    if (opt < 0 || opt >= (int)g.options.size()) return "خيار غير صالح";
    if (opt == c.laws[group]) return "مفعّل حالياً";
    const LawDef& l = g.options[opt];
    if (!hasNode(c, l.reqNode)) return "يتطلب عقدة سياسية";
    if (group == LG_SUFFRAGE && opt > kGovs[c.gov].maxSuffrage) return "يمنعه نظام الحكم";
    if (c.authority < lawChangeCost(c, group, opt)) return "سلطة غير كافية";
    return nullptr;
}

inline bool enactLaw(World& w, Country& c, int group, int opt) {
    if (lawBlockReason(c, group, opt)) return false;
    c.authority -= lawChangeCost(c, group, opt);
    c.laws[group] = opt;
    c.mods = computeMods(c);
    updateInterestGroups(w, c);
    c.stability = clampf(c.stability - 3.f, 0.f, 100.f);
    w.notify(c.name + ": سُنَّ قانون جديد في «" + lawGroups()[group].name + "»: " + lawGroups()[group].options[opt].name, c.id, -1, 3);
    return true;
}

// ----------------------------------------------------------------------------
//  الشجرة السياسية
// ----------------------------------------------------------------------------
inline const char* nodeBlockReason(const Country& c, int n) {
    if (n < 0 || n >= (int)politicalTree().size()) return "عقدة غير صالحة";
    if (c.treeDone.size() > (size_t)n && c.treeDone[n]) return "منجزة";
    for (int p : node(n).prereq) if (!hasNode(c, p)) return "تتطلب عقدة سابقة";
    if (c.authority < node(n).cost) return "سلطة غير كافية";
    return nullptr;
}

inline bool researchNode(World& w, Country& c, int n) {
    if (nodeBlockReason(c, n)) return false;
    c.authority -= node(n).cost;
    c.treeDone[n] = 1;
    c.mods = computeMods(c);
    c.legitimacy = clampf(c.legitimacy + 1.f, 0.f, 100.f);
    w.notify(c.name + " أنجزت: " + node(n).name, c.id, -1, 3);
    return true;
}

// ----------------------------------------------------------------------------
//  تغيير نظام الحكم
// ----------------------------------------------------------------------------
inline const char* govBlockReason(const Country& c, int gov) {
    if (gov == c.gov) return "النظام الحالي";
    if (!hasNode(c, kGovs[gov].reqNode)) return "يتطلب عقدة سياسية";
    if (c.authority < 120.f) return "تتطلب ١٢٠ سلطة";
    if (c.legitimacy < 30.f) return "الشرعية متدنية";
    return nullptr;
}

inline bool changeGovernment(World& w, Country& c, int gov) {
    if (govBlockReason(c, gov)) return false;
    c.authority -= 120.f;
    c.gov = gov;
    // القوانين التي تتجاوز سقف النظام الجديد تُخفض
    if (c.laws[LG_SUFFRAGE] > kGovs[gov].maxSuffrage) c.laws[LG_SUFFRAGE] = kGovs[gov].maxSuffrage;
    c.stability = clampf(c.stability - 15.f, 0.f, 100.f);
    c.legitimacy = clampf(c.legitimacy - 10.f, 0.f, 100.f);
    c.mods = computeMods(c);
    updateInterestGroups(w, c);
    c.ruler = std::string(kGovs[gov].rulerTitle) + " " + rulerGivenName(c.culture, w.rng);
    std::string pref = kGovs[gov].prefix;
    w.notify(c.name + " غيّرت نظام حكمها إلى «" + kGovs[gov].name + "»", c.id, -1, 3);
    w.politicalVersion++;
    return true;
}

// ----------------------------------------------------------------------------
//  الابتكار
// ----------------------------------------------------------------------------
inline const char* techBlockReason(const Country& c, int t) {
    if (t < 0 || t >= (int)techs().size()) return "غير صالح";
    if (hasTech(c, t)) return "منجز";
    int pre = techs()[t].prereq;
    if (pre >= 0 && !hasTech(c, pre)) return "يتطلب ابتكاراً سابقاً";
    int era = techs()[t].era;
    int lvl = techLevel(c);
    if (era > lvl + 2) return "عصر متقدم جداً";
    return nullptr;
}

inline bool startResearch(Country& c, int t) {
    if (techBlockReason(c, t)) return false;
    c.researching = t;
    c.researchProgress = 0;
    return true;
}

inline int bestTechToResearch(const Country& c, Rng& r) {
    std::vector<int> cands;
    for (int i = 0; i < (int)techs().size(); ++i) if (!techBlockReason(c, i)) cands.push_back(i);
    if (cands.empty()) return -1;
    std::sort(cands.begin(), cands.end(), [&](int a, int b) { return techs()[a].cost < techs()[b].cost; });
    int k = std::min<int>(3, (int)cands.size());
    return cands[r.irange(0, k - 1)];
}

// ----------------------------------------------------------------------------
//  دورة السياسة الشهرية
// ----------------------------------------------------------------------------
inline void tickPoliticsMonthly(World& w) {
    for (Country& c : w.countries) {
        if (!c.alive) continue;
        ensureVectors(c);
        c.mods = computeMods(c);
        updateInterestGroups(w, c);
        // السلطة
        float aGain = 1.2f + c.bureaucracy * 0.04f + c.mods[MK_AUTHORITY] + kGovs[c.gov].baseAuthority * 0.05f;
        c.authority = clampf(c.authority + aGain, 0.f, 600.f);
        // الشرعية: مقاربة الموافقة المرجحة
        float target = clampf(50.f + weightedApproval(c) * 0.4f + c.mods[MK_LEGIT] + c.prestige * 0.05f, 0.f, 100.f);
        c.legitimacy = lerpf(c.legitimacy, target, 0.08f);
        float stTarget = clampf(c.legitimacy * 0.7f + 20.f + c.mods[MK_STABILITY] * 2.f - (w.isAtWar(c.id) ? 8.f : 0.f), 0.f, 100.f);
        c.stability = lerpf(c.stability, stTarget, 0.10f);
        // هيبة تنمو مع الحجم الاقتصادي
        c.prestige = clampf(c.prestige * 0.998f + (float)std::log10(std::max(10.0, c.gdp)) * 0.02f + c.mods[MK_PRESTIGE] * 0.1f, 0.f, 999.f);
        // نقاط الابتكار
        float rp = 1.0f + c.literacy * 8.f + c.mods[MK_RESEARCH] * 10.f;
        c.innovation += rp;
        if (c.researching >= 0) {
            c.researchProgress += rp + c.innovation * 0.0f;
            const TechDef& td = techs()[c.researching];
            if (c.researchProgress >= td.cost) {
                c.techDone[c.researching] = 1;
                w.notify(c.name + " أنجزت ابتكار «" + td.name + "»", c.id, -1, 3);
                c.researching = -1;
                c.researchProgress = 0;
                c.mods = computeMods(c);
            }
        }
    }
}

// ----------------------------------------------------------------------------
//  ملخص نص لمعدّل
// ----------------------------------------------------------------------------
inline std::string modsText(const Mods& m, int maxLines = 8) {
    std::string s;
    int n = 0;
    for (int i = 0; i < MK_COUNT && n < maxLines; ++i) {
        if (std::fabs(m[i]) < 1e-4f) continue;
        bool pct = !(i == MK_STABILITY || i == MK_LEGIT || i == MK_AUTHORITY || i == MK_PRESTIGE);
        std::string v = pct ? ar::signedNum(m[i] * 100.f, 0) + "٪" : ar::signedNum(m[i], 1);
        s += std::string(kModNames[i]) + ": " + v + "\n";
        ++n;
    }
    return s;
}

}  // namespace pol
}  // namespace gs
