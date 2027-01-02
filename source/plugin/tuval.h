// Nosee Ink: paints tattoos into the picture the skin of a part reads (its UV square), texel by texel. The body tells
// for every texel which triangle of skin it is on, the flat skin of yerlesim.h tells where that is on the tattoo.
// Nothing is cut and nothing lands on other skin.
#pragma once
#include "yerlesim.h"

namespace tuval {
using namespace yer;

constexpr int kFine = 2048;     // the largest picture the game can bake for a part of the skin
constexpr int kSpare = 256;     // empty rows below every picture, see deri::make_texture
constexpr int kDraft = 1024;    // while the tattoo is being moved: a quarter of the work
constexpr int kBleed = 4;      // texels painted beyond the edge of an island, so that no seam shows
constexpr float kSoft = 0.0003f; // metres the ink spreads in the skin; less than a texel nearly everywhere

using Dye = std::array<float, 4>; // red, green, blue (sRGB 0..1, times the amount) and the amount of coloured ink

struct Mask { // how much black ink the design has, with its smaller copies; and its coloured ink, if it has any
    std::vector<std::vector<uint8_t>> level;
    std::vector<std::vector<std::array<uint8_t, 4>>> dye; // times the amount
    int n = 0;
    float left = 0, right = 1;  // where across the picture the ink begins and ends
    float lap = 1.03f;          // round a limb the ends lie over each other as far as they are frayed, so that no skin shows between them
    void measure()
    {
        const int s = 64, l = int(std::log2(n / s));
        if (n < s) return;
        int a = s, b = -1;
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) if (level[size_t(l)][size_t(y) * s + x] > 20 || (!dye.empty() && dye[size_t(l)][size_t(y) * s + x][3] > 20)) a = std::min(a, x), b = std::max(b, x);
        if (b - a <= s / 4) return;
        left = float(a) / s, right = float(b + 1) / s;
        std::vector<int> frayed; // row by row, how much is missing at both ends together
        for (int y = 0; y < s; ++y) {
            int c = s, d = -1;
            for (int x = 0; x < s; ++x) if (level[size_t(l)][size_t(y) * s + x] > 20 || (!dye.empty() && dye[size_t(l)][size_t(y) * s + x][3] > 20)) c = std::min(c, x), d = std::max(d, x);
            if (d >= 0) frayed.push_back((c - a) + (b - d));
        }
        std::sort(frayed.begin(), frayed.end());
        lap = std::clamp(1 / (1 - float(frayed[frayed.size() * 8 / 10]) / float(b + 1 - a)), 1.03f, 1.35f);
    }
    bool build(std::vector<uint8_t> top, int size)
    {
        if (size < 1 || (size & (size - 1)) || top.size() != size_t(size) * size) return false;
        n = size;
        level.assign(1, std::move(top));
        for (int s = size / 2; s; s /= 2) {
            const auto& a = level.back();
            std::vector<uint8_t> b(size_t(s) * s);
            for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
                const size_t p = size_t(y) * 2 * s * 2 + size_t(x) * 2;
                b[size_t(y) * s + x] = uint8_t((a[p] + a[p + 1] + a[p + 2 * size_t(s)] + a[p + 2 * size_t(s) + 1] + 2) / 4);
            }
            level.push_back(std::move(b));
        }
        measure();
        return true;
    }
    bool build_dye(std::vector<std::array<uint8_t, 4>> top) // after build
    {
        if (!n || top.size() != size_t(n) * n) return false;
        dye.assign(1, std::move(top));
        for (int s = n / 2; s; s /= 2) {
            const auto& a = dye.back();
            std::vector<std::array<uint8_t, 4>> b(size_t(s) * s);
            for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) for (size_t c = 0; c < 4; ++c) {
                const size_t p = size_t(y) * 2 * s * 2 + size_t(x) * 2;
                b[size_t(y) * s + x][c] = uint8_t((a[p][c] + a[p + 1][c] + a[p + 2 * size_t(s)][c] + a[p + 2 * size_t(s) + 1][c] + 2) / 4);
            }
            dye.push_back(std::move(b));
        }
        measure();
        return true;
    }
    void flat_dye(int l, float x, float y, float k, Dye& out) const // adds k times the colour there
    {
        const int s = n >> l;
        const float fx = x * s - .5f, fy = y * s - .5f, bx = std::floor(fx), by = std::floor(fy);
        const int ix = int(bx), iy = int(by);
        const float ax = fx - bx, ay = fy - by;
        for (int j = 0; j < 2; ++j) for (int i = 0; i < 2; ++i) {
            if (ix + i < 0 || iy + j < 0 || ix + i >= s || iy + j >= s) continue;
            const float w = k * (i ? ax : 1 - ax) * (j ? ay : 1 - ay) / 255.f;
            const auto& t = dye[size_t(l)][size_t(iy + j) * s + ix + i];
            for (size_t c = 0; c < 4; ++c) out[c] += w * t[c];
        }
    }
    void read_dye(float x, float y, float lod, float k, Dye& out) const
    {
        lod = std::clamp(lod, 0.f, float(dye.size() - 1));
        const int l = int(lod);
        const float f = lod - l;
        flat_dye(l, x, y, k * (1 - f), out);
        if (f > 0) flat_dye(l + 1, x, y, k * f, out);
    }
    float cover(float x, float y, float lod) const // ink of any kind
    {
        Dye d{};
        if (!dye.empty()) read_dye(x, y, lod, 1, d);
        return std::min(1.f, read(x, y, lod) + d[3]);
    }
    float flat(int l, float x, float y) const // bilinear; nothing beyond the border
    {
        const int s = n >> l;
        const float fx = x * s - .5f, fy = y * s - .5f, bx = std::floor(fx), by = std::floor(fy);
        const int ix = int(bx), iy = int(by);
        const float ax = fx - bx, ay = fy - by;
        const auto& t = level[size_t(l)];
        auto at = [&](int i, int j) { return i < 0 || j < 0 || i >= s || j >= s ? 0.f : float(t[size_t(j) * s + i]); };
        return (at(ix, iy) * (1 - ax) + at(ix + 1, iy) * ax) * (1 - ay) + (at(ix, iy + 1) * (1 - ax) + at(ix + 1, iy + 1) * ax) * ay;
    }
    float read(float x, float y, float lod) const // 0..1
    {
        lod = std::clamp(lod, 0.f, float(level.size() - 1));
        const int l = int(lod);
        const float k = lod - l, a = flat(l, x, y);
        return (k > 0 ? a + (flat(l + 1, x, y) - a) * k : a) / 255.f;
    }
};

