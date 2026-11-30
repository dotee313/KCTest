// =============================================================================
//  init.hpp  -  تهيئة العالم بعد توليد الخريطة: الثقافات، الدول، السكان،
//  الأسواق، العلاقات، الأعلام، ثم ربط أنظمة الاقتصاد والسياسة.
//  هذه طبقة «اللصق» التي كانت ناقصة في الملفات الأصلية.
// =============================================================================
#pragma once
#include "mapgen.hpp"
#include "economy.hpp"

namespace gs {

// ----------------------------------------------------------------------------
//  دوال مساعدة للتهيئة
// ----------------------------------------------------------------------------
inline int stateScore(const World& w, int id) {
    const State& s = w.states[id];
    return (int)s.provinces.size() * 3 + (int)(s.arable * 0.15f) + (s.coastal ? 6 : 0);
}

inline void initCultures(World& w) {
    w.cultureColors.clear();
    for (const auto& c : cultures()) w.cultureColors.push_back(c.color);
    w.cultureOwnerHint.assign(cultures().size(), -1);
    w.cultureCenters.assign(cultures().size(), -1);

    int count = clampi(w.set.cultureCount, 1, (int)cultures().size());
    for (State& s : w.states) {
        float u = s.center.x / (float)std::max(1, w.W);
        float jitter = w.noise.fbm(s.center.x * 0.01f, s.center.y * 0.01f, 3) * 1.6f;
        int c = clampi((int)((u + jitter) * count), 0, count - 1);
        int r = (c * 3 + clampi((int)(s.center.y / (float)std::max(1, w.H) * 3.f), 0, 2)) % 6;
        s.homeCulture = c;
        s.homeReligion = r;
        // أسماء الولايات والأقاليم كانت فارغة في المولّد الأصلي
        s.name = placeName(c, w.rng);
        w.cultureCenters[c] = s.id;
    }
    for (Province& p : w.provinces) {
        if (!p.name.empty()) continue;
        p.name = placeName(p.culture, w.rng);
    }
}

inline void seedPops(World& w, State& s) {
    int cc = clampi(w.set.cultureCount, 1, (int)cultures().size());
    float density = 0.55f + tdef(s.provinces.empty() ? Terrain::Plains : w.provinces[s.provinces[0]].terrain).density * 0.8f;
    float base = w.rng.range(9000.f, 26000.f) * density;
    if (s.coastal) base *= 1.15f;
    if (s.native) base *= 0.55f;
    int total = std::max(200, (int)base);

    auto split = [&](float share, int prof) {
        int n = (int)(total * share);
        int culture = s.native ? s.nativeCulture : s.homeCulture;
        eco::addPop(s, culture, s.homeReligion, prof, (float)n, s.native);
        if (!s.native && w.rng.chance(0.55f)) {
            int other = clampi(culture + w.rng.irange(1, std::max(1, cc - 1)), 0, cc - 1);
            eco::addPop(s, other, s.homeReligion, prof, (float)(n * w.rng.range(0.05f, 0.25f)));
        }
    };
    split(0.68f, P_PEASANT);
    split(0.09f, P_LABORER);
    split(0.07f, P_ARTISAN);
    split(0.015f, P_CAPITALIST);
    split(0.025f, P_ARISTO);
    split(0.035f, P_SOLDIER);
    split(0.010f, P_OFFICER);
    split(0.030f, P_CLERGY);
    eco::recomputeStatePop(s);
}

inline FlagSpec makeFlag(Rng& r, const Color& base) {
    FlagSpec f;
    f.seed = (u32)r.next();
    f.pattern = (FlagPattern)r.irange((int)FlagPattern::HStripes2, (int)FlagPattern::Chevrons);
    f.c[0] = base;
    f.c[1] = Color(base.rgb() ^ 0x404040, 255).blend(Color(0xF2, 0xE9, 0xD8), 0.35f);
    f.c[2] = Color((u32)r.next());
    f.c[3] = Color(0x33, 0x33, 0x33);
    f.emblem = (Symbol)r.irange(1, (int)Symbol::Wheat);
    f.emblemColor = Color(0xF5, 0xEA, 0xC8);
    f.emblemPos = (u8)r.irange(0, 2);
    f.emblemScale = r.range(0.35f, 0.65f);
    if (r.chance(0.35f)) {
        f.hasCanton = true;
        f.cantonPattern = (FlagPattern)r.irange((int)FlagPattern::HStripes2, (int)FlagPattern::VStripes3);
        f.canton[0] = f.c[2];
        f.canton[1] = f.c[1];
        f.canton[2] = f.c[0];
    }
    f.border = r.chance(0.25f);
    return f;
}

inline void initCountries(World& w) {
    int nStates = (int)w.states.size();
    int n = clampi(w.set.countries, 1, std::max(1, nStates / 2));
    n = std::min(n, nStates);

    std::vector<int> order(nStates);
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return stateScore(w, a) > stateScore(w, b); });

    std::vector<char> taken(nStates, 0);
    std::vector<int> capitals;
    std::set<std::string> usedTags;
    w.countries.clear();

    for (int i = 0; i < n; ++i) {
        int pick = -1;
        for (size_t k = 0; k < order.size() && pick < 0; ++k) {
            int s = order[k];
            if (taken[s]) continue;
            bool far = true;
            for (int c : capitals)
                if (w.states[s].center.dist(w.states[c].center) < std::min(w.W, w.H) * 0.18f) { far = false; break; }
            if (far || (int)capitals.size() + 1 >= n) pick = s;
        }
        if (pick < 0) {
            for (int s : order) if (!taken[s]) { pick = s; break; }
        }
        if (pick < 0) break;
        taken[pick] = 1;
        capitals.push_back(pick);

        Country c;
        c.id = (int)w.countries.size();
        int culture = w.states[pick].homeCulture;
        c.culture = culture;
        c.religion = w.states[pick].homeReligion;
        c.name = countryName(culture, w.rng);
        c.adj = cultures()[clampi(culture, 0, (int)cultures().size() - 1)].adj;
        do {
            c.tag.clear();
            for (int t = 0; t < 3; ++t) c.tag += (char)('A' + w.rng.irange(0, 25));
        } while (!usedTags.insert(c.tag).second);
        c.color = Color((u32)w.rng.next());
        c.color.a = 255;
        c.flag = makeFlag(w.rng, c.color);

        int gov = w.rng.irange(0, GOV_COUNT - 1);
        if (i < 3) gov = (int)(GOV_KINGDOM + w.rng.irange(0, 2));
        c.gov = gov;
        c.laws = kDefaultLaws[gov];
        c.igPower = kGovs[gov].igPower;
        c.authority = kGovs[gov].baseAuthority * 5.f + 40.f;
        c.legitimacy = w.rng.range(45.f, 75.f);
        c.stability = w.rng.range(45.f, 72.f);
        c.prestige = w.rng.range(2.f, 25.f);
        c.bureaucracy = 30.f;
        c.taxLevel = w.rng.irange(1, 3);
        c.tariffLevel = w.rng.irange(0, 2);
        c.militarySpend = w.rng.irange(1, 3);
        c.eduSpend = w.rng.irange(1, 3);
        c.ai = true;
        c.colonialPower = i < clampi(w.set.colonialPowers, 0, n);
        c.ruler = rulerGivenName(culture, w.rng);
        c.capital = pick;
        w.countries.push_back(c);
        w.cultureOwnerHint[culture] = c.id;
    }

    // توزيع الولايات: قريبة من العاصمة، وجزء منها يبقى أرضاً أصلية
    float unclaimed = clampf(w.set.unclaimed, 0.f, 0.8f);
    std::vector<int> ownerOfState(nStates, -1);
    for (size_t i = 0; i < capitals.size(); ++i) ownerOfState[capitals[i]] = (int)i;

    std::vector<int> rest;
    for (int s = 0; s < nStates; ++s) if (ownerOfState[s] < 0) rest.push_back(s);
    w.rng.shuffle(rest);
    for (int s : rest) {
        State& st = w.states[s];
        bool leave = st.coastal ? w.rng.chance(unclaimed * 0.55f) : w.rng.chance(unclaimed);
        if (leave) {
            st.native = true;
            st.nativeCulture = st.homeCulture;
            continue;
        }
        int best = 0;
        float bd = 1e9f;
        for (size_t c = 0; c < capitals.size(); ++c) {
            float d = st.center.dist(w.states[capitals[c]].center);
            d *= w.rng.range(0.85f, 1.15f);
            if (d < bd) { bd = d; best = (int)c; }
        }
        ownerOfState[s] = best;
    }
    for (int s = 0; s < nStates; ++s) {
        w.states[s].owner = ownerOfState[s];
        w.states[s].originalOwner = ownerOfState[s];
        if (ownerOfState[s] >= 0) w.countries[ownerOfState[s]].states.push_back(s);
        else w.states[s].colonizer = -1;
    }
    for (Country& c : w.countries) {
        if (c.capital >= 0) w.states[c.capital].colonizer = -1;
        c.colonizeProgressRate = c.colonialPower ? 0.12f : 0.04f;
    }

    // العلاقات الدبلوماسية
    int C = (int)w.countries.size();
    w.relations.assign(C, std::vector<i16>(C, 0));
    w.diplo.assign(C, std::vector<u8>(C, 0));
    for (int a = 0; a < C; ++a)
        for (int b = a + 1; b < C; ++b) {
            i16 v = (i16)w.rng.irange(-60, 60);
            w.relations[a][b] = v;
            w.relations[b][a] = v;
        }
}

