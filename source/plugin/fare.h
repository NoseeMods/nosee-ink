// Nosee Ink: the mouse. Under Vodka the game's own controls do not report it (GET_CONTROL_NORMAL stays 0), so it is
// taken from Windows, with a low-level mouse hook on a thread of its own, only while the tattoo mode is on. The wheel is
// kept from the game and other mods meanwhile; movement and buttons are passed on.
#pragma once
#include "oyun.h"
#include <thread>

namespace fare {

inline std::atomic<int> g_dx{0}, g_dy{0}, g_wheel{0}; // since they were last taken; the wheel in 120ths of a notch
inline std::atomic<bool> g_on{false}, g_running{false}, g_mine{false}; // mine: our keys are active, no menu is open
inline std::atomic<uint32_t> g_seen{0}, g_moves{0}, g_notches{0}; // for the log
inline std::atomic<DWORD> g_thread{0};

// Windows tells the hook the place in real pixels, but GetCursorPos and GetClientRect in those of the asking thread's own scale: with
// Windows' scale above 100% the two did not fit, and the pointer ran off to the lower right (nosee-graffiti issue 1). So we ask in real pixels too.
struct RealPixels {
    DPI_AWARENESS_CONTEXT was = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    RealPixels() { if (!was) was = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE); }
    ~RealPixels() { if (was) SetThreadDpiAwarenessContext(was); }
    RealPixels(const RealPixels&) = delete;
};
inline bool in_front()
{
    DWORD pid = 0;
    const HWND w = GetForegroundWindow();
    return w && GetWindowThreadProcessId(w, &pid) && pid == GetCurrentProcessId();
}
// The place in the message is where the pointer would go, also when it is held in one spot: the difference is the movement.
inline bool take(WPARAM what, const MSLLHOOKSTRUCT& m, POINT pointer) // true: nobody else gets it
{
    if (what == WM_MOUSEMOVE) {
        const int x = m.pt.x - pointer.x, y = m.pt.y - pointer.y;
        if (std::abs(x) > 600 || std::abs(y) > 600) return false; // the pointer was put somewhere, not moved
        g_dx += x, g_dy += y;
        ++g_moves;
    } else if (what == WM_MOUSEWHEEL) {
        g_wheel += SHORT(HIWORD(m.mouseData));
        ++g_notches;
        return true;
    }
    return false;
}
inline float per_pixel() // how many of the panel's units (the screen is 1080 of them high) a pixel is
{
    const RealPixels real; // the thread is the game's: its own scale comes back
    RECT r{};
    const HWND w = GetForegroundWindow();
    return w && GetClientRect(w, &r) && r.bottom > 200 ? 1080.f / float(r.bottom) : 1.f;
}
inline LRESULT CALLBACK hook(int code, WPARAM what, LPARAM at)
{
    POINT p;
    ++g_seen;
    if (code == HC_ACTION && g_mine.load(std::memory_order_relaxed) && in_front() && GetCursorPos(&p) && take(what, *reinterpret_cast<MSLLHOOKSTRUCT*>(at), p)) return 1;
    return CallNextHookEx(nullptr, code, what, at);
}
inline void work(HMODULE self)
{
    const RealPixels real;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL); // Windows waits for the answer
    g_thread = GetCurrentThreadId();
    const HHOOK h = SetWindowsHookExW(WH_MOUSE_LL, hook, self, 0);
    const DWORD why = h ? 0 : GetLastError();
    logf(h ? "fare baglandi" : "fare baglanamadi (%lu)", why);
    MSG m;
    if (h) {
        SetTimer(nullptr, 0, 200, nullptr); // looks now and then whether it is still wanted
        while (g_on && GetMessageW(&m, nullptr, 0, 0) > 0) {}
        UnhookWindowsHookEx(h);
    }
    g_running = false;
}
inline void tick(bool on, bool mine, HMODULE self)
{
    static double again = 0;
    g_mine = on && mine;
    g_on = on;
    if (!on) { again = 0; return; }
    if (g_running || now_ms() < again) return;
    again = now_ms() + 5000;
    g_dx = g_dy = g_wheel = 0;
    g_running = true;
    try { std::thread(work, self).detach(); } catch (...) { g_running = false; }
}

} // namespace fare