// The texels of each triangle of one part.
struct Map {
    std::vector<uint32_t> at, px; // triangle -> first of its texels; the texels
    int n = 0;                    // texels along each side of the picture
    void build(const Mesh& m, int cat, int size)
    {
        n = size;
        const int kN = n;
        const int set = kTarget[cat];
        std::vector<int> own(size_t(kN) * kN, -1);
        for (uint32_t i = 0; i < m.t.size(); ++i) {
            if (m.t[i].cat != cat) continue;
            V2 p[3];
            for (int k = 0; k < 3; ++k) p[k] = {m.uv[m.t[i].v[k]][set].x * kN - .5f, m.uv[m.t[i].v[k]][set].y * kN - .5f};
            const float d = (p[1].x - p[0].x) * (p[2].y - p[0].y) - (p[1].y - p[0].y) * (p[2].x - p[0].x);
            if (std::fabs(d) < 1e-9f) continue;
            const int x0 = std::max(0, int(std::ceil(std::min({p[0].x, p[1].x, p[2].x})))), x1 = std::min(kN - 1, int(std::floor(std::max({p[0].x, p[1].x, p[2].x}))));
            const int y0 = std::max(0, int(std::ceil(std::min({p[0].y, p[1].y, p[2].y})))), y1 = std::min(kN - 1, int(std::floor(std::max({p[0].y, p[1].y, p[2].y}))));
            for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) {
                const float b = ((x - p[0].x) * (p[2].y - p[0].y) - (y - p[0].y) * (p[2].x - p[0].x)) / d, c = ((p[1].x - p[0].x) * (y - p[0].y) - (p[1].y - p[0].y) * (x - p[0].x)) / d;
                if (b >= -1e-4f && c >= -1e-4f && b + c <= 1.0001f) own[size_t(y) * kN + x] = int(i);
            }
        }
        for (int r = 0; r < kBleed; ++r) {
            std::vector<std::pair<uint32_t, int>> more;
            for (int y = 0; y < kN; ++y) for (int x = 0; x < kN; ++x) {
                if (own[size_t(y) * kN + x] >= 0) continue;
                for (const auto& [dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
                    const int a = x + dx, b = y + dy;
                    if (a < 0 || b < 0 || a >= kN || b >= kN || own[size_t(b) * kN + a] < 0) continue;
                    more.push_back({uint32_t(y) * kN + x, own[size_t(b) * kN + a]});
                    break;
                }
            }
            for (const auto& [p, i] : more) own[p] = i;
        }
        at.assign(m.t.size() + 1, 0);
        for (int i : own) if (i >= 0) ++at[size_t(i) + 1];
        for (size_t i = 0; i < m.t.size(); ++i) at[i + 1] += at[i];
        px.resize(at.back());
        std::vector<uint32_t> next(at.begin(), at.end() - 1);
        for (uint32_t p = 0; p < own.size(); ++p) if (own[p] >= 0) px[next[size_t(own[p])]++] = p;
    }
};

struct Sheet { // the ink of one part, 0..1 per texel; empty: none
    std::vector<float> ink;   // black
    std::vector<Dye> dye;     // coloured, lies above the black: colour (not times the amount) and amount
    bool any() const { return !ink.empty() || !dye.empty(); }
    void clear() { ink.clear(); dye.clear(); }
    // A newer tattoo lies over the older ones, whatever their colours.
    void add_black(size_t at, float s, size_t all)
    {
        if (ink.empty()) ink.assign(all, 0.f);
        const float d = dye.empty() ? 0.f : dye[at][3];
        if (d <= 0) { ink[at] += s * (1 - ink[at]); return; }
        const float left = d * (1 - s), skin = (1 - ink[at]) * (1 - d) * (1 - s);
        dye[at][3] = left;
        ink[at] = left < 0.999f ? std::clamp(1 - skin / (1 - left), 0.f, 1.f) : 0.f;
    }
    void add_dye(size_t at, const Dye& c, size_t all) // c: times the amount
    {
        if (dye.empty()) dye.assign(all, Dye{});
        Dye& o = dye[at];
        const float a = c[3] + o[3] * (1 - c[3]);
        for (size_t k = 0; k < 3; ++k) o[k] = (c[k] + o[k] * o[3] * (1 - c[3])) / a;
        o[3] = a;
    }
};

