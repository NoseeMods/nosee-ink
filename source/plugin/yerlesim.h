// Nosee Ink: the skin as a surface. Walking over it, and laying it flat around a tattoo.
#pragma once
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <queue>
#include <string>
#include <tuple>
#include <unordered_map>
#include <vector>

namespace yer {

struct V2 { float x = 0, y = 0; };
struct V3 { float x = 0, y = 0, z = 0; };
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float len(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 norm(V3 a) { const float l = len(a); return l > 1e-9f ? a * (1 / l) : V3{0, 0, 1}; }
inline V3 flat(V3 v, V3 n) { return v - n * dot(v, n); }

constexpr int kSets = 6, kCats = 3;
constexpr int kTarget[kCats] = {1, 1, 0};     // the UV set in which the skin of a part reads its tattoo picture
constexpr float kNoUv = -50.f;

struct Tri { uint32_t v[3]; uint8_t cat; float area; };

struct Mesh {
    std::vector<V3> p, n;                         // per vertex
    std::vector<uint32_t> cat, node;              // per vertex; node: vertices at one place on one part
    std::vector<uint32_t> same;                   // per vertex: the first one at this place with the same UV in the target set
    std::vector<std::array<V2, kSets>> uv;
    std::vector<Tri> t;
    std::vector<V3> np, nn;                       // per node
    std::vector<V3> cp, cn;                       // the same with a calm face: no nose, lips or eyes stand out (calm_face)
    std::vector<uint32_t> adj_at, adj;            // node -> neighbour nodes, across the parts too
    struct Tie { uint32_t node = 0, at[3]{}; float w[3]{}; bool over = false; };
    std::vector<Tie> ties;                        // where head and legs lie on the torso: a node of theirs and its place there
    std::vector<float> face, hand;                // per node of an arm: metres to the line between the back of the hand (above 0) and the palm; to the hand
    V3 pit, limb, joint;                          // left side: the armpit, the way down the arm, the middle of the arm there
    std::vector<float> flank;                     // per node: below 0 on the side of the chest that looks at the arm
    std::vector<uint8_t> arm;                     // per node: on an arm
    // The middle line of the left arm, of the left leg and of the body, downwards; the right arm and leg are their mirror
    // images. from, to: where a picture round it may lie, in metres down the line. ring: once round it there, in metres;
    // part: how much of that lies before each of kRing steps of the way round.
    static constexpr int kRing = 48;
    struct Limb { std::vector<V3> c, t; std::vector<float> s; float from = 0, to = 0; std::vector<float> ring; std::vector<std::array<float, kRing + 1>> part; } line[3];
    struct Roll { float s = 0, u = 0, ring = 1, out = 9; V3 away, along; }; // a node on its limb: down it, the way round (1: once), once round there
    std::vector<uint8_t> on;                      // per node: its part
    std::vector<Roll> roll[2];                    // per node: on its arm or leg, as if on the left; on the body
    std::unordered_map<uint64_t, std::vector<uint32_t>> grid; // cell -> triangles
    bool ready() const { return !t.empty(); }
};

constexpr float kCell = 0.03f;
inline uint64_t cell(int x, int y, int z) { return uint64_t(x + 512) << 40 | uint64_t(y + 512) << 20 | uint64_t(z + 512); }
inline int ci(float v) { return int(std::floor(v / kCell)); }

struct Spot { V3 p, n, up; };                     // up: the picture's up direction, along the skin

// The point of triangle abc nearest to p, as weights of its corners.
inline V3 closest(V3 p, V3 a, V3 b, V3 c)
{
    const V3 ab = b - a, ac = c - a, ap = p - a;
    const float d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0 && d2 <= 0) return {1, 0, 0};
    const V3 bp = p - b;
    const float d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) return {0, 1, 0};
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) { const float v = d1 / (d1 - d3); return {1 - v, v, 0}; }
    const V3 cp = p - c;
    const float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0 && d5 <= d6) return {0, 0, 1};
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) { const float w = d2 / (d2 - d6); return {1 - w, 0, w}; }
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) { const float w = (d4 - d3) / ((d4 - d3) + (d5 - d6)); return {0, 1 - w, w}; }
    const float s = va + vb + vc;
    if (!(std::fabs(s) > 1e-20f)) return {1, 0, 0};
    return {va / s, vb / s, vc / s};
}

// Parts the hands into back and palm, fingers and thumb too. The middle of either side is known from the layout of the
// skin's picture, which both bodies share; the line between lies as far from the one as from the other, over the skin.
inline void part_hands(Mesh& m)
{
    struct Box { float u0, u1, v0, v1; }; // of the left hand; the right one is half a picture further left
    static constexpr Box sides[2][6] = {
        {{.500f, .527f, .010f, .027f}, {.500f, .527f, .050f, .068f}, {.500f, .527f, .089f, .104f}, {.500f, .527f, .126f, .145f}, {.517f, .540f, .192f, .206f}, {.530f, .585f, .030f, .140f}},
        {{.500f, .527f, .385f, .401f}, {.500f, .527f, .347f, .364f}, {.500f, .527f, .311f, .327f}, {.500f, .527f, .278f, .293f}, {.517f, .532f, .236f, .249f}, {.530f, .575f, .280f, .390f}}};
    const size_t N = m.np.size();
    constexpr float far_off = 9;
    float wide = 0;
    for (const V3& p : m.p) wide = std::max(wide, std::fabs(p.x));
    std::vector<float> way[2];
    for (int k = 0; k < 2; ++k) {
        way[k].assign(N, far_off);
        using Item = std::pair<float, uint32_t>;
        std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq;
        for (size_t i = 0; i < m.p.size(); ++i) {
            if (m.cat[i] != 0 || std::fabs(m.p[i].x) < 0.7f * wide) continue;
            const V2 uv = m.uv[i][kTarget[0]];
            const float u = uv.x + (m.p[i].x > 0 ? 0.f : .5f);
            for (const Box& b : sides[k]) if (u > b.u0 && u < b.u1 && uv.y > b.v0 && uv.y < b.v1 && way[k][m.node[i]] > 0) way[k][m.node[i]] = 0, pq.push({0.f, m.node[i]});
        }
        while (!pq.empty()) {
            const auto [d, i] = pq.top();
            pq.pop();
            if (d > way[k][i] || d > 0.6f) continue;
            for (uint32_t a = m.adj_at[i]; a < m.adj_at[i + 1]; ++a) {
                const uint32_t j = m.adj[a];
                const float e = d + len(m.np[i] - m.np[j]);
                if (e < way[k][j]) way[k][j] = e, pq.push({e, j});
            }
        }
    }
    m.face.assign(N, 0); m.hand.assign(N, far_off);
    for (size_t i = 0; i < N; ++i) if (way[0][i] < far_off && way[1][i] < far_off) m.face[i] = (way[1][i] - way[0][i]) / 2, m.hand[i] = std::min(way[0][i], way[1][i]);
    for (int r = 0; r < 4; ++r) { // the edges of the triangles make a crooked way
        const std::vector<float> was = m.face;
        for (uint32_t i = 0; i < N; ++i) {
            if (m.hand[i] > 0.5f) continue;
            float s = was[i];
            for (uint32_t a = m.adj_at[i]; a < m.adj_at[i + 1]; ++a) s += was[m.adj[a]];
            m.face[i] = s / float(1 + m.adj_at[i + 1] - m.adj_at[i]);
        }
    }
}

inline V3 mirrored(V3 v, float side) { return side < 0 ? V3{-v.x, v.y, v.z} : v; }

