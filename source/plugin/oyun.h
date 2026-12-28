// Nosee Ink: what is shared by the parts: the host, the log, safe memory reads and the game's own functions.
// All addresses belong to game 1.0.2.1 (Xbox build, timestamp 0x6AF783D4); right_game() refuses any other build.
#pragma once
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>
#include "vise.h"

inline const vise_host_api_v1* g_host = nullptr;
inline uintptr_t g_base = 0;
inline std::string g_dir; // <vodka>\nosee_ink\ 

inline void logf(const char* f, ...)
{
    char b[600];
    va_list a;
    va_start(a, f);
    vsnprintf(b, sizeof b, f, a);
    va_end(a);
    const std::string s = std::string("[nosee_ink] ") + b;
    if (g_host) g_host->log(g_host->ctx, VISE_LOG_INFO, {s.data(), s.size()});
}
inline double now_ms()
{
    static const double f = [] { LARGE_INTEGER q; QueryPerformanceFrequency(&q); return 1000.0 / double(q.QuadPart); }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return double(t.QuadPart) * f;
}
inline bool rd(uintptr_t a, void* o, size_t n)
{
    if (a < 0x10000) return false;
    __try { memcpy(o, reinterpret_cast<const void*>(a), n); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
template <class T> bool rd(uintptr_t a, T& o) { return rd(a, &o, sizeof o); }
template <class T> T get(const void* p, size_t at) { T v; memcpy(&v, static_cast<const uint8_t*>(p) + at, sizeof v); return v; }
template <class T> void put(void* p, size_t at, T v) { memcpy(static_cast<uint8_t*>(p) + at, &v, sizeof v); }

constexpr uint32_t joaat(const char* s)
{
    uint32_t h = 0;
    for (; *s; ++s) { h += uint8_t(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s); h += h << 10; h ^= h >> 6; }
    h += h << 3; h ^= h >> 11; h += h << 15;
    return h;
}

struct Site { uint32_t rva; uint8_t b[16]; };
// Functions this mod hooks
constexpr Site S_LIST{0x54e44a0, {0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x81,0xec,0x78}};
constexpr Site S_BUILD{0x3745230, {0x55,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x53,0x48,0x81,0xec,0xe8}};
constexpr Site S_LEVEL{0x0cfb550, {0x41,0x57,0x41,0x56,0x41,0x54,0x56,0x57,0x53,0x48,0x83,0xec,0x38,0x83,0xb9,0x24}};
constexpr Site S_POSE{0x4da5740, {0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x81,0xec,0x28}};
constexpr Site S_PICTURE{0x53e1140, {0x48,0x83,0xec,0x28,0xf7,0xc1,0xff,0xff,0xff,0x1f,0x0f,0x84,0x8e,0x00,0x00,0x00}};
// Functions this mod calls
constexpr Site S_TEXTURE{0x034beb0, {0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x83,0xec,0x68}};
constexpr Site S_LETGO{0x4fb0380, {0x56,0x48,0x83,0xec,0x20,0x66,0xb8,0xff,0xff,0x66,0xf0,0x0f,0xc1,0x41,0x46,0x0f}};
constexpr Site S_BAKE{0x0fea940, {0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x81,0xec,0xb8}};
constexpr Site S_APPLY{0x3744050, {0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x81,0xec,0xd8}};
constexpr Site S_OWNER{0x54cb640, {0x48,0x83,0xc1,0x18,0xba,0x0a,0x00,0x00,0x00,0xe9,0x82,0x4f,0xba,0xff,0xcc,0xcc}};
constexpr Site S_NEWOWNER{0x0fec570, {0x56,0x57,0x53,0x48,0x83,0xec,0x20,0x49,0x89,0xd1,0x48,0x89,0xcb,0x48,0x83,0xc1}};
constexpr Site S_SKEL{0x4e258a0, {0x56,0x48,0x83,0xec,0x20,0x48,0x89,0xce,0xe8,0x43,0x00,0x00,0x00,0x48,0x85,0xc0}};
constexpr Site S_ENTITY{0x526e340, {0x56,0x48,0x83,0xec,0x20,0xe8,0x86,0x8f,0x1c,0xfb,0x48,0x85,0xc0,0x74,0x1e,0x48}};
constexpr Site S_LOAD{0x3bdd340, {0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x81,0xec,0x88}};
constexpr Site S_REQUEST{0x27993d0, {0x41,0x56,0x56,0x57,0x53,0x48,0x81,0xec,0x98,0x00,0x00,0x00,0x89,0xce,0x48,0x8d}};
constexpr Site S_OUTFIT{0x2772490, {0x0f,0xb7,0xc1,0x3b,0x05,0x3b,0x10,0x13,0x05,0x73,0x21,0xc1,0xe0,0x07,0x48,0x8d}};
constexpr Site S_LOCK{0x0004b40, {0x41,0x57,0x41,0x56,0x56,0x57,0x55,0x53,0x48,0x83,0xec,0x28,0x8b,0x69,0x1c,0x48}};
constexpr Site S_UNLOCK{0x4d9dab0, {0x48,0x8b,0x01,0xff,0x49,0x10,0x75,0x2a,0x49,0xb8,0x00,0x00,0x00,0x00,0xff,0xff}};
constexpr Site S_LIGHT{0x3c34b80, {0x48,0x83,0xec,0x48,0xc5,0xf8,0x28,0x11,0xc5,0xfa,0x10,0x44,0x24,0x70,0xc5,0xfa}}; // what the native DRAW_LIGHT_WITH_RANGE calls
constexpr Site S_LIGHTS{0x54c1c20, {0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x83,0xec,0x38}}; // empties the list of lights, once a frame (hooked on ViceHook only)
constexpr uint32_t D_DECOR = 0x8f02dd8, D_CATALOG = 0xab566c0, D_CATLOCK = 0x98d4618, D_OUTFITLOCK = 0x7895ab8, D_BAKER = 0x8f05d50,
                   D_PEOPLE = 0x78aba10, // the characters that are saved, and their number behind it
                   D_NATIVELOCK = 0xaad44e0; // the lock every native of the game takes while it works

template <class F> F game(const Site& s) { return reinterpret_cast<F>(g_base + s.rva); }

constexpr uint32_t kStamp = 0x6AF783D4, kImage = 0x0B06D000; // of the game as it is on the disc
// Some launchers (Tequila) put a part of their own behind the last one of the game: the image is larger then, and all of
// the game is where it always is. So more is fine, as long as the parts of the game that can be read stand at their places.
inline bool same_layout()
{
    uint8_t h[0x1000];
    if (!rd(g_base, h) || get<uint16_t>(h, 0) != IMAGE_DOS_SIGNATURE) return true; // header taken away: the code below tells
    const uint32_t at = get<uint32_t>(h, 0x3C);
    if (at > sizeof h - 0x200 || get<uint32_t>(h, at) != IMAGE_NT_SIGNATURE) return true;
    const uint32_t n = get<uint16_t>(h, at + 6), first = at + 24 + get<uint16_t>(h, at + 20);
    for (uint32_t i = 0; i < n && first + 40 * (i + 1) <= sizeof h; ++i)
        if (!memcmp(h + first + 40 * i, ".data\0\0", 8)) return get<uint32_t>(h, first + 40 * i + 12) == 0x67E2000;
    return true;
}
inline bool right_game()
{
    vise_target_image_info_v1 t{};
    t.size = sizeof t;
    if (g_host->target_image(g_host->ctx, &t) != VISE_OK) return logf("the mod loader does not say which game this is, the mod stays off"), false;
    if (t.coff_timestamp != kStamp || t.image_size < kImage || t.image_size > kImage + 0x4000000ull) {
        logf("this version of the game is not supported (stamp %u, size %llx), the mod stays off", t.coff_timestamp, static_cast<unsigned long long>(t.image_size));
        return false;
    }
    g_base = uintptr_t(t.base_address);
    if (t.image_size != kImage) {
        logf("the game is larger in memory than usual (size %llx), looking closer", static_cast<unsigned long long>(t.image_size));
        if (!same_layout()) return logf("its parts are at other places, the mod stays off"), false;
    }
    for (const Site* s : {&S_LIST, &S_BUILD, &S_LEVEL, &S_POSE, &S_PICTURE, &S_TEXTURE, &S_LETGO, &S_BAKE, &S_APPLY, &S_OWNER, &S_NEWOWNER, &S_SKEL, &S_ENTITY, &S_LOAD, &S_REQUEST, &S_OUTFIT, &S_LOCK, &S_UNLOCK, &S_LIGHT}) {
        const bool hooked = s == &S_LIST || s == &S_BUILD || s == &S_LEVEL || s == &S_POSE || s == &S_PICTURE; // looked at when they are hooked
        if (hooked && t.image_size == kImage) continue;
        uint8_t b[16];
        if (!rd(g_base + s->rva, b)) return logf("the code at %x cannot be read, the mod stays off", s->rva), false;
        const bool patched = b[0] == 0xE9 || (b[0] == 0xFF && b[1] == 0x25); // another mod's hook: still callable
        if (memcmp(b, s->b, 16) && !patched) {
            logf("the code at %x is not the expected one, the mod stays off", s->rva);
            return false;
        }
    }
    return true;
}

struct Call {
    vise_native_ctx_v1 c{};
    bool ok = false;
    Call(uint64_t h, std::initializer_list<uint64_t> a = {})
    {
        c.size = sizeof c;
        for (uint64_t v : a) c.args[c.arg_count++] = v;
        ok = g_host && g_host->invoke_native(g_host->ctx, h, &c) == VISE_OK;
    }
    bool yes() const { return ok && c.return_count && (c.returns[0] & 0xFF); }
    uint32_t u32(uint32_t bad) const { return ok && c.return_count ? uint32_t(c.returns[0]) : bad; }
};

struct Ped {
    uint64_t lo = 0, hi = 0;
    bool operator==(const Ped&) const = default;
    explicit operator bool() const { return lo || hi; }
};
inline Ped player() { Call c(0x6471F11FF69D8A77); return c.ok && c.c.return_count >= 2 ? Ped{c.c.returns[0], c.c.returns[1]} : Ped{}; }
// The one the tattoos are made on: the player, or for a while the other of the two, who goes along with them.
inline bool g_on_partner = false;
inline Ped partner() { Call c(0xDA47D31E9BE29968); return c.ok && c.c.return_count >= 2 ? Ped{c.c.returns[0], c.c.returns[1]} : Ped{}; }
inline Ped subject() { return g_on_partner ? partner() : player(); }
inline int player_side() // 0 Jason, 1 Lucia
{
    switch (Call(0x6BB683FC651CCE47, {0}).u32(0)) { case 0x072b3ff4: return 0; case 0xd058819f: return 1; default: return -1; }
}
// Nothing is changed on the player while the game saves, plays a cutscene or switches characters.
inline bool quiet()
{
    for (uint64_t n : {0xF5B05E48C919637Eull, 0x0F62045B14D3B3B1ull, 0x5729033625EDA6F2ull, 0xAD6886E212DF34E0ull}) {
        Call c(n);
        if (!c.ok || (c.c.returns[0] & 0xFF)) return false;
    }
    return true;
}

inline uintptr_t seh_ptr(const Site& s, uintptr_t a) // a game function of one pointer that returns one
{
    __try { return a ? game<uintptr_t (*)(uintptr_t)>(s)(a) : 0; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}

struct Lock {
    uintptr_t a;
    bool held = false;
    static bool go(const Site& s, uintptr_t at)
    {
        __try { game<void (*)(uintptr_t)>(s)(at); return true; }
        __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    }
    explicit Lock(uint32_t rva) : a(g_base + rva) { held = go(S_LOCK, a); }
    ~Lock() { if (held) go(S_UNLOCK, a); }
    Lock(const Lock&) = delete;
    Lock& operator=(const Lock&) = delete;
};

inline bool hook(const Site& s, void* detour, void** original, const char* what)
{
    vise_hook_desc_v1 d{};
    d.size = sizeof d;
    d.target_rva = s.rva;
    d.detour = detour;
    d.original = original;
    d.expected = s.b;
    d.expected_len = 16;
    vise_handle_t h{};
    const vise_status_t r = g_host->register_hook(g_host->ctx, &d, &h);
    if (r != VISE_OK) logf("kanca kurulamadi: %s (%s)", what, vise_status_name(r));
    return r == VISE_OK;
}
