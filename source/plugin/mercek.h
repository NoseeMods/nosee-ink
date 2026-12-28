// Nosee Ink: where the game really shows a point of the body. The game is asked for a few points around the skin, and the
// camera is worked out from its answers, so that the pointer and the ink agree whatever the game does with our camera.
#pragma once
#include <array>
#include <cmath>
#include <vector>
#include "yerlesim.h"

namespace mercek {
using yer::V3;
using yer::dot; using yer::cross; using yer::len; using yer::norm;

struct Seen { V3 p; float x = 0, y = 0; }; // a point in the ped's space and where it is on the screen: 1080ths of the height from the middle, right and down
struct Lens {
    bool ok = false;
    V3 mid;               // the numbers below are for (p - mid) / span
    double span = 1, m[3][4]{};
    double deep = 1;      // makes metres of the third row
    float reach = 1;      // pixels to a metre one metre away
    V3 eye;
    V3 at(V3 p) const // on the screen, and metres away
    {
        const double q[3] = {(double(p.x) - mid.x) / span, (double(p.y) - mid.y) / span, (double(p.z) - mid.z) / span};
        double r[3];
        for (int i = 0; i < 3; ++i) r[i] = m[i][0] * q[0] + m[i][1] * q[1] + m[i][2] * q[2] + m[i][3];
        const double z = r[2] * deep;
        return z > .02 ? V3{float(r[0] / r[2]), float(r[1] / r[2]), float(z)} : V3{0, 0, float(z)};
    }
    void finish() // what follows from the rows
    {
        auto row = [&](int i) { return std::array<double, 3>{m[i][0], m[i][1], m[i][2]}; };
        auto cr = [](const std::array<double, 3>& a, const std::array<double, 3>& b) { return std::array<double, 3>{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; };
        auto l = [](const std::array<double, 3>& a) { return std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); };
        const auto a = row(0), b = row(1), c = row(2), bc = cr(b, c), ca = cr(c, a), ab = cr(a, b);
        const double n = l(c), d = a[0] * bc[0] + a[1] * bc[1] + a[2] * bc[2];
        if (!(n > 1e-9) || !(std::fabs(d) > 1e-12)) { ok = false; return; }
        deep = span / n;
        reach = float(l(bc) / (n * n));
        double e[3]; // where all three are 0
        for (int i = 0; i < 3; ++i) e[i] = -(m[0][3] * bc[size_t(i)] + m[1][3] * ca[size_t(i)] + m[2][3] * ab[size_t(i)]) / d;
        eye = mid + V3{float(e[0] * span), float(e[1] * span), float(e[2] * span)};
        ok = std::isfinite(eye.x + eye.y + eye.z + reach);
    }
};
// The camera as we have asked for it.
inline Lens wanted(V3 eye, V3 f, V3 up, float reach)
{
    Lens o;
    const V3 right = cross(f, up);
    auto set = [&](int i, V3 v, double k) { o.m[i][0] = v.x * k, o.m[i][1] = v.y * k, o.m[i][2] = v.z * k, o.m[i][3] = 0; };
    o.mid = eye;
    set(0, right, reach), set(1, up, -double(reach)), set(2, f, 1);
    o.reach = reach, o.eye = eye, o.ok = true;
    return o;
}
// How far the lens is from what was seen, in pixels: on average (root of the squares), and at most.
inline std::array<float, 2> miss(const Lens& l, const std::vector<Seen>& s)
{
    double sum = 0, most = 0;
    for (const Seen& q : s) {
        const V3 a = l.at(q.p);
        const double d = a.z > .02f ? std::hypot(double(a.x) - q.x, double(a.y) - q.y) : 1e6;
        sum += d * d, most = std::max(most, d);
    }
    return {float(std::sqrt(sum / double(std::max<size_t>(1, s.size())))), float(most)};
}
inline Lens fit(const std::vector<Seen>& s)
{
    Lens o;
    if (s.size() < 8) return o;
    V3 mid;
    for (const Seen& q : s) mid = mid + q.p * (1.f / float(s.size()));
    double span = 0;
    for (const Seen& q : s) span = std::max(span, double(len(q.p - mid)));
    if (span < 1e-3) return o;
    o.mid = mid, o.span = span;
    constexpr int N = 11;
    constexpr double kPx = 500; // so that all numbers are about 1
    double a[N][N + 1]{};
    for (const Seen& q : s) {
        const double p[3] = {(double(q.p.x) - mid.x) / span, (double(q.p.y) - mid.y) / span, (double(q.p.z) - mid.z) / span};
        for (int k = 0; k < 2; ++k) {
            const double v = (k ? q.y : q.x) / kPx;
            double r[N + 1]{};
            for (int i = 0; i < 3; ++i) r[k * 4 + i] = p[i], r[8 + i] = -v * p[i];
            r[k * 4 + 3] = 1, r[N] = v;
            for (int i = 0; i < N; ++i) for (int j = 0; j <= N; ++j) a[i][j] += r[i] * r[j];
        }
    }
    for (int c = 0; c < N; ++c) {
        int best = c;
        for (int i = c + 1; i < N; ++i) if (std::fabs(a[i][c]) > std::fabs(a[best][c])) best = i;
        if (std::fabs(a[best][c]) < 1e-12) return o;
        for (int j = 0; j <= N; ++j) std::swap(a[c][j], a[best][j]);
        for (int i = 0; i < N; ++i) if (i != c) {
            const double k = a[i][c] / a[c][c];
            for (int j = c; j <= N; ++j) a[i][j] -= k * a[c][j];
        }
    }
    double x[N];
    for (int i = 0; i < N; ++i) x[i] = a[i][N] / a[i][i];
    for (int i = 0; i < 4; ++i) o.m[0][i] = x[i] * kPx, o.m[1][i] = x[4 + i] * kPx;
    for (int i = 0; i < 3; ++i) o.m[2][i] = x[8 + i];
    o.m[2][3] = 1; // the middle of the points is in front of the camera
    o.ok = true;
    o.finish();
    return o;
}

// How far the bones are from where they are in the rest pose, and what that does to the skin near them.
struct Pull { V3 at, by; };
inline V3 pulled(const std::vector<Pull>& all, V3 p)
{
    if (all.empty()) return p;
    V3 sum;
    float n = 0;
    for (const Pull& b : all) {
        const V3 d = p - b.at;
        const float w = 1 / (dot(d, d) + .002f), k = w * w;
        sum = sum + b.by * k, n += k;
    }
    return p + sum * (1 / n);
}
// The game shows a character a little larger than the model is (Jason: 1.027 times). That holds for all of the skin, so it
// is found from all bones together; only what it does not explain is left to the bones near by.
struct Grown { float by = 1; V3 go; V3 at(V3 p) const { return p * by + go; } };
inline Grown grown(std::vector<Pull>& all) // leaves in the list what is left over
{
    Grown g;
    if (all.size() < 2) return g;
    const float k = 1 / float(all.size());
    V3 a, b;
    for (const Pull& q : all) a = a + q.at * k, b = b + (q.at + q.by) * k;
    float up = 0, down = 0;
    for (const Pull& q : all) up += dot(q.at - a, q.at + q.by - b), down += dot(q.at - a, q.at - a);
    if (!(down > 1e-4f)) return g;
    g.by = up / down;
    g.go = b - a * g.by;
    for (Pull& q : all) { const V3 to = q.at + q.by; q.at = g.at(q.at), q.by = to - q.at; }
    return g;
}
} // namespace mercek