// Tells the arms from the chest. Going outwards, the lowest skin jumps up where the arm leaves the body: the armpit.
inline void part_arms(Mesh& m)
{
    const size_t N = m.np.size();
    m.flank.assign(N, 0.01f); m.arm.assign(N, 0);
    std::vector<uint8_t> top(N, 0);
    for (size_t i = 0; i < m.p.size(); ++i) if (!m.cat[i]) top[m.node[i]] = 1;
    auto slice = [&](float x, float half, V3& mid) { // the lowest height there
        V3 lo{9, 9, 9}, hi{-9, -9, -9};
        for (size_t i = 0; i < N; ++i) if (top[i] && std::fabs(m.np[i].x - x) < half)
            lo = {0, std::min(lo.y, m.np[i].y), std::min(lo.z, m.np[i].z)}, hi = {0, std::max(hi.y, m.np[i].y), std::max(hi.z, m.np[i].z)};
        mid = {x, (lo.y + hi.y) / 2, (lo.z + hi.z) / 2};
        return lo.z;
    };
    V3 mid, far_mid;
    float x = 0.12f;
    const float low = slice(0.10f, 0.01f, mid);
    while (x < 0.26f && slice(x, 0.006f, mid) < low + 0.2f) x += 0.004f;
    slice(x + 0.03f, 0.012f, m.joint);
    slice(x + 0.20f, 0.012f, far_mid);
    m.limb = norm(far_mid - m.joint);
    m.pit = {x, m.joint.y, slice(x, 0.006f, mid)};
    for (size_t i = 0; i < N; ++i) {
        const float side = m.np[i].x < 0 ? -1.f : 1.f;
        const V3 p = mirrored(m.np[i], side), n = mirrored(m.nn[i], side);
        if (!top[i]) continue;
        const V3 way = p - m.joint, out = flat(way, m.limb); // the hips hang beyond the armpit too, but not round the arm
        m.arm[i] = p.x > m.pit.x - 0.04f && dot(p - m.pit, m.limb) > 0 && (p.x > m.pit.x + 0.08f || (len(out) < 0.1f && dot(n, norm(out)) > -0.1f));
        if (m.arm[i] || p.x < 0.04f || p.z > m.pit.z + 0.05f) continue;
        const V3 off = p - m.joint - m.limb * std::max(0.f, dot(p - m.joint, m.limb));
        m.flank[i] = std::min(0.01f, (dot(n, norm(off)) + 0.1f) * 0.1f);
    }
}

// Where a point lies on a limb: metres down the middle line, the way round it, how far out from it. Smooth over the joints.
struct OnLimb { float s = 0, angle = 0, out = 0; V3 along, away; };
inline OnLimb on_limb(const Mesh::Limb& l, V3 p)
{
    OnLimb o;
    float sum = 0;
    V3 mid;
    for (size_t i = 0; i < l.c.size(); ++i) {
        const V3 d = p - l.c[i];
        const float w = std::exp(-dot(d, d) / (0.05f * 0.05f)) + 1e-12f, k = dot(d, l.t[i]);
        sum += w; o.s += w * (l.s[i] + k); o.along = o.along + l.t[i] * w; mid = mid + (l.c[i] + l.t[i] * k) * w;
    }
    o.s /= sum;
    o.along = norm(o.along);
    const V3 d = p - mid * (1 / sum), e1 = norm(flat({0, 1, 0}, o.along));
    o.out = len(d);
    o.away = norm(d);
    o.angle = std::atan2(dot(d, cross(o.along, e1)), dot(d, e1));
    return o;
}
// Once round a limb at s, and how much of it lies before an angle: measured over the skin, so that a picture is as wide as it says.
inline float round_at(const Mesh::Limb& l, float s, float angle, float& ring)
{
    size_t i = 0;
    while (i + 2 < l.s.size() && l.s[i + 1] < s) ++i;
    const float k = std::clamp((s - l.s[i]) / (l.s[i + 1] - l.s[i]), 0.f, 1.f);
    ring = l.ring[i] * (1 - k) + l.ring[i + 1] * k;
    const float at = std::clamp((angle / 6.2831853f + .5f) * Mesh::kRing, 0.f, Mesh::kRing - 1e-3f);
    const size_t b = size_t(at);
    const float f = at - float(b);
    auto part = [&](size_t j) { return l.part[j][b] * (1 - f) + l.part[j][b + 1] * f; };
    return part(i) * (1 - k) + part(i + 1) * k;
}
// takes: whether a node belongs to the limb; body: both sides count, each for the other too
template <class F> void measure_rings(const Mesh& m, Mesh::Limb& l, bool body, F takes)
{
    constexpr int R = Mesh::kRing;
    const size_t S = l.c.size();
    std::vector<std::array<float, R>> sum(S), n(S);
    for (auto& a : sum) a.fill(0);
    for (auto& a : n) a.fill(0);
    for (const Tri& t : m.t) {
        if (!takes(m.node[t.v[0]]) || !takes(m.node[t.v[1]]) || !takes(m.node[t.v[2]])) continue;
        const V3 a = m.p[t.v[0]], b = m.p[t.v[1]] - a, c = m.p[t.v[2]] - a;
        const int k = std::clamp(int(std::max({len(b), len(c), len(b - c)}) / 0.006f) + 1, 1, 12);
        for (int i = 0; i < k; ++i) for (int j = 0; j < k - i; ++j) {
            const V3 p = a + b * ((i + .33f) / float(k)) + c * ((j + .33f) / float(k));
            if (!body && p.x < 0) continue;
            const OnLimb o = on_limb(l, p);
            size_t at = 0;
            for (size_t q = 1; q < S; ++q) if (std::fabs(l.s[q] - o.s) < std::fabs(l.s[at] - o.s)) at = q;
            if (std::fabs(l.s[at] - o.s) > 0.02f) continue;
            for (float w : {o.angle, -o.angle}) {
                const size_t r = size_t(std::clamp(int((w / 6.2831853f + .5f) * R), 0, R - 1));
                sum[at][r] += o.out * t.area / float(k * k); n[at][r] += t.area / float(k * k);
                if (!body) break;
            }
        }
    }
    std::vector<std::array<float, R>> far_(S);
    for (size_t i = 0; i < S; ++i) for (size_t r = 0; r < R; ++r) {
        float s = 0, w = 0;
        for (int wide = 1; w <= 0 && wide < 14; ++wide) // where nothing was found, what lies nearest
            for (int di = -wide; di <= wide; ++di) for (int dr = -wide; dr <= wide; ++dr) {
                const size_t y = size_t(std::clamp(int(i) + di, 0, int(S) - 1)), x = size_t((int(r) + dr + R) % R);
                const float g = float((wide + 1 - std::abs(di)) * (wide + 1 - std::abs(dr)));
                s += sum[y][x] * g; w += n[y][x] * g;
            }
        far_[i][r] = w > 0 ? s / w : 0.05f;
    }
    for (int k = 0; k < 6; ++k) { // calm: bumps of the skin must not bend the picture
        const auto was = far_;
        for (size_t i = 0; i < S; ++i) for (size_t r = 0; r < R; ++r)
            far_[i][r] = was[i][r] * .4f + (was[i ? i - 1 : 0][r] + was[std::min(i + 1, S - 1)][r] + was[i][(r + 1) % R] + was[i][(r + R - 1) % R]) * .15f;
    }
    l.ring.assign(S, 0); l.part.assign(S, {});
    for (size_t i = 0; i < S; ++i) {
        float way = 0;
        for (size_t r = 0; r < R; ++r) { // step r lies in the middle of bin r: from half a bin before to half a bin after
            const float a = (far_[i][r] + far_[i][(r + R - 1) % R]) / 2, b = (far_[i][r] + far_[i][(r + 1) % R]) / 2;
            way += std::hypot(b - a, (a + b) / 2 * 6.2831853f / R);
            l.part[i][r + 1] = way;
        }
        for (float& v : l.part[i]) v /= way;
        l.ring[i] = way;
    }
}
inline void find_limbs(Mesh& m) // after part_hands and part_arms
{
    const size_t N = m.np.size();
    std::vector<uint32_t> cat(N, 0);
    for (size_t i = 0; i < m.p.size(); ++i) cat[m.node[i]] = m.cat[i];
    m.on.assign(cat.begin(), cat.end());
    for (int leg = 0; leg < 2; ++leg) {
        Mesh::Limb& l = m.line[leg];
        l = {};
        const V3 down = leg ? V3{0, 0, -1} : m.limb, zero = leg ? V3{0, 0, -0.13f} : m.pit + m.limb * 0.02f, e1 = norm(flat({0, 1, 0}, down)), e2 = cross(down, e1);
        for (int i = 0; i < 45; ++i) { // slices across it, 2 cm apart
            const float at = 0.02f * i;
            if (leg && at > 0.77f) break;
            float lo[2] = {9, 9}, hi[2] = {-9, -9};
            int n = 0;
            bool ends = false; // here the hand begins
            for (size_t k = 0; k < N; ++k) {
                const V3 d = m.np[k] - zero;
                if (m.np[k].x < 0 || cat[k] != uint32_t(leg) || (!leg && !m.arm[k]) || std::fabs(dot(d, down) - at) > 0.014f) continue;
                if (!leg && m.hand[k] < 0.07f) ends = true;
                const float x = dot(d, e1), y = dot(d, e2);
                lo[0] = std::min(lo[0], x); lo[1] = std::min(lo[1], y); hi[0] = std::max(hi[0], x); hi[1] = std::max(hi[1], y);
                ++n;
            }
            if (ends) break;
            if (n >= 8) l.c.push_back(zero + down * at + e1 * ((lo[0] + hi[0]) / 2) + e2 * ((lo[1] + hi[1]) / 2)); // fewer: big triangles, the next slice will do
        }
        if (l.c.size() < 5) { l = {}; continue; }
        if (!leg) { // on inside the shoulder up to the neck, so that a picture goes over it in one piece
            std::vector<V3> in;
            for (float x = l.c[0].x - 0.015f; x > 0.07f; x -= 0.015f) {
                V3 top{0, 0, -9};
                for (size_t i = 0; i < N; ++i) if (cat[i] == 0 && !m.arm[i] && std::fabs(m.np[i].x - x) < 0.012f && m.np[i].z > top.z) top = m.np[i];
                if (top.z > 0) in.push_back({x, top.y, top.z - 0.07f});
            }
            std::reverse(in.begin(), in.end());
            const size_t n = in.size();
            l.c.insert(l.c.begin(), in.begin(), in.end());
            for (int r = 0; r < 25; ++r) { const auto was = l.c; for (size_t i = 1; i < n + 4 && i + 1 < was.size(); ++i) l.c[i] = (was[i - 1] + was[i] * 2 + was[i + 1]) * 0.25f; }
        }
        for (int r = 0; r < 6; ++r) { const auto was = l.c; for (size_t i = 1; i + 1 < was.size(); ++i) l.c[i] = (was[i - 1] + was[i] * 2 + was[i + 1]) * 0.25f; }
        for (size_t i = 0; i < l.c.size(); ++i) {
            l.t.push_back(norm(l.c[std::min(i + 1, l.c.size() - 1)] - l.c[i ? i - 1 : 0]));
            l.s.push_back(i ? l.s.back() + len(l.c[i] - l.c[i - 1]) : 0);
        }
        l.from = leg ? 0.f : on_limb(l, m.pit).s;
        l.to = l.s.back();
        measure_rings(m, l, false, [&](uint32_t i) { 
            if (cat[i] != uint32_t(leg)) return false;
            if (leg || m.arm[i]) return true;
            if (m.np[i].x < 0.05f || m.flank[i] < 0) return false;
            const OnLimb o = on_limb(l, m.np[i]);
            return o.out < 0.14f && o.away.z > -0.2f && dot(o.away, m.nn[i]) > 0;
        });
    }
    Mesh::Limb& l = m.line[2]; // the body: a straight line down, from the shoulders to where the legs part
    l = {};
    for (float z = m.pit.z + 0.10f; z > -0.13f; z -= 0.02f) {
        float lo = 9, hi = -9;
        for (size_t i = 0; i < N; ++i) if (cat[i] < 2 && !m.arm[i] && std::fabs(m.np[i].x) < m.pit.x && std::fabs(m.np[i].z - z) < 0.014f) lo = std::min(lo, m.np[i].y), hi = std::max(hi, m.np[i].y);
        if (hi > lo) l.c.push_back({0, (lo + hi) / 2, z});
    }
    if (l.c.size() < 5) l = {};
    for (int r = 0; r < 20; ++r) { const auto was = l.c; for (size_t i = 1; i + 1 < was.size(); ++i) l.c[i].y = (was[i - 1].y + was[i].y * 2 + was[i + 1].y) * 0.25f; }
    for (const V3& c : l.c) l.t.push_back({0, 0, -1}), l.s.push_back(l.c[0].z - c.z);
    if (!l.c.empty()) {
        l.to = l.s.back();
        measure_rings(m, l, true, [&](uint32_t i) { return cat[i] < 2 && !m.arm[i] && (m.np[i].z < m.pit.z - 0.1f || std::fabs(m.np[i].x) < m.pit.x + 0.03f); });
    }
    for (int k = 0; k < 2; ++k) {
        m.roll[k].assign(N, {});
        for (size_t i = 0; i < N; ++i) {
            const Mesh::Limb& on = m.line[k ? 2 : cat[i]];
            if (cat[i] > 1 || on.c.empty()) continue;
            const OnLimb o = on_limb(on, k ? m.np[i] : mirrored(m.np[i], m.np[i].x));
            Mesh::Roll& r = m.roll[k][i];
            r.s = o.s; r.out = o.out; r.away = o.away; r.along = o.along;
            r.u = round_at(on, o.s, o.angle, r.ring);
        }
    }
}
// Metres to where an arm or leg ends as something that is round: below 0 beyond it, on the shoulder, the hip, the hand or
// the foot. A picture goes on there, but follows the skin. x: metres from the middle of the body.
inline float limb_end(const Mesh& m, int limb, float s, V3 away, float x)
{
    const Mesh::Limb& l = m.line[limb];
    if (limb == 0) // over the shoulder up to the neck, below it ends at the armpit
        return std::min({std::max(s - l.from, (away.z + 0.45f) * 0.15f), l.to - s, x - 0.06f});
    return std::min(s - l.from + 0.12f * std::clamp(0.4f + away.x, 0.f, 1.f), l.to - s);
}
inline int limb_of(const Mesh& m, const Spot& s) // 0 an arm, 1 a leg, -1 neither: can a picture go round here?
{
    const V3 p = mirrored(s.p, s.p.x), n = mirrored(s.n, s.p.x);
    for (int k = 0; k < 2; ++k) {
        if (m.line[k].c.empty() || (k == 0) != (p.x > m.pit.x && p.z > -0.1f && (p.x > m.pit.x + 0.06f || dot(p - m.pit, m.limb) > -0.12f))) continue;
        const OnLimb o = on_limb(m.line[k], p);
        if (limb_end(m, k, o.s, o.away, p.x) > 0.02f && (k == 0 || (o.s > 0 && p.x > 0.035f)) && o.out < 0.14f && dot(n, o.away) > 0.2f) return k;
    }
    return -1;
}

