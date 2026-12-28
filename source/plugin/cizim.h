// Nosee Ink: drawing on the skin itself. The brush leaves dabs: small round spots of ink, each at a place on the body at rest.
// So a drawing knows no picture size, goes over every edge between the parts of the body, and can be painted anew at any
// time. This file keeps them, paints them into the pictures of the skin and stores them; where the pointer meets the
// skin is found in nosee_ink.cpp.
#pragma once
#include "boya.h"
#include "tuval.h"
#include <climits>
#include <memory>

namespace cizim {
using namespace yer;

enum Kind : uint8_t { BRUSH, ERASE, STAMP, FILL, kKinds };
enum Shape : uint8_t { ROUND, SOFT, SPRAY, kShapes };
constexpr float kUnit = 0.00005f, kRound = 0.00001f; // metres: of a place and of a radius
constexpr size_t kMostDabs = 60000, kLong = 3000;    // in a drawing; in one piece of a stroke
constexpr float kFillReach = 0.15f;                  // metres from where the bucket was used: farther out it is no closed area
constexpr float kLeast = 0.0004f, kLargest = 0.12f;  // metres: the radius of a dab

struct Dab {
    int16_t p[3];
    int8_t n[3];
    uint8_t zero = 0;
    uint16_t r;
    V3 at() const { return {p[0] * kUnit, p[1] * kUnit, p[2] * kUnit}; }
    V3 out() const { return norm({float(n[0]), float(n[1]), float(n[2])}); }
    float radius() const { return r * kRound; }
};
static_assert(sizeof(Dab) == 12);
inline Dab dab(V3 p, V3 n, float r)
{
    auto a = [](float v) { return int16_t(std::clamp(std::round(v / kUnit), -32767.f, 32767.f)); };
    auto b = [](float v) { return int8_t(std::clamp(std::round(v * 127), -127.f, 127.f)); };
    return {{a(p.x), a(p.y), a(p.z)}, {b(n.x), b(n.y), b(n.z)}, 0, uint16_t(std::clamp(r, kLeast, kLargest) / kRound + .5f)};
}
struct Stencil { // a design pressed on
    std::string name;
    Spot at;
    float size = .1f, ratio = 1;
    boya::Tint tint{};
    std::shared_ptr<tuval::Mask> mask; // not stored: found again by the name
    boya::Inks inks;
};
struct Op {
    uint32_t id = 0;
    Kind kind = BRUSH;
    Shape shape = ROUND;
    bool on = false; // goes on with the one before: they are undone together
    float alpha = 1;
    uint32_t colour = 0;
    std::vector<Dab> d; // STAMP, FILL: one, where it was used
    std::shared_ptr<const Stencil> s;
};
using Ops = std::vector<std::shared_ptr<const Op>>;

inline size_t dabs(const Ops& all) { size_t n = 0; for (const auto& o : all) n += o->d.size(); return n; }
inline bool any(const Ops& all) { return std::any_of(all.begin(), all.end(), [](const auto& o) { return o->kind != ERASE && !o->d.empty(); }); }
inline bool black(uint32_t c) { return std::max({c >> 16 & 255, c >> 8 & 255, c & 255}) < 0x30; } // goes on as the mod's tattoo black

// --- painting ---------------------------------------------------------------------------------------------------

template <class F> void around(const Mesh& m, V3 p, float r, F&& each) // every triangle that may be that near, once
{
    static thread_local std::vector<uint32_t> seen;
    static thread_local uint32_t turn = 0;
    if (seen.size() < m.t.size()) seen.resize(m.t.size(), 0);
    if (!++turn) std::fill(seen.begin(), seen.end(), 0u), turn = 1;
    for (int x = ci(p.x - r); x <= ci(p.x + r); ++x) for (int y = ci(p.y - r); y <= ci(p.y + r); ++y) for (int z = ci(p.z - r); z <= ci(p.z + r); ++z) {
        const auto it = m.grid.find(cell(x, y, z));
        if (it == m.grid.end()) continue;
        for (uint32_t i : it->second) if (seen[i] != turn) seen[i] = turn, each(i);
    }
}
struct Face { V3 o, x, y, n; float texel = 0; }; // where the first texel of the picture would lie, a step of one texel, which way it looks
inline bool face(const Mesh& m, const tuval::Map& map, uint32_t i, Face& f)
{
    const Tri& t = m.t[i];
    const int set = kTarget[t.cat];
    double u[3], v[3];
    for (int k = 0; k < 3; ++k) u[k] = double(m.uv[t.v[k]][set].x) * map.n - .5, v[k] = double(m.uv[t.v[k]][set].y) * map.n - .5;
    const double d = (u[1] - u[0]) * (v[2] - v[0]) - (v[1] - v[0]) * (u[2] - u[0]);
    if (std::fabs(d) < 1e-9) return false;
    const V3 a = m.p[t.v[0]], e = m.p[t.v[1]] - a, g = m.p[t.v[2]] - a;
    f.x = e * float((v[2] - v[0]) / d) - g * float((v[1] - v[0]) / d);
    f.y = g * float((u[1] - u[0]) / d) - e * float((u[2] - u[0]) / d);
    f.o = a - f.x * float(u[0]) - f.y * float(v[0]);
    f.n = norm(m.n[t.v[0]] + m.n[t.v[1]] + m.n[t.v[2]]);
    f.texel = std::clamp(std::sqrt(len(cross(f.x, f.y))), 0.0001f, 0.004f);
    return true;
}
inline float cover(const tuval::Sheet& s, size_t at)
{
    const float a = s.ink.empty() ? 0 : s.ink[at], b = s.dye.empty() ? 0 : s.dye[at][3];
    return 1 - (1 - a) * (1 - b);
}
inline tuval::Dye dye_of(uint32_t c, float a) { return {float(c >> 16 & 255) / 255 * a, float(c >> 8 & 255) / 255 * a, float(c & 255) / 255 * a, a}; }
inline void add(tuval::Sheet& s, size_t at, uint32_t colour, float a, size_t all)
{
    if (a < .004f) return;
    if (black(colour)) s.add_black(at, a, all); else s.add_dye(at, dye_of(colour, a), all);
}

// How much a stroke of the eraser has taken away at each texel so far. Its dabs overlap: without this, half an eraser would
// take nearly everything in one go.
struct Worn {
    std::vector<float> a[kCats];
    std::vector<uint32_t> at[kCats]; // the texels that are not 0
    void clear() { for (int c = 0; c < kCats; ++c) { for (uint32_t i : at[c]) a[c][i] = 0; at[c].clear(); } }
    float left(int c, uint32_t i, float take, size_t all) // of what is there now
    {
        if (a[c].size() != all) a[c].assign(all, 0.f), at[c].clear();
        float& was = a[c][i];
        if (take <= was) return 1;
        const float keep = (1 - take) / (1 - was);
        if (was <= 0) at[c].push_back(i);
        was = take;
        return keep;
    }
};
inline void paint(const Mesh& m, const tuval::Map (&map)[kCats], const Op& o, const Dab& b, tuval::Sheet (&out)[kCats], Worn& worn)
{
    const V3 p = b.at(), n = b.out();
    const float r = b.radius();
    const float reach = (o.shape == SOFT ? r * 1.25f : r) + .003f;
    around(m, p, reach, [&](uint32_t i) {
        const Tri& t = m.t[i];
        const tuval::Map& mp = map[t.cat];
        tuval::Sheet& s = out[t.cat];
        if (mp.at[i] == mp.at[i + 1] || (o.kind == ERASE && !s.any())) return;
        const V3 A = m.p[t.v[0]], B = m.p[t.v[1]], C = m.p[t.v[2]], w = closest(p, A, B, C);
        if (len(A * w.x + B * w.y + C * w.z - p) > reach) return;
        Face f;
        if (!face(m, mp, i, f) || dot(f.n, n) < 0) return; // the other side of a finger, or the other leg
        const size_t all = size_t(mp.n) * size_t(mp.n);
        for (uint32_t k = mp.at[i]; k < mp.at[i + 1]; ++k) {
            const uint32_t at = mp.px[k];
            const float d = len(f.o + f.x * float(at % uint32_t(mp.n)) + f.y * float(at / uint32_t(mp.n)) - p);
            float a;
            if (o.shape == SOFT) { const float x = std::clamp(1 - d / (r * 1.25f), 0.f, 1.f); a = x * x * (3 - 2 * x); }
            else a = std::clamp((r - d) / f.texel + .5f, 0.f, 1.f);
            a *= o.alpha;
            if (a < .004f) continue;
            if (o.kind != ERASE) { add(s, at, o.colour, a, all); continue; }
            const float keep = worn.left(t.cat, at, a, all);
            if (!s.ink.empty()) s.ink[at] *= keep;
            if (!s.dye.empty()) s.dye[at][3] *= keep;
        }
    });
}

// The bucket: from where it is used the colour runs over the skin up to the ink around it, over the edges of the parts too.
// False: nothing holds it back, then nothing is filled.
inline bool fill(const Mesh& m, const tuval::Map (&map)[kCats], const Op& o, const Dab& b, tuval::Sheet (&out)[kCats])
{
    struct Texel { uint32_t at; uint8_t cat; float far_off; V3 p; };
    std::vector<Texel> all;
    std::vector<uint32_t> where[kCats]; // texel -> its place in 'all', from 1
    const V3 p = b.at();
    around(m, p, kFillReach, [&](uint32_t i) {
        const int c = m.t[i].cat;
        const tuval::Map& mp = map[c];
        Face f;
        if (mp.at[i] == mp.at[i + 1] || !face(m, mp, i, f)) return;
        if (where[c].empty()) where[c].assign(size_t(mp.n) * size_t(mp.n), 0);
        for (uint32_t k = mp.at[i]; k < mp.at[i + 1]; ++k) {
            const uint32_t at = mp.px[k];
            const V3 q = f.o + f.x * float(at % uint32_t(mp.n)) + f.y * float(at / uint32_t(mp.n));
            const float d = len(q - p);
            if (d > kFillReach) continue;
            all.push_back({at, uint8_t(c), d, q});
            where[c][at] = uint32_t(all.size());
        }
    });
    // The skin at a place: the texel there on every part that has one.
    auto here = [&](V3 q, float reach, auto&& go) {
        around(m, q, reach, [&](uint32_t i) {
            const Tri& t = m.t[i];
            const V3 A = m.p[t.v[0]], B = m.p[t.v[1]], C = m.p[t.v[2]], w = closest(q, A, B, C);
            if (where[t.cat].empty() || len(A * w.x + B * w.y + C * w.z - q) > reach || dot(m.n[t.v[0]], b.out()) < -.5f) return;
            const int set = kTarget[t.cat], n = map[t.cat].n;
            const V2 a = m.uv[t.v[0]][set], e = m.uv[t.v[1]][set], g = m.uv[t.v[2]][set];
            const int x = std::clamp(int((a.x * w.x + e.x * w.y + g.x * w.z) * float(n)), 0, n - 1), y = std::clamp(int((a.y * w.x + e.y * w.y + g.y * w.z) * float(n)), 0, n - 1);
            if (const uint32_t to = where[t.cat][size_t(y) * size_t(n) + size_t(x)]) go(to - 1);
        });
    };
    constexpr float kWall = .25f;
    std::vector<uint8_t> in(all.size(), 0); // 1: filled, 2: under the ink at its edge
    std::vector<uint32_t> todo, edge;
    auto open = [&](uint32_t i) { return !in[i] && cover(out[all[i].cat], all[i].at) < kWall; };
    { // the nearest one
        uint32_t best = UINT32_MAX;
        here(p, .002f, [&](uint32_t i) { if (open(i) && (best == UINT32_MAX || all[i].far_off < all[best].far_off)) best = i; });
        if (best == UINT32_MAX) return true; // on ink: there is nothing to fill
        in[best] = 1, todo.push_back(best);
    }
    auto beside = [&](uint32_t i, auto&& go) { // false: the picture ends here
        const uint32_t n = uint32_t(map[all[i].cat].n), x = all[i].at % n, y = all[i].at / n;
        bool whole = true;
        for (const auto& [dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
            const uint32_t a = x + uint32_t(dx), c = y + uint32_t(dy);
            const uint32_t to = a < n && c < n ? where[all[i].cat][size_t(c) * n + a] : 0;
            if (to) go(to - 1); else whole = false;
        }
        return whole;
    };
    while (!todo.empty()) {
        const uint32_t i = todo.back();
        todo.pop_back();
        if (all[i].far_off > kFillReach - .006f) return false;
        auto take = [&](uint32_t j) { if (open(j)) in[j] = 1, todo.push_back(j); };
        if (!beside(i, take)) here(all[i].p, .0025f, take);
    }
    for (int ring = 0; ring < 2; ++ring) { // on under the soft edge of the line, so that no skin shows between the two
        edge.clear();
        for (uint32_t i = 0; i < all.size(); ++i) if (in[i]) beside(i, [&](uint32_t j) { if (!in[j]) edge.push_back(j); });
        for (uint32_t j : edge) in[j] = 2;
    }
    for (uint32_t i = 0; i < all.size(); ++i) {
        if (!in[i]) continue;
        tuval::Sheet& s = out[all[i].cat];
        const size_t n = size_t(map[all[i].cat].n), at = all[i].at;
        const float ink = s.ink.empty() ? 0 : s.ink[at];
        const tuval::Dye dye = s.dye.empty() ? tuval::Dye{} : s.dye[at];
        if (!s.ink.empty()) s.ink[at] = 0;
        if (!s.dye.empty()) s.dye[at] = {};
        add(s, at, o.colour, o.alpha, n * n);
        if (ink >= .004f) s.add_black(at, ink, n * n);
        if (dye[3] >= .004f) s.add_dye(at, {dye[0] * dye[3], dye[1] * dye[3], dye[2] * dye[3], dye[3]}, n * n);
    }
    return true;
}

// A drawing as pictures of the skin. It is brought up to date: what is on it already is not painted again.
struct Canvas {
    tuval::Sheet s[kCats];
    Worn worn;                                     // by the last stroke
    std::vector<std::pair<uint32_t, size_t>> made; // of each stroke: its number and how many dabs are on
    uint32_t leaked = 0;                           // the last stroke with a bucket that found no edge
    struct Rows { int from = 0, to = INT_MAX; bool any() const { return from < to; } };
    Rows changed[kCats];                           // rows of the picture, since whoever uses it set them back to none; may be too many, never too few
    void clear() { for (auto& x : s) x = {}; made.clear(); worn.clear(); leaked = 0; std::fill(changed, changed + kCats, Rows{}); }
    template <class Press> void bring(const Mesh& m, const tuval::Map (&map)[kCats], const Ops& ops, Press&& press)
    {
        bool fits = made.size() <= ops.size();
        for (size_t k = 0; fits && k < made.size(); ++k)
            fits = made[k].first == ops[k]->id && (k + 1 < made.size() ? made[k].second == ops[k]->d.size() : made[k].second <= ops[k]->d.size());
        if (!fits) clear();
        for (size_t k = made.empty() ? 0 : made.size() - 1; k < ops.size(); ++k) {
            const Op& o = *ops[k];
            if (k == made.size()) {
                made.push_back({o.id, 0});
                if (!o.on) worn.clear(); // a long stroke is kept in pieces
            }
            for (size_t& i = made[k].second; i < o.d.size(); ++i) {
                if (o.kind == STAMP || o.kind == FILL) std::fill(changed, changed + kCats, Rows{});
                else around(m, o.d[i].at(), o.d[i].radius() * 1.25f + .003f, [&](uint32_t t) {
                    const tuval::Map& mp = map[m.t[t].cat];
                    Rows& w = changed[m.t[t].cat];
                    for (uint32_t q = mp.at[t]; q < mp.at[t + 1]; ++q) {
                        const int y = int(mp.px[q] / uint32_t(mp.n));
                        if (!w.any()) w = {y, y + 1}; else w.from = std::min(w.from, y), w.to = std::max(w.to, y + 1);
                    }
                });
                if (o.kind == STAMP) { if (o.s && o.s->mask) press(*o.s, o.alpha, s); }
                else if (o.kind == FILL) { if (!fill(m, map, o, o.d[i], s)) leaked = o.id; }
                else paint(m, map, o, o.d[i], s, worn);
            }
        }
    }
    void over(tuval::Sheet (&to)[kCats], const bool* which = nullptr) const // lies on top of what is there; which: only on these parts
    {
        for (int c = 0; c < kCats; ++c) if (!which || which[c]) over(c, to[c], 0, std::max(s[c].ink.size(), s[c].dye.size()));
    }
    void over(int c, tuval::Sheet& to, size_t from, size_t count) const // to: that many texels of part c, the first of them is number 'from'
    {
        const tuval::Sheet& x = s[c];
        if (!x.any()) return;
        for (size_t i = 0; i < count; ++i) {
            if (!x.ink.empty() && x.ink[from + i] >= .004f) to.add_black(i, x.ink[from + i], count);
            if (!x.dye.empty() && x.dye[from + i][3] >= .004f) { const tuval::Dye& d = x.dye[from + i]; to.add_dye(i, {d[0] * d[3], d[1] * d[3], d[2] * d[3], d[3]}, count); }
        }
    }
};

// --- the file ---------------------------------------------------------------------------------------------------

inline std::vector<uint8_t> pack(const Ops& ops)
{
    std::vector<uint8_t> b;
    auto put = [&](const void* p, size_t n) { b.insert(b.end(), static_cast<const uint8_t*>(p), static_cast<const uint8_t*>(p) + n); };
    auto num = [&](auto v) { put(&v, sizeof v); };
    put("NOSEEC1", 8);
    num(uint32_t(ops.size()));
    for (const auto& o : ops) {
        for (uint8_t v : {uint8_t(o->kind), uint8_t(o->shape), uint8_t(o->on), uint8_t(0)}) num(v);
        num(o->alpha); num(o->colour); num(uint32_t(o->d.size()));
        put(o->d.data(), o->d.size() * sizeof(Dab));
        if (o->kind != STAMP) continue;
        const Stencil none, &s = o->s ? *o->s : none;
        num(uint16_t(s.name.size())); put(s.name.data(), s.name.size());
        num(s.at); num(s.size);
        for (uint32_t t : s.tint) num(t);
    }
    return b;
}
inline uint32_t next_id() { static uint32_t n = 0; return ++n ? n : ++n; } // on the game's thread only
inline bool unpack(const std::vector<uint8_t>& b, Ops& ops)
{
    size_t at = 0;
    auto get = [&](void* p, size_t n) { if (b.size() - at < n) return false; memcpy(p, b.data() + at, n); at += n; return true; };
    char magic[8];
    uint32_t count = 0;
    size_t dabs = 0;
    if (!get(magic, 8) || memcmp(magic, "NOSEEC1", 8) || !get(&count, 4) || count > kMostDabs) return false;
    ops.clear();
    for (uint32_t i = 0; i < count; ++i) {
        auto o = std::make_shared<Op>();
        uint8_t h[4];
        uint32_t n = 0;
        if (!get(h, 4) || !get(&o->alpha, 4) || !get(&o->colour, 4) || !get(&n, 4)) return false;
        if (h[0] >= kKinds || h[1] >= kShapes || !(o->alpha > 0 && o->alpha <= 1) || (dabs += n) > kMostDabs) return false;
        o->id = next_id(); o->kind = Kind(h[0]); o->shape = Shape(h[1]); o->on = h[2] != 0; o->colour &= 0xFFFFFF;
        o->d.resize(n);
        if (n && !get(o->d.data(), n * sizeof(Dab))) return false;
        for (const Dab& d : o->d) if (d.radius() > kLargest * 1.01f) return false;
        if (o->kind == STAMP) {
            auto s = std::make_shared<Stencil>();
            uint16_t l = 0;
            if (!get(&l, 2) || l > 63) return false;
            s->name.resize(l);
            if (!get(s->name.data(), l) || !get(&s->at, sizeof s->at) || !get(&s->size, 4)) return false;
            for (uint32_t& t : s->tint) if (!get(&t, 4)) return false;
            const float* f = &s->at.p.x;
            for (int k = 0; k < 9; ++k) if (!(std::fabs(f[k]) < 3)) return false;
            if (!(s->size >= .02f && s->size <= .7f) || n != 1) return false;
            o->s = s;
        }
        ops.push_back(std::move(o));
    }
    return at == b.size();
}
inline std::string name_of(const std::vector<uint8_t>& b) // c_, and what is in it as a number: the same drawing has the same name
{
    uint64_t h = 14695981039346656037ull;
    for (uint8_t v : b) h = (h ^ v) * 1099511628211ull;
    char n[24];
    snprintf(n, sizeof n, "c_%016llx", static_cast<unsigned long long>(h));
    return n;
}

} // namespace cizim
