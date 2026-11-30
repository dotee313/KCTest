// =============================================================================
//  types.hpp  -  الأنواع الأساسية المشتركة بين كل أنظمة المحرك
//  أضيفت هذه الطبقة لإكمال الملفات الأصلية التي كانت تفترض وجودها.
// =============================================================================
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <initializer_list>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <numeric>
#include <queue>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace gs {

using u8 = std::uint8_t;
using i8 = std::int8_t;
using u16 = std::uint16_t;
using i16 = std::int16_t;
using u32 = std::uint32_t;
using i32 = std::int32_t;
using u64 = std::uint64_t;
using i64 = std::int64_t;
using f32 = float;
using f64 = double;

// ----------------------------------------------------------------------------
//  اللون
// ----------------------------------------------------------------------------
struct Color {
    u8 r = 0, g = 0, b = 0, a = 255;

    constexpr Color() = default;
    constexpr Color(int rr, int gg, int bb, int aa = 255)
        : r((u8)rr), g((u8)gg), b((u8)bb), a((u8)aa) {}
    constexpr Color(u32 hex, u8 aa = 255)
        : r((u8)((hex >> 16) & 0xFF)), g((u8)((hex >> 8) & 0xFF)),
          b((u8)(hex & 0xFF)), a(aa) {}

    constexpr u32 rgb() const { return ((u32)r << 16) | ((u32)g << 8) | (u32)b; }

    constexpr Color operator*(float k) const {
        return Color((int)std::min(255.f, r * k), (int)std::min(255.f, g * k),
                     (int)std::min(255.f, b * k), a);
    }
    constexpr Color blend(const Color& o, float t) const {
        return Color((int)(r + (o.r - r) * t), (int)(g + (o.g - g) * t),
                     (int)(b + (o.b - b) * t), (int)(a + (o.a - a) * t));
    }
    constexpr bool operator==(const Color& o) const {
        return r == o.r && g == o.g && b == o.b && a == o.a;
    }
};

// ----------------------------------------------------------------------------
//  متجه ثنائي الأبعاد
// ----------------------------------------------------------------------------
struct Vec2 {
    float x = 0.f, y = 0.f;
    constexpr Vec2() = default;
    constexpr Vec2(float xx, float yy) : x(xx), y(yy) {}

    constexpr Vec2& operator+=(const Vec2& o) { x += o.x; y += o.y; return *this; }
    constexpr Vec2& operator-=(const Vec2& o) { x -= o.x; y -= o.y; return *this; }
    constexpr Vec2& operator*=(float k) { x *= k; y *= k; return *this; }
    constexpr Vec2& operator/=(float k) { x /= k; y /= k; return *this; }

    float len() const { return std::sqrt(x * x + y * y); }
    float dist(const Vec2& o) const { return std::hypot(x - o.x, y - o.y); }
    float dist2(const Vec2& o) const {
        float dx = x - o.x, dy = y - o.y;
        return dx * dx + dy * dy;
    }
};

inline constexpr Vec2 operator+(Vec2 a, const Vec2& b) { return a += b; }
inline constexpr Vec2 operator-(Vec2 a, const Vec2& b) { return a -= b; }
inline constexpr Vec2 operator*(Vec2 a, float k) { return a *= k; }
inline constexpr Vec2 operator*(float k, Vec2 a) { return a *= k; }
inline constexpr Vec2 operator/(Vec2 a, float k) { return a /= k; }

// ----------------------------------------------------------------------------
//  التاريخ
// ----------------------------------------------------------------------------
struct Date {
    int year = 1836, month = 1, day = 1;

    std::string text() const {
        std::ostringstream os;
        os << std::setw(4) << std::setfill('0') << year << '-'
           << std::setw(2) << std::setfill('0') << month << '-'
           << std::setw(2) << std::setfill('0') << day;
        return os.str();
    }
    std::string shortText() const {
        std::ostringstream os;
        os << year << '/' << month;
        return os.str();
    }
    long serial() const { return (long)year * 372L + (long)month * 31L + day; }
    bool operator==(const Date& o) const { return serial() == o.serial(); }
    bool operator<(const Date& o) const { return serial() < o.serial(); }
    Date& nextMonth() {
        if (++month > 12) { month = 1; ++year; }
        day = 1;
        return *this;
    }
};

// ----------------------------------------------------------------------------
//  مولد عشوائي حتمي (قابل لإعادة الإنتاج بالبذرة)
// ----------------------------------------------------------------------------
class Rng {
public:
    explicit Rng(u64 seed = 1) { reseed(seed); }

    void reseed(u64 seed) { s_ = seed ? seed : 0x9E3779B97F4A7C15ULL; }