// A picture on the face lies as if it had been put on from outside, over nose, lips and eyes: it does not follow every fold,
// or it would be torn at the mouth and squeezed beside the nose. For that the head gets a second, calm shape: every node goes to
// the plane that fits the skin around it. Skin that lies in a fold or inside the mouth takes the place of what covers it.
inline void calm_face(Mesh& m)
{
    m.cp = m.np; m.cn = m.nn;
    const size_t N = m.np.size();
    std::vector<uint8_t> head(N, 0);
    std::vector<float> area(N, 0);
    float top = -FLT_MAX;
    V3 nose{0, FLT_MAX, 0};
    for (size_t i = 0; i < m.p.size(); ++i) if (m.cat[i] == 2) {
        head[m.node[i]] = 1; top = std::max(top, m.p[i].z);
        if (m.p[i].y < nose.y) nose = m.p[i];
    }
    if (top < 0) return;
    for (const Tri& t : m.t) for (uint32_t v : t.v) area[m.node[v]] += t.area / 3;
    auto covered = [&](V3 p, V3 n) { // other skin lies within 3 cm in front of it
        const V3 from = p + n * 0.002f;
        uint64_t seen[4]{};
        for (int step = 0; step < 4; ++step) {
            const V3 q = from + n * (0.01f * float(step));
            const uint64_t c = seen[step] = cell(ci(q.x), ci(q.y), ci(q.z));
            if (step && c == seen[step - 1]) continue;
            const auto it = m.grid.find(c);
            if (it == m.grid.end()) continue;
            for (uint32_t k : it->second) {
                const V3 a = m.p[m.t[k].v[0]], e1 = m.p[m.t[k].v[1]] - a, e2 = m.p[m.t[k].v[2]] - a, h = cross(n, e2);
                const float d = dot(e1, h);
                if (std::fabs(d) < 1e-12f) continue;
                const V3 s = from - a;
                const float u = dot(s, h) / d;
                if (u < 0 || u > 1) continue;
                const V3 r = cross(s, e1);
                const float w = dot(n, r) / d;
                if (w < 0 || u + w > 1) continue;
                if (const float ahead = dot(e2, r) / d; ahead > 0 && ahead < 0.03f) return true;
            }
        }
        return false;
    };
    struct Bit { V3 p, n; float a = 0; };             // the skin seen from outside, in crumbs of 5 mm
    std::unordered_map<uint64_t, Bit> crumbs;
    for (size_t i = 0; i < N; ++i) {
        const V3 p = m.np[i];
        if (p.z < top - 0.40f || std::fabs(p.x) > 0.2f || area[i] <= 0 || covered(p, m.nn[i])) continue;
        Bit& b = crumbs[cell(int(std::floor(p.x / 0.005f)), int(std::floor(p.y / 0.005f)), int(std::floor(p.z / 0.005f)))];
        b.p = b.p + p * area[i]; b.n = b.n + m.nn[i] * area[i]; b.a += area[i];
    }
    std::vector<Bit> bits;
    for (const auto& [k, b] : crumbs) bits.push_back({b.p * (1 / b.a), norm(b.n), b.a});
    std::sort(bits.begin(), bits.end(), [](const Bit& a, const Bit& b) { return std::tie(a.p.z, a.p.x, a.p.y) < std::tie(b.p.z, b.p.x, b.p.y); }); // the same sum every time
    constexpr float kReach = 0.022f;                  // how wide the skin is that a plane is fitted to
    for (size_t i = 0; i < N; ++i) {
        if (!head[i]) continue;
        const float x = std::clamp((m.np[i].z - (nose.z - 0.085f)) / 0.03f, 0.f, 1.f), k = x * x * (3 - 2 * x); // chin and neck stay as they are
        if (k <= 0) continue;
        V3 p = m.np[i], n = m.nn[i];
        for (int turn = 0; turn < 3; ++turn) {
            V3 mid, face; float sum = 0;
            for (const Bit& b : bits) {
                const V3 d = b.p - p;
                const float l = dot(d, d) / (2 * kReach * kReach);
                if (l > 6) continue;
                const float w = std::exp(-l) * b.a * (turn ? std::max(0.f, dot(b.n, n)) : 1.f); // not the far side of an ear
                mid = mid + b.p * w; face = face + b.n * w; sum += w;
            }
            if (sum <= 0 || len(face) < 0.1f * sum) break;
            n = norm(face);
            p = p + n * dot(mid * (1 / sum) - p, n);
        }
        m.cp[i] = m.np[i] + (p - m.np[i]) * k;
        m.cn[i] = norm(m.nn[i] + (n - m.nn[i]) * k);
    }
}

