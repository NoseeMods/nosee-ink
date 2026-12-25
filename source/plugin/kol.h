// Nosee Ink: controllers. Xbox ones are read with XInput. PlayStation ones are opened by Vodka itself, through its
// SDL3.dll: what that knows about them is read here, nothing is opened, closed or updated. Where the launcher reads them
// without SDL, as VODKA and larp do for the adaptive triggers, hidkol.h does the same. What none of
// the three shows is asked for the way the game does (oyunkol.h). The game's own controls are no source: all of them are
// held back while a tattoo is being placed. Each way tells whether a controller is there, pressed or not.
#pragma once
#include "oyun.h"
#include "hidkol.h"
#include "oyunkol.h"

namespace kol {

enum Button : uint32_t { A = 1, B = 2, X = 4, Y = 8, LB = 16, RB = 32, LS = 64, RS = 128, UP = 256, DOWN = 512, LEFT = 1024, RIGHT = 2048, LT = 4096, RT = 8192 };
enum Kind { NO_PAD, XBOX, SONY };
struct State { uint32_t b = 0; float lx = 0, ly = 0, rx = 0, ry = 0, lt = 0, rt = 0; Kind kind = NO_PAD; }; // sticks: right and up are positive; triggers: 0 to 1
inline State g_now;

// A stick at rest is never quite at 0; from the edge of the dead zone it starts at 0 again.
inline void stick(float& x, float& y)
{
    const float l = std::sqrt(x * x + y * y);
    const float to = l < 0.22f ? 0 : std::min(1.f, (l - 0.22f) / 0.73f) / l;
    x *= to, y *= to;
}
inline void add(State& s, uint32_t b, float lx, float ly, float rx, float ry, float lt, float rt, Kind kind)
{
    stick(lx, ly);
    stick(rx, ry);
    if (lt > 0.35f) b |= LT;
    if (rt > 0.35f) b |= RT;
    auto pull = [](float v) { return v < 0.08f ? 0.f : std::min(1.f, (v - 0.08f) / 0.87f); };
    lt = pull(lt), rt = pull(rt);
    if (!b && !lx && !ly && !rx && !ry && !lt && !rt) return;
    s.lt = std::max(s.lt, lt), s.rt = std::max(s.rt, rt);
    s.b |= b; // the same one may be there twice, once for each way
    if (std::fabs(lx) + std::fabs(ly) > std::fabs(s.lx) + std::fabs(s.ly)) s.lx = lx, s.ly = ly;
    if (std::fabs(rx) + std::fabs(ry) > std::fabs(s.rx) + std::fabs(s.ry)) s.rx = rx, s.ry = ry;
    s.kind = std::max(s.kind, kind);
}

struct XPad { DWORD packet; WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; };
static_assert(sizeof(XPad) == 16);
using XGet = DWORD(WINAPI*)(DWORD, XPad*);
inline void add_xbox(State& s, const XPad& p)
{
    constexpr struct { WORD x; uint32_t b; } k[] = {{0x1000, A}, {0x2000, B}, {0x4000, X}, {0x8000, Y}, {0x100, LB}, {0x200, RB}, {0x40, LS}, {0x80, RS}, {1, UP}, {2, DOWN}, {4, LEFT}, {8, RIGHT}};
    uint32_t b = 0;
    for (auto& i : k) if (p.buttons & i.x) b |= i.b;
    add(s, b, p.lx / 32768.f, p.ly / 32768.f, p.rx / 32768.f, p.ry / 32768.f, p.lt / 255.f, p.rt / 255.f, XBOX);
}
inline bool read_xbox(State& s)
{
    static XGet get = [] {
        char path[MAX_PATH + 20];
        const UINT n = GetSystemDirectoryA(path, MAX_PATH); // Windows' own, not the one VISE put beside the game
        if (!n || n >= MAX_PATH) return XGet(nullptr);
        strcat_s(path, "\\xinput1_4.dll");
        const HMODULE m = LoadLibraryA(path);
        return m ? reinterpret_cast<XGet>(GetProcAddress(m, "XInputGetState")) : nullptr;
    }();
    static double again[4]{};
    if (!get) return false;
    bool there = false;
    for (DWORD i = 0; i < 4; ++i) {
        if (now_ms() < again[i]) continue; // to ask for one that is not there takes long
        XPad p{};
        if (get(i, &p) == 0) add_xbox(s, p), there = true;
        else again[i] = now_ms() + 2000 + i * 300;
    }
    return there;
}

struct Sdl {
    void (*lock)(), (*unlock)();
    uint32_t (*was_init)(uint32_t);
    uint32_t* (*list)(int*);
    void (*free)(void*);
    void* (*from)(uint32_t);
    bool (*there)(void*);
    bool (*button)(void*, int);
    int16_t (*axis)(void*, int);
    int (*type)(void*);
    const char* (*name)(void*);
    bool load(HMODULE m)
    {
        bool ok = true;
        auto f = [&](auto& to, const char* n) { to = reinterpret_cast<std::remove_reference_t<decltype(to)>>(GetProcAddress(m, n)); ok = ok && to; };
        f(lock, "SDL_LockJoysticks"); f(unlock, "SDL_UnlockJoysticks"); f(was_init, "SDL_WasInit"); f(list, "SDL_GetGamepads"); f(free, "SDL_free");
        f(from, "SDL_GetGamepadFromID"); f(there, "SDL_GamepadConnected"); f(button, "SDL_GetGamepadButton"); f(axis, "SDL_GetGamepadAxis"); f(type, "SDL_GetGamepadType"); f(name, "SDL_GetGamepadName");
        return ok;
    }
};
inline Sdl g_sdl;
inline int g_sdl_ok = 0; // 1: ready, -1: not to be used
inline void add_sdl(State& s, const Sdl& d, void* pad)
{
    constexpr uint32_t k[15] = {A, B, X, Y, 0, 0, 0, LS, RS, LB, RB, UP, DOWN, LEFT, RIGHT}; // in the order of SDL_GamepadButton
    uint32_t b = 0;
    for (int i = 0; i < 15; ++i) if (k[i] && d.button(pad, i)) b |= k[i];
    float a[6];
    for (int i = 0; i < 6; ++i) a[i] = d.axis(pad, i) / 32768.f;
    const int t = d.type(pad); // 4 to 6: PlayStation 3, 4 and 5
    add(s, b, a[0], -a[1], a[2], -a[3], a[4], a[5], t >= 4 && t <= 6 ? SONY : XBOX);
}
inline bool read_sdl_now(State& s)
{
    static uint32_t ids[8];
    static int n = 0;
    static double again = 0;
    if (!g_sdl_ok) {
        const HMODULE m = GetModuleHandleA("SDL3.dll");
        if (!m) return false;
        g_sdl_ok = g_sdl.load(m) ? 1 : -1;
    }
    if (g_sdl_ok < 0 || !(g_sdl.was_init(0x2000) & 0x2000)) return false; // SDL_INIT_GAMEPAD
    if (now_ms() >= again) {
        again = now_ms() + 1000;
        int k = 0;
        uint32_t* l = g_sdl.list(&k);
        n = 0;
        for (int i = 0; l && i < k && n < 8; ++i) ids[n++] = l[i];
        if (l) g_sdl.free(l);
    }
    if (!n) return false;
    bool there = false;
    g_sdl.lock();
    for (int i = 0; i < n; ++i) if (void* p = g_sdl.from(ids[i])) if (g_sdl.there(p)) {
        const char* name = g_sdl.name(p);
        if (name && !strcmp(name, "VISE Virtual Controller")) continue; // the keyboard, played as a controller
        add_sdl(s, g_sdl, p), there = true;
    } // only those Vodka has opened
    g_sdl.unlock();
    return there;
}
inline bool read_sdl(State& s)
{
    __try { return read_sdl_now(s); } __except (EXCEPTION_EXECUTE_HANDLER) { g_sdl_ok = -1; return false; }
}
inline void add_hid(State& s, const hidkol::Pad& p)
{
    constexpr uint32_t k[12] = {X, A, B, Y, LB, RB, 0, 0, 0, 0, LS, RS}, hat[9] = {UP, UP | RIGHT, RIGHT, RIGHT | DOWN, DOWN, DOWN | LEFT, LEFT, LEFT | UP, 0};
    uint32_t b = hat[p.hat];
    for (int i = 0; i < 12; ++i) if (p.b >> i & 1) b |= k[i];
    add(s, b, p.lx, -p.ly, p.rx, -p.ry, p.l2, p.r2, SONY);
}
inline bool read_hid(State& s)
{
    hidkol::Pad p[hidkol::kMost];
    const int n = hidkol::read(p, hidkol::kMost);
    for (int i = 0; i < n; ++i) add_hid(s, p[i]);
    return n > 0;
}
inline void add_game(State& s, const oyunkol::Pad& p)
{
    constexpr uint32_t k[14] = {0, 0, A, B, X, Y, UP, DOWN, LEFT, RIGHT, LB, RB, LS, RS}; // in the order of GameInputGamepadButtons
    uint32_t b = 0;
    for (int i = 0; i < 14; ++i) if (p.b >> i & 1) b |= k[i];
    add(s, b, p.lx, p.ly, p.rx, p.ry, p.lt, p.rt, XBOX); // whose it is it does not say
}
inline bool read_game(State& s)
{
    oyunkol::Pad p{};
    return oyunkol::read(p) && (add_game(s, p), true);
}
inline int g_way = 0; // that a controller was found by last: 1 XInput, 2 SDL, 4 its own reports, 8 the game's way
inline void read(bool front, bool keys = false) // keys: one is down, so what the game's way shows may be the keyboard's
{
    State s;
    if (front) {
        int way = int(read_xbox(s)) | int(read_sdl(s)) << 1 | int(read_hid(s)) << 2;
        if (!way && !keys && read_game(s)) way = 8;
        if (way && way != g_way) g_way = way, logf("kol var, yol %d", way);
    }
    if (s.kind && s.kind != g_now.kind) {
        static Kind said = NO_PAD;
        if (said != s.kind) said = s.kind, logf("kol: %s", s.kind == SONY ? "PlayStation" : "Xbox");
    }
    g_now = s;
}

// What each button does, as the key that does the same. While placing, the left stick moves the tattoo itself and the
// triggers change its size by how far they are pulled (see move_new); in the panel they stand for W, A, S, D and for F, R.
// The right stick turns the camera.
inline bool key(int vk, bool placing)
{
    const State& s = g_now;
    auto b = [&](uint32_t x) { return (s.b & x) != 0; };
    switch (vk) {
    case VK_RETURN: return b(A);
    case VK_BACK: return b(B);
    case 'X': return b(X);
    case 'H': return b(Y);
    case 'V': return b(RS);
    case VK_LSHIFT: return b(LS);
    case 'Q': return b(LB);
    case 'E': return b(RB);
    case 'R': return !placing && b(RT);
    case 'F': return !placing && b(LT);
    case VK_UP: return b(UP);
    case VK_DOWN: return b(DOWN);
    case VK_LEFT: return b(LEFT);
    case VK_RIGHT: return b(RIGHT);
    case 'W': return !placing && s.ly > 0.5f && s.ly > std::fabs(s.lx);
    case 'S': return !placing && s.ly < -0.5f && -s.ly > std::fabs(s.lx);
    case 'A': return !placing && s.lx < -0.5f && -s.lx > std::fabs(s.ly);
    case 'D': return !placing && s.lx > 0.5f && s.lx > std::fabs(s.ly);
    default: return false;
    }
}

} // namespace kol
