// Nosee Ink: what a tattoo costs, the tattoo machine and the bottles of ink the player owns, and which bottles a design
// needs. Nothing in here knows the game: money is taken by the script, see "nosee_ink:pay".
#pragma once
#include "boya.h"
#include <cstdio>
#include <string>

namespace atolye {

// The bottles, in the order of BOTTLES in scripts\nosee_ink.luau
enum Bottle { BLACK, RED, ORANGE, YELLOW, GREEN, BLUE, PURPLE, BROWN, PINK, WHITE, kBottles };
constexpr const char* kNames[kBottles] = {"Black", "Red", "Orange", "Yellow", "Green", "Blue", "Purple", "Brown", "Pink", "White"};
constexpr int kMachinePrice = 750, kBottlePrice = 45;
constexpr int kUses = 10;       // tattoos one bottle is enough for
constexpr int kMostUses = 990;

inline Bottle bottle_of(const std::array<float, 3>& c)
{
    const boya::Tone t = boya::tone(c);
    if (t.strong < .3f) return t.light > .55f ? WHITE : BLACK;
    const float h = t.hue * 360;
    if (h < 12 || h >= 345) return t.light > .5f ? PINK : RED;
    if (h < 38) return t.light < .33f ? BROWN : ORANGE;
    if (h < 70) return YELLOW;
    if (h < 190) return GREEN;
    if (h < 255) return BLUE;
    return h < 310 ? PURPLE : PINK;
}
// The bottles a design needs in the colours chosen for it, a bit each.
inline uint32_t needs(const boya::Inks& inks, const boya::Tint& tint)
{
    uint32_t out = 0;
    for (size_t i = 0; i < inks.size() && i < size_t(boya::kMost); ++i) {
        const bool black = tint[i] ? tint[i] == boya::kSet : inks[i].kind == boya::Ink::DARK;
        out |= 1u << (black ? BLACK : bottle_of(tint[i] ? boya::colour(tint[i]) : inks[i].c));
    }
    return out ? out : 1u << BLACK;
}

// What the player owns. It belongs to the save, like the tattoos and the money: see tattoo_text.
struct Kit {
    bool machine = false;
    std::array<int, kBottles> ink{};
    bool operator==(const Kit&) const = default;
    uint32_t missing(uint32_t need) const
    {
        uint32_t out = 0;
        for (int i = 0; i < kBottles; ++i) if (need >> i & 1 && ink[size_t(i)] <= 0) out |= 1u << i;
        return out;
    }
    void use(uint32_t need) { for (int i = 0; i < kBottles; ++i) if (need >> i & 1 && ink[size_t(i)] > 0) --ink[size_t(i)]; }
    std::string text() const // empty while nothing is owned, so that the lists of those who never buy stay as they were
    {
        std::string s = machine ? "m 1\n" : "";
        char b[32];
        for (int i = 0; i < kBottles; ++i) if (ink[size_t(i)] > 0) snprintf(b, sizeof b, "b %d %d\n", i, ink[size_t(i)]), s += b;
        return s;
    }
    bool read(const char* line) // true: it was one of ours
    {
        int i = 0, n = 0;
        if (line[0] == 'm' && line[1] == ' ') return machine = sscanf(line, "m %d", &n) == 1 && n == 1, true;
        if (line[0] != 'b' || line[1] != ' ') return false;
        if (sscanf(line, "b %d %d", &i, &n) == 2 && i >= 0 && i < kBottles) ink[size_t(i)] = std::clamp(n, 0, kMostUses);
        return true;
    }
};

// How much of its frame a design covers, and how fine its lines are: 0 one solid piece, 1 thin lines everywhere.
struct Shape { float cover = 0, fine = 0; };
inline Shape shape_of(const tuval::Mask& m)
{
    Shape s;
    if (m.level.empty()) return s;
    const int n = std::min(256, m.n);
    const size_t l = size_t(std::log2(m.n / n) + .5f), w = size_t(n);
    std::vector<float> a(w * w);
    for (size_t i = 0; i < a.size(); ++i) a[i] = std::max(m.level[l][i], m.dye.empty() ? uint8_t(0) : m.dye[l][i][3]) / 255.f;
    double ink = 0, edge = 0;
    for (size_t y = 0; y < w; ++y) for (size_t x = 0; x < w; ++x) {
        const float v = a[y * w + x];
        ink += v;
        if (x + 1 < w) edge += std::fabs(a[y * w + x + 1] - v);
        if (y + 1 < w) edge += std::fabs(a[(y + 1) * w + x] - v);
    }
    s.cover = float(ink / double(a.size()));
    s.fine = ink < 1 ? 0.f : float(std::clamp(edge / ink / .6, 0., 1.));
    return s;
}
// w, h: metres on the skin. In whole tens, like a price list.
inline int price(const Shape& s, float w, float h, size_t colours)
{
    const float cm2 = std::max(w * h, 0.f) * 1e4f * s.cover;
    const float sum = 60 + cm2 * (1.5f + 3 * s.fine) + 35.f * float(colours > 1 ? colours - 1 : 0);
    return int(std::clamp(sum, 60.f, 9990.f) / 10 + .5f) * 10;
}

} // namespace atolye