inline bool finish(Mesh& m)
{
    uint32_t nodes = 0;
    for (uint32_t w : m.node) nodes = std::max(nodes, w + 1);
    if (nodes > m.p.size()) return false;
    m.np.assign(nodes, {}); m.nn.assign(nodes, {});
    for (size_t i = 0; i < m.p.size(); ++i) { m.np[m.node[i]] = m.p[i]; m.nn[m.node[i]] = m.n[i]; }
    {
        std::unordered_map<uint32_t, std::vector<uint32_t>> at;
        m.same.resize(m.p.size());
        for (uint32_t i = 0; i < m.p.size(); ++i) {
            const int set = kTarget[m.cat[i]];
            auto& v = at[m.node[i]];
            m.same[i] = i;
            for (uint32_t j : v) if (std::fabs(m.uv[i][set].x - m.uv[j][set].x) + std::fabs(m.uv[i][set].y - m.uv[j][set].y) < 1e-3f) { m.same[i] = j; break; }
            if (m.same[i] == i) v.push_back(i);
        }
    }
    std::vector<uint64_t> e;
    auto link = [&](uint32_t a, uint32_t b) { if (a != b) { e.push_back(uint64_t(a) << 32 | b); e.push_back(uint64_t(b) << 32 | a); } };
    m.grid.clear();
    for (uint32_t i = 0; i < m.t.size(); ++i) {
        Tri& t = m.t[i];
        const V3 a = m.p[t.v[0]], b = m.p[t.v[1]], c = m.p[t.v[2]];
        t.cat = uint8_t(m.cat[t.v[0]]);
        t.area = len(cross(b - a, c - a)) / 2;
        for (int k = 0; k < 3; ++k) link(m.node[t.v[k]], m.node[t.v[(k + 1) % 3]]);
        const V3 lo{std::min({a.x, b.x, c.x}), std::min({a.y, b.y, c.y}), std::min({a.z, b.z, c.z})};
        const V3 hi{std::max({a.x, b.x, c.x}), std::max({a.y, b.y, c.y}), std::max({a.z, b.z, c.z})};
        for (int x = ci(lo.x); x <= ci(hi.x); ++x)
            for (int y = ci(lo.y); y <= ci(hi.y); ++y)
                for (int z = ci(lo.z); z <= ci(hi.z); ++z) m.grid[cell(x, y, z)].push_back(i);
    }
    // Head and legs overlap the torso in a band at the neck and the hips. There the torso leads: a point of theirs that
    // lies over or under it is tied to that very place on the torso, not to the edge where the torso ends.
    std::vector<uint32_t> ncat(nodes, 0);
    for (size_t i = 0; i < m.p.size(); ++i) ncat[m.node[i]] = m.cat[i];
    m.ties.clear();
    for (uint32_t i = 0; i < nodes; ++i) {
        if (!ncat[i]) continue;
        Mesh::Tie tie;
        float best = 0.012f;
        const V3 q = m.np[i];
        for (int x = -1; x <= 1; ++x) for (int y = -1; y <= 1; ++y) for (int z = -1; z <= 1; ++z) {
            const auto it = m.grid.find(cell(ci(q.x) + x, ci(q.y) + y, ci(q.z) + z));
            if (it == m.grid.end()) continue;
            for (uint32_t k : it->second) {
                const Tri& t = m.t[k];
                if (t.cat || dot(m.n[t.v[0]], m.nn[i]) < 0.6f) continue;
                const V3 w = closest(q, m.p[t.v[0]], m.p[t.v[1]], m.p[t.v[2]]);
                const V3 off = m.p[t.v[0]] * w.x + m.p[t.v[1]] * w.y + m.p[t.v[2]] * w.z - q;
                const float d = len(off);
                if (d >= best) continue;
                best = d;
                const V3 n = norm(m.n[t.v[0]] * w.x + m.n[t.v[1]] * w.y + m.n[t.v[2]] * w.z);
                tie = {i, {m.node[t.v[0]], m.node[t.v[1]], m.node[t.v[2]]}, {w.x, w.y, w.z}, len(flat(off, n)) < 0.001f};
            }
        }
        if (best >= 0.012f) continue;
        for (uint32_t k : tie.at) link(i, k);
        if (tie.over) m.ties.push_back(tie);
    }
    std::sort(e.begin(), e.end());
    e.erase(std::unique(e.begin(), e.end()), e.end());
    m.adj_at.assign(nodes + 1, 0);
    m.adj.resize(e.size());
    for (size_t i = 0; i < e.size(); ++i) { ++m.adj_at[size_t(e[i] >> 32) + 1]; m.adj[i] = uint32_t(e[i]); }
    for (uint32_t i = 0; i < nodes; ++i) m.adj_at[i + 1] += m.adj_at[i];
    part_hands(m);
    part_arms(m);
    find_limbs(m);
    calm_face(m);
    return true;
}

inline bool load(const std::string& path, Mesh (&out)[2])
{
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    char magic[4]; uint32_t ver = 0;
    bool ok = fread(magic, 1, 4, f) == 4 && !memcmp(magic, "NINK", 4) && fread(&ver, 4, 1, f) == 1 && ver == 1;
    struct Raw { V3 p, n; uint32_t c, w; V2 uv[kSets]; };
    static_assert(sizeof(Raw) == 80);
    for (int s = 0; s < 2 && ok; ++s) {
        uint32_t h[2];
        ok = fread(h, 4, 2, f) == 2 && h[0] && h[0] < 300000 && h[1] && h[1] < 300000;
        if (!ok) break;
        std::vector<Raw> v(h[0]);
        std::vector<uint32_t> t(size_t(h[1]) * 3);
        ok = fread(v.data(), sizeof(Raw), v.size(), f) == v.size() && fread(t.data(), 4, t.size(), f) == t.size();
        for (size_t i = 0; ok && i < v.size(); ++i) ok = v[i].c < kCats && v[i].w < h[0];
        for (size_t i = 0; ok && i < t.size(); ++i) ok = t[i] < h[0];
        if (!ok) break;
        Mesh& m = out[s];
        m = Mesh{};
        for (const Raw& r : v) {
            m.p.push_back(r.p); m.n.push_back(norm(r.n)); m.cat.push_back(r.c); m.node.push_back(r.w);
            std::array<V2, kSets> u; memcpy(u.data(), r.uv, sizeof r.uv); m.uv.push_back(u);
        }
        for (size_t i = 0; i < t.size(); i += 3) m.t.push_back({{t[i], t[i + 1], t[i + 2]}, 0, 0});
        ok = finish(m);
    }
    fclose(f);
    return ok;
}

struct Hit { int tri = -1; V3 p, n; float d = 0; };