struct Look { Spot at; float w = 0, h = 0, opacity = 0.8f; bool flip = false; const Mask* mask = nullptr; bool wrap = false;
    // Parts of the body, a number for each node: the ink is left out on those in 'hide'; 'touch' tells on which there is any.
    const std::vector<uint8_t>* region = nullptr; uint32_t hide = 0; uint32_t* touch = nullptr; };

// Leaves of the bits (triangles as the picture sees them) only one piece of paper: going out from the middle of the picture
// over the skin, nearest first, each bit is taken that hangs together with one already taken there, unless that place of the
// picture already lies on other skin. So nothing is cut off and nothing is there twice.
struct Whole { // where on the picture it hangs together: 1 there, 0 beyond a tear
    int w = 0, h = 0;
    std::vector<float> v;
    float at(float x, float y) const
    {
        const float fx = std::clamp(x * w - .5f, 0.f, w - 1.001f), fy = std::clamp(y * h - .5f, 0.f, h - 1.001f);
        const int ix = int(fx), iy = int(fy);
        const float ax = fx - ix, ay = fy - iy, *p = &v[size_t(iy) * w + ix];
        const float k = (p[0] * (1 - ax) + p[1] * ax) * (1 - ay) + (p[w] * (1 - ax) + p[w + 1] * ax) * ay;
        return std::clamp((k - .4f) / .2f, 0.f, 1.f);
    }
};
template <class Bit> void hang_together(const Mesh& m, const Spot& spot, const Flat& f, float w, float h, V2 half, std::vector<Bit>& bits, Whole& out)
{
    out.v.clear();
    constexpr float kNear = 0.006f; // metres on the picture: the same place
    constexpr float kCellOf = 0.008f;
    static thread_local std::vector<uint32_t> first, next;
    static thread_local std::vector<uint8_t> taken; // 1 yes, 2 no
    static thread_local std::vector<float> way;
    first.assign(m.np.size(), UINT32_MAX); next.assign(bits.size() * 3, UINT32_MAX); taken.assign(bits.size(), 0); way.assign(bits.size(), 1e9f);
    auto off = [&](V2 a, V2 b) { return std::hypot((a.x - b.x) * w, (a.y - b.y) * h); };
    auto node = [&](uint32_t i, uint32_t k) { return m.node[m.t[bits[i].tri].v[k]]; };
    auto open = [&](uint32_t i, uint32_t k) { return !bits[i].cut || bits[i].e[k] > 0; };
    auto mid = [&](uint32_t i) { return V2{(bits[i].q[0].x + bits[i].q[1].x + bits[i].q[2].x) / 3, (bits[i].q[0].y + bits[i].q[1].y + bits[i].q[2].y) / 3}; };
    auto centre = [&](uint32_t i) { return (point(m, f, node(i, 0)) + point(m, f, node(i, 1)) + point(m, f, node(i, 2))) * (1 / 3.f); };
    float best = 9;
    uint32_t seat = UINT32_MAX;
    for (uint32_t i = 0; i < bits.size(); ++i) for (uint32_t k = 0; k < 3; ++k) {
        const uint32_t n = node(i, k);
        if (n == f.seat[0] || n == f.seat[1] || n == f.seat[2]) if (const float d = off(mid(i), half); d < best) best = d, seat = i;
        if (open(i, k)) next[i * 3 + k] = first[n], first[n] = i * 3 + k;
    }
    if (seat == UINT32_MAX) return;
    const int gw = int(w / kCellOf) + 2, gh = int(h / kCellOf) + 2;
    struct Lies { V3 p; bool any; };
    static thread_local std::vector<Lies> lies; // cell of the picture -> the skin it lies on
    lies.assign(size_t(gw) * gh, {});
    auto cells = [&](uint32_t i, auto&& go) { // the cells whose middle the bit covers, at least the one it is in
        const V2* q = bits[i].q;
        const float x0 = std::min({q[0].x, q[1].x, q[2].x}) * gw, x1 = std::max({q[0].x, q[1].x, q[2].x}) * gw, y0 = std::min({q[0].y, q[1].y, q[2].y}) * gh, y1 = std::max({q[0].y, q[1].y, q[2].y}) * gh;
        const float d = (q[1].x - q[0].x) * (q[2].y - q[0].y) - (q[1].y - q[0].y) * (q[2].x - q[0].x);
        bool any = false;
        if (std::fabs(d) > 1e-12f) for (int y = std::max(0, int(std::ceil(y0 - .5f))); y <= std::min(gh - 1, int(std::floor(y1 - .5f))); ++y) for (int x = std::max(0, int(std::ceil(x0 - .5f))); x <= std::min(gw - 1, int(std::floor(x1 - .5f))); ++x) {
            const float px = (x + .5f) / gw - q[0].x, py = (y + .5f) / gh - q[0].y, u = (px * (q[2].y - q[0].y) - py * (q[2].x - q[0].x)) / d, v = ((q[1].x - q[0].x) * py - (q[1].y - q[0].y) * px) / d;
            if (u < 0 || v < 0 || u + v > 1) continue;
            any = true;
            go(size_t(y) * gw + x, point(m, f, node(i, 0)) * (1 - u - v) + point(m, f, node(i, 1)) * u + point(m, f, node(i, 2)) * v);
        }
        const V2 c = mid(i);
        if (!any && c.x >= 0 && c.y >= 0 && c.x < 1 && c.y < 1) go(size_t(c.y * gh) * gw + size_t(c.x * gw), centre(i));
    };
    using Item = std::pair<float, uint32_t>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq;
    way[seat] = 0;
    pq.push({0.f, seat});
    while (!pq.empty()) {
        const auto [d, i] = pq.top();
        pq.pop();
        if (taken[i]) continue;
        const V3 at = centre(i);
        int all = 0, other = 0;
        cells(i, [&](size_t c, V3 p) { ++all; other += lies[c].any && len(lies[c].p - p) > 0.035f; });
        taken[i] = other * 2 > all ? 2 : 1;
        if (taken[i] == 2) continue;
        cells(i, [&](size_t c, V3 p) { if (!lies[c].any) lies[c] = {p, true}; });
        for (uint32_t k = 0; k < 3; ++k) {
            const uint32_t n = node(i, k);
            if (!open(i, k)) continue;
            auto on = [&](uint32_t j, float near_) {
                for (uint32_t o = first[j]; o != UINT32_MAX; o = next[o]) {
                    const uint32_t b = o / 3;
                    if (taken[b] || off(bits[i].q[k], bits[b].q[o % 3]) >= near_) continue;
                    if (const float e = d + len(centre(b) - at); e < way[b]) way[b] = e, pq.push({e, b});
                }
            };
            on(n, kNear);
            for (uint32_t a = m.adj_at[n]; a < m.adj_at[n + 1]; ++a) if (const uint32_t j = m.adj[a]; m.on[j] != m.on[n]) on(j, kNear + 1.7f * len(m.np[n] - m.np[j])); // from part to part
        }
    }
    uint32_t to = 0;
    for (uint32_t i = 0; i < bits.size(); ++i) if (taken[i] == 1) bits[to++] = bits[i];
    bits.resize(to);
    // Straight out from the middle the skin must go on without a jump, else what lies beyond is an island of its own.
    out.w = gw; out.h = gh;
    out.v.assign(size_t(gw) * gh, 1.f);
    for (int y = 0; y < gh; ++y) for (int x = 0; x < gw; ++x) {
        if (!lies[size_t(y) * gw + x].any) continue;
        const float dx = (x + .5f) / gw - half.x, dy = (y + .5f) / gh - half.y;
        const int n = int(std::hypot(dx * w, dy * h) / kCellOf) + 1;
        V3 last = spot.p;
        int since = 0;
        for (int k = 0; k <= n; ++k) {
            ++since;
            const int cx = std::clamp(int((half.x + dx * k / n) * gw), 0, gw - 1), cy = std::clamp(int((half.y + dy * k / n) * gh), 0, gh - 1);
            const Lies& l = lies[size_t(cy) * gw + cx];
            if (!l.any) continue;
            if (len(l.p - last) > 0.02f + 0.018f * std::min(since, 4)) { out.v[size_t(y) * gw + x] = 0; break; }
            last = l.p; since = 0;
        }
    }
    for (int r = 0; r < 4; ++r) { // a calm edge; what no skin lies under goes with the cells around it
        const std::vector<float> was = out.v;
        for (int y = 0; y < gh; ++y) for (int x = 0; x < gw; ++x) {
            const size_t c = size_t(y) * gw + x;
            if (r > 1 && lies[c].any) continue;
            float sum = 0, all = 0;
            for (int j = -1; j <= 1; ++j) for (int i = -1; i <= 1; ++i) {
                const size_t o = size_t(std::clamp(y + j, 0, gh - 1)) * gw + std::clamp(x + i, 0, gw - 1);
                const float k = lies[o].any ? 1.f : 1e-3f;
                sum += was[o] * k; all += k;
            }
            out.v[c] = sum / all;
        }
    }
    // What now hangs on by nothing goes too.
    std::vector<uint32_t> todo;
    first.assign(m.np.size(), UINT32_MAX); taken.assign(bits.size(), 0);
    float near_ = 9;
    for (uint32_t i = 0; i < bits.size(); ++i) {
        bool shows = false;
        for (uint32_t k = 0; k < 3; ++k) if (open(i, k) && out.at(bits[i].q[k].x, bits[i].q[k].y) > 0) next[i * 3 + k] = first[node(i, k)], first[node(i, k)] = i * 3 + k, shows = true;
        if (const float d = off(mid(i), half); shows && d < near_) near_ = d, todo.assign(1, i);
    }
    if (todo.empty()) return;
    taken[todo[0]] = 1;
    while (!todo.empty()) {
        const uint32_t i = todo.back();
        todo.pop_back();
        for (uint32_t k = 0; k < 3; ++k) {
            const uint32_t n = node(i, k);
            if (!open(i, k) || out.at(bits[i].q[k].x, bits[i].q[k].y) <= 0) continue;
            auto on = [&](uint32_t j, float reach) {
                for (uint32_t o = first[j]; o != UINT32_MAX; o = next[o]) if (!taken[o / 3] && off(bits[i].q[k], bits[o / 3].q[o % 3]) < reach) taken[o / 3] = 1, todo.push_back(o / 3);
            };
            on(n, kNear);
            for (uint32_t a = m.adj_at[n]; a < m.adj_at[n + 1]; ++a) if (const uint32_t j = m.adj[a]; m.on[j] != m.on[n]) on(j, kNear + 1.7f * len(m.np[n] - m.np[j]));
        }
    }
    to = 0;
    for (uint32_t i = 0; i < bits.size(); ++i) if (taken[i]) bits[to++] = bits[i];
    bits.resize(to);
}

