// Nosee Ink: other colours for a design. Finds the few inks a design is made of, and makes the same design in others:
// what is lighter or darker within an ink stays lighter or darker.
#pragma once
#include "tuval.h"
#include <memory>

namespace boya {
using tuval::Mask;

constexpr int kMost = 4; // inks of one design that can be chosen
using Tint = std::array<uint32_t, kMost>; // for each ink 0: as it is, else kSet | red << 16 | green << 8 | blue
constexpr uint32_t kSet = 1u << 24; // alone: black, which is the mod's own black ink and not a dye

struct Ink { enum Kind { DARK, LIGHT, HUE } kind = DARK; float hue = 0, light = 0, share = 0; std::array<float, 3> c{}; }; // c: its colour, light: how light that is
using Inks = std::vector<Ink>;

inline float smooth(float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }
inline float light_of(const std::array<float, 3>& c) { return .3f * c[0] + .59f * c[1] + .11f * c[2]; }
struct Tone { float hue = 0, strong = 0, light = 0; }; // hue 0..1; strong: 1 a colour, 0 black, grey or white
inline Tone tone(const std::array<float, 3>& c)
{
    const float v = std::max({c[0], c[1], c[2]}), d = v - std::min({c[0], c[1], c[2]});
    Tone t{0, smooth(.09f, .24f, d), light_of(c)};
    if (d > 1e-5f) t.hue = (v == c[0] ? std::fmod((c[1] - c[2]) / d + 6, 6.f) : v == c[1] ? (c[2] - c[0]) / d + 2 : (c[0] - c[1]) / d + 4) / 6;
    return t;
}
inline float apart(float a, float b) { return std::fabs(std::remainder(a - b, 1.f)); }
inline float dark(float light) { return 1 - smooth(.5f, .7f, light); }

// The inks of a design, the one there is most of first.
inline Inks find(const Mask& m)
{
    Inks out;
    if (m.level.empty()) return out;
    const int s = std::min(256, m.n);
    const size_t l = size_t(std::log2(m.n / s) + .5f);
    double all = 0, black = 0;
    for (uint8_t b : m.level[l]) black += b / 255.;
    all = black;
    struct Sum { double w = 0, c[3]{}, x = 0, y = 0; void add(double k, const std::array<float, 3>& p) { w += k; for (size_t i = 0; i < 3; ++i) c[i] += k * p[i]; } } grey[2];
    struct Px { float w, hue; std::array<float, 3> c; };
    std::vector<Px> px;
    std::array<double, 36> bin{};
    if (!m.dye.empty()) for (const auto& d : m.dye[l]) {
        if (d[3] < 24) continue;
        const float a = d[3] / 255.f;
        std::array<float, 3> c;
        for (size_t i = 0; i < 3; ++i) c[i] = std::min(1.f, d[i] / float(d[3]));
        const Tone t = tone(c);
        const float k = dark(t.light);
        all += a;
        grey[0].add(a * (1 - t.strong) * k, c); grey[1].add(a * (1 - t.strong) * (1 - k), c);
        if (t.strong > .02f) px.push_back({a * t.strong, t.hue, c}), bin[size_t(t.hue * 35.999f)] += a * t.strong;
    }
    if (all < 1) return out;
    auto put = [&](Ink::Kind k, const Sum& g, double w, float hue) {
        Ink i;
        i.kind = k; i.share = float(w / all); i.hue = hue;
        for (size_t c = 0; c < 3; ++c) i.c[c] = float(g.c[c] / std::max(g.w, 1e-9));
        i.light = light_of(i.c);
        out.push_back(i);
    };
    for (int n = 0; n < kMost; ++n) {
        double most = 0;
        int at = 0;
        for (int i = 0; i < 36; ++i) {
            double v = 0;
            for (int j = -2; j <= 2; ++j) v += bin[size_t((i + j + 36) % 36)] * (3 - std::abs(j));
            if (v > most) most = v, at = i;
        }
        if (most <= 0) break;
        const float mid = (at + .5f) / 36;
        Sum g;
        for (Px& p : px) if (apart(p.hue, mid) < .085f) { // counted once
            g.add(p.w, p.c); g.x += p.w * std::cos(6.2831853 * p.hue); g.y += p.w * std::sin(6.2831853 * p.hue);
            p.w = 0;
        }
        for (int j = -3; j <= 3; ++j) bin[size_t((at + j + 36) % 36)] = 0;
        if (g.w >= .04 * all) put(Ink::HUE, g, g.w, float(std::atan2(g.y, g.x) / 6.2831853));
    }
    for (Ink& i : out) if (i.hue < 0) i.hue += 1;
    if (black + grey[0].w >= .04 * all) { // the mod's own black counts as the tone it has in the panel
        grey[0].add(black, {.055f, .055f, .055f});
        put(Ink::DARK, grey[0], grey[0].w, 0);
    }
    if (grey[1].w >= .12 * all || out.empty()) put(Ink::LIGHT, grey[1], grey[1].w, 0);
    std::sort(out.begin(), out.end(), [](const Ink& a, const Ink& b) { return a.share > b.share; });
    if (out.size() > kMost) out.resize(kMost);
    return out;
}

inline std::array<float, 3> colour(uint32_t t) { return {float(t >> 16 & 255) / 255, float(t >> 8 & 255) / 255, float(t & 255) / 255}; }
inline bool any(const Tint& t) { for (uint32_t v : t) if (v) return true; return false; }

// The same design in other inks. null: out of memory.
inline std::shared_ptr<Mask> make(const Mask& m, const Inks& inks, const Tint& tint)
{
    const size_t n = m.level[0].size(), k = std::min(inks.size(), size_t(kMost));
    std::vector<uint8_t> black = m.level[0];
    std::vector<uint8_t> more(n); // ink that becomes the mod's own black
    std::vector<std::array<uint8_t, 4>> dye(n);
    if (!m.dye.empty()) dye = m.dye[0];
    const bool alone = k == 1; // all of it is this ink, its light places too
    std::array<std::array<float, 3>, kMost> to{};
    int dark_ink = -1;
    std::array<std::array<float, kMost>, 256> by_hue{}; // how much a hue belongs to each ink
    for (size_t i = 0; i < k; ++i) {
        to[i] = colour(tint[i]);
        if (inks[i].kind == Ink::DARK) dark_ink = int(i);
    }
    for (size_t h = 0; h < 256; ++h) {
        float sum = 0;
        for (size_t i = 0; i < k; ++i) if (inks[i].kind == Ink::HUE) {
            const float d = apart(h / 255.f, inks[i].hue);
            sum += by_hue[h][i] = d > .16f ? 0.f : std::exp(-d * d / (.035f * .035f));
        }
        if (sum > 1e-20f) for (float& v : by_hue[h]) v /= sum;
    }
    auto shaded = [&](size_t i, float light) { // the new ink, as light against itself as the old one was
        const Ink& a = inks[i];
        std::array<float, 3> c = to[i];
        if (light <= a.light) { const float s = std::max(a.kind == Ink::DARK ? .8f : .25f, light / std::max(a.light, .02f)); for (float& v : c) v *= s; }
        else { const float s = (light - a.light) / std::max(1 - a.light, .02f); for (float& v : c) v += (1 - v) * s; }
        return c;
    };
    if (!m.dye.empty()) for (size_t p = 0; p < n; ++p) {
        auto& d = dye[p];
        if (!d[3]) continue;
        std::array<float, 3> c;
        for (size_t i = 0; i < 3; ++i) c[i] = std::min(1.f, d[i] / float(d[3]));
        const Tone t = tone(c);
        std::array<float, 3> o{};
        float left = 1, gone = 0, blacker = 0;
        for (size_t i = 0; i < k; ++i) {
            if (!tint[i]) continue;
            const float w = alone ? 1.f : inks[i].kind == Ink::HUE ? t.strong * by_hue[size_t(t.hue * 255)][i] : (1 - t.strong) * (inks[i].kind == Ink::DARK ? dark(t.light) : 1 - dark(t.light));
            if (w <= 0) continue;
            left -= w;
            if (tint[i] == kSet) {
                gone += w;
                blacker += w * std::clamp(1 - .95f * (t.light - inks[i].light) / std::max(1 - inks[i].light, .02f), 0.f, 1.f);
                continue;
            }
            const auto q = shaded(i, t.light);
            for (size_t j = 0; j < 3; ++j) o[j] += q[j] * w;
        }
        left = std::max(left, 0.f);
        for (size_t i = 0; i < 3; ++i) d[i] = uint8_t(std::clamp(o[i] + c[i] * left, 0.f, 1.f) * d[3] + .5f);
        more[p] = uint8_t(std::clamp(blacker, 0.f, 1.f) * d[3] + .5f);
        d[3] = std::max({uint8_t(std::clamp(1 - gone, 0.f, 1.f) * d[3] + .5f), d[0], d[1], d[2]});
    }
    if (const uint32_t t = dark_ink < 0 ? 0 : tint[size_t(dark_ink)]; t && t != kSet) { // the mod's own black lies under the colours
        const auto& c = to[size_t(dark_ink)];
        for (size_t i = 0; i < n; ++i) {
            if (!black[i]) continue;
            auto& d = dye[i];
            const float a = black[i] / 255.f * (1 - d[3] / 255.f);
            for (size_t j = 0; j < 3; ++j) d[j] = uint8_t(std::min(255.f, d[j] + c[j] * a * 255 + .5f));
            d[3] = uint8_t(std::min(255.f, d[3] + a * 255 + .5f));
            black[i] = 0;
        }
    }
    for (size_t i = 0; i < n; ++i) if (more[i]) black[i] = uint8_t(black[i] + (255 - black[i]) * more[i] / 255);
    auto out = std::make_shared<Mask>();
    if (!out->build(std::move(black), m.n) || !out->build_dye(std::move(dye))) return nullptr;
    out->left = m.left; out->right = m.right; out->lap = m.lap;
    return out;
}

} // namespace boya