    u64 next() {
        u64 z = (s_ += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    float f() { return (float)((next() >> 11) * (1.0 / 9007199254740992.0)); }
    double d() { return (double)((next() >> 11) * (1.0 / 9007199254740992.0)); }
    float range(float lo, float hi) { return lo + (hi - lo) * f(); }
    double range(double lo, double hi) { return lo + (hi - lo) * d(); }
    int irange(int lo, int hi) {
        if (hi < lo) return lo;
        return lo + (int)(next() % (u64)(hi - lo + 1));
    }
    bool chance(float p) { return f() < p; }
    float gauss() {
        float u = std::max(1e-6f, f()), v = f();
        return std::sqrt(-2.f * std::log(u)) * std::cos(6.28318530718f * v);
    }

    template <class T>
    const T& pick(const std::vector<T>& v) const {
        // التقييد الثابت للبذرة: نستخدم نسخة محلية حتى لا نغير حالة المولد الأصلي
        Rng& self = const_cast<Rng&>(*this);
        return v[(size_t)self.irange(0, (int)v.size() - 1)];
    }

    template <class T>
    void shuffle(std::vector<T>& v) {
        for (size_t i = v.size(); i > 1; --i) {
            size_t j = (size_t)(next() % i);
            std::swap(v[i - 1], v[j]);
        }
    }

private:
    u64 s_ = 1;
};

// ----------------------------------------------------------------------------
//  ضجيج هندسي (Value/Perlin + fbm + ridged)
// ----------------------------------------------------------------------------
inline float hashf(int x, int y, int seed) {
    u64 h = (u64)(u32)x * 0x27D4EB2D165A15B4ULL ^ (u64)(u32)y * 0x165667B19E3779F9ULL ^
            (u64)(u32)seed * 0x9E3779B97F4A7C15ULL;
    h ^= h >> 33;
    h *= 0xFF51AFD7ED558CCDULL;
    h ^= h >> 33;
    h *= 0xC4CEB9FE1A85EC53ULL;
    h ^= h >> 33;
    return (float)((h >> 11) * (1.0 / 9007199254740992.0));
}

class Noise {
public:
    explicit Noise(u64 seed = 1) : seed_((u32)seed) {}

    float value(float x, float y) const {
        int xi = (int)std::floor(x), yi = (int)std::floor(y);
        float tx = x - xi, ty = y - yi;
        float u = tx * tx * (3.f - 2.f * tx);
        float v = ty * ty * (3.f - 2.f * ty);
        float a = hashf(xi, yi, seed_);
        float b = hashf(xi + 1, yi, seed_);
        float c = hashf(xi, yi + 1, seed_);
        float d = hashf(xi + 1, yi + 1, seed_);
        return (a * (1 - u) + b * u) * (1 - v) + (c * (1 - u) + d * u) * v;
    }

    float perlin(float x, float y) const {
        int xi = (int)std::floor(x), yi = (int)std::floor(y);
        float tx = x - xi, ty = y - yi;
        float u = tx * tx * tx * (tx * (tx * 6.f - 15.f) + 10.f);
        float v = ty * ty * ty * (ty * (ty * 6.f - 15.f) + 10.f);
        auto dot = [&](int gx, int gy, float dx, float dy) {
            float a = hashf(gx, gy, seed_) * 6.28318530718f;
            return std::cos(a) * dx + std::sin(a) * dy;
        };
        float a = dot(xi, yi, tx, ty);
        float b = dot(xi + 1, yi, tx - 1.f, ty);
        float c = dot(xi, yi + 1, tx, ty - 1.f);
        float d = dot(xi + 1, yi + 1, tx - 1.f, ty - 1.f);
        return (a * (1 - u) + b * u) * (1 - v) + (c * (1 - u) + d * u) * v;
    }

    float fbm(float x, float y, int octaves = 4) const {
        float sum = 0.f, amp = 0.5f, norm = 0.f;
        for (int i = 0; i < std::max(1, octaves); ++i) {
            sum += perlin(x, y) * amp;
            norm += amp;
            x *= 2.02f; y *= 2.02f; amp *= 0.5f;
        }
        return norm > 0 ? sum / norm : 0.f;
    }

    float ridged(float x, float y, int octaves = 4) const {
        float sum = 0.f, amp = 0.5f, norm = 0.f;
        for (int i = 0; i < std::max(1, octaves); ++i) {
            float n = 1.f - std::fabs(perlin(x, y));
            sum += n * n * amp;
            norm += amp;
            x *= 2.03f; y *= 2.03f; amp *= 0.5f;
        }
        return norm > 0 ? sum / norm : 0.f;
    }

private:
    u32 seed_ = 1;
};

// ----------------------------------------------------------------------------
//  شبكة خلايا
// ----------------------------------------------------------------------------
template <class T>
struct Grid {
    int w = 0, h = 0;
    std::vector<T> d;

    Grid() = default;
    Grid(int ww, int hh, const T& v = T()) { init(ww, hh, v); }

    void init(int ww, int hh, const T& v = T()) {
        w = std::max(0, ww);
        h = std::max(0, hh);
        d.assign((size_t)w * h, v);
    }
    bool in(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h; }
    size_t idx(int x, int y) const { return (size_t)y * (size_t)w + (size_t)x; }

    T& operator()(int x, int y) { return d[idx(x, y)]; }
    const T& operator()(int x, int y) const { return d[idx(x, y)]; }

    T clampAt(int x, int y) const {
        return d[idx(std::min(std::max(x, 0), w - 1), std::min(std::max(y, 0), h - 1))];
    }
    void fill(const T& v) { std::fill(d.begin(), d.end(), v); }
};

// ----------------------------------------------------------------------------
//  دوال مساعدة
// ----------------------------------------------------------------------------
template <class T>
inline T clampv(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline int clampi(int v, int lo, int hi) { return clampv<int>(v, lo, hi); }
inline float clampf(float v, float lo, float hi) { return clampv<float>(v, lo, hi); }
inline double clampd(double v, double lo, double hi) { return clampv<double>(v, lo, hi); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline double lerpd(double a, double b, double t) { return a + (b - a) * t; }

inline float smoothstep(float e0, float e1, float x) {
    float t = clampf((x - e0) / std::max(1e-6f, e1 - e0), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

template <class Container, class T>
inline bool contains(const Container& c, const T& v) {
    return std::find(c.begin(), c.end(), v) != c.end();
}

template <class Container, class T>
inline size_t indexOf(const Container& c, const T& v) {
    auto it = std::find(c.begin(), c.end(), v);
    return it == c.end() ? (size_t)-1 : (size_t)(it - c.begin());
}

inline std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

// ----------------------------------------------------------------------------
//  الأعلام: أنماط ورموز تُرسَم إجرائياً
// ----------------------------------------------------------------------------
enum class FlagPattern : u8 {
    Solid, HStripes2, HStripes3, VStripes2, VStripes3,
    HorizontalSplit, VerticalSplit, Diagonal, Cross, Chevrons
};
enum class Symbol : u8 {
    None, Sun, Star, Crescent, Anchor, Leaf, Sword, Wheel, Tower, Eye, Wheat
};

// ----------------------------------------------------------------------------
//  المعدِّلات: مفاتيح وحاوية
// ----------------------------------------------------------------------------
enum ModKey {
    MK_STABILITY = 0, MK_LEGIT, MK_AUTHORITY, MK_PRESTIGE, MK_TAX, MK_TARIFF,
    MK_TRADE, MK_INVEST, MK_OUTPUT, MK_WAGE, MK_RESEARCH, MK_LITERACY,
    MK_BUREAU, MK_MILITARY, MK_DEFENSE, MK_CONSTRUCT, MK_INFRA, MK_COLONIZE,
    MK_MIGRATION, MK_ASSIMIL, MK_LANDUSE, MK_POPGROWTH, MK_RADICAL,
    MK_COUNT
};

struct Mods {
    std::array<float, MK_COUNT> v{};

    float& operator[](int k) { return v[clampi(k, 0, MK_COUNT - 1)]; }
    float operator[](int k) const { return v[clampi(k, 0, MK_COUNT - 1)]; }

    Mods& operator+=(const Mods& o) {
        for (int i = 0; i < MK_COUNT; ++i) v[i] += o.v[i];
        return *this;
    }
    Mods& operator-=(const Mods& o) {
        for (int i = 0; i < MK_COUNT; ++i) v[i] -= o.v[i];
        return *this;
    }
    Mods operator+(const Mods& o) const { Mods r = *this; return r += o; }
    Mods operator-(const Mods& o) const { Mods r = *this; return r -= o; }
};

inline Mods M(std::initializer_list<std::pair<int, float>> items) {
    Mods m;
    for (const auto& kv : items) m[kv.first] += kv.second;
    return m;
}

inline const char* kModNames[MK_COUNT] = {
    "الاستقرار", "الشرعية", "السلطة", "الهيبة", "الضرائب", "الجمارك",
    "التجارة", "الاستثمار", "الإنتاج", "الأجور", "البحث", "التعليم",
    "البيروقراطية", "العسكرية", "الدفاع", "البناء", "البنية التحتية", "الاستعمار",
    "الهجرة", "الاندماج", "استخدام الأرض", "نمو السكان", "الراديكالية"
};

}  // namespace gs