// The skin nearest to p that faces the same way as n: a finger beside the thigh is not the thigh.
inline Hit nearest(const Mesh& m, V3 p, V3 n, float reach = 0.05f)
{
    Hit h;
    float best = reach;
    const int r = int(std::ceil(reach / kCell));
    const int cx = ci(p.x), cy = ci(p.y), cz = ci(p.z);
    for (int ring = 0; ring <= r; ++ring) {
        if (h.tri >= 0 && (ring - 1) * kCell > best) break;
        for (int x = -ring; x <= ring; ++x) for (int y = -ring; y <= ring; ++y) for (int z = -ring; z <= ring; ++z) {
            if (std::max({std::abs(x), std::abs(y), std::abs(z)}) != ring) continue;
            const auto it = m.grid.find(cell(cx + x, cy + y, cz + z));
            if (it == m.grid.end()) continue;
            for (uint32_t i : it->second) {
                const Tri& t = m.t[i];
                const V3 a = m.p[t.v[0]], b = m.p[t.v[1]], c = m.p[t.v[2]];
                const V3 w = closest(p, a, b, c);
                const V3 q = a * w.x + b * w.y + c * w.z;
                const float d = len(q - p);
                if (d >= best) continue;
                const V3 nn = norm(m.n[t.v[0]] * w.x + m.n[t.v[1]] * w.y + m.n[t.v[2]] * w.z);
                if (dot(nn, n) < 0.25f) continue;
                best = d; h = {int(i), q, nn, d};
            }
        }
    }
    return h;
}

inline V3 any_up(V3 n) // up along the skin: the body's up, or on a level surface its back
{
    V3 u = flat({0, 0, 1}, n);
    if (len(u) < 0.2f) u = flat({0, 1, 0}, n);
    return norm(u);
}

// Upright at a place: up the body, on an arm towards the shoulder, laid along the skin. Its length tells how clear that is;
// on top of the head or of a shoulder it is not.
inline V3 upright(const Mesh& m, V3 p, V3 n)
{
    const float x = std::clamp((std::fabs(p.x) - m.pit.x + 0.07f) / 0.12f, 0.f, 1.f), k = x * x * (3 - 2 * x);
    auto along = [&](int limb) { return m.line[limb].c.empty() ? limb ? V3{0, 0, -1} : mirrored(m.limb, p.x) : mirrored(on_limb(m.line[limb], mirrored(p, p.x)).along, p.x); };
    const float down = k > 0 ? 0.f : std::clamp((-0.10f - p.z) / 0.08f, 0.f, 1.f);
    if (down > 0) return flat(norm(V3{0, 0, 1} * (1 - down) - along(1) * down), n);
    return flat(k > 0 ? norm(V3{0, 0, 1} * (1 - k) - along(0) * k) : V3{0, 0, 1}, n);
}
inline float angle_at(const Mesh& m, const Spot& s) // degrees the picture is turned from upright, clockwise
{
    V3 u = upright(m, s.p, s.n);
    if (len(u) < 0.05f) u = any_up(s.n);
    return -std::atan2(dot(cross(u, s.up), s.n), dot(u, s.up)) * 57.29578f;
}

inline bool place(const Mesh& m, V3 p, V3 n, V3 up, Spot& out, float reach = 0.05f)
{
    const Hit h = nearest(m, p, n, reach);
    if (h.tri < 0) return false;
    V3 u = flat(up, h.n);
    out = {h.p, h.n, len(u) > 0.05f ? norm(u) : any_up(h.n)};
    return true;
}

// Between the chest and the belly, on the front.
inline bool start(const Mesh& m, Spot& out)
{
    float lo = FLT_MAX, hi = -FLT_MAX;
    for (size_t i = 0; i < m.p.size(); ++i)
        if (m.cat[i] == 0 && std::fabs(m.p[i].x) < 0.12f) lo = std::min(lo, m.p[i].z), hi = std::max(hi, m.p[i].z);
    if (!(hi > lo)) return false;
    // Fingers point to the front, so the front is the side the hands are on.
    float front = 0;
    for (size_t i = 0; i < m.p.size(); ++i)
        if (m.cat[i] == 0 && std::fabs(m.p[i].x) > 0.45f) front += m.p[i].y;
    front = front < 0 ? -1.f : 1.f;
    return place(m, {0, front * 0.12f, lo + (hi - lo) * 0.46f}, {0, front, 0}, {0, 0, 1}, out, 0.12f);
}

inline V3 turn(V3 v, V3 axis, float rad)
{
    const float c = std::cos(rad), s = std::sin(rad);
    return v * c + cross(axis, v) * s + axis * (dot(axis, v) * (1 - c));
}
// Carries a direction along the skin from normal a to normal b.
inline V3 carry(V3 v, V3 a, V3 b)
{
    const V3 ax = cross(a, b);
    const float s = len(ax);
    return s < 1e-6f ? flat(v, b) : flat(turn(v, ax * (1 / s), std::atan2(s, dot(a, b))), b);
}

// Moves along the skin; dir is a direction on the skin and is carried along, dist in metres. Returns the way made.
inline float walk(const Mesh& m, Spot& s, V3& dir, float dist)
{
    float made = 0;
    while (dist > 1e-6f) {
        const float st = std::min(dist, 0.004f);
        dist -= st;
        const V3 d = flat(dir, s.n);
        if (len(d) < 1e-4f) break;
        const Hit h = nearest(m, s.p + norm(d) * st, s.n, 0.025f);
        if (h.tri < 0 || len(h.p - s.p) < st * 0.2f) break; // the edge of the skin (mouth, nails)
        dir = carry(dir, s.n, h.n);
        s.up = norm(carry(s.up, s.n, h.n));
        s.p = h.p; s.n = h.n;
        made += st;
    }
    return made;
}

// What looks upright on skin that faces n, as unit vectors in the space it is seen in; away: from whoever stands before the
// body. Up, or on skin that faces up what lies further back, on skin that faces down what lies nearer: as one goes on over
// it from the front. Its length tells how clear that is.
inline V3 seen_up(V3 n, V3 away)
{
    return flat(norm(V3{0, 0, 1} + away * (0.5f * n.z * std::fabs(n.z))), n);
}
inline float angle_to(const Spot& s, V3 u) // degrees the picture is turned from u, clockwise
{
    return -std::atan2(dot(cross(u, s.up), s.n), dot(u, s.up)) * 57.29578f;
}
// Carried along the skin a picture turns a little by itself. This brings it back to the angle it was given, little by little
// where upright is not clear. Beyond the top of an arm or a shoulder it would have to turn over: there it stays as it was
// pushed, and has another angle from then on. made: metres walked; u: what looks upright there.
inline void steady(Spot& s, V3 u, float& degrees, float made)
{
    const float clear = std::clamp((len(u) - 0.25f) / 0.35f, 0.f, 1.f);
    if (clear <= 0) return;
    const float off = std::remainder(angle_to(s, u) - degrees, 360.f), most = made * 60 * 57.29578f * clear;
    if (std::fabs(off) > 40) { degrees = std::remainder(degrees + off, 360.f); return; }
    s.up = norm(flat(turn(s.up, s.n, std::clamp(off, -most, most) / 57.29578f), s.n));
}

// Skin around a spot, laid flat: node -> metres to the right and up in the picture's axes.
struct Flat {
    bool calm = false;                            // laid over the calm shape of the face
    uint32_t seat[3]{};           // the triangle under the spot, and where in it the spot is
    V3 in;
    std::vector<V2> q;
    std::vector<uint8_t> on;
    bool limb = false;            // the spot is on an arm or the shoulder (not on a hip): nothing goes on to the side of the chest
};

inline bool armpit(const Mesh& m, uint32_t a, uint32_t b) // an edge from the side of the chest to the arm
{
    return m.arm[a] != m.arm[b] && std::min(m.flank[a], m.flank[b]) < 0;
}

