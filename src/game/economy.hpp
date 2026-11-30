// =============================================================================
//  economy.hpp  -  الاقتصاد: الإنتاج، السكان، الأسواق والأسعار، التجارة بين
//  الأسواق، الاستثمار المحلي والأجنبي، المالية العامة، والبناء.
// =============================================================================
#pragma once
#include "politics.hpp"

namespace gs {
namespace eco {

inline const BuildingDef& bdef(int id) { return buildings()[id]; }

inline int stateTech(const World& w, const State& s) {
    if (s.owner < 0) return 0;
    return pol::techLevel(w.countries[s.owner]);
}

inline float totalLevels(const State& s, int def) {
    float n = 0;
    for (const Building& b : s.buildings) if (b.def == def) n += b.level + b.queued;
    return n;
}

inline Building* findBuilding(State& s, int def, int owner) {
    for (Building& b : s.buildings) if (b.def == def && b.owner == owner) return &b;
    return nullptr;
}

// المستويات الإضافية الممكنة لمبنى في ولاية
inline float freeCapacity(const World& w, const State& s, int defId) {
    const BuildingDef& d = bdef(defId);
    float cap = 1e6f;
    if (d.deposit >= 0) {
        float used = 0;
        for (const Building& b : s.buildings) {
            const BuildingDef& o = bdef(b.def);
            if (o.deposit == d.deposit) used += b.level + b.queued;
        }
        cap = std::min(cap, s.deposits[d.deposit] - used);
    }
    if (d.arable) {
        float used = 0;
        for (const Building& b : s.buildings) if (bdef(b.def).arable) used += b.level + b.queued;
        cap = std::min(cap, s.arable - used);
    }
    if (d.coastal && !s.coastal) cap = 0;
    if (d.cat == BC_INDUSTRY || d.cat == BC_SERVICE || d.cat == BC_TRADE || d.cat == BC_CULTURE ||
        d.cat == BC_GOV || d.cat == BC_MILITARY || d.cat == BC_INFRA) {
        float used = 0;
        for (const Building& b : s.buildings) if (b.def == defId) used += b.level + b.queued;
        float lim = (float)(s.popTotal / 9000.0);
        if (d.cat == BC_TRADE) lim = s.coastal ? 8.f + (float)(s.popTotal / 30000.0) : 0.f;
        if (d.cat == BC_INFRA) lim = (float)(s.popTotal / 20000.0) + 2.f;
        if (d.cat == BC_GOV) lim = 4.f + (float)(s.popTotal / 40000.0);
        if (d.cat == BC_CULTURE) lim = 3.f + (float)(s.popTotal / 50000.0);
        cap = std::min(cap, lim - used);
    }
    if (s.owner >= 0) {
        if (d.minTech > stateTech(w, s)) cap = 0;
    } else if (d.cat != BC_AGRI && d.cat != BC_MINE) cap = 0;
    return cap;
}

inline double buildCost(const World& w, const State& s, int defId) {
    const BuildingDef& d = bdef(defId);
    double mult = 1.0;
    if (s.owner >= 0) mult *= std::max(0.5, 1.0 - w.countries[s.owner].mods[MK_CONSTRUCT]);
    return d.cost * 16.0 * mult;
}

// ----------------------------------------------------------------------------
//  الأسعار والأسواق
// ----------------------------------------------------------------------------
inline void initMarketPrices(Market& m) {
    for (int g = 0; g < G_COUNT; ++g) {
        m.price[g] = kGoods[g].basePrice;
        m.stock[g] = 20.f;
    }
}

inline void rebuildMarketMembership(World& w) {
    for (Market& m : w.markets) m.states.clear();
    for (State& s : w.states) {
        if (s.market < 0) continue;
        w.markets[s.market].states.push_back(s.id);
    }
    for (Market& m : w.markets) {
        m.owner = m.centerState >= 0 ? w.states[m.centerState].owner : -1;
    }
}

inline void updateTradeCapacity(World& w, Market& m) {
    float cap = 15.f;
    for (int sid : m.states) {
        const State& s = w.states[sid];
        for (const Building& b : s.buildings) {
            const BuildingDef& d = bdef(b.def);
            if (d.cat == BC_TRADE || d.cat == BC_INFRA) cap += d.special * b.level * (b.owner < 0 ? 1.f : 0.8f);
        }
    }
    if (m.owner >= 0) cap *= 1.f + w.countries[m.owner].mods[MK_TRADE];
    m.tradeCapacity = cap;
}

// ----------------------------------------------------------------------------
//  السكان
// ----------------------------------------------------------------------------
inline void recomputeStatePop(State& s) {
    double tot = 0, sol = 0, lit = 0;
    for (const Pop& p : s.pops) {
        tot += p.size;
        sol += p.size * p.wealth;
        lit += p.size * p.literacy;
    }
    s.popTotal = tot;
    s.sol = tot > 0 ? (float)(sol / tot) : 1.f;
    s.literacy = tot > 0 ? (float)(lit / tot) : 0.f;
}

inline void recomputeAllStatePop(World& w) {
    for (State& s : w.states) recomputeStatePop(s);
}

inline Pop* findPop(State& s, int culture, int religion, int prof) {
    for (Pop& p : s.pops)
        if (p.culture == culture && p.religion == religion && p.prof == prof) return &p;
    return nullptr;
}

inline void addPop(State& s, int culture, int religion, int prof, float size, bool native = false) {
    if (size <= 0) return;
    if (Pop* p = findPop(s, culture, religion, prof)) { p->size += size; return; }
    Pop np;
    np.culture = culture; np.religion = religion; np.prof = prof; np.size = size; np.native = native;
    np.wealth = clampf(0.5f + kProfs[prof].wage * 0.45f, 0.5f, 4.5f);
    np.literacy = kProfs[prof].literacy * 0.6f;
    s.pops.push_back(np);
}

// ----------------------------------------------------------------------------
//  إنشاء أبنية البداية في ولاية
// ----------------------------------------------------------------------------
inline void addInitial(World& w, State& s, int def, float levels, int owner = -1) {
    float cap = freeCapacity(w, s, def);
    int lv = (int)std::floor(std::min(levels, cap) + w.rng.f() * 0.99f);
    if (lv <= 0) return;
    if (Building* b = findBuilding(s, def, owner)) { b->level += lv; return; }
    Building b;
    b.def = def; b.level = lv; b.owner = owner;
    s.buildings.push_back(b);
}

inline void seedStateBuildings(World& w, State& s) {
    float avgT = 0, avgM = 0;
    for (int p : s.provinces) { avgT += w.provinces[p].temperature; avgM += w.provinces[p].moisture; }
    float n = (float)std::max<size_t>(1, s.provinces.size());
    avgT /= n; avgM /= n;
    bool tropical = avgT > 0.62f && avgM > 0.45f;
    bool dry = avgM < 0.35f;
    float A = s.arable;
    bool hills = false;
    for (int p : s.provinces) {
        Terrain t = w.provinces[p].terrain;
        if (t == Terrain::Hills || t == Terrain::Highland || t == Terrain::Steppe || t == Terrain::Grassland) hills = true;
    }
    float dev = s.native ? 0.4f : 1.0f;
    addInitial(w, s, B_WHEAT, A * (tropical ? 0.12f : 0.30f) * dev);
    addInitial(w, s, B_RICE, A * (tropical ? 0.30f : (avgM > 0.6f ? 0.12f : 0.02f)) * dev);
    addInitial(w, s, B_VEG, A * 0.10f * dev);
    addInitial(w, s, B_ORCHARD, A * (dry ? 0.04f : 0.08f) * dev);
    addInitial(w, s, B_RANCH, A * 0.12f * dev);
    if (hills) addInitial(w, s, B_SHEEP, A * 0.10f * dev);
    addInitial(w, s, B_STUD, s.deposits[G_HORSES] * 0.5f);
    addInitial(w, s, B_COTTON, s.deposits[G_COTTON] * 0.45f * dev);
    addInitial(w, s, B_SUGAR, s.deposits[G_SUGAR] * 0.45f * dev);
    addInitial(w, s, B_TEA, s.deposits[G_TEA] * 0.45f * dev);
    addInitial(w, s, B_COFFEE, s.deposits[G_COFFEE] * 0.45f * dev);
    addInitial(w, s, B_TOBACCO, s.deposits[G_TOBACCO] * 0.45f * dev);
    addInitial(w, s, B_SILK, s.deposits[G_SILK] * 0.45f * dev);
    addInitial(w, s, B_DYE, s.deposits[G_DYE] * 0.4f * dev);
    addInitial(w, s, B_FLAX, s.deposits[G_FLAX] * 0.45f * dev);
    addInitial(w, s, B_SPICE, s.deposits[G_SPICE] * 0.45f * dev);
    addInitial(w, s, B_LOGGING, s.deposits[G_TIMBER] * 0.40f);
    addInitial(w, s, B_FISHERY, s.deposits[G_FISH] * 0.50f);
    if (s.native) {
        addInitial(w, s, B_TEMPLE, 1);
        return;
    }
    addInitial(w, s, B_IRON_MINE, s.deposits[G_IRON] * 0.40f);
    addInitial(w, s, B_COAL_MINE, s.deposits[G_COAL] * 0.40f);
    addInitial(w, s, B_COPPER_MINE, s.deposits[G_COPPER] * 0.40f);
    addInitial(w, s, B_LEAD_MINE, s.deposits[G_LEAD] * 0.40f);
    addInitial(w, s, B_GOLD_MINE, s.deposits[G_GOLD] * 0.45f);
    addInitial(w, s, B_SILVER_MINE, s.deposits[G_SILVER] * 0.45f);
    addInitial(w, s, B_QUARRY, s.deposits[G_STONE] * 0.35f);
    addInitial(w, s, B_SALTERN, s.deposits[G_SALT] * 0.40f);
    float u = (float)(s.popTotal / 80000.0);
    addInitial(w, s, B_TEXTILE, u * 1.2f);
    addInitial(w, s, B_CLOTHES, u * 0.9f);
    addInitial(w, s, B_FURNITURE, u * 0.5f);
    addInitial(w, s, B_TOOLS, u * 0.8f);
    addInitial(w, s, B_POTTERY, u * 0.6f);
    addInitial(w, s, B_GLASS, u * 0.3f);
    addInitial(w, s, B_PAPER, u * 0.3f);
    addInitial(w, s, B_GUNPOWDER, u * 0.3f);
    addInitial(w, s, B_ARMS, u * 0.25f);
    addInitial(w, s, B_AMMO, u * 0.25f);
    addInitial(w, s, B_MARKET, u * 1.5f);
    addInitial(w, s, B_TEMPLE, u * 1.2f);
    addInitial(w, s, B_BARRACKS, u * 1.0f);
    addInitial(w, s, B_ADMIN, 1.f + u * 0.3f);
    if (s.coastal) {
        addInitial(w, s, B_PORT, 2.f + u * 0.4f);
        addInitial(w, s, B_SHIPYARD, u * 0.3f);
    }
    if (s.deposits[G_IRON] > 3 && s.deposits[G_COAL] > 3) addInitial(w, s, B_STEELWORKS, 1.f);
    addInitial(w, s, B_LUXURY, u * 0.15f);
}

// ----------------------------------------------------------------------------
//  تهيئة الاقتصاد للعالم بأكمله
// ----------------------------------------------------------------------------
inline void seedWorldEconomy(World& w) {
    for (State& s : w.states) {
        recomputeStatePop(s);
        s.buildings.clear();
        seedStateBuildings(w, s);
        // مدينة العاصمة: جامعة ومصرف
        if (s.owner >= 0 && w.countries[s.owner].capital == s.id) {
            addInitial(w, s, B_UNIVERSITY, 1.f);
            addInitial(w, s, B_BANK, 1.f);
            addInitial(w, s, B_ADMIN, 2.f);
        }
    }
    for (Market& m : w.markets) initMarketPrices(m);
    rebuildMarketMembership(w);
}

// ----------------------------------------------------------------------------
//  الدورة الاقتصادية الشهرية لسوق
// ----------------------------------------------------------------------------
struct StateWork {
    std::array<float, P_COUNT> avail;
    std::array<float, P_COUNT> demand;
    std::array<float, P_COUNT> factor;
};

inline void tickMarket(World& w, Market& m) {
    if (m.states.empty()) return;
    m.supply.fill(0.f);
    m.demand.fill(0.f);
    m.imports.fill(0.f);
    m.exports.fill(0.f);
    updateTradeCapacity(w, m);
    m.tradeUsed = 0;

    // --- التوظيف
    std::vector<StateWork> work(m.states.size());
    for (size_t i = 0; i < m.states.size(); ++i) {
        State& s = w.states[m.states[i]];
        recomputeStatePop(s);
        StateWork& sw = work[i];
        sw.avail.fill(0.f); sw.demand.fill(0.f); sw.factor.fill(1.f);
        for (const Pop& p : s.pops) sw.avail[p.prof] += p.size;
        for (const Building& b : s.buildings) sw.demand[bdef(b.def).prof] += (float)b.level * bdef(b.def).jobs;
        for (int pr = 0; pr < P_COUNT; ++pr)
            sw.factor[pr] = sw.demand[pr] > 0 ? std::min(1.f, sw.avail[pr] / sw.demand[pr]) : 1.f;
        // بنية تحتية
        float used = 0;
        float infra = 8.f;
        for (const Building& b : s.buildings) {
            used += b.level * 0.6f;
            if (bdef(b.def).cat == BC_INFRA) infra += b.level * bdef(b.def).special;
        }
        if (s.owner >= 0) infra *= 1.f + w.countries[s.owner].mods[MK_INFRA];
        s.infra = infra; s.infraUsed = used;
    }

    // --- ترتيب المباني: الأقل رقماً أولاً (المواد الخام ثم الصناعة)
    struct Ref { int si; int bi; int def; };
    std::vector<Ref> order;
    for (size_t i = 0; i < m.states.size(); ++i) {
        State& s = w.states[m.states[i]];
        for (int b = 0; b < (int)s.buildings.size(); ++b) order.push_back({(int)i, b, s.buildings[b].def});
    }
    std::stable_sort(order.begin(), order.end(), [](const Ref& a, const Ref& b) { return a.def < b.def; });

    for (const Ref& r : order) {
        State& s = w.states[m.states[r.si]];
        Building& b = s.buildings[r.bi];
        const BuildingDef& d = bdef(b.def);
        StateWork& sw = work[r.si];
        float outMod = 1.f;
        if (s.owner >= 0) outMod += w.countries[s.owner].mods[MK_OUTPUT];
        float infraF = clampf(s.infra / std::max(1.f, s.infraUsed), 0.55f, 1.15f);
        float empl = sw.factor[d.prof];
        b.employed = b.level * d.jobs * empl;
        // الحاجة إلى المدخلات
        float sat = 1.f;
        for (const GoodAmt& in : d.in) {
            float need = in.amt * b.level;
            m.demand[in.good] += need;
            if (need > 0) sat = std::min(sat, m.stock[in.good] / need);
        }
        sat = clampf(sat, 0.f, 1.f);
        float thr = sat * empl * infraF * outMod;
        b.efficiency = thr;
        double cost = 0, rev = 0;
        for (const GoodAmt& in : d.in) {
            float used = in.amt * b.level * sat;
            m.stock[in.good] = std::max(0.f, m.stock[in.good] - used);
            cost += used * m.price[in.good];
        }
        for (const GoodAmt& o : d.out) {
            float prod = o.amt * b.level * thr;
            m.stock[o.good] += prod;
            m.supply[o.good] += prod;
            rev += prod * m.price[o.good];
        }
        double wages = b.employed * 0.0012 * kProfs[d.prof].wage * (1.0 + (s.owner >= 0 ? w.countries[s.owner].mods[MK_WAGE] : 0.0));
        b.revenue = rev; b.cost = cost + wages;
        b.profit = rev - cost - wages;
        // الدخل إلى السكان العاملين
        if (b.employed > 0) {
            float totalProf = std::max(1.f, sw.avail[d.prof]);
            for (Pop& p : s.pops) if (p.prof == d.prof) p.income += wages * (p.size / totalProf);
        }
        // أرباح الملاك: رأسماليون ونبلاء محليون
        if (b.profit > 0) {
            for (Pop& p : s.pops) if (p.prof == P_CAPITALIST || p.prof == P_ARISTO) p.income += b.profit * 0.05 * (p.size / std::max(1.0, s.popTotal * 0.01));
        }
        s.gdp += rev;
    }

    // --- استهلاك السكان
    for (size_t i = 0; i < m.states.size(); ++i) {
        State& s = w.states[m.states[i]];
        for (Pop& p : s.pops) {
            float k = p.size / 1000.f;
            int tier = clampi((int)p.wealth, 0, 4);
            float subs = (p.prof == P_PEASANT || p.native) ? 0.45f : 0.f;
            float foodWanted = k * FOOD_PER_K * (0.75f + 0.08f * tier) * (1.f - subs);
            float foodGot = 0;
            // توزيع الطلب على سلع الغذاء
            for (int f = 0; f < NUM_FOOD; ++f) m.demand[kFood[f].good] += foodWanted * kFood[f].w;
            float remaining = foodWanted;
            for (int pass = 0; pass < 2 && remaining > 1e-4f; ++pass) {
                float totalW = 0;
                for (int f = 0; f < NUM_FOOD; ++f) if (m.stock[kFood[f].good] > 0.01f) totalW += kFood[f].w;
                if (totalW <= 0) break;
                float want = remaining;
                for (int f = 0; f < NUM_FOOD; ++f) {
                    int g = kFood[f].good;
                    if (m.stock[g] <= 0.01f) continue;
                    float take = std::min(m.stock[g], want * kFood[f].w / totalW);
                    m.stock[g] -= take;
                    foodGot += take;
                    remaining -= take;
                }
            }
            float foodSat = foodWanted > 0 ? clampf(foodGot / foodWanted, 0.f, 1.f) : 1.f;
            float needSum = 0, needGot = 0;
            for (int n = 0; n < NUM_NEEDS; ++n) {
                const NeedDef& nd = kNeeds[n];
                if (tier < nd.minWealth) continue;
                float want = k * nd.perK;
                m.demand[nd.good] += want;
                float take = std::min(m.stock[nd.good], want);
                m.stock[nd.good] -= take;
                needSum += want;
                needGot += take;
            }
            float otherSat = needSum > 0 ? needGot / needSum : 1.f;
            float sat = 0.6f * foodSat + 0.4f * otherSat;
            float wageMul = 1.f + (s.owner >= 0 ? w.countries[s.owner].mods[MK_WAGE] : 0.f);
            float emp = 1.f;
            if (p.prof != P_PEASANT && p.prof != P_ARISTO && p.prof != P_CAPITALIST) {
                // عمالة غير موظفة تقلل الازدهار
                float dem = 0;
                for (const Building& b : s.buildings) if (bdef(b.def).prof == p.prof) dem += b.level * bdef(b.def).jobs;
                emp = clampf(dem / std::max(1.f, p.size), 0.35f, 1.f);
            }
            float target = clampf(kProfs[p.prof].wage * 0.85f * (0.35f + 0.65f * sat) * wageMul * (0.6f + 0.4f * emp), 0.2f, 5.f);
            p.wealth += (target - p.wealth) * 0.08f;
            // نمو السكان
            float rate = 0.0005f + (sat - 0.65f) * 0.003f;
            if (s.owner >= 0) rate += w.countries[s.owner].mods[MK_POPGROWTH] / 12.f;
            if (foodSat < 0.5f) rate -= 0.004f;
            p.size = std::max(10.f, p.size * (1.f + rate));
            // الراديكالية
            float rad = p.radical;
            rad += (sat < 0.6f ? 0.8f : -0.5f) + (p.wealth < 1.0f ? 0.4f : -0.1f);
            if (s.owner >= 0) rad += w.countries[s.owner].mods[MK_RADICAL] * 3.f + (50.f - w.countries[s.owner].stability) * 0.02f;
            p.radical = clampf(rad, 0.f, 100.f);
            p.income = 0;
        }
        recomputeStatePop(s);
        // أنماط التوظيف: تحويل فلاحين إلى عمال حسب الطلب
        float needL = 0, haveL = 0;
        for (const Building& b : s.buildings) {
            int pr = bdef(b.def).prof;
            if (pr == P_LABORER) needL += b.level * bdef(b.def).jobs;
        }
        for (const Pop& p : s.pops) if (p.prof == P_LABORER) haveL += p.size;
        if (needL > haveL * 1.1f && !s.native) {
            for (Pop& p : s.pops) {
                if (p.prof == P_PEASANT && p.size > 200) {
                    float mv = std::min(p.size * 0.004f, needL - haveL);
                    p.size -= mv;
                    addPop(s, p.culture, p.religion, P_LABORER, mv);
                    break;
                }
            }
        }
        float needA = 0, haveA = 0;
        for (const Building& b : s.buildings) if (bdef(b.def).prof == P_ARTISAN) needA += b.level * bdef(b.def).jobs;
        for (const Pop& p : s.pops) if (p.prof == P_ARTISAN) haveA += p.size;
        if (needA > haveA * 1.1f && !s.native) {
            for (Pop& p : s.pops) {
                if (p.prof == P_PEASANT && p.size > 200) {
                    float mv = std::min(p.size * 0.003f, needA - haveA);
                    p.size -= mv;
                    addPop(s, p.culture, p.religion, P_ARTISAN, mv);
                    break;
                }
            }
        }
        // التعليم
        float uni = 0;
        for (const Building& b : s.buildings) if (b.def == B_UNIVERSITY) uni += b.level;
        float lit = 0.0003f + uni * 0.0004f;
        if (s.owner >= 0) lit += w.countries[s.owner].mods[MK_LITERACY] * 0.02f;
        for (Pop& p : s.pops) p.literacy = clampf(p.literacy + lit, 0.f, 1.f);
    }

    // --- تحديث الأسعار
    for (int g = 0; g < G_COUNT; ++g) {
        if (!kGoods[g].tradable && g != G_SERVICES) continue;
        float sup = m.supply[g] + m.stock[g] * 0.2f;
        float dem = m.demand[g];
        float ratio = (dem + 2.f) / (sup + 2.f);
        float target = kGoods[g].basePrice * clampf(std::pow(ratio, 0.65f), 0.35f, 3.5f);
        m.price[g] += (target - m.price[g]) * 0.25f;
        m.balance[g] = m.supply[g] - m.demand[g];
        // تلف المخزون
        m.stock[g] *= (kGoods[g].cat == GC_FOOD || g == G_SERVICES) ? 0.80f : 0.93f;
    }
    float prosp = 0;
    for (int sid : m.states) prosp += w.states[sid].sol;
    m.prosperity = prosp / std::max<size_t>(1, m.states.size());
}

// ----------------------------------------------------------------------------
//  التجارة بين الأسواق
// ----------------------------------------------------------------------------
inline bool marketsConnected(const World& w, const Market& a, const Market& b) {
    if (a.id == b.id || a.centerState < 0 || b.centerState < 0) return false;
    const State& sa = w.states[a.centerState];
    const State& sb = w.states[b.centerState];
    if (sa.owner >= 0 && sb.owner >= 0) {
        if (w.atWar(sa.owner, sb.owner)) return false;
        if (w.hasFlag(sa.owner, sb.owner, DF_EMBARGO)) return false;
    }
    bool sameLand = !w.stateLandmass.empty() && w.stateLandmass[sa.id] == w.stateLandmass[sb.id];
    float d = sa.center.dist(sb.center);
    float lim = (float)std::max(w.W, w.H) * 0.55f;
    if (sameLand) return d < lim * 0.55f;
    return sa.coastal && sb.coastal && d < lim;
}

inline double tariffRate(const World& w, int country) {
    if (country < 0) return 0.0;
    const Country& c = w.countries[country];
    return (0.03 * c.tariffLevel) * (1.0 + c.mods[MK_TARIFF]);
}

// ينشئ مسارات تلقائية للمراجحة
inline void autoTrade(World& w) {
    w.routes.erase(std::remove_if(w.routes.begin(), w.routes.end(), [](const TradeRoute& r) { return r.autoRoute; }), w.routes.end());
    std::vector<int> active;
    for (const Market& m : w.markets) if (!m.states.empty() && m.centerState >= 0) active.push_back(m.id);
    std::vector<float> capLeft(w.markets.size(), 0.f);
    for (const Market& m : w.markets) {
        float used = 0;
        for (const TradeRoute& r : w.routes) if (r.from == m.id || r.to == m.id) used += r.volume * 0.2f;
        capLeft[m.id] = std::max(0.f, m.tradeCapacity - used);
    }
    for (int g = 0; g < G_COUNT; ++g) {
        if (!kGoods[g].tradable) continue;
        std::vector<int> byPrice = active;
        std::sort(byPrice.begin(), byPrice.end(), [&](int a, int b) { return w.markets[a].price[g] < w.markets[b].price[g]; });
        int tries = 0;
        for (size_t i = 0; i < byPrice.size() && tries < 40; ++i) {
            const Market& lo = w.markets[byPrice[i]];
            if (lo.stock[g] < 4.f) continue;
            for (size_t j = byPrice.size(); j-- > i + 1 && tries < 40;) {
                const Market& hi = w.markets[byPrice[j]];
                ++tries;
                float margin = hi.price[g] / std::max(1.f, lo.price[g]);
                if (margin < 1.18f) break;
                if (!marketsConnected(w, lo, hi)) continue;
                float vol = std::min(lo.stock[g] * 0.35f, std::max(0.f, hi.demand[g] - hi.supply[g]) + 3.f);
                vol = std::min(vol, std::min(capLeft[lo.id], capLeft[hi.id]) * 5.f);
                if (vol < 1.f) continue;
                TradeRoute r;
                r.id = w.nextRouteId++;
                r.from = lo.id; r.to = hi.id; r.good = g; r.volume = vol; r.target = vol;
                r.owner = hi.owner >= 0 ? hi.owner : lo.owner;
                r.autoRoute = true;
                w.routes.push_back(r);
                capLeft[lo.id] -= vol * 0.2f;
                capLeft[hi.id] -= vol * 0.2f;
                break;
            }
        }
    }
}

inline void executeTrade(World& w) {
    for (Country& c : w.countries) { c.tradeIncome = 0; c.tariffIncome = 0; c.importVol.fill(0.f); c.exportVol.fill(0.f); c.tradeUsed = 0; }
    for (TradeRoute& r : w.routes) {
        if (!r.active) continue;
        Market& a = w.markets[r.from];
        Market& b = w.markets[r.to];
        if (a.states.empty() || b.states.empty()) { r.profit = 0; continue; }
        float vol = std::min(r.target, a.stock[r.good] * 0.5f);
        float capA = a.tradeCapacity - a.tradeUsed, capB = b.tradeCapacity - b.tradeUsed;
        vol = std::min(vol, std::max(0.f, std::min(capA, capB)) * 5.f);
        if (vol <= 0.01f) { r.profit = 0; continue; }
        a.tradeUsed += vol * 0.2f;
        b.tradeUsed += vol * 0.2f;
        a.stock[r.good] -= vol;
        b.stock[r.good] += vol;
        a.exports[r.good] += vol;
        b.imports[r.good] += vol;
        float dist = w.states[a.centerState].center.dist(w.states[b.centerState].center);
        double transport = 0.0004 * dist * kGoods[r.good].basePrice;
        double gross = (b.price[r.good] - a.price[r.good] - transport) * vol;
        int impC = b.owner, expC = a.owner;
        double tar = impC >= 0 && expC != impC ? tariffRate(w, impC) * b.price[r.good] * vol : 0.0;
        double profit = gross - tar;
        r.profit = profit;
        if (r.owner >= 0 && profit > 0) {
            w.countries[r.owner].treasury += profit * 0.35;
            w.countries[r.owner].tradeIncome += profit * 0.35;
            w.countries[r.owner].tradeUsed += (int)(vol * 0.2f);
        }
        if (impC >= 0) {
            w.countries[impC].treasury += tar;
            w.countries[impC].tariffIncome += tar;
            w.countries[impC].importVol[r.good] += vol;
        }
        if (expC >= 0) {
            w.countries[expC].exportVol[r.good] += vol;
            if (impC >= 0 && expC != impC) w.addRelation(expC, impC, 0);
        }
    }
}

// ----------------------------------------------------------------------------
//  البناء والاستثمار
// ----------------------------------------------------------------------------
inline bool queueBuilding(World& w, State& s, int defId, int owner, double* payFrom) {
    float cap = freeCapacity(w, s, defId);
    if (cap < 1.f) return false;
    double cost = buildCost(w, s, defId);
    if (!payFrom || *payFrom < cost) return false;
    *payFrom -= cost;
    Building* b = findBuilding(s, defId, owner);
    if (!b) {
        Building nb;
        nb.def = defId; nb.level = 0; nb.owner = owner;
        s.buildings.push_back(nb);
        b = &s.buildings.back();
    }
    b->queued += 1;
    return true;
}

inline void tickConstruction(World& w, State& s) {
    float speed = 7.f;
    if (s.owner >= 0) speed *= 1.f + w.countries[s.owner].mods[MK_CONSTRUCT];
    for (Building& b : s.buildings) {
        if (b.queued <= 0) continue;
        b.built += speed;
        float need = bdef(b.def).cost;
        while (b.queued > 0 && b.built >= need) {
            b.built -= need;
            b.queued--;
            b.level++;
        }
        if (b.queued == 0) b.built = 0;
    }
    s.buildings.erase(std::remove_if(s.buildings.begin(), s.buildings.end(),
                      [](const Building& b) { return b.level <= 0 && b.queued <= 0; }), s.buildings.end());
}

// أفضل مبنى ربحية لولاية بحسب أسعار سوقها
inline int bestBuildingFor(const World& w, const State& s, const Market& m, double* expProfit) {
    int best = -1;
    double bp = 0;
    for (int d = 0; d < B_COUNT; ++d) {
        const BuildingDef& bd = bdef(d);
        if (bd.out.empty()) continue;
        if (freeCapacity(w, s, d) < 1.f) continue;
        double rev = 0, cost = 0;
        for (const GoodAmt& o : bd.out) rev += o.amt * m.price[o.good];
        for (const GoodAmt& in : bd.in) cost += in.amt * m.price[in.good] * (m.stock[in.good] > in.amt ? 1.0 : 1.6);
        double wages = bd.jobs * 0.0012 * kProfs[bd.prof].wage;
        double profit = rev - cost - wages;
        if (profit > bp) { bp = profit; best = d; }
    }
    if (expProfit) *expProfit = bp;
    return best;
}

inline void privateInvestment(World& w, State& s) {
    if (s.owner < 0 || s.market < 0) return;
    const Market& m = w.markets[s.market];
    double pool = 0;
    for (const Building& b : s.buildings) if (b.owner < 0 && b.profit > 0) pool += b.profit * 0.22;
    for (const Pop& p : s.pops) if (p.prof == P_CAPITALIST) pool += p.size * 0.02;
    Country& c = w.countries[s.owner];
    pool *= 1.0 + c.mods[MK_INVEST];
    double exp = 0;
    int best = bestBuildingFor(w, s, m, &exp);
    if (best < 0 || exp < 8.0) return;
    // المستثمرون المحليون يبنون إذا كان الربح كافياً
    double cost = buildCost(w, s, best);
    if (pool >= cost * 0.15) {
        double budget = cost;
        if (queueBuilding(w, s, best, -1, &budget)) {}
    }
}

// الاستثمار الأجنبي: رأس المال يبحث عن أرباح خارج الحدود
inline void foreignInvestment(World& w, Country& c) {
    if (c.mods[MK_INVEST] < 0.04f && pol::techLevel(c) < 1) return;
    double pool = c.investPool;
    if (pool < 200) return;
    int bestState = -1, bestDef = -1;
    double bestProfit = 10.0;
    for (State& t : w.states) {
        if (t.owner == c.id || t.market < 0 || t.owner < 0) continue;
        Country& host = w.countries[t.owner];
        if (w.atWar(c.id, host.id) || w.hasFlag(c.id, host.id, DF_EMBARGO)) continue;
        if (host.laws[LG_TRADE] == 0) continue;
        // الدول المستعمَرة والتابعة تستقبل دائماً
        bool allowed = host.overlord == c.id || host.laws[LG_ECONOMY] >= 2 || w.getRelation(c.id, host.id) > 20;
        if (!allowed) continue;
        double exp = 0;
        int d = bestBuildingFor(w, t, w.markets[t.market], &exp);
        if (d < 0) continue;
        exp *= 1.0 + 0.2 * (host.overlord == c.id);
        if (exp > bestProfit) { bestProfit = exp; bestState = t.id; bestDef = d; }
    }
    if (bestState < 0) return;
    State& target = w.states[bestState];
    double cost = buildCost(w, target, bestDef);
    if (pool >= cost) {
        double budget = cost;
        if (queueBuilding(w, target, bestDef, c.id, &budget)) {
            c.investPool -= cost;
            w.addRelation(c.id, target.owner, 1);
        }
    }
}

// ----------------------------------------------------------------------------
//  المالية العامة وإحصاءات الدولة
// ----------------------------------------------------------------------------
inline void tickCountryFinance(World& w, Country& c) {
    c.income = 0; c.expense = 0; c.taxIncome = 0; c.investIncome = 0;
    c.gdp = 0; c.popTotal = 0;
    double lit = 0, soldiers = 0, bureauCap = 20.0 + c.mods[MK_BUREAU] * 100.0;
    double popTax = 0, bTax = 0;
    int nStates = 0;
    float barracks = 0;
    for (int sid : c.states) {
        State& s = w.states[sid];
        ++nStates;
        c.popTotal += s.popTotal;
        lit += s.literacy * s.popTotal;
        for (const Pop& p : s.pops) {
            popTax += p.size * (0.0005 + 0.00032 * p.wealth);
            if (p.prof == P_SOLDIER || p.prof == P_OFFICER) soldiers += p.size * (p.prof == P_OFFICER ? 3.0 : 1.0);
        }
        for (const Building& b : s.buildings) {
            const BuildingDef& d = bdef(b.def);
            if (d.cat == BC_GOV) bureauCap += d.special * b.level;
            if (d.cat == BC_MILITARY) barracks += d.special * b.level;
            if (b.profit > 0) {
                bTax += b.profit * 0.10;
                if (b.owner >= 0) {
                    // أرباح المستثمر الأجنبي
                    double div = b.profit * 0.60;
                    w.countries[b.owner].treasury += div;
                    w.countries[b.owner].investIncome += div;
                    w.countries[b.owner].investPool += div * 0.5;
                }
            }
            c.gdp += b.revenue;
        }
        s.gdp = 0;
        for (const Building& b : s.buildings) s.gdp += b.revenue;
    }
    c.bureaucracy = (float)bureauCap;
    double eff = clampd(bureauCap / std::max(1.0, nStates * 4.0), 0.45, 1.25);
    double taxMul = (1.0 + c.taxLevel * 0.35) * (1.0 + c.mods[MK_TAX]) * eff;
    c.taxIncome = (popTax + bTax) * taxMul;
    c.income = c.taxIncome + c.tariffIncome + c.tradeIncome + c.investIncome;
    // مصروفات
    double milCost = soldiers * 0.0007 * (1.0 + c.militarySpend * 0.35);
    double eduCost = c.popTotal * 0.00006 * (c.eduSpend + 1);
    double adminCost = nStates * 14.0 + bureauCap * 1.2;
    double interest = c.debt * 0.004;
    c.expense = milCost + eduCost + adminCost + interest;
    // الجزية: التابعون يدفعون جزءاً من دخلهم لسيدهم
    if (c.overlord >= 0) {
        double tribute = c.taxIncome * (c.subjectType == SubjectType::Colony ? 0.0 : 0.15);
        c.expense += tribute;
        w.countries[c.overlord].treasury += tribute;
        w.countries[c.overlord].income += tribute;
    }
    c.armyStrength = soldiers * (1.0 + c.mods[MK_MILITARY]) * (1.0 + barracks * 0.002);
    c.literacy = c.popTotal > 0 ? (float)(lit / c.popTotal) : 0.f;
    double net = c.income - c.expense;
    c.treasury += net;
    c.investPool += c.income * 0.04;
    if (c.treasury < 0) {
        c.debt += -c.treasury;
        c.treasury = 0;
    } else if (c.debt > 0 && c.treasury > 500) {
        double pay = std::min(c.debt, (c.treasury - 500) * 0.2);
        c.debt -= pay; c.treasury -= pay;
    }
    if (c.debt > c.gdp * 6 + 5000) c.stability = clampf(c.stability - 0.5f, 0.f, 100.f);
    c.tradeCapacity = 0;
    if (c.capital >= 0 && w.states[c.capital].market >= 0) c.tradeCapacity = (int)w.markets[w.states[c.capital].market].tradeCapacity;
    w.globalGdp += c.gdp;
}

inline void tickEconomyMonthly(World& w) {
    w.globalGdp = 0;
    for (State& s : w.states) { s.gdp = 0; }
    for (Market& m : w.markets) tickMarket(w, m);
    autoTrade(w);
    executeTrade(w);
    for (State& s : w.states) {
        tickConstruction(w, s);
        if (!s.native && s.owner >= 0) privateInvestment(w, s);
    }
    for (Country& c : w.countries) {
        if (!c.alive) continue;
        tickCountryFinance(w, c);
        foreignInvestment(w, c);
    }
    w.economyVersion++;
}

}  // namespace eco
}  // namespace gs