// Adds the tattoo to the sheets. Returns the share of the design that found no skin.
inline float paint(const Mesh& m, const Map (&map)[kCats], const Look& l, Sheet (&out)[kCats])
{
    static thread_local Flat f;
    static thread_local std::vector<float> edge, all_round; // all_round: how wide the picture sees the skin once round there
    const int limb = limb_of(m, l.at);
    const bool round = limb >= 0;
    const float ink = (l.mask->right - l.mask->left) * l.w;
    const size_t N = m.np.size();
    static thread_local std::vector<V2> rolled;       // on an arm or leg: turns to the right of the spot, metres above it
    static thread_local std::vector<uint8_t> inside;  // there the picture lies round the limb, however often; elsewhere as laid flat
    yer::Sheet paper;
    bool torso = false;
    float shift = 0;
    if (round) {
        paper = sheet_at(m, l.at, limb);
        if (l.wrap) paper.co = paper.co < -0.5f ? -1.f : 1.f, // a picture that lies across the limb goes round it all the same
            paper.si = 0, shift = ((l.mask->left + l.mask->right) / 2 - .5f) * l.w; // the middle of the ink
        // A picture wider than the limb is round lies over itself. There it is narrower, so that its ends just meet.
        const float co = std::fabs(paper.co), si = std::fabs(paper.si);
        paper.need = std::min(co > 1e-3f ? ink / co : 9.f, si > 1e-3f ? l.h / si : 9.f) / l.mask->lap;
        if (l.wrap) paper.all = true;
        lay_round(m, l.at, l.w, l.h, paper, f);
        rolled.assign(N, {}); inside.assign(N, 0); edge.assign(N, 0.01f); all_round.assign(N, 0);
        for (uint32_t i = 0; i < N; ++i) {
            const float x = m.np[i].x * paper.side;
            if (V2 to; on_paper(m, paper, i, to) == 1) {
                inside[i] = 1;
                rolled[i] = upright_on(paper, m.roll[0][i]);
                all_round[i] = paper.round(m.roll[0][i].ring);
            } else if (limb) edge[i] = m.np[i].z < -0.11f ? std::clamp(x, -0.01f, 0.01f) : 0.01f; // not on to the other leg
            else if (!m.arm[i]) edge[i] = m.on[i] ? 0.01f : over_shoulder(m, i, l.wrap);
        }
    } else lay_flat(m, l.at, l.w, l.h, f);
    const float side = round ? 0.f : side_of_hand(m, f);
    if (torso = !round && side == 0 && std::fabs(l.at.p.x) < m.pit.x && !m.arm[f.seat[0]] && !m.arm[f.seat[1]] && !m.arm[f.seat[2]]; torso) {
        edge.assign(N, 0.01f); // over the shoulder on to the arm, but not on to its underside
        for (uint32_t i = 0; i < N; ++i) {
            const bool arm = m.arm[i] || (std::fabs(m.np[i].x) > m.pit.x && m.np[i].z > m.pit.z - 0.12f && dot(mirrored(m.np[i], m.np[i].x) - m.pit, m.limb) > 0);
            if (arm) edge[i] = std::min(0.01f, (m.roll[0][i].away.z + 0.1f) * 0.05f);
        }
    }
    constexpr float kRim = 0.002f; // metres over which the ink ends at the edge of the hand
    // The picture is one piece of paper: first every bit of skin it could lie on is gathered, then only what hangs together
    // with the middle of it is inked. So no cut-off piece lands on skin that merely happens to have the same place on it.
    struct Bit { uint32_t tri; int end; V2 q[3]; float e[3]; bool one, cut; Seam seam; };
    static thread_local std::vector<Bit> bits;
    bits.clear();
    constexpr int G = 64; // a coarse look at which of the design is on skin
    std::array<uint8_t, G * G> found{};
    const float soft = std::log2(std::max(1.f, kSoft / std::min(l.w, l.h) * l.mask->n));
    auto project = [&](uint32_t i) {
        const Tri& t = m.t[i];
        const uint32_t a = m.node[t.v[0]], b = m.node[t.v[1]], c = m.node[t.v[2]];
        Seam seam;
        const bool turns = round && inside[a] && inside[b] && inside[c], one = turns || whole(m, f, a, b, c);
        if (round && limb == 0 && !one && !m.arm[a] && !m.arm[b] && !m.arm[c]) return; // skin that folds at the neck
        if (torso && !one && (m.arm[a] || m.arm[b] || m.arm[c])) return; // skin that folds where the arm begins
        if (!one && !seam_of(m, f, {a, b, c}, seam)) return;
        for (int end = 0; end < (turns ? 7 : one ? 1 : seam.n); ++end) {
        V2 q[3] = {f.q[a], f.q[b], f.q[c]};
        if (!one) for (int k = 0; k < 3; ++k) q[k] = seam.q[end][k];
        // metres to the edge of this side of the hand, or to the side of the chest
        float e[3] = {side * m.face[a], side * m.face[b], side * m.face[c]};
        const bool chest = side == 0 && f.limb && std::min({m.flank[a], m.flank[b], m.flank[c]}) < kRim;
        if (chest) e[0] = m.flank[a], e[1] = m.flank[b], e[2] = m.flank[c];
        if (round || torso) e[0] = edge[a], e[1] = edge[b], e[2] = edge[c];
        const bool cut = (side != 0 || chest || round || torso) && std::min({e[0], e[1], e[2]}) < kRim;
        if (cut && std::max({e[0], e[1], e[2]}) <= 0) continue;
        if (turns) {
            for (int k = 0; k < 3; ++k) q[k] = rolled[k == 0 ? a : k == 1 ? b : c];
            for (int k = 1; k < 3; ++k) q[k].x -= std::round(q[k].x - q[0].x); // all three on the same turn
            const uint32_t n[3] = {a, b, c};
            for (int k = 0; k < 3; ++k) {
                const V2 v = turned_by(paper, (q[k].x + float(end - 3)) * all_round[n[k]], q[k].y);
                q[k] = {((l.flip ? -v.x : v.x) + shift) / l.w + .5f, .5f - v.y / l.h};
            }
        } else for (V2& v : q) v = {((l.flip ? -v.x : v.x) + shift) / l.w + .5f, .5f - v.y / l.h};
        const float x0 = std::min({q[0].x, q[1].x, q[2].x}), x1 = std::max({q[0].x, q[1].x, q[2].x}), y0 = std::min({q[0].y, q[1].y, q[2].y}), y1 = std::max({q[0].y, q[1].y, q[2].y});
        const float reach = 0.01f;
        if (x1 < -reach || x0 > 1 + reach || y1 < -reach || y0 > 1 + reach) continue;
        Bit bit{i, end, {q[0], q[1], q[2]}, {e[0], e[1], e[2]}, one, cut, {}};
        if (!one) bit.seam = seam;
        bits.push_back(bit);
        }
    };
    for (uint32_t i = 0; i < m.t.size(); ++i) project(i);
    // Shown or not, per node, made smooth: the ink ends in a clean line, not along the triangles.
    static thread_local std::vector<float> shown, before;
    const bool hides = l.region && l.hide;
    if (hides) {
        shown.assign(N, 1.f);
        for (size_t i = 0; i < N; ++i) if (l.hide >> (*l.region)[i] & 1) shown[i] = 0;
        for (int turn = 0; turn < 4; ++turn) {
            before = shown;
            for (size_t i = 0; i < N; ++i) {
                float sum = before[i];
                for (uint32_t k = m.adj_at[i]; k < m.adj_at[i + 1]; ++k) sum += before[m.adj[k]];
                shown[i] = sum / float(1 + m.adj_at[i + 1] - m.adj_at[i]);
            }
        }
    }
    std::array<uint32_t, 32> inked{};
    static thread_local Whole piece;
    hang_together(m, l.at, f, l.w, l.h, {.5f + shift / l.w, .5f}, bits, piece);
    // The centreline ends before the wrist. Keep the periodic mapping on
    // complete distal arm faces only. Do not change the hand/shoulder solve.
    const size_t ordinary = bits.size();
    static thread_local std::vector<uint8_t> covered;
    // Index by map entry, independent of ink/alpha or other tattoos.
    const bool repair = l.wrap && limb == 0;
    if (repair) covered.assign(map[0].px.size(), 0);
    if (repair) {
        auto distal = [&](uint32_t n) {
            const auto& u = m.roll[0][n];
            return m.arm[n] && m.hand[n] > 0.025f && m.flank[n] >= 0 &&
                u.s >= m.line[0].from + 0.05f && on_sheet(m, paper, n, m.on[n]);
        };
        auto eligible = [&](uint32_t i) {
            const auto& t = m.t[i];
            return t.cat == 0 && distal(m.node[t.v[0]]) && distal(m.node[t.v[1]]) && distal(m.node[t.v[2]]);
        };
        for (uint32_t n = 0; n < N; ++n) if (!inside[n] && distal(n)) {
            inside[n] = 1;
            rolled[n] = upright_on(paper, m.roll[0][n]);
            all_round[n] = paper.need;
        }
        for (uint32_t i = 0; i < m.t.size(); ++i) if (eligible(i)) project(i);
    }
    for (const Bit& bit : bits) {
        const bool fallback = size_t(&bit - bits.data()) >= ordinary;
        const uint32_t i = bit.tri;
        const Tri& t = m.t[i];
        const Seam& seam = bit.seam;
        const V2 (&q)[3] = bit.q;
        const float (&e)[3] = bit.e;
        const bool one = bit.one, cut = bit.cut;
        const int end = bit.end;
        const float x0 = std::min({q[0].x, q[1].x, q[2].x}), x1 = std::max({q[0].x, q[1].x, q[2].x}), y0 = std::min({q[0].y, q[1].y, q[2].y}), y1 = std::max({q[0].y, q[1].y, q[2].y});
        const float qd = (q[1].x - q[0].x) * (q[2].y - q[0].y) - (q[1].y - q[0].y) * (q[2].x - q[0].x);
        if (std::fabs(qd) > 1e-12f)
            for (int y = std::max(0, int(y0 * G - .5f)); y <= std::min(G - 1, int(y1 * G)); ++y) for (int x = std::max(0, int(x0 * G - .5f)); x <= std::min(G - 1, int(x1 * G)); ++x) {
                const float px = (x + .5f) / G - q[0].x, py = (y + .5f) / G - q[0].y;
                const float u = (px * (q[2].y - q[0].y) - py * (q[2].x - q[0].x)) / qd, v = ((q[1].x - q[0].x) * py - (q[1].y - q[0].y) * px) / qd;
                if (u >= -.01f && v >= -.01f && u + v <= 1.01f && (!cut || e[0] + u * (e[1] - e[0]) + v * (e[2] - e[0]) > 0) && (piece.v.empty() || piece.at((x + .5f) / G, (y + .5f) / G) > 0)) found[size_t(y) * G + x] = 1;
            }
        const Map& mp = map[t.cat];
        if (mp.at[i] == mp.at[i + 1]) continue;
        const int kN = mp.n;
        const int set = kTarget[t.cat];
        V2 p[3];
        for (int k = 0; k < 3; ++k) p[k] = {m.uv[t.v[k]][set].x * kN - .5f, m.uv[t.v[k]][set].y * kN - .5f};
        const double d = (double(p[1].x) - p[0].x) * (double(p[2].y) - p[0].y) - (double(p[1].y) - p[0].y) * (double(p[2].x) - p[0].x);
        if (std::fabs(d) < 1e-9) continue;
        double g[2][2]; // a step of one texel, on the design
        for (int k = 0; k < 2; ++k) {
            const double e1 = k ? q[1].y - q[0].y : q[1].x - q[0].x, e2 = k ? q[2].y - q[0].y : q[2].x - q[0].x;
            g[k][0] = (e1 * (double(p[2].y) - p[0].y) - e2 * (double(p[1].y) - p[0].y)) / d;
            g[k][1] = (e2 * (double(p[1].x) - p[0].x) - e1 * (double(p[2].x) - p[0].x)) / d;
        }
        const float size = std::sqrt(float(std::max(std::fabs(g[0][0] * g[1][1] - g[0][1] * g[1][0]), 1e-12))) * l.mask->n;
        const float lod = std::max(std::log2(size), soft);
        const double en[2] = {((e[1] - e[0]) * (double(p[2].y) - p[0].y) - (e[2] - e[0]) * (double(p[1].y) - p[0].y)) / d,
                              ((e[2] - e[0]) * (double(p[1].x) - p[0].x) - (e[1] - e[0]) * (double(p[2].x) - p[0].x)) / d};
        const float gx[2] = {float(g[0][0]), float(g[0][1])}, gy[2] = {float(g[1][0]), float(g[1][1])};
        double lead[3][3]; // of the other ends over this one: at the first corner, and a step of one texel
        const int others = one ? 0 : seam.n;
        for (int o = 0; o < others; ++o) {
            const double l0 = seam.lead[o][0] - seam.lead[end][0], l1 = seam.lead[o][1] - seam.lead[end][1] - l0, l2 = seam.lead[o][2] - seam.lead[end][2] - l0;
            lead[o][0] = l0;
            lead[o][1] = (l1 * (double(p[2].y) - p[0].y) - l2 * (double(p[1].y) - p[0].y)) / d;
            lead[o][2] = (l2 * (double(p[1].x) - p[0].x) - l1 * (double(p[2].x) - p[0].x)) / d;
        }
        const uint32_t corner[3] = {m.node[t.v[0]], m.node[t.v[1]], m.node[t.v[2]]};
        const int region = l.region ? (*l.region)[corner[0]] & 31 : 0;
        double sg[3] = {1, 0, 0}; // shown: at the first corner, and a step of one texel
        if (hides) {
            const double s0 = shown[corner[0]], s1 = shown[corner[1]] - s0, s2 = shown[corner[2]] - s0;
            sg[0] = s0;
            sg[1] = (s1 * (double(p[2].y) - p[0].y) - s2 * (double(p[1].y) - p[0].y)) / d;
            sg[2] = (s2 * (double(p[1].x) - p[0].x) - s1 * (double(p[2].x) - p[0].x)) / d;
        }
        Sheet& to = out[t.cat];
        const size_t whole_sheet = size_t(kN) * kN;
        for (uint32_t k = mp.at[i]; k < mp.at[i + 1]; ++k) {
            const uint32_t at = mp.px[k];
            const double dx = at % kN - double(p[0].x), dy = at / kN - double(p[0].y);
            bool mine = true;
            for (int o = 0; o < others && mine; ++o) if (const double v = lead[o][0] + lead[o][1] * dx + lead[o][2] * dy; o != end && (v > 0 || (v == 0 && o < end))) mine = false;
            if (!mine) continue;
            const float x = float(q[0].x + g[0][0] * dx + g[0][1] * dy), y = float(q[0].y + g[1][0] * dx + g[1][1] * dy);
            if (x < 0 || y < 0 || x > 1 || y > 1) continue;
            const float in = (cut ? std::clamp(float(e[0] + en[0] * dx + en[1] * dy) / kRim, 0.f, 1.f) : 1.f) * (fallback || piece.v.empty() ? 1.f : piece.at(x, y));
            if (in <= 0) continue;
            if (repair && t.cat == 0) {
                if (fallback && covered[k]) continue;
                if (!fallback) covered[k] = 1;
            }
            const float seen = hides ? std::clamp(float(sg[0] + sg[1] * dx + sg[2] * dy - .5) * 10 + .5f, 0.f, 1.f) : 1.f;
            if (seen <= 0 && !l.touch) continue;
            // Four looks at a finer copy around the texel: as calm as one at the coarse copy, but far sharper.
            float s = 0;
            Dye tint{};
            for (const auto& [i4, j4] : {std::pair{-.25f, -.25f}, {.25f, -.25f}, {-.25f, .25f}, {.25f, .25f}}) {
                const float sx = x + gx[0] * i4 + gx[1] * j4, sy = y + gy[0] * i4 + gy[1] * j4;
                s += l.mask->read(sx, sy, lod - 1);
                if (!l.mask->dye.empty()) l.mask->read_dye(sx, sy, lod - 1, .25f * l.opacity * in * seen, tint);
            }
            if (l.touch && l.mask->cover(x, y, lod) * in > .3f) ++inked[size_t(region)];
            s *= .25f * l.opacity * in * seen;
            if (s >= 0.004f) to.add_black(at, s, whole_sheet);
            if (tint[3] >= 0.004f) to.add_dye(at, tint, whole_sheet);
        }
    }
    if (l.touch) {
        uint32_t sum = 0;
        for (uint32_t n : inked) sum += n;
        *l.touch = 0;
        for (uint32_t k = 0; k < 32; ++k) if (inked[k] * 400ull > sum) *l.touch |= 1u << k; // not a stray texel or two
    }
    float all = 0, lost = 0;
    const float lod = std::log2(float(l.mask->n) / G);
    for (int y = 0; y < G; ++y) for (int x = 0; x < G; ++x) {
        const float s = l.mask->cover((x + .5f) / G, (y + .5f) / G, lod);
        all += s;
        if (!found[size_t(y) * G + x]) lost += s;
    }
    return all > 0 ? lost / all : 1.f;
}