// Skin as a sheet of paper laid round a limb or the body sees it: straight down the limb, and measured over the skin on the
// way round. So the lines of a picture stay straight, whatever bends below them.
struct Sheet { int limb = -1; float side = 1, s = 0, u = 0, way = 1, co = 1, si = 0, need = 0;
    // The arm leads up to the shoulder, the shoulder leads in to the neck. A picture on the front or the back of an arm does
    // not turn on to the chest or the back there but goes on up: lift is the way round to the top, low where that begins.
    float lift = 0, low = 0, begun = 0;
    float risen(float at) const { const float t = std::clamp((low - at) / 0.14f, 0.f, 1.f); return t * t * (3 - 2 * t); }
    bool all = false; // every way round is as wide as need, not only the narrower ones
    float round(float ring) const { return all ? need : std::max(ring, need); } // how wide the picture sees the skin once round there
};
inline Sheet sheet_at(const Mesh& m, const Spot& at, int limb)
{
    Sheet r;
    r.limb = limb;
    r.side = limb < 2 && at.p.x < 0 ? -1.f : 1.f;
    const Mesh::Limb& l = m.line[limb];
    const OnLimb o = on_limb(l, mirrored(at.p, r.side));
    float ring;
    r.s = o.s; r.u = round_at(l, o.s, o.angle, ring);
    if (limb == 0) {
        const V3 inner = l.t[0], e1 = norm(flat({0, 1, 0}, inner)), top = flat({0, 0, 1}, inner);
        const float d = std::remainder(round_at(l, l.from * .5f, std::atan2(dot(top, cross(inner, e1)), dot(top, e1)), ring) - r.u, 1.f);
        r.lift = d * 0.7f * std::clamp((0.40f - std::fabs(d)) / 0.12f, 0.f, 1.f); // from under the arm there is no way up
        r.low = l.from + 0.05f;
        r.begun = r.risen(r.s);
    }
    r.way = -r.side;                             // which way round is to the right; in the mirror it is the other one
    const V3 up = norm(flat(mirrored(o.along * -1, r.side), at.n)), right = cross(up, at.n);
    r.co = dot(at.up, up); r.si = dot(at.up, right);
    return r;
}
inline V2 upright_on(const Sheet& r, const Mesh::Roll& n) // turns to the right of the spot (-.5 to .5), metres above it
{
    return {r.way * std::remainder(n.u - r.u - r.lift * std::max(0.f, r.risen(n.s) - r.begun), 1.f), r.s - n.s};
}
inline V2 turned_by(const Sheet& r, float x, float y) { return {x * r.co - y * r.si, x * r.si + y * r.co}; }

inline bool on_sheet(const Mesh& m, const Sheet& r, uint32_t i, uint32_t cat)
{
    const Mesh::Roll& n = m.roll[0][i];
    const float x = m.np[i].x * r.side;
    if (cat != uint32_t(r.limb) || x < 0.02f || n.out > 0.16f) return false;
    return r.limb || m.arm[i] || dot(mirrored(m.nn[i], r.side), n.away) > 0;
}

// Where a node lies on the sheet, and how much that counts (0 to 1). to: where it lies so far. Where the skin looks away from the middle
// line it lies as the paper does; the top of the shoulders and the skin between the legs follow their neighbours.
inline float on_paper(const Mesh& m, const Sheet& r, uint32_t i, V2& to)
{
    if (r.limb < 2) {
        const Mesh::Roll& n = m.roll[0][i];
        if (!on_sheet(m, r, i, m.on[i]) || m.flank[i] < 0) return 0;
        const float k = std::clamp(limb_end(m, r.limb, n.s, n.away, m.np[i].x * r.side) / 0.05f, 0.f, 1.f);
        const V2 u = upright_on(r, n);
        const float ring = r.round(n.ring);
        const V2 was = to;
        to = turned_by(r, u.x * ring, u.y);
        if (k < 1) for (float t : {-1.f, 1.f}) { // the end of the picture that is nearer
            const V2 o = turned_by(r, (u.x + t) * ring, u.y);
            if (std::hypot(o.x - was.x, o.y - was.y) < std::hypot(to.x - was.x, to.y - was.y)) to = o;
        }
        return k;
    }
    const Mesh::Roll& n = m.roll[1][i];
    if (n.out > 0.3f || m.arm[i]) return 0;
    const float x = std::clamp((dot(m.nn[i], n.away) - 0.35f) / 0.4f, 0.f, 1.f), low = -0.13f - 0.2f * std::clamp((std::fabs(n.away.x) - 0.3f) / 0.4f, 0.f, 1.f), // the outside of the hip goes on down the leg
        y = std::clamp((m.np[i].z - low) / 0.05f, 0.f, 1.f), z = std::clamp((m.pit.z + 0.10f - m.np[i].z) / 0.06f, 0.f, 1.f);
    const float k = x * y * z;
    if (k <= 0) return 0;
    const V2 u = upright_on(r, n);
    to = turned_by(r, u.x * n.ring, u.y);
    return k;
}

// From an arm a picture goes on over the shoulder to the back, the chest and the neck, but not from under the arm on to the
// side of the body: metres to where that begins, below 0 there. The line down the arm, led on inwards, tells over from under.
inline float over_shoulder(const Mesh& m, uint32_t i, bool wrap = false)
{
    return std::min({0.01f, m.flank[i], std::max((m.roll[0][i].away.z + 0.45f) * 0.05f, wrap ? -1.f : (m.np[i].z - m.pit.z + 0.10f) * 0.2f)}); // the chest and the shoulder blade beside the arm belong to it, the waist does not; a sleeve stays on the arm
}

inline const V3& point(const Mesh& m, const Flat& f, uint32_t i) { return (f.calm ? m.cp : m.np)[i]; }
inline const V3& facing(const Mesh& m, const Flat& f, uint32_t i) { return (f.calm ? m.cn : m.nn)[i]; }
inline Spot calm(const Mesh& m, const Spot& s) // where a spot lies on the calm shape of the face; elsewhere it is the same
{
    const Hit h = nearest(m, s.p, s.n);
    if (h.tri < 0 || m.t[size_t(h.tri)].cat != 2) return s;
    const Tri& t = m.t[size_t(h.tri)];
    const V3 w = closest(s.p, m.p[t.v[0]], m.p[t.v[1]], m.p[t.v[2]]);
    const uint32_t a = m.node[t.v[0]], b = m.node[t.v[1]], c = m.node[t.v[2]];
    Spot r;
    r.p = s.p + (m.cp[a] - m.np[a]) * w.x + (m.cp[b] - m.np[b]) * w.y + (m.cp[c] - m.np[c]) * w.z;
    r.n = norm(m.cn[a] * w.x + m.cn[b] * w.y + m.cn[c] * w.z);
    if (dot(m.cn[a], m.nn[a]) > 0.9999f && dot(m.cn[b], m.nn[b]) > 0.9999f && dot(m.cn[c], m.nn[c]) > 0.9999f) r.n = s.n;
    r.up = norm(carry(s.up, s.n, r.n));
    return r;
}