inline void initMarkets(World& w) {
    w.markets.clear();
    std::vector<int> mOfState(w.states.size(), -1);
    for (Country& c : w.countries) {
        if (c.capital < 0) continue;
        Market m;
        m.id = (int)w.markets.size();
        m.centerState = c.capital;
        m.owner = c.id;
        eco::initMarketPrices(m);
        w.markets.push_back(m);
        mOfState[c.capital] = m.id;
    }
    if (w.markets.empty()) {
        Market m;
        m.id = 0;
        m.centerState = w.states.empty() ? -1 : 0;
        eco::initMarketPrices(m);
        w.markets.push_back(m);
    }
    for (State& s : w.states) {
        int m = -1;
        if (s.owner >= 0 && s.owner < (int)w.countries.size() && w.countries[s.owner].capital >= 0)
            m = mOfState[w.countries[s.owner].capital];
        if (m < 0) {
            float bd = 1e9f;
            for (const Market& mk : w.markets) {
                if (mk.centerState < 0) continue;
                float d = s.center.dist(w.states[mk.centerState].center);
                if (d < bd) { bd = d; m = mk.id; }
            }
        }
        s.market = m;
    }
    eco::rebuildMarketMembership(w);
}

inline void computeLandmasses(World& w) {
    w.stateLandmass.assign(w.states.size(), -1);
    int id = 0;
    for (size_t i = 0; i < w.states.size(); ++i) {
        if (w.stateLandmass[i] >= 0) continue;
        std::vector<int> st{(int)i};
        w.stateLandmass[i] = id;
        while (!st.empty()) {
            int s = st.back(); st.pop_back();
            for (int n : w.states[s].neighbors)
                if (n >= 0 && n < (int)w.states.size() && w.stateLandmass[n] < 0) {
                    w.stateLandmass[n] = id;
                    st.push_back(n);
                }
        }
        ++id;
    }
}