// The game's own black tattoos are no pictures: green says dark, middle or light ink, alpha how much of it, and the
// colour stands in the layer (deri.h). Ours are made the same way, all in the middle tone as most of the game's are.
constexpr uint32_t kInk = 0x00008000;
inline void colour(const Sheet& s, std::vector<uint32_t>& out)
{
    if (s.ink.empty()) return out.clear();
    out.assign(s.ink.size(), kInk);
    for (size_t i = 0; i < out.size(); ++i) out[i] |= uint32_t(s.ink[i] * 255.f + .5f) << 24;
}
// Its coloured tattoos are plain pictures, with no colour in the layer. The game reads our texture without a curve, so the
// colours are written as linear light.
// rim: the colour where there is no ink, if it is known already. Gives back the one used.
inline uint32_t colour_dye(const Sheet& s, std::vector<uint32_t>& out, const uint32_t* rim = nullptr)
{
    if (s.dye.empty()) return out.clear(), 0;
    static const auto light = [] {
        std::array<uint8_t, 1025> t{};
        for (size_t i = 0; i < t.size(); ++i) {
            const float x = float(i) / 1024.f;
            t[i] = uint8_t((x <= .04045f ? x / 12.92f : std::pow((x + .055f) / 1.055f, 2.4f)) * 255.f + .5f);
        }
        return t;
    }();
    auto pack = [&](const Dye& d) {
        uint32_t o = 0;
        for (size_t k = 0; k < 3; ++k) o |= uint32_t(light[size_t(std::clamp(d[k], 0.f, 1.f) * 1024.f)]) << (8 * k);
        return o;
    };
    double sum[4]{};
    if (!rim) for (const Dye& d : s.dye) if (d[3] > 0) { for (size_t k = 0; k < 3; ++k) sum[k] += double(d[k]) * d[3]; sum[3] += d[3]; }
    const double w = sum[3] > 0 ? sum[3] : 1;
    const uint32_t around = rim ? *rim : pack({float(sum[0] / w), float(sum[1] / w), float(sum[2] / w), 0}); // no dark rim where the ink ends
    out.resize(s.dye.size());
    for (size_t i = 0; i < out.size(); ++i) out[i] = (s.dye[i][3] > 0 ? pack(s.dye[i]) : around) | uint32_t(std::min(s.dye[i][3], 1.f) * 255.f + .5f) << 24;
    return around;
}

} // namespace tuval