inline void unroll(const Mesh& m, const Spot& o, float radius, Flat& f, const Sheet* paper = nullptr)
{
    const Spot s = f.calm ? calm(m, o) : o;
    const size_t N = m.np.size();
    f.q.assign(N, {}); f.on.assign(N, 0);
    f.limb = false;
    std::vector<float> key(N, FLT_MAX), way(N, FLT_MAX); // straight distance, and the way there over the edges
    std::vector<V3> ex(N);
    std::vector<uint8_t> seed(N, 0);
    using Item = std::pair<float, uint32_t>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq;
    const V3 up = s.up, right = norm(cross(up, s.n));
    auto lay = [](V3 d, V3 x, V3 y, V3 n) { // the vector laid into the tangent plane, length kept
        const V3 t = flat(d, n);
        const float l = len(t);
        return l < 1e-9f ? V2{} : V2{dot(t, x) / l * len(d), dot(t, y) / l * len(d)};
    };
    for (uint32_t i = 0; i < N; ++i) {
        const V3 d = point(m, f, i) - s.p;
        if (std::fabs(d.x) > 0.02f || std::fabs(d.y) > 0.02f || std::fabs(d.z) > 0.02f || dot(facing(m, f, i), s.n) < 0.5f) continue;
        const float l = len(d);
        if (l > 0.02f) continue;
        f.q[i] = lay(d, right, up, s.n);
        ex[i] = norm(carry(right, s.n, facing(m, f, i)));
        key[i] = way[i] = l;
        seed[i] = 1;
        pq.push({l, uint32_t(i)});
    }
    // Where the skin is made of big triangles there may be no node near: the corners of the one under the spot always count.
    if (const Hit h = nearest(m, o.p, o.n); h.tri >= 0) {
        const Tri& t = m.t[size_t(h.tri)];
        f.in = closest(o.p, m.p[t.v[0]], m.p[t.v[1]], m.p[t.v[2]]);
        for (int k = 0; k < 3; ++k) {
            const uint32_t i = f.seat[k] = m.node[t.v[k]];
            if (seed[i]) continue;
            const V3 d = point(m, f, i) - s.p;
            const float l = len(d);
            f.q[i] = lay(d, right, up, s.n);
            ex[i] = norm(carry(right, s.n, facing(m, f, i)));
            key[i] = way[i] = l;
            seed[i] = 1;
            pq.push({l, i});
        }
        f.limb = !m.on[f.seat[0]] && std::fabs(s.p.x) > m.pit.x - 0.02f && std::min({m.flank[f.seat[0]], m.flank[f.seat[1]], m.flank[f.seat[2]]}) > 0;
    }
    while (!pq.empty()) {
        const auto [k, i] = pq.top();
        pq.pop();
        if (f.on[i] || k > key[i]) continue;
        if (!seed[i]) { // the mean of what every settled neighbour says is far smoother than one path
            float wsum = 0; V2 q{}; V3 x{};
            for (uint32_t a = m.adj_at[i]; a < m.adj_at[i + 1]; ++a) {
                const uint32_t j = m.adj[a];
                if (!f.on[j]) continue;
                const V3 d = point(m, f, i) - point(m, f, j);
                const float w = 1 / (len(d) + 1e-3f);
                const V2 e = lay(d, ex[j], norm(cross(facing(m, f, j), ex[j])), facing(m, f, j));
                const V2 c{f.q[j].x + e.x, f.q[j].y + e.y};
                // Behind an arm the two ends of the flat skin meet: only what lies on this end counts.
                if (std::hypot(c.x - f.q[i].x, c.y - f.q[i].y) > 0.004f + 0.4f * len(d)) continue;
                q.x += c.x * w; q.y += c.y * w;
                x = x + norm(carry(ex[j], facing(m, f, j), facing(m, f, i))) * w;
                wsum += w;
            }
            if (wsum > 0) { f.q[i] = {q.x / wsum, q.y / wsum}; ex[i] = norm(flat(x, facing(m, f, i))); }
        }
        if (V2 to = f.q[i]; paper) if (const float p = on_paper(m, *paper, i, to); p == 1 || (p > 0 && std::hypot(to.x - f.q[i].x, to.y - f.q[i].y) < (paper->limb < 2 ? 0.08f : 0.25f))) {
            f.q[i] = {f.q[i].x + (to.x - f.q[i].x) * p, f.q[i].y + (to.y - f.q[i].y) * p};
            const V3 u = norm(flat(paper->limb < 2 ? mirrored(m.roll[0][i].along * -1, paper->side) : V3{0, 0, 1}, facing(m, f, i))), x = cross(u, facing(m, f, i)) * paper->co - u * paper->si;
            ex[i] = norm(flat(ex[i] * (1 - p) + x * p, facing(m, f, i)));
        }
        f.on[i] = 1;
        if (std::hypot(f.q[i].x, f.q[i].y) > radius || way[i] > radius * 1.8f || (f.limb && m.flank[i] < 0) || (paper && paper->limb == 0 && !m.on[i] && !m.arm[i] && over_shoulder(m, i, paper->all) < 0)) continue;
        for (uint32_t a = m.adj_at[i]; a < m.adj_at[i + 1]; ++a) {
            const uint32_t j = m.adj[a];
            if (f.on[j] || armpit(m, i, j)) continue;
            const V2 e = lay(point(m, f, j) - point(m, f, i), ex[i], norm(cross(facing(m, f, i), ex[i])), facing(m, f, i));
            const V2 q{f.q[i].x + e.x, f.q[i].y + e.y};
            // Skin that looks the other way comes last: a leg is reached over its front, not from between the legs.
            const float d = std::sqrt(q.x * q.x + q.y * q.y) + std::max(0.f, 0.2f - dot(facing(m, f, j), s.n));
            if (d < key[j]) { key[j] = d; way[j] = way[i] + len(point(m, f, j) - point(m, f, i)); f.q[j] = q; pq.push({d, j}); }
        }
    }
}

inline bool torn(const Mesh& m, const Flat& f, uint32_t a, uint32_t b) // an edge between the two ends of the flat skin
{
    const float l = len(point(m, f, a) - point(m, f, b)), q = std::hypot(f.q[a].x - f.q[b].x, f.q[a].y - f.q[b].y);
    return q > l * 1.7f + 0.004f;
}

inline bool whole(const Mesh& m, const Flat& f, uint32_t a, uint32_t b, uint32_t c)
{
    return f.on[a] && f.on[b] && f.on[c] && !torn(m, f, a, b) && !torn(m, f, b, c) && !torn(m, f, c, a);
}

// The turn a node's surroundings have in the flat skin, against the axes x and y at its place.
inline V2 turned(const Mesh& m, const Flat& f, uint32_t i, V3 x, V3 y)
{
    V2 r{};
    for (uint32_t a = m.adj_at[i]; a < m.adj_at[i + 1]; ++a) {
        const uint32_t j = m.adj[a];
        if (!f.on[j] || torn(m, f, i, j)) continue;
        const V3 d = point(m, f, j) - point(m, f, i);
        const V2 e{dot(d, x), dot(d, y)}, g{f.q[j].x - f.q[i].x, f.q[j].y - f.q[i].y};
        r.x += e.x * g.x + e.y * g.y; r.y += e.x * g.y - e.y * g.x;
    }
    const float l = std::hypot(r.x, r.y);
    return l > 1e-12f ? V2{r.x / l, r.y / l} : V2{1, 0};
}

// Where the two ends of the flat skin meet, a triangle lies on both. Each end goes on over it in its true shape; the line
// between them is where both are as far from the middle of the picture, and always between the corners of either end.
struct Seam { int n = 0; V2 q[3][3]; float lead[3][3]; }; // ends; the corners as each end sees them; how much each end leads there
inline bool seam_of(const Mesh& m, const Flat& f, const uint32_t (&n)[3], Seam& s)
{
    s.n = 0;
    if (!f.on[n[0]] || !f.on[n[1]] || !f.on[n[2]]) return false;
    int end[3] = {0, 1, 2};
    for (int k = 0; k < 3; ++k) if (!torn(m, f, n[k], n[(k + 1) % 3])) { const int a = end[k], b = end[(k + 1) % 3]; for (int& e : end) if (e == b) e = a; }
    const V3 b = point(m, f, n[1]) - point(m, f, n[0]), c = point(m, f, n[2]) - point(m, f, n[0]);
    V3 nn = cross(b, c);
    if (len(nn) < 1e-10f || len(b) < 1e-6f) return false;
    if (dot(nn, facing(m, f, n[0])) < 0) nn = nn * -1;
    const V3 x = norm(b), y = norm(cross(nn, x));
    const V2 at[3] = {{0, 0}, {len(b), 0}, {dot(c, x), dot(c, y)}};
    int who[3]{};
    for (int e = 0; e < 3; ++e) {
        int in[3], k = 0;
        for (int i = 0; i < 3; ++i) if (end[i] == e) in[k++] = i;
        if (!k) continue;
        if (k == 3) return false;                    // one end only: folded, nothing to mend
        V2 r;
        if (k == 2) {
            const V2 g{at[in[1]].x - at[in[0]].x, at[in[1]].y - at[in[0]].y}, h{f.q[n[in[1]]].x - f.q[n[in[0]]].x, f.q[n[in[1]]].y - f.q[n[in[0]]].y};
            r = {g.x * h.x + g.y * h.y, g.x * h.y - g.y * h.x};
            const float l = std::hypot(r.x, r.y);
            r = l > 1e-12f ? V2{r.x / l, r.y / l} : turned(m, f, n[in[0]], x, y);
        } else r = turned(m, f, n[in[0]], x, y);
        for (int i = 0; i < 3; ++i) {
            if (end[i] == e) { s.q[s.n][i] = f.q[n[i]]; continue; }
            int from = in[0];
            if (k == 2 && std::hypot(at[i].x - at[in[1]].x, at[i].y - at[in[1]].y) < std::hypot(at[i].x - at[from].x, at[i].y - at[from].y)) from = in[1];
            const V2 d{at[i].x - at[from].x, at[i].y - at[from].y};
            s.q[s.n][i] = {f.q[n[from]].x + d.x * r.x - d.y * r.y, f.q[n[from]].y + d.x * r.y + d.y * r.x};
        }
        who[s.n++] = e;
    }
    for (int i = 0; i < 3; ++i) {
        float own = 0;
        for (int e = 0; e < s.n; ++e) s.lead[e][i] = -std::hypot(s.q[e][i].x, s.q[e][i].y);
        for (int e = 0; e < s.n; ++e) if (who[e] == end[i]) own = s.lead[e][i];
        for (int e = 0; e < s.n; ++e) if (who[e] != end[i]) s.lead[e][i] = std::min(s.lead[e][i], own - 1e-4f);
    }
    return s.n > 1;
}

