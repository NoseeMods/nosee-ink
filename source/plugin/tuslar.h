// Nosee Ink: while a tattoo is being placed the keyboard belongs to this mod alone. The other mods (and VISE for its
// scripts) ask Windows for a key with GetAsyncKeyState or GetKeyState; the pointers they keep to these two are replaced
// by ours, which says "not pressed" as long as the session is on. Nothing in Windows or in the game itself is changed.
#pragma once
#include "oyun.h"
#include "kol.h"
#include <psapi.h>

namespace tuslar {

// In the order of KEYS in scripts\nosee_ink.luau
constexpr int kKeys[] = {'W', 'A', 'S', 'D', 'Q', 'E', 'R', 'F', 'Z', 'C', 'X', VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_RETURN, VK_SPACE, VK_BACK, VK_LSHIFT, 'V', 'H', VK_LBUTTON, VK_RBUTTON, 'G', VK_MBUTTON, VK_LCONTROL, 'Y', '1', '2', '3', '4', '5'};

using Fn = SHORT(WINAPI*)(int);
inline Fn o_async = nullptr, o_state = nullptr;
inline std::atomic<bool> g_block{false};
inline std::atomic<uint32_t> g_kept{0}; // presses that did not reach another mod

// Left to everyone: the mouse, Tab, Alt, Esc, Print Screen, Delete (the Nosee Mod Menu), the Windows keys and F1 to F24.
constexpr bool for_all(int vk)
{
    return vk <= 0x06 || vk == VK_TAB || vk == VK_MENU || vk == VK_LMENU || vk == VK_RMENU || vk == VK_ESCAPE || vk == VK_SNAPSHOT || vk == VK_DELETE ||
           vk == VK_LWIN || vk == VK_RWIN || (vk >= VK_F1 && vk <= VK_F24);
}
inline SHORT answer(Fn real, int vk)
{
    const SHORT r = real(vk);
    if (!g_block.load(std::memory_order_relaxed) || for_all(vk)) return r;
    if (r < 0) g_kept.fetch_add(1, std::memory_order_relaxed);
    return 0;
}
inline SHORT WINAPI h_async(int vk) { return answer(o_async, vk); }
inline SHORT WINAPI h_state(int vk) { return answer(o_state, vk); }

inline int swap_in(uintptr_t at, size_t n) // replaces both pointers in a piece of memory
{
    int done = 0;
    __try {
        for (auto* p = reinterpret_cast<uintptr_t*>((at + 7) & ~uintptr_t(7)); uintptr_t(p + 1) <= at + n; ++p) {
            const uintptr_t to = *p == uintptr_t(o_async) ? uintptr_t(&h_async) : *p == uintptr_t(o_state) ? uintptr_t(&h_state) : 0;
            if (!to) continue;
            DWORD old = 0;
            if (!VirtualProtect(p, 8, PAGE_READWRITE, &old)) continue;
            InterlockedExchange64(reinterpret_cast<volatile LONG64*>(p), LONG64(to));
            VirtualProtect(p, 8, old, &old);
            ++done;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return done;
}
inline int swap_module(HMODULE m)
{
    int done = 0;
    const uintptr_t b = uintptr_t(m);
    IMAGE_DOS_HEADER d;
    IMAGE_NT_HEADERS64 h;
    if (!rd(b, d) || d.e_magic != IMAGE_DOS_SIGNATURE || !rd(b + d.e_lfanew, h) || h.Signature != IMAGE_NT_SIGNATURE) return 0;
    const uintptr_t first = b + d.e_lfanew + offsetof(IMAGE_NT_HEADERS64, OptionalHeader) + h.FileHeader.SizeOfOptionalHeader;
    for (int i = 0; i < h.FileHeader.NumberOfSections; ++i) {
        IMAGE_SECTION_HEADER s;
        if (!rd(first + i * sizeof s, s)) break;
        if (s.Characteristics & IMAGE_SCN_MEM_EXECUTE || s.Misc.VirtualSize > (64u << 20)) continue;
        for (uintptr_t p = b + s.VirtualAddress, end = p + s.Misc.VirtualSize; p < end;) {
            MEMORY_BASIC_INFORMATION q{};
            if (!VirtualQuery(reinterpret_cast<void*>(p), &q, sizeof q) || !q.RegionSize) break;
            const uintptr_t stop = std::min(end, uintptr_t(q.BaseAddress) + q.RegionSize);
            if (q.State == MEM_COMMIT && !(q.Protect & (PAGE_NOACCESS | PAGE_GUARD))) done += swap_in(p, stop - p);
            p = stop;
        }
    }
    return done;
}
inline bool is_mod(std::string path) // another mod's file, or VISE's
{
    for (char& c : path) c = c == '/' ? '\\' : char(tolower(uint8_t(c)));
    return path.find("\\plugins\\") != std::string::npos || path.find("\\mods\\") != std::string::npos || path.ends_with("\\vise_core.dll") || path.ends_with("\\xinput1_4.dll");
}
// A mod may be loaded, or ask for the function, later: looked at again whenever a session begins.
inline void take(HMODULE self)
{
    const double t = now_ms();
    if (!o_async) {
        const HMODULE u = GetModuleHandleA("user32.dll");
        if (!u) return;
        o_state = reinterpret_cast<Fn>(GetProcAddress(u, "GetKeyState"));
        o_async = reinterpret_cast<Fn>(GetProcAddress(u, "GetAsyncKeyState"));
        if (!o_async || !o_state) { o_async = nullptr; return; }
    }
    HMODULE all[1024];
    DWORD bytes = 0;
    if (!K32EnumProcessModules(GetCurrentProcess(), all, sizeof all, &bytes)) return;
    int mods = 0, places = 0;
    for (DWORD i = 0; i < std::min<DWORD>(bytes / sizeof(HMODULE), 1024); ++i) {
        char path[MAX_PATH];
        const DWORD n = GetModuleFileNameA(all[i], path, MAX_PATH);
        if (all[i] == self || !n || n >= MAX_PATH || !is_mod(path)) continue;
        if (const int k = swap_module(all[i])) ++mods, places += k;
    }
    if (places) logf("tuslar: %d modda %d yer baglandi, %.0f ms", mods, places, now_ms() - t);
}

constexpr int kCount = int(std::size(kKeys));
constexpr uint32_t bit_of(int vk)
{
    for (int i = 0; i < kCount; ++i) if (kKeys[i] == vk) return 1u << i;
    return 0;
}
constexpr double kLong = 300, kFirst = 380, kNext = 110, kLoose = 45; // ms: a long press; it repeats after, and every; shorter gaps are none
struct Now { uint32_t held = 0, hit = 0, held_long = 0, step = 0; }; // bits: down; went down; down for long; went down or repeats

// One press is one press, however long a frame takes: everything here goes by the clock.
struct Watch {
    struct { bool down = false; double since = 0, up = 0, next = 0; } k[kCount];
    bool fresh = true; // what is down when the session begins was not meant for us
    Now look(double t, bool (*down)(int), bool (*tapped)(int))
    {
        Now o;
        for (int i = 0; i < kCount; ++i) {
            auto& s = k[i];
            const uint32_t bit = 1u << i;
            const bool on = down(i), quick = tapped(i) && !on; // down and up again between two frames
            if (on && !s.down) {
                s = {true, t, 0, t + kFirst};
                if (!fresh) o.hit |= bit, o.step |= bit;
            } else if (!on && s.down) {
                if (!s.up) s.up = t;
                if (t - s.up >= kLoose) s.down = false;
            } else if (on) s.up = 0;
            else if (quick && !fresh) o.hit |= bit, o.step |= bit;
            if (!s.down) continue;
            o.held |= bit;
            if (s.up) continue;
            if (t - s.since >= kLong) o.held_long |= bit;
            if (t >= s.next) s.next = std::max(s.next + kNext, t + kNext / 2), o.step |= bit;
        }
        fresh = false;
        return o;
    }
};
inline SHORT g_raw[kCount];
inline bool g_placing = false;          // some buttons do something else then
inline int g_device = kol::NO_PAD;      // what was used last: its buttons are shown
inline bool sample() // false: another window is in front
{
    DWORD pid = 0;
    const HWND w = GetForegroundWindow();
    const bool ours = o_async && w && GetWindowThreadProcessId(w, &pid) && pid == GetCurrentProcessId();
    bool any = false;
    for (int i = 0; i < kCount; ++i) g_raw[i] = ours ? o_async(kKeys[i]) : SHORT(0), any |= g_raw[i] < 0;
    kol::read(ours, any);
    if (any) g_device = kol::NO_PAD;
    else if (kol::g_now.kind) g_device = kol::g_now.kind;
    for (int i = 0; i < kCount; ++i) if (kol::key(kKeys[i], g_placing)) g_raw[i] = SHORT(0x8000);
    return ours;
}
// In front of the counter of a studio, no session on: E, and right on the directional buttons of a controller. Read here
// as well as in the script, so that one of the two sees it whatever the launcher does. Nothing is kept from anybody.
struct Desk { int e = 0, pad = 0; bool down_e = true, down_pad = true; double left = 0; }; // e, pad: presses so far
inline Desk g_desk;
inline void look_desk(bool e, bool tapped, bool pad)
{
    if (e || tapped) { if (!g_desk.down_e) ++g_desk.e; }
    g_desk.down_e = e;
    if (pad && !g_desk.down_pad) ++g_desk.pad;
    g_desk.down_pad = pad;
}
inline void desk(double dt)
{
    if (g_desk.left <= 0) return;
    if ((g_desk.left -= dt) <= 0) { g_desk.down_e = g_desk.down_pad = true; return; } // what is down next time was not meant for us
    DWORD pid = 0;
    const HWND w = GetForegroundWindow();
    const bool ours = w && GetWindowThreadProcessId(w, &pid) && pid == GetCurrentProcessId();
    const Fn ask = o_async ? o_async : &GetAsyncKeyState;
    bool any = false;
    SHORT e = 0;
    if (ours) for (int k : kKeys) { const SHORT r = ask(k); any |= r < 0; if (k == 'E') e = r; }
    kol::read(ours, any);
    if (any) g_device = kol::NO_PAD;
    else if (kol::g_now.kind) g_device = kol::g_now.kind;
    look_desk(e < 0, (e & 1) != 0, (kol::g_now.b & kol::RIGHT) != 0);
}

// Every tick. 'mine': the session is on and the menu is closed. Afterwards the keys still held are kept back until they
// are let go, so that the last press does not start something in another mod.
inline Now tick(bool mine, double dt)
{
    static double after = 0;
    static Watch watch;
    if (!mine && !g_block.load(std::memory_order_relaxed)) { watch.fresh = true; return {}; }
    sample();
    const Now o = watch.look(now_ms(), [](int i) { return g_raw[i] < 0; }, [](int i) { return (g_raw[i] & 1) != 0; });
    if (mine) g_block = true, after = 1.5;
    else if (!o.held || (after -= dt) <= 0) g_block = false;
    return mine ? o : Now{o.held};
}

} // namespace tuslar
