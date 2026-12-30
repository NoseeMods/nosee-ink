// Nosee Ink: gets tattoos onto the skin through the game's own bake, without any wardrobe item. The game hands the
// player's skin decorations to the bake as a list of presets; ours are put into that list (S_LIST), and when they
// change, drive() bakes the list the skin already has again with the new ones, from the script tick and under the lock
// of the game's own natives: the game itself only comes by when the clothes or the distance change. Nothing reaches a save.
// All the ink of a part is one texture as large as the skin's picture, and a second one if there is coloured ink (tuval.h). The game makes the texture, and when its
// bake asks for the picture of our layer (S_PICTURE) it gets that one. In the preset stands a texture from our .ttpf,
// because the bake wants one it can find by name.
#pragma once
#include "oyun.h"
#include "tuval.h"
#include <mutex>

namespace deri {

constexpr size_t kPreset = 0xE0, kLayer = 0x140;
constexpr int kLayers = 3; // with one or two layers the game skips the bake and lays the picture straight on: two are unseen
constexpr int kRing = 32;  // looks of one part that may be on their way at once
constexpr double kRest = 400; // ms a texture stays after the last use: the graphics card may still read it
struct Part { const char* name; uint32_t category, model; uint32_t set; };
constexpr Part kParts[yer::kCats] = {
    {"ust govde", 0x3817131d, 0x1cde3fbb, yer::kTarget[0]},
    {"bacak", 0x44925bfd, 0xcb6c0a1e, yer::kTarget[1]},
    {"kafa", 0x378ad10c, 0x8d7f2629, yer::kTarget[2]},
};

struct Paint { std::vector<uint32_t> px, dye; int n = 0; uint64_t id = 1; }; // one part: the texels of its black and its coloured ink (empty: none), n along each side, and a number for this very picture

struct alignas(16) Slot { // one look of one part
    uint8_t preset[kPreset], layer[kLayers][kLayer], extra[kLayers][32];
    std::atomic<uintptr_t> texture{0}, dye{0}; // the black ink and the coloured; 0: none
    uint64_t id = 0;
    double idle = 0;                   // since when nobody uses it
};
inline Slot g_ring[2][yer::kCats][kRing];
struct Model { bool ok = false; uint8_t preset[kPreset], layer[kLayer], extra[32]; };
inline Model g_model[yer::kCats + 1]; // the last: make-up, see below
// Make-up has a picture of its own that lies above the one of the tattoos. Lucia's head tattoos go into that one, as its
// last and so topmost entry. Jason's stay with the tattoos.
constexpr int kMakeup = yer::kCats, kHead = 2;
constexpr uint32_t kMakeupModel = 0x8e290e43;
inline uint32_t g_next_id = 0x4E494E4B;

inline std::atomic<uintptr_t> g_entity{0};               // the player's ped
inline std::atomic<uintptr_t> g_owner_now{0};            // and the object that keeps its skin
inline std::atomic<int> g_who{0};                       // which of the two the player is: 0 Jason, 1 Lucia
inline std::atomic<Slot*> g_want[yer::kCats];            // what its skin should show; null: not ours to touch
inline std::atomic<Slot*> g_other[yer::kCats];           // the same for the one of the two who is not played
inline std::atomic<Slot*> g_shown[2][yer::kCats];        // what was handed over last
inline std::atomic<uint32_t> g_bakes{0}, g_pending{0}, g_lists{0}, g_faults{0};
inline std::atomic<uint32_t> g_bake_us{0};
inline uint32_t g_full = 0; // times no slot was free
inline std::atomic<uint32_t> g_copies{0}; // lists of second bodies that got the tattoos
inline std::atomic<uint32_t> g_given{0}, g_make_us{0}; // pictures handed to the bake; how long the last texture took
inline uint32_t g_made = 0, g_freed = 0, g_again = 0; // again: a new texture lies where one lay before

// --- presets --------------------------------------------------------------------------------------------------

inline bool read_models()
{
    uintptr_t root = 0, arr = 0;
    uint32_t n = 0;
    if (!rd(g_base + D_DECOR, root) || !root || !rd(root + 0x0C, n) || !rd(root + 0x10, arr) || n < 100 || n > 100000 || !arr) return false;
    bool all = true;
    for (int k = 0; k <= kMakeup; ++k) {
        Model& m = g_model[k];
        if (m.ok) continue;
        const int c = k == kMakeup ? kHead : k;
        const uint32_t name = k == kMakeup ? kMakeupModel : kParts[c].model;
        uint32_t lo = 0, hi = n;
        while (lo < hi) { // sorted by name
            const uint32_t mid = (lo + hi) / 2;
            uint32_t h = 0;
            if (!rd(arr + mid * kPreset + 4, h)) return false;
            if (h < name) lo = mid + 1; else hi = mid;
        }
        if (lo >= n || !rd(arr + lo * kPreset, m.preset, kPreset) || get<uint32_t>(m.preset, 4) != name ||
            get<uint32_t>(m.preset, 0x6C) != kParts[c].category || !get<uint32_t>(m.preset, 0xA4) ||
            !rd(get<uint64_t>(m.preset, 0xA8), m.layer, kLayer) || !rd(get<uint64_t>(m.preset, 0xB8), m.extra, sizeof m.extra)) {
            if (k != kMakeup) all = false;
            continue;
        }
        m.ok = true;
        logf("ornek kayit %s%s: set %u (katman %u), yer %u, hedef %x, boyut %u, projeksiyon %llx, ek doku %d%d%d%d", kParts[c].name, k == kMakeup ? " (makyaj)" : "",
             get<uint32_t>(m.preset, 0xC), get<uint32_t>(m.layer, 0xDC), get<uint32_t>(m.preset, 0x68), get<uint32_t>(m.preset, 8),
             get<uint16_t>(m.preset, 0x96), (unsigned long long)get<uint64_t>(m.preset, 0x78), get<uint64_t>(m.layer, 0x10) != 0,
             get<uint64_t>(m.layer, 0x18) != 0, get<uint64_t>(m.layer, 0x20) != 0, get<uint64_t>(m.layer, 0x28) != 0);
    }
    return all;
}

constexpr uint32_t kNoHandle = 0x0FFFFFFF;
constexpr uint32_t kPicture = 0x1FFFFFFF; // the picture in a reference; let go of, the game leaves 0x80000000 there (0x4E3AF50)
inline bool released(const Slot& s) // the bake has let go of every picture it took through this preset
{
    const uint32_t n = std::min<uint32_t>(get<uint32_t>(s.preset, 0xA4), kLayers);
    if (!n) return true;
    for (int at : {0xD8, 0xDC}) if ((get<uint32_t>(s.preset, at) & kNoHandle) != kNoHandle) return false;
    for (uint32_t i = 0; i < n; ++i) {
        for (int at = 0x120; at <= 0x130; at += 4) if (get<uint32_t>(s.layer[i], at) & kPicture) return false;
        if ((get<uint32_t>(s.layer[i], 0x134) & kNoHandle) != kNoHandle) return false;
    }
    return true;
}

// The game looks a finished picture up by the content numbers of its presets (0xC8E750). A new look needs a number it
// has never seen, or it gets the picture of the last one.
inline uint64_t fresh_content()
{
    static uint64_t n = uint64_t(GetTickCount64()) * 0x9E3779B97F4A7C15ull ^ uintptr_t(g_ring);
    uint64_t z = n += 0x9E3779B97F4A7C15ull;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

// Some launchers know a picture by its place in memory and its size, and go on showing the old one when a new one of that
// size comes to lie there (issue 6, and probably 7). So every texture gets a height of its own; the rows below the picture are empty.
inline int next_height(const Paint& p)
{
    static uint32_t turn = 0;
    const int spare = std::min(int(std::max(p.px.size(), p.dye.size()) / size_t(p.n)) - p.n, tuval::kSpare) / 4;
    return spare > 0 ? p.n + 4 * int(1 + turn++ % uint32_t(spare)) : p.n;
}
inline uintptr_t make_texture(const std::vector<uint32_t>& px, int n, int h)
{
    struct { uint16_t w, h, mips; uint8_t depth, format, a, b, c, d, e, f, g[2]; } desc{uint16_t(n), uint16_t(h), 1, 1, 0x1C /* R8G8B8A8_UNORM */, 0xFF, 0, 1, 0, 0, 0, {}};
    static_assert(sizeof desc == 16);
    struct { const void* px; uint64_t size, none[3]; } source{px.data(), size_t(n) * size_t(h) * 4, {}};
    alignas(16) uint8_t clear[0x30]{};
    __try {
        return game<uintptr_t (*)(uint64_t, const void*, uint32_t, uint32_t, const void*, uint32_t, uint8_t, void*, uint64_t, void*)>(S_TEXTURE)(0, &desc, 0, 2, &source, 8, 0, clear, 0, nullptr);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_faults.fetch_add(1);
        return 0;
    }
}
inline void let_go(uintptr_t texture)
{
    __try { game<void (*)(uintptr_t)>(S_LETGO)(texture); }
    __except (EXCEPTION_EXECUTE_HANDLER) { g_faults.fetch_add(1); }
}

// The ink of the game's own black work: hue, saturation, value, a byte each. sRGB 31 65 67, which on skin looks like a
// black that has been under it for years. With a colour here the game reads the picture as ink, see tuval::colour.
constexpr uint32_t kInkColour = 0xFF438982;

inline void fill(Slot& s, int side, int cat, bool ink, bool dye, uint64_t any_texture, float tall_ink = 1, float tall_dye = 1) // tall: how much of the texture's height the picture takes
{
    const Model& m = g_model[side == 1 && cat == kHead && g_model[kMakeup].ok ? kMakeup : cat];
    memcpy(s.preset, m.preset, kPreset);
    const float one[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    put(s.preset, 0x04, ++g_next_id);
    put(s.preset, 0xC0, fresh_content());
    put(s.preset, 0x0C, kParts[cat].set);
    memcpy(s.preset + 0x20, one, sizeof one);
    // No projection model: the game then paints straight onto the skin's own picture, and only layers in that UV set count.
    for (int at : {0x70, 0x78, 0x80, 0x88}) put(s.preset, at, uint64_t(0));
    put(s.preset, 0x08, get<uint32_t>(s.preset, 8) & 1 ? 1u : get<uint32_t>(s.preset, 8)); // colour only: no gloss, no relief
    put(s.preset, 0x96, uint16_t(tuval::kFine));
    memset(s.preset + 0xC8, 0, 16);
    put(s.preset, 0xD8, kNoHandle);
    put(s.preset, 0xDC, kNoHandle);
    uint32_t n = 0;
    auto add = [&](uint64_t tex, float op, uint32_t set, const float (&mat)[6], const float (*edge)[4], uint32_t tone) {
        uint8_t* l = s.layer[n];
        memcpy(l, m.layer, kLayer);
        const float mm[12] = {mat[0], mat[1], 0, 0, mat[2], mat[3], 0, 0, mat[4], mat[5], 1, 0};
        put(l, 0x08, tex);
        memset(l + 0x10, 0, 32);
        memcpy(l + 0x50, edge, 64);
        memset(l + 0x30, 0, 32);
        put(l, 0x44, tone);
        put(l, 0xD0, 0u);
        put(l, 0xD4, op);
        put(l, 0xDC, set);
        memcpy(l + 0xE0, mm, sizeof mm);
        memset(l + 0x120, 0, 20);
        put(l, 0x134, kNoHandle);
        memcpy(s.extra[n], m.extra, 32);
        ++n;
    };
    const float same[6] = {1, 0, 0, 1, 0, 0}, of_ink[6] = {1, 0, 0, tall_ink, 0, 0}, of_dye[6] = {1, 0, 0, tall_dye, 0, 0};
    const float full[4][4] = {{0, 0, 0, 1}, {0, 1, 1, 1}, {1, 1, 1, 0}, {1, 0, 0, 0}};
    const float dot[4][4] = {{0, 0, 0, .002f}, {0, .002f, .002f, .002f}, {.002f, .002f, .002f, 0}, {.002f, 0, 0, 0}};
    // Always black first and coloured second: h_picture tells them apart by their place.
    add(any_texture, ink ? 1.f : 0.f, kParts[cat].set, of_ink, ink ? full : dot, kInkColour);
    add(any_texture, dye ? 1.f : 0.f, kParts[cat].set, of_dye, dye ? full : dot, dye ? 0u : kInkColour);
    while (n < uint32_t(kLayers)) add(any_texture, 0.f, kParts[cat].set, same, dot, kInkColour);
    put(s.preset, 0xA0, n);
    put(s.preset, 0xA4, n);
    put(s.preset, 0xA8, uint64_t(uintptr_t(s.layer)));
    put(s.preset, 0xB0, n);
    put(s.preset, 0xB4, n);
    put(s.preset, 0xB8, uint64_t(uintptr_t(s.extra)));
}

inline bool ours(const void* p) { return p >= static_cast<void*>(g_ring) && p < static_cast<void*>(g_ring + 2); }

inline bool ours_of(const Slot* s, int side) { return s >= &g_ring[side][0][0] && s < &g_ring[side][0][0] + yer::kCats * kRing; }
inline bool in_use(const Slot* s)
{
    for (int c = 0; c < yer::kCats; ++c) if (s == g_want[c].load() || s == g_other[c].load() || s == g_shown[0][c].load() || s == g_shown[1][c].load()) return true;
    return !released(*s);
}
inline void tidy() // gives textures back that nothing needs any more
{
    const double now = now_ms();
    for (auto& side : g_ring) for (auto& part : side) for (Slot& s : part) {
        if (!s.texture.load() && !s.dye.load()) continue;
        if (in_use(&s)) { s.idle = 0; continue; }
        if (!s.idle) s.idle = now;
        else if (now - s.idle > kRest) {
            for (auto* t : {&s.texture, &s.dye}) if (const uintptr_t x = t->exchange(0)) let_go(x), ++g_freed;
            s.idle = 0;
        }
    }
}

// Makes the ink the skin's new look; a part whose picture is the one it has keeps it. False: the bake is still behind,
// ask again next frame. 'touch' keeps the parts without ink in the list as well, so that a tattoo moving onto them needs
// nothing new.
inline bool show(int side, const Paint (&paint)[yer::kCats], uint64_t any_texture, bool touch, std::atomic<Slot*> (&into)[yer::kCats] = g_want)
{
    Slot* next[yer::kCats]{};
    for (int c = 0; c < yer::kCats; ++c) {
        Slot* now = into[c].load();
        if (now && ours_of(now, side) && now->id == paint[c].id) { next[c] = now; continue; }
        const bool ink = !paint[c].px.empty(), dye = !paint[c].dye.empty();
        if (!(touch || ink || dye || g_shown[side][c].load()) || !g_model[c].ok) continue;
        static int turn[2][yer::kCats]{};
        for (int k = 0; k < kRing && !next[c]; ++k) {
            Slot* s = &g_ring[side][c][turn[side][c] = (turn[side][c] + 1) % kRing];
            if (!s->texture.load() && !s->dye.load() && !in_use(s)) next[c] = s;
        }
        if (!next[c]) { ++g_full; return false; }
        const double t = now_ms();
        const int n = paint[c].n, h1 = ink ? next_height(paint[c]) : 1, h2 = dye ? next_height(paint[c]) : 1;
        const uintptr_t texture = ink ? make_texture(paint[c].px, n, h1) : 0;
        const uintptr_t second = dye && (texture || !ink) ? make_texture(paint[c].dye, n, h2) : 0;
        if ((ink && !texture) || (dye && !second)) {
            if (texture) let_go(texture);
            ++g_full;
            return false;
        }
        if (ink || dye) g_make_us.store(uint32_t((now_ms() - t) * 1000)), g_made += ink + dye;
        for (const uintptr_t t2 : {texture, second}) if (t2) { // for the log
            static uintptr_t past[64]{};
            static uint32_t at = 0;
            g_again += std::find(past, past + 64, t2) != past + 64;
            past[at++ % 64] = t2;
        }
        fill(*next[c], side, c, ink, dye, any_texture, ink ? float(n) / float(h1) : 1.f, dye ? float(n) / float(h2) : 1.f);
        next[c]->id = paint[c].id;
        next[c]->idle = 0;
        next[c]->dye.store(second, std::memory_order_release);
        next[c]->texture.store(texture, std::memory_order_release);
    }
    for (int c = 0; c < yer::kCats; ++c) into[c].store(next[c], std::memory_order_release);
    return true;
}
inline bool settled(int side)
{
    for (int c = 0; c < yer::kCats; ++c) if (Slot* s = g_want[c].load()) if (g_shown[side][c].load() != s) return false;
    return true;
}
inline void forget() // the player is someone else now
{
    g_entity.store(0);
    g_owner_now.store(0);
    for (auto& w : g_want) w.store(nullptr);
    for (auto& w : g_other) w.store(nullptr);
}

// --- hooks ----------------------------------------------------------------------------------------------------

struct Entry { const void* preset; float weight; uint32_t zero; const void* extra; }; // of the ped's whole list
struct Held { const void* preset; float weight; uint32_t zero; };                     // of the list a skin part keeps
struct List { const void* at; uint32_t n; };
static_assert(sizeof(Entry) == 24 && sizeof(Held) == 16);

using FnList = void (*)(uintptr_t owner, List* list, uint8_t level);
using FnBuild = uintptr_t (*)(uintptr_t ped, uintptr_t ctx, uintptr_t force);
using FnLevel = void (*)(uintptr_t owner, uint32_t level);
using FnPicture = uintptr_t (*)(uint32_t reference);
using FnBake = void (*)(uintptr_t owner, List* list, uint32_t comp, uint32_t level, const void* extra);
inline FnList o_list = nullptr;
inline FnBuild o_build = nullptr;
inline FnLevel o_level = nullptr;
inline FnPicture o_picture = nullptr;
inline thread_local uintptr_t t_ped = 0;
inline thread_local bool t_listed = false;

// In a wardrobe, a shop, at the hairdresser's and in the pause menu the game shows a second body made after the player,
// and the pause menu shows the other one of the two as well. The name of the model tells who a body is.
constexpr uint32_t kModels[2] = {0x072b3ff4, 0xd058819f}; // player_jason, player_lucia
enum Who { NOBODY, PLAYER, COPY, OTHER };
inline Who who_is(uintptr_t ped)
{
    const uintptr_t player = g_entity.load(std::memory_order_acquire);
    if (!ped || !player) return NOBODY;
    if (ped == player) return PLAYER;
    uintptr_t kind = 0;
    uint32_t model = 0;
    if (!rd(ped + 0x20, kind) || !kind || !rd(kind + 0x174, model)) return NOBODY;
    const int who = g_who.load(std::memory_order_acquire);
    return model == kModels[who] ? COPY : model == kModels[1 - who] ? OTHER : NOBODY;
}

inline void mark_shown(int c, Slot* s) { g_shown[(s - &g_ring[0][0][0]) >= yer::kCats * kRing ? 1 : 0][c].store(s, std::memory_order_release); }

// The skin's lists are changed by the game's threads and by drive(). For the player only one of them is let in at a
// time. The game waits a few milliseconds at the very most, drive() never does: it comes back next frame.
struct Gate {
    static inline std::atomic<DWORD> by{0};
    static inline std::atomic<double> last{0}; // when the game was here
    bool held = false, inside = false;
    explicit Gate(double wait) // below 0: not our business
    {
        if (wait < 0) return;
        const DWORD me = GetCurrentThreadId();
        if (by.load() == me) { inside = true; return; }
        const double end = now_ms() + wait;
        for (;;) {
            DWORD none = 0;
            if (by.compare_exchange_strong(none, me)) { held = true; return; }
            if (now_ms() >= end) return;
            SwitchToThread();
        }
    }
    ~Gate() { if (held) by.store(0); }
    Gate(const Gate&) = delete;
    Gate& operator=(const Gate&) = delete;
};

// The game halves the skin's picture once for every step the texture quality is below the best (0xFEA940 copies the number
// of halvings into the job). While something of the player is ordered there are none; everybody else keeps theirs.
struct Full {
    static inline std::mutex m;
    static inline int users = 0;
    static inline uint8_t before = 0;
    static inline std::atomic<int> seen{-1}; // for the log: the halvings the game wants; -1: not understood, left alone
    uint8_t* at = nullptr;
    explicit Full(bool mine)
    {
        uintptr_t baker = 0;
        uint8_t steps = 0;
        uint16_t most = 0;
        if (!mine || !rd(g_base + D_BAKER, baker) || !baker || !rd(baker + 0x60C, most) || most != tuval::kFine) return;
        std::lock_guard l(m);
        if (!users) {
            if (!rd(baker + 0x68C, steps) || steps > 4) return;
            before = steps;
            seen = steps;
        }
        at = reinterpret_cast<uint8_t*>(baker + 0x68C);
        ++users;
        *at = 0;
    }
    ~Full()
    {
        if (!at) return;
        std::lock_guard l(m);
        if (!--users && !*at) *at = before;
    }
    Full(const Full&) = delete;
    Full& operator=(const Full&) = delete;
};

constexpr uint32_t kMaxList = 256;
// Copies the list with our presets beside those of the same part and slot. Returns the new length, 0 on trouble.
inline uint32_t merge(const List* in, Entry* out, Who who = PLAYER)
{
    uint32_t n = 0;
    __try {
        if (in->n > kMaxList - yer::kCats) return 0;
        const Entry* e = static_cast<const Entry*>(in->at);
        for (uint32_t i = 0; i < in->n; ++i) if (!ours(e[i].preset)) out[n++] = e[i];
        for (int c = 0; c < yer::kCats; ++c) {
            Slot* s = (who == OTHER ? g_other : g_want)[c].load(std::memory_order_acquire);
            if (!s) continue;
            const uint32_t slot = get<uint32_t>(s->preset, 0x68);
            uint32_t at = n;
            for (int pass = 0; pass < 2 && at == n; ++pass) // same part and slot, else same part
                for (uint32_t i = n; i-- > 0;)
                    if (get<uint32_t>(out[i].preset, 0x6C) == kParts[c].category && (pass || get<uint32_t>(out[i].preset, 0x68) == slot)) { at = i + 1; break; }
            memmove(out + at + 1, out + at, (n - at) * sizeof(Entry));
            out[at] = {s->preset, 1.f, 0, nullptr};
            ++n;
            if (who == PLAYER) mark_shown(c, s);
        }
        return n;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_faults.fetch_add(1);
        return 0;
    }
}

inline void h_list(uintptr_t owner, List* list, uint8_t level)
{
    const Who who = who_is(t_ped);
    if (who != NOBODY && list) {
        Gate gate(5);
        if (who == PLAYER) Gate::last = now_ms();
        t_listed = true;
        Entry out[kMaxList];
        if (const uint32_t n = merge(list, out, who)) {
            if (who != PLAYER) g_copies.fetch_add(1, std::memory_order_relaxed);
            List l{out, n};
            g_lists.fetch_add(1, std::memory_order_relaxed);
            const Full full(true);
            return o_list(owner, &l, level);
        }
    }
    o_list(owner, list, level);
}

inline void order(uintptr_t owner, List& l) { const Full full(true); o_list(owner, &l, 0); }
inline void first_list(uintptr_t ped) // a skin that never had a decoration has no place for one yet
{
    __try {
        const uintptr_t look = *reinterpret_cast<uintptr_t*>(ped + 0x28);
        if (!look || game<uintptr_t (*)(uintptr_t)>(S_OWNER)(look)) return; // with a place, drive() adds ours
        const uintptr_t o = game<uintptr_t (*)(uintptr_t, uintptr_t, uintptr_t)>(S_NEWOWNER)(look, *reinterpret_cast<uintptr_t*>(ped + 0x20), ped);
        const Who who = who_is(ped);
        if (!o || who == NOBODY) return;
        Entry out[kMaxList];
        const List none{nullptr, 0};
        List l{out, merge(&none, out, who)};
        if (l.n) order(o, l), g_lists.fetch_add(1, std::memory_order_relaxed);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_faults.fetch_add(1);
    }
}

inline uintptr_t h_build(uintptr_t ped, uintptr_t ctx, uintptr_t force)
{
    const uintptr_t before = t_ped;
    const bool listed = t_listed;
    t_ped = ped;
    t_listed = false;
    const bool mine = ped && ped == g_entity.load(std::memory_order_acquire);
    Gate gate(mine ? 5 : -1);
    if (mine) Gate::last = now_ms();
    const uintptr_t r = o_build(ped, ctx, force);
    if (mine) Gate::last = now_ms();
    if (!t_listed && who_is(ped) != NOBODY && g_faults.load() < 5)
        for (int c = 0; c < yer::kCats; ++c) if (g_want[c].load() || g_other[c].load()) { first_list(ped); break; }
    t_ped = before;
    t_listed = listed;
    return r;
}

inline bool apply(uintptr_t owner) // puts every picture that is finished onto the skin; what is not yet stays as it is
{
    __try { game<void (*)(uintptr_t)>(S_APPLY)(owner); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { g_faults.fetch_add(1); return false; }
}

struct Seen { uint32_t have = 0, set = 0; int comp = -1, slot = 0; uint8_t level = 0, flags = 0; bool ours = false; uint16_t size = 0; bool now = false, next = false; uint32_t layers = 0, found = 0; };
inline Seen g_seen[yer::kCats]; // for the log: what the skin had when we last looked

inline void bake(uintptr_t owner, List& l, uint32_t comp, uint32_t level) { const Full full(true); game<FnBake>(S_BAKE)(owner, &l, comp, level, nullptr); }
inline void rebake(uintptr_t owner)
{
    static uint32_t wait[yer::kCats], busy[yer::kCats]; // one that was turned down is not offered every frame
    static const void* last[yer::kCats];
    bool applied = false;
    __try {
        const uintptr_t comps = *reinterpret_cast<uintptr_t*>(owner + 0x128);
        const uint32_t n = *reinterpret_cast<uint32_t*>(owner + 0x124);
        for (auto& s : g_seen) s = {};
        if (!comps || n > 64) return;
        for (int c = 0; c < yer::kCats; ++c) {
            Slot* want = g_want[c].load(std::memory_order_acquire);
            if (!want) continue;
            uint32_t i = 0;
            while (i < n && *reinterpret_cast<uint32_t*>(comps + i * 0x1F8 + 0x1E4) != kParts[c].category) ++i;
            const uint32_t slot = get<uint32_t>(want->preset, 0x68);
            if (i == n || slot > 2) continue;
            const uintptr_t at = comps + i * 0x1F8 + slot * 0xA0;
            const uint32_t have = *reinterpret_cast<uint32_t*>(at + 0x8C);
            const Held* held = *reinterpret_cast<Held**>(at + 0x90);
            const uint8_t level = have ? *reinterpret_cast<uint8_t*>(at + 0x9A) : 0;
            uint8_t flags = *reinterpret_cast<uint8_t*>(at + 0x9D);
            g_seen[c] = {have, 0, int(i), int(slot), level, flags, false};
            if (have > 60 || (have && !held)) continue;
            if (have) g_seen[c].set = get<uint32_t>(held[0].preset, 0xC);
            g_seen[c].size = *reinterpret_cast<uint16_t*>(at + 0x98);
            g_seen[c].now = *reinterpret_cast<uintptr_t*>(at + 0x68) != 0;
            g_seen[c].next = *reinterpret_cast<uintptr_t*>(at + 0x78) != 0;
            g_seen[c].layers = (want->texture.load() ? 1 : 0) + (want->dye.load() ? 1 : 0);
            for (const auto& l : want->layer) g_seen[c].found += (get<uint32_t>(l, 0x120) & kPicture) != 0;
            Held out[64];
            uint32_t m = 0;
            bool there = false, put_in = false;
            auto put_ours = [&] { out[m++] = {want->preset, 1.f, 0}; put_in = true; };
            for (uint32_t k = 0; k < have; ++k) {
                if (held[k].preset == want->preset) there = true;
                if (!ours(held[k].preset)) out[m++] = held[k];
                else if (g_seen[c].ours = true, !put_in) put_ours();
            }
            if (flags & 1) { // still at the last one: finish it
                if (!applied && !apply(owner)) return;
                applied = true;
                flags = *reinterpret_cast<uint8_t*>(at + 0x9D);
            }
            if (there) { mark_shown(c, want); busy[c] = 0; continue; }
            if (flags & 1 && ++busy[c] < 60) { g_pending.fetch_add(1, std::memory_order_relaxed); continue; }
            busy[c] = 0;
            if (last[c] == want && wait[c]) { --wait[c]; continue; }
            last[c] = want;
            wait[c] = 20;
            if (!put_in) put_ours();
            List l{out, m};
            const double t = now_ms();
            bake(owner, l, i, level);
            g_bake_us.store(uint32_t((now_ms() - t) * 1000), std::memory_order_relaxed);
            g_bakes.fetch_add(1, std::memory_order_relaxed);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_faults.fetch_add(1);
    }
}

// Every script tick: brings the player's skin to what it should show.
inline void drive()
{
    tidy();
    const uintptr_t ped = g_entity.load(std::memory_order_acquire);
    if (!ped || g_faults.load() >= 5) return;
    uintptr_t look = 0;
    const uintptr_t owner = rd(ped + 0x28, look) && look ? seh_ptr(S_OWNER, look) : 0;
    g_owner_now.store(owner);
    bool any = false;
    for (auto& w : g_want) any |= w.load() != nullptr;
    if (!any || !look || now_ms() - Gate::last < 60) return; // the clothes are changing right now
    Lock lock(D_NATIVELOCK);
    if (!lock.held) return;
    Gate gate(0);
    if (!gate.held) return;
    static int without = 0;
    if (owner) without = 0, rebake(owner);
    else if (++without % 60 == 30) first_list(ped);
}

inline void h_level(uintptr_t owner, uint32_t level)
{
    if (!owner || owner != g_owner_now.load(std::memory_order_acquire)) return o_level(owner, level);
    Gate gate(5);
    const Full full(true);
    o_level(owner, level);
}

// The bake asks for the picture behind a reference. References are handed out anew for every bake, so the one that stands
// in our layer belongs to that layer alone.
inline uintptr_t h_picture(uint32_t reference)
{
    if (reference & kPicture)
        for (auto& side : g_ring) for (auto& part : side) for (Slot& s : part)
            for (int i = 0; i < 2; ++i)
                if (const uintptr_t t = (i ? s.dye : s.texture).load(std::memory_order_acquire))
                    if (!((get<uint32_t>(s.layer[i], 0x120) ^ reference) & kPicture)) { g_given.fetch_add(1, std::memory_order_relaxed); return t; }
    return o_picture(reference);
}

inline void describe() // one line about the player's skin for the log
{
    std::string s;
    char b[220];
    for (int c = 0; c < yer::kCats; ++c) {
        const Seen& x = g_seen[c];
        snprintf(b, sizeof b, "%s %s: parca %d yer %d kayit %u (set %u) duzey %u bayrak %x boyut %u resim %d%d boya %u (basvuru %u)%s", c ? "," : "", kParts[c].name, x.comp, x.slot, x.have, x.set, x.level, x.flags, x.size, x.now, x.next, x.layers, x.found,
                 x.ours ? " BIZDE" : "");
        s += b;
    }
    logf("deri%s%s", g_owner_now.load() ? "" : " (nesne yok)", s.c_str());
}

inline bool install()
{
    return hook(S_PICTURE, reinterpret_cast<void*>(&h_picture), reinterpret_cast<void**>(&o_picture), "boya") &&
           hook(S_LIST, reinterpret_cast<void*>(&h_list), reinterpret_cast<void**>(&o_list), "deri listesi") &&
           hook(S_BUILD, reinterpret_cast<void*>(&h_build), reinterpret_cast<void**>(&o_build), "deri kurulumu") &&
           hook(S_LEVEL, reinterpret_cast<void*>(&h_level), reinterpret_cast<void**>(&o_level), "deri yenileme");
}

} // namespace deri