inline void initPopulation(World& w) {
    for (State& s : w.states) seedPops(w, s);
    eco::recomputeAllStatePop(w);
}

inline void initPolitics(World& w) {
    for (Country& c : w.countries) {
        pol::ensureVectors(c);
        int grants = w.rng.irange(0, 2);
        for (int k = 0; k < grants; ++k) {
            int n = w.rng.irange(0, (int)politicalTree().size() - 1);
            pol::grantNode(c, n);
        }
        c.mods = pol::computeMods(c);
        int t = pol::bestTechToResearch(c, w.rng);
        if (t >= 0) pol::startResearch(c, t);
        pol::updateInterestGroups(w, c);
    }
}

// التهيئة الكاملة: خريطة + دول + سكان + أسواق + اقتصاد + سياسة
inline void initWorld(World& w, MapGen::Progress prog = nullptr) {
    auto step = [&](float f, const char* t) { if (prog) prog(f, t); };
    MapGen(w).run([&](float f, const char* t) { step(f * 0.6f, t); });
    w.date = Date{w.set.startYear, 1, 1};
    step(0.62f, "توزيع الثقافات");
    initCultures(w);
    step(0.70f, "تشكيل الدول");
    initCountries(w);
    step(0.76f, "توزيع السكان");
    initMarkets(w);
    initPopulation(w);
    step(0.82f, "حساب التضاريس القارية");
    computeLandmasses(w);
    step(0.88f, "تهيئة الاقتصاد");
    eco::seedWorldEconomy(w);
    step(0.95f, "تهيئة السياسة");
    initPolitics(w);
    step(1.0f, "العالم جاهز");
}

}  // namespace gs
