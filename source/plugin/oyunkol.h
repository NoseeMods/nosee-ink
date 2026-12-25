// The controller as the game itself gets it: GameInput. The launcher puts everything it reads into that, whatever way it
// reads it, so this is the last resort for a controller none of the other ways shows. It is asked only then: reading it
// while a program that plays controller with the keyboard is there (native_input.dll) would take presses from the game.
// Some launchers (LarpMoreBetter) also turn the keyboard and the mouse into a controller there: while one of those is used,
// and half a second after it, what is shown here is taken for theirs. Game thread only.
#pragma once
#include "oyun.h"

namespace oyunkol {

struct Pad { uint32_t b; float lt, rt, lx, ly, rx, ry; }; // GameInputGamepadState; up and right are positive
static_assert(sizeof(Pad) == 28);
using Create = HRESULT(WINAPI*)(void**);

inline bool named(uintptr_t at, const char* what)
{
    char s[24]{};
    return rd(at, s, sizeof s - 1) && !_stricmp(s, what);
}
// GameInputCreate as it is bound for the game. The launcher that maps the game itself leaves the import directory
// pointing at the empty last entry of the table; the entries are before it then.
inline void* find(uintptr_t base)
{
    int32_t pe = 0;
    IMAGE_NT_HEADERS64 nt;
    if (!base || !rd(base + 0x3C, pe) || !rd(base + pe, nt) || nt.Signature != IMAGE_NT_SIGNATURE) return nullptr;
    const uint32_t size = nt.OptionalHeader.SizeOfImage, dir = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (!dir || dir >= size) return nullptr;
    IMAGE_IMPORT_DESCRIPTOR d;
    if (!rd(base + dir, d)) return nullptr;
    const int step = d.Name ? 1 : -1;
    for (int i = step < 0 ? 1 : 0; i < 1024; ++i) {
        if (!rd(base + dir + intptr_t(step * i) * intptr_t(sizeof d), d)) return nullptr;
        if (!d.Name || d.Name >= size || !d.OriginalFirstThunk || d.OriginalFirstThunk >= size || d.FirstThunk >= size) return nullptr;
        if (!named(base + d.Name, "GameInput.dll")) continue;
        for (int k = 0; k < 64; ++k) {
            uint64_t name = 0, to = 0;
            if (!rd(base + d.OriginalFirstThunk + k * 8, name) || !name || !rd(base + d.FirstThunk + k * 8, to)) return nullptr;
            if (name >> 63 ? (name & 0xFFFF) == 1 : named(base + uint32_t(name) + 2, "GameInputCreate")) return reinterpret_cast<void*>(to);
        }
        return nullptr;
    }
    return nullptr;
}

template <class F> F slot(void* o, int i) { return reinterpret_cast<F>((*static_cast<void***>(o))[i]); }
inline void let_go(void*& o) { if (o) slot<ULONG(WINAPI*)(void*)>(o, 2)(o), o = nullptr; }

inline int g_state = 0; // 1: ready, -1: not to be used
inline void *g_input = nullptr, *g_device = nullptr; // the device that answered first: without one, any that wrote last answers
inline bool read_now(Pad& p)
{
    if (!g_state) {
        const auto make = reinterpret_cast<Create>(find(g_base));
        g_state = make && make(&g_input) >= 0 && g_input ? 1 : -1;
    }
    if (g_state < 0) return false;
    void* r = nullptr;
    if (slot<HRESULT(WINAPI*)(void*, uint32_t, void*, void**)>(g_input, 4)(g_input, 0x40000, g_device, &r) < 0 || !r) return let_go(g_device), false;
    if (!g_device) slot<void(WINAPI*)(void*, void**)>(r, 6)(r, &g_device);
    const bool ok = slot<bool(WINAPI*)(void*, Pad*)>(r, 22)(r, &p);
    let_go(r);
    return ok;
}
// A key or a mouse button is down, or the keyboard or the mouse was used within the last half second.
inline bool by_hand()
{
    LASTINPUTINFO l{sizeof l, 0};
    if (GetLastInputInfo(&l) && GetTickCount() - l.dwTime < 500) return true;
    for (int k = 1; k < 0xFF; ++k) if ((k < 0xC3 || k > 0xDA) && GetAsyncKeyState(k) < 0) return true; // between them: controllers
    return false;
}
inline bool (*g_by_hand)() = &by_hand; // the test puts its own here
inline bool read(Pad& p)
{
    if (g_by_hand()) return false;
    if (GetModuleHandleA("native_input.dll")) return false;
    __try { return read_now(p); } __except (EXCEPTION_EXECUTE_HANDLER) { g_state = -1; return false; }
}

} // namespace oyunkol