// Evens out the flat skin: every triangle pulls towards its true shape, those that look away from the picture only a
// little, and where two parts overlap both get the same place in the picture.
inline void relax(const Mesh& m, const Spot& o, Flat& f, int rounds, const Sheet* paper = nullptr)
{
    const Spot s = f.calm ? calm(m, o) : o;
    struct T { uint32_t n[3]; V2 x[3]; float c[3]; }; // corners, their true shape, and the weight of the edge opposite each
    static thread_local std::vector<T> ts;
    static thread_local std::vector<V2> sum;
    static thread_local std::vector<float> w;
    static thread_local std::vector<uint8_t> fixed;
    ts.clear();
    const size_t N = f.q.size();
    fixed.assign(N, 0);
    for (uint32_t i = 0; i < N; ++i) if (f.on[i] && len(point(m, f, i) - s.p) < 0.015f && dot(facing(m, f, i), s.n) > 0.5f) fixed[i] = 1;
    for (const Tri& t : m.t) {
        T q;
        for (int k = 0; k < 3; ++k) q.n[k] = m.node[t.v[k]];
        if (t.area < 1e-9f || !f.on[q.n[0]] || !f.on[q.n[1]] || !f.on[q.n[2]]) continue;
        if (torn(m, f, q.n[0], q.n[1]) || torn(m, f, q.n[1], q.n[2]) || torn(m, f, q.n[2], q.n[0])) continue;
        const V3 a = point(m, f, q.n[0]), b = point(m, f, q.n[1]) - a, c = point(m, f, q.n[2]) - a, nn = cross(b, c);
        const float lb = len(b), area2 = len(nn);
        if (lb < 1e-6f || area2 < 1e-10f) continue;
        const V3 ex = b * (1 / lb);
        q.x[0] = {0, 0}; q.x[1] = {lb, 0}; q.x[2] = {dot(c, ex), area2 / lb};
        const V3 out = facing(m, f, q.n[0]);
        if (dot(out, nn) < 0) q.x[2].y = -q.x[2].y; // seen from outside
        const float see = std::clamp(0.35f + 0.65f * dot(out, s.n), 0.05f, 1.f);
        for (int k = 0; k < 3; ++k) {
            const V2 u{q.x[(k + 1) % 3].x - q.x[k].x, q.x[(k + 1) % 3].y - q.x[k].y}, v{q.x[(k + 2) % 3].x - q.x[k].x, q.x[(k + 2) % 3].y - q.x[k].y};
            q.c[k] = std::clamp((u.x * v.x + u.y * v.y) / area2, 0.05f, 5.f) * see;
        }
        ts.push_back(q);
    }
    auto place_of = [&](const Mesh::Tie& t) {
        V2 q{};
        for (int k = 0; k < 3; ++k) q.x += f.q[t.at[k]].x * t.w[k], q.y += f.q[t.at[k]].y * t.w[k];
        return q;
    };
    static thread_local std::vector<uint8_t> tied;
    tied.assign(m.ties.size(), 0);
    for (size_t i = 0; i < m.ties.size(); ++i) { // not where the two ends of the flat skin meet
        const Mesh::Tie& t = m.ties[i];
        if (!f.on[t.node] || !f.on[t.at[0]] || !f.on[t.at[1]] || !f.on[t.at[2]] || torn(m, f, t.at[0], t.at[1]) || torn(m, f, t.at[1], t.at[2]) || torn(m, f, t.at[2], t.at[0])) continue;
        const V2 q = place_of(t);
        tied[i] = std::hypot(q.x - f.q[t.node].x, q.y - f.q[t.node].y) < 0.08f;
        if (tied[i]) f.q[t.node] = q;
    }
    auto holds = [&](const Mesh::Tie& t) { return tied[size_t(&t - m.ties.data())] != 0; };
    struct Pull { uint32_t node; V2 to; float k; };
    static thread_local std::vector<Pull> pulls;
    pulls.clear();
    if (paper) for (uint32_t i = 0; i < N; ++i) {
        V2 to = f.q[i];
        const float k = f.on[i] ? on_paper(m, *paper, i, to) : 0;
        if (k == 1 || (k > 0 && std::hypot(to.x - f.q[i].x, to.y - f.q[i].y) < (paper->limb < 2 ? 0.08f : 0.12f))) pulls.push_back({i, to, k});
    }
    for (int r = 0; r < rounds; ++r) {
        sum.assign(N, {}); w.assign(N, 0);
        for (const T& t : ts) {
            float co = 0, si = 0;
            for (int k = 0; k < 3; ++k) {
                const int i = (k + 1) % 3, j = (k + 2) % 3;
                const V2 e{t.x[i].x - t.x[j].x, t.x[i].y - t.x[j].y}, g{f.q[t.n[i]].x - f.q[t.n[j]].x, f.q[t.n[i]].y - f.q[t.n[j]].y};
                co += t.c[k] * (e.x * g.x + e.y * g.y); si += t.c[k] * (e.x * g.y - e.y * g.x);
            }
            const float l = std::sqrt(co * co + si * si);
            if (l < 1e-12f) continue;
            co /= l; si /= l;
            for (int k = 0; k < 3; ++k) {
                const uint32_t i = t.n[(k + 1) % 3], j = t.n[(k + 2) % 3];
                const V2 a = t.x[(k + 1) % 3], b = t.x[(k + 2) % 3];
                const V2 e{(a.x - b.x) * co - (a.y - b.y) * si, (a.x - b.x) * si + (a.y - b.y) * co};
                const float c = t.c[k];
                sum[i].x += c * (f.q[j].x + e.x); sum[i].y += c * (f.q[j].y + e.y); w[i] += c;
                sum[j].x += c * (f.q[i].x - e.x); sum[j].y += c * (f.q[i].y - e.y); w[j] += c;
            }
        }
        for (const Mesh::Tie& t : m.ties) { // what pulls at a tied point pulls at the place it is tied to
            if (!holds(t)) continue;
            const V2 q = place_of(t);
            const float c = w[t.node];
            for (int k = 0; k < 3 && c > 0; ++k) {
                const uint32_t i = t.at[k];
                const float ck = c * t.w[k];
                sum[i].x += ck * (sum[t.node].x / c - q.x + f.q[i].x); sum[i].y += ck * (sum[t.node].y / c - q.y + f.q[i].y); w[i] += ck;
            }
        }
        for (size_t i = 0; i < N; ++i)
            if (w[i] > 0 && !fixed[i]) f.q[i] = {f.q[i].x * 0.1f + sum[i].x / w[i] * 0.9f, f.q[i].y * 0.1f + sum[i].y / w[i] * 0.9f};
        if (paper) for (const Pull& p : pulls) f.q[p.node] = {f.q[p.node].x + (p.to.x - f.q[p.node].x) * p.k, f.q[p.node].y + (p.to.y - f.q[p.node].y) * p.k};
        for (const Mesh::Tie& t : m.ties) if (holds(t)) f.q[t.node] = place_of(t);
    }
}

// A tattoo on a hand stays on the side it is on: 1 the back, -1 the palm, 0 not on a hand. f: laid flat around it.
inline float side_of_hand(const Mesh& m, const Flat& f)
{
    const float w[3] = {f.in.x, f.in.y, f.in.z};
    float face = 0, hand = 0;
    for (int k = 0; k < 3; ++k) face += w[k] * m.face[f.seat[k]], hand += w[k] * m.hand[f.seat[k]];
    return hand > 0.04f ? 0.f : face < 0 ? -1.f : 1.f;
}

inline bool on_body(const Mesh& m, const Spot& s)
{
    if (m.line[2].c.empty() || std::fabs(s.p.x) > m.pit.x + 0.02f || s.p.z < -0.10f || s.p.z > m.pit.z + 0.08f) return false;
    const OnLimb o = on_limb(m.line[2], s.p);
    return o.out < 0.25f && dot(s.n, o.away) > 0.5f;
}

// The same on an arm or a leg: there as the sheet lies, and on from it over the shoulder or the hip.
inline void lay_round(const Mesh& m, const Spot& s, float w, float h, const Sheet& paper, Flat& f)
{
    f.calm = false;
    unroll(m, s, std::sqrt(w * w + h * h) / 2 + 0.08f, f, &paper);
    relax(m, s, f, 40, &paper);
}

// The skin around s laid flat for a picture of w x h metres, evened out, with the spot in the middle.
inline void lay_flat(const Mesh& m, const Spot& s, float w, float h, Flat& f)
{
    const float half = std::sqrt(w * w + h * h) / 2;
    f.calm = true;
    if (!on_body(m, s)) return unroll(m, s, half + 0.05f, f), relax(m, s, f, 40);
    const Sheet paper = sheet_at(m, s, 2);
    unroll(m, s, half + 0.08f, f, &paper);
    relax(m, s, f, 40, &paper);
}

} // namespace yer
