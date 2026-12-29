// Nosee Ink on ViceHook, which runs this plugin through its own VISE table. The scripts there cannot draw with the
// game's sprites, make objects or show anything on the phone, so vicehook\nosee_ink_host.luau sends what they want here
// ("nosee_ink:vh_..." events) and this file does it with ViceHook's own functions, found by name: under VISE none of
// this ever runs.
//   vh_draw {s, t, i, of, d}   the whole list of pieces of a script (s) for the screen (t = 1) or the phone (2), in parts
//   vh_live {s, t} vh_bye {s}  the list is still good / its script has gone
//   vh_pic {k, p}              picture k is the file p in the scripts folder
//   vh_show {on}               our picture on the phone, or the phone's own again
//   vh_new {k, m, x, y, z, h}  an object or a person of model m
//   vh_mark, vh_unmark         the studios on the map
//   vh_light {s, d}           the lamps of a script (s): place, colour, reach and power of one in each line
//   vh_watch                   from now on "nosee_ink:vh_phone" {open} says whether the phone is out
#pragma once
#include "oyun.h"
#include "resim.h"
#include <condition_variable>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace vicehook {

struct Vec { float x, y, z, w; };
struct Body { uint64_t a, b; };
struct Api {
    void (*scriptRegisterAdditionalThread)(HMODULE, void (*)());
    void (*scriptWait)(DWORD);
    int (*createTextureFromPixels)(const uint32_t*, int, int);
    BOOL (*setTexturePixels)(int, const uint32_t*, int, int);
    void (*drawImage)(int, float, float, float, float, float);
    int (*layerBegin)(int);
    void (*layerEnd)();
    BOOL (*phoneScreenShow)(int);
    BOOL (*phoneScreenOpen)();
    uint32_t (*phoneFocusedApp)();
    BOOL (*spawnObject)(uint64_t, Vec, Body*);
    BOOL (*spawnPed)(uint64_t, Vec, float, Body*);
    int (*mapMarkerAdd)(Vec, uint32_t);
    BOOL (*mapMarkerName)(int, uint32_t);
    BOOL (*mapMarkerColour)(int, uint32_t);
    BOOL (*mapMarkerRemove)(int);
};
inline Api g_api{};

// ---- Pictures and pieces -------------------------------------------------------------------------------------------
struct Level { int w = 0, h = 0; std::vector<uint32_t> px; };                      // blue lowest, times the opacity
struct Image { std::vector<Level> levels; };
struct Piece { std::string key; float x, y, w, h, turn; uint32_t rgba; float u1, v1, u2, v2; }; // the middle and the size, 0 to 1

inline uint32_t mix4(uint32_t a, uint32_t b, uint32_t t) // t: 0 to 256
{
    const uint32_t lo = ((a & 0xFF00FF) * (256 - t) + (b & 0xFF00FF) * t) >> 8 & 0xFF00FF;
    const uint32_t hi = ((a >> 8 & 0xFF00FF) * (256 - t) + (b >> 8 & 0xFF00FF) * t) & 0xFF00FF00;
    return lo | hi;
}
inline Image make_image(const resim::Picture& p)
{
    Image o;
    Level l{p.w, p.h, std::vector<uint32_t>(size_t(p.w) * p.h)};
    for (size_t i = 0; i < l.px.size(); ++i) l.px[i] = uint32_t(p.px[i * 4 + 2]) | uint32_t(p.px[i * 4 + 1]) << 8 | uint32_t(p.px[i * 4]) << 16 | uint32_t(p.px[i * 4 + 3]) << 24;
    o.levels.push_back(std::move(l));
    while (o.levels.back().w > 8 && o.levels.back().h > 8 && o.levels.size() < 6) {
        const Level& a = o.levels.back();
        Level b{a.w / 2, a.h / 2, {}};
        b.px.resize(size_t(b.w) * b.h);
        for (int y = 0; y < b.h; ++y) for (int x = 0; x < b.w; ++x) {
            const uint32_t* r = &a.px[size_t(y) * 2 * a.w + size_t(x) * 2];
            b.px[size_t(y) * b.w + x] = mix4(mix4(r[0], r[1], 128), mix4(r[a.w], r[a.w + 1], 128), 128);
        }
        o.levels.push_back(std::move(b));
    }
    return o;
}
inline std::vector<Piece> parse(const std::string& s)
{
    std::vector<Piece> out;
    for (size_t at = 0; at < s.size();) {
        size_t e = s.find('\n', at);
        if (e == std::string::npos) e = s.size();
        const size_t k = s.find(' ', at);
        double v[10];
        const char* p = s.c_str() + (k < e ? k : e);
        int n = 0;
        for (; n < 10; ++n) { char* q = nullptr; v[n] = strtod(p, &q); if (q == p || q > s.c_str() + e) break; p = q; }
        if (n == 10) {
            const float f = 1.f / 20000, g = 1.f / 65536;
            out.push_back({s.substr(at, k - at), float(v[0]) * f, float(v[1]) * f, float(v[2]) * f, float(v[3]) * f, float(v[4]) / 1000, uint32_t(int64_t(v[5])), float(v[6]) * g, float(v[7]) * g, float(v[8]) * g, float(v[9]) * g});
        }
        at = e + 1;
    }
    return out;
}
// One piece into the canvas (W x H pixels of the part of the screen that begins at x0, y0; sw x sh is the whole).
inline void paint(std::vector<uint32_t>& to, int W, int H, int x0, int y0, int sw, int sh, const Piece& p, const Image& im)
{
    const float w = p.w * sw, h = p.h * sh, cx = p.x * sw - x0, cy = p.y * sh - y0;
    if (w <= 0 || h <= 0 || im.levels.empty()) return;
    const float c = std::cos(p.turn), s = std::sin(p.turn), rx = (std::fabs(w * c) + std::fabs(h * s)) / 2, ry = (std::fabs(w * s) + std::fabs(h * c)) / 2;
    int ax = std::max(0, int(std::ceil(cx - rx - .5f))), bx = std::min(W - 1, int(std::ceil(cx + rx - .5f)) - 1);
    int ay = std::max(0, int(std::ceil(cy - ry - .5f))), by = std::min(H - 1, int(std::ceil(cy + ry - .5f)) - 1);
    const float du = p.u2 - p.u1, dv = p.v2 - p.v1;
    const float shrink = std::max(std::fabs(du) * im.levels[0].w / w, std::fabs(dv) * im.levels[0].h / h);
    const Level& l = im.levels[size_t(std::clamp(int(std::log2(std::max(1.f, shrink)) + .4f), 0, int(im.levels.size()) - 1))];
    const uint32_t A = p.rgba & 255, tr = (p.rgba >> 24) * A / 255, tg = (p.rgba >> 16 & 255) * A / 255, tb = (p.rgba >> 8 & 255) * A / 255;
    const bool plain = A == 255 && tr == 255 && tg == 255 && tb == 255;
    if (!A) return;
    const float ux = du * c / w * l.w, vx = -dv * s / h * l.h; // one pixel to the right
    for (int y = ay; y <= by; ++y) {
        const float dy = y + .5f - cy, dx = ax + .5f - cx, a = (dx * c + dy * s) / w + .5f, b = (dy * c - dx * s) / h + .5f;
        float u = (p.u1 + du * a) * l.w - .5f, v = (p.v1 + dv * b) * l.h - .5f, fa = a, fb = b;
        uint32_t* row = &to[size_t(y) * W];
        for (int x = ax; x <= bx; ++x, u += ux, v += vx, fa += c / w, fb -= s / h) {
            if (p.turn != 0 && (fa < 0 || fa >= 1 || fb < 0 || fb >= 1)) continue;
            const float cu = std::clamp(u, 0.f, float(l.w - 1)), cv = std::clamp(v, 0.f, float(l.h - 1));
            const int iu = int(cu), iv = int(cv);
            const uint32_t* q = &l.px[size_t(iv) * l.w + iu];
            const int r = iu + 1 < l.w, d = iv + 1 < l.h ? l.w : 0;
            uint32_t t = q[0];
            if (t != q[r] || t != q[d] || t != q[d + r]) t = mix4(mix4(q[0], q[r], uint32_t((cu - iu) * 256)), mix4(q[d], q[d + r], uint32_t((cu - iu) * 256)), uint32_t((cv - iv) * 256));
            if (!plain) t = (t & 255) * tb / 255 | (t >> 8 & 255) * tg / 255 << 8 | (t >> 16 & 255) * tr / 255 << 16 | (t >> 24) * A / 255 << 24;
            const uint32_t left = 255 - (t >> 24);
            if (left == 255 && !t) continue;
            if (!left) { row[x] = t; continue; }
            const uint32_t o = row[x], k = left + (left >> 7);
            row[x] = t + (((o & 0xFF00FF) * k >> 8 & 0xFF00FF) | ((o >> 8 & 0xFF00FF) * k & 0xFF00FF00));
        }
    }
}

// ---- What the scripts want -----------------------------------------------------------------------------------------
struct List { std::string parts, text; int got = 0; ULONGLONG seen = 0; };
struct Shown { int tex[2]{-1, -1}, layer[2]{0, 0}, at = 0; float x = 0, y = 0, w = 0, h = 0; bool on = false; };
struct Loaded { std::string path; Image im; ULONGLONG used = 0; bool tried = false; };
struct Wanted { bool ped; std::string key; Vec at; float heading; };
struct Mark { Vec at; uint32_t style, label; int id = 0; };

inline std::mutex g_lock;                      // everything below, but g_pictures' images: those are the worker's
inline std::map<std::string, List> g_lists[2]; // by script
inline std::map<std::string, Loaded> g_pictures;
inline std::map<std::string, std::string> g_paths;
inline std::deque<Wanted> g_new;
inline std::map<int, Mark> g_marks;
inline std::vector<int> g_unmark;
inline Shown g_shown[2];
inline bool g_changed[2]{}, g_phone_on = false, g_watch = false, g_quit = false, g_phone_open = false;
inline std::condition_variable g_wake;
inline std::thread& g_worker = *new std::thread; // never destroyed: the game may close without stop(), and destroying a running thread ends in abort()
inline std::string g_scripts;
inline vise_handle_t g_events[10];

inline std::string text_of(const std::string& j, const char* key)
{
    const std::string k = std::string("\"") + key + "\":\"";
    size_t p = j.find(k);
    std::string o;
    if (p == std::string::npos) return o;
    for (p += k.size(); p < j.size() && j[p] != '"'; ++p) {
        if (j[p] != '\\' || p + 1 >= j.size()) { o += j[p]; continue; }
        const char c = j[++p];
        if (c == 'u' && p + 4 < j.size()) { o += char(strtol(j.substr(p + 1, 4).c_str(), nullptr, 16)); p += 4; } // only control signs come like this
        else o += c == 'n' ? '\n' : c == 't' ? '\t' : c;
    }
    return o;
}
inline double number_of(const std::string& j, const char* key)
{
    const std::string k = std::string("\"") + key + "\":";
    const size_t p = j.find(k);
    if (p == std::string::npos) return 0;
    if (!j.compare(p + k.size(), 4, "true")) return 1;
    const double v = strtod(j.c_str() + p + k.size(), nullptr);
    return std::isfinite(v) ? v : 0;
}
// ---- Lamps ---------------------------------------------------------------------------------------------------------
// A light lives for one frame: the game empties its list and fills it anew. ViceHook runs the scripts beside that, now
// before it and now after, and what a script lights before it is gone at once: the studio went dark in every third or
// fourth frame. So the lamps are kept here and put into the list right after the game has emptied it.
struct Lamp { Vec at; int r, g, b; float reach, power; };
struct Lamps { std::vector<Lamp> all; ULONGLONG seen = 0; };
inline std::mutex g_lamp_lock;
inline std::map<std::string, Lamps> g_lamps;
inline void (*o_lights)() = nullptr;

inline std::vector<Lamp> lamps_of(const std::string& s)
{
    std::vector<Lamp> out;
    for (size_t at = 0; at < s.size() && out.size() < 64;) {
        size_t e = s.find('\n', at);
        if (e == std::string::npos) e = s.size();
        const std::string line = s.substr(at, e - at);
        Lamp l{};
        if (sscanf_s(line.c_str(), "%f %f %f %d %d %d %f %f", &l.at.x, &l.at.y, &l.at.z, &l.r, &l.g, &l.b, &l.reach, &l.power) == 8) out.push_back(l);
        at = e + 1;
    }
    return out;
}
inline bool light(const Lamp& l)
{
    alignas(16) const Vec at = l.at;
    __try { game<void (*)(const Vec*, int, int, int, float, float)>(S_LIGHT)(&at, l.r, l.g, l.b, l.reach, l.power); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
inline void light_all()
{
    static bool broken = false;
    const std::lock_guard<std::mutex> l(g_lamp_lock);
    const ULONGLONG now = GetTickCount64();
    for (const auto& [s, q] : g_lamps) {
        if (broken || now - q.seen > 1000) continue; // its script has stopped
        for (const Lamp& one : q.all) if (!light(one)) { broken = true; logf("isik verilemedi"); break; }
    }
}
inline void h_lights()
{
    o_lights();
    light_all();
}

inline void VISE_CALL on_event(void* what, vise_str_view_t, vise_str_view_t data)
{
    const std::string j(data.data ? data.data : "", data.data ? data.len : 0), s = text_of(j, "s");
    auto num = [&](const char* k) { return number_of(j, k); };
    auto spot = [&] { return Vec{float(num("x")), float(num("y")), float(num("z")), 0}; };
    const std::lock_guard<std::mutex> l(g_lock);
    const int t = int(num("t")) == 2;
    switch (int(intptr_t(what))) {
    case 0: { // draw
        List& q = g_lists[t][s];
        const int i = int(num("i")), of = int(num("of"));
        if (i == 1) q.parts.clear(), q.got = 0;
        if (i != q.got + 1) return;
        q.parts += text_of(j, "d");
        q.got = i;
        if (i < of) return;
        q.text.swap(q.parts);
        q.seen = GetTickCount64();
        g_changed[t] = true;
        g_wake.notify_all();
        break;
    }
    case 1: if (auto q = g_lists[t].find(s); q != g_lists[t].end()) q->second.seen = GetTickCount64(); break;
    case 2:
        for (int k = 0; k < 2; ++k) if (g_lists[k].erase(s)) g_changed[k] = true;
        {
            const std::lock_guard<std::mutex> k(g_lamp_lock);
            g_lamps.erase(s);
        }
        g_wake.notify_all();
        break;
    case 3: {
        const std::string p = text_of(j, "p");
        if (p.find("..") == std::string::npos && p.find(':') == std::string::npos) g_paths[text_of(j, "k")] = p;
        break;
    }
    case 4: g_phone_on = num("on") != 0; break;
    case 5: {
        const Wanted w{text_of(j, "k") == "ped", text_of(j, "m"), spot(), float(num("h"))};
        for (const Wanted& o : g_new) if (o.key == w.key && o.at.x == w.at.x && o.at.y == w.at.y && o.at.z == w.at.z) return;
        if (g_new.size() < 400) g_new.push_back(w);
        break;
    }
    case 6: g_marks[int(num("n"))] = {spot(), uint32_t(int64_t(num("style"))), uint32_t(int64_t(num("label")))}; break;
    case 7: if (auto m = g_marks.find(int(num("n"))); m != g_marks.end()) { if (m->second.id) g_unmark.push_back(m->second.id); g_marks.erase(m); } break;
    case 8: g_watch = true; break;
    case 9: {
        std::vector<Lamp> all = lamps_of(text_of(j, "d"));
        const std::lock_guard<std::mutex> k(g_lamp_lock);
        g_lamps[s] = {std::move(all), GetTickCount64()};
        break;
    }
    }
}

// ---- The worker: from lists to pictures ----------------------------------------------------------------------------
inline std::vector<uint8_t> read_file(const std::string& path)
{
    std::vector<uint8_t> b;
    if (FILE* f = nullptr; !fopen_s(&f, path.c_str(), "rb") && f) {
        fseek(f, 0, SEEK_END);
        const long n = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (n > 0 && n < 64 << 20) b.resize(size_t(n)), b.resize(fread(b.data(), 1, b.size(), f));
        fclose(f);
    }
    return b;
}
struct Canvas { int x = 0, y = 0, w = 0, h = 0; std::vector<uint32_t> px; };
template <class Find> Canvas compose(const std::vector<Piece>& pieces, int sw, int sh, bool whole, Find&& find)
{
    Canvas c;
    float a = 1, b = 1, d = 0, e = 0;
    for (const Piece& p : pieces) {
        const float r = p.turn != 0 ? std::hypot(p.w * sw, p.h * sh) / 2 : 0, hx = p.turn != 0 ? r / sw : p.w / 2, hy = p.turn != 0 ? r / sh : p.h / 2;
        a = std::min(a, p.x - hx), b = std::min(b, p.y - hy), d = std::max(d, p.x + hx), e = std::max(e, p.y + hy);
    }
    if (whole) a = b = 0, d = e = 1;
    c.x = std::max(0, int(a * sw)), c.y = std::max(0, int(b * sh));
    c.w = std::min(sw, int(std::ceil(d * sw))) - c.x, c.h = std::min(sh, int(std::ceil(e * sh))) - c.y;
    if (c.w <= 0 || c.h <= 0) return c.w = c.h = 0, c;
    c.px.assign(size_t(c.w) * c.h, 0);
    for (const Piece& p : pieces) if (const Image* im = find(p.key)) paint(c.px, c.w, c.h, c.x, c.y, sw, sh, p, *im);
    return c;
}
inline const Image* image_of(const std::string& key)
{
    std::string path;
    {
        const std::lock_guard<std::mutex> l(g_lock);
        if (const auto p = g_paths.find(key); p != g_paths.end()) path = p->second;
    }
    Loaded& o = g_pictures[key];
    o.used = GetTickCount64();
    if (path != o.path) o = {path, {}, o.used, false};
    if (!o.tried && !path.empty()) {
        o.tried = true;
        std::vector<uint8_t> file = read_file(g_scripts + path);
        resim::Picture p;
        if (resim::open(file, p)) o.im = make_image(p); else logf("resim acilamadi: %s", path.c_str());
    }
    return o.im.levels.empty() ? nullptr : &o.im;
}
inline void work()
{
    (void)CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    std::unique_lock<std::mutex> l(g_lock);
    while (!g_quit) {
        g_wake.wait_for(l, std::chrono::seconds(1), [] { return g_quit || g_changed[0] || g_changed[1]; });
        for (int k = 0; k < 2 && !g_quit; ++k) {
            if (!g_changed[k]) continue;
            g_changed[k] = false;
            std::string all;
            for (const auto& [s, q] : g_lists[k]) all += q.text + "\n";
            Shown next = g_shown[k];
            l.unlock();
            const std::vector<Piece> pieces = parse(all);
            Canvas c;
            if (!pieces.empty()) {
                int sw = 512, sh = 1024;
                if (!k) {
                    RECT r{};
                    DWORD pid = 0;
                    const HWND w = GetForegroundWindow();
                    if (w) GetWindowThreadProcessId(w, &pid);
                    static int last_w = 1920, last_h = 1080;
                    if (pid == GetCurrentProcessId() && GetClientRect(w, &r) && r.bottom > 300 && r.right > 300) last_w = r.right, last_h = r.bottom;
                    sh = std::min(last_h, 1440), sw = int(std::lround(double(last_w) * sh / last_h));
                }
                c = compose(pieces, sw, sh, k == 1, image_of);
                if (c.w) {
                    next.at ^= 1; // the other one is still on the screen
                    int& t = next.tex[next.at];
                    if (t < 0) t = g_api.createTextureFromPixels(c.px.data(), c.w, c.h); else g_api.setTexturePixels(t, c.px.data(), c.w, c.h);
                    next.x = float(c.x) / sw, next.y = float(c.y) / sh, next.w = float(c.w) / sw, next.h = float(c.h) / sh;
                    next.on = t >= 0;
                }
            }
            if (!c.w) next.on = false;
            l.lock();
            g_shown[k] = next;
        }
        l.unlock();
        const ULONGLONG now = GetTickCount64();
        std::erase_if(g_pictures, [now](const auto& p) { return now - p.second.used > 20000; });
        l.lock();
    }
    l.unlock();
    CoUninitialize();
}

// ---- Fibers of the game's script thread ----------------------------------------------------------------------------
inline void show_loop() // draws every frame; the phone; the map
{
    bool phone_shown = false, first = true;
    int shown_layer = 0;
    ULONGLONG told = 0;
    for (;; g_api.scriptWait(0)) {
        Shown a, b;
        bool phone, watch;
        std::vector<int> gone;
        std::vector<std::pair<int, Mark>> fresh;
        const ULONGLONG now = GetTickCount64();
        {
            const std::lock_guard<std::mutex> l(g_lock);
            for (int k = 0; k < 2; ++k) if (std::erase_if(g_lists[k], [now](const auto& q) { return !q.second.text.empty() && now - q.second.seen > 2500; })) g_changed[k] = true, g_wake.notify_all();
            a = g_shown[0], b = g_shown[1], phone = g_phone_on && b.on, watch = g_watch;
            gone.swap(g_unmark);
            for (const auto& m : g_marks) if (!m.second.id) fresh.push_back(m);
        }
        if (!o_lights) light_all(); // no hook: as a script would do it
        if (a.on) g_api.drawImage(a.tex[a.at], a.x, a.y, a.w, a.h, 1);
        if (phone) {
            int& layer = b.layer[b.at];
            layer = g_api.layerBegin(layer);
            if (layer > 0) {
                g_api.drawImage(b.tex[b.at], 0, 0, 1, 1, 1);
                g_api.layerEnd();
                if (!phone_shown || shown_layer != layer) g_api.phoneScreenShow(shown_layer = layer);
                phone_shown = true;
                const std::lock_guard<std::mutex> l(g_lock);
                g_shown[1].layer[b.at] = layer;
            }
        } else if (phone_shown) g_api.phoneScreenShow(0), phone_shown = false;
        if (watch) {
            if (first) first = false, g_api.phoneFocusedApp(); // from now on ViceHook tells which tile was chosen
            const bool open = g_api.phoneScreenOpen() != FALSE;
            if ((open != g_phone_open || now - told > 1000) && g_host) {
                g_phone_open = open, told = now;
                const std::string j = open ? "{\"open\":true}" : "{\"open\":false}";
                g_host->emit_event(g_host->ctx, {"nosee_ink:vh_phone", 18}, {j.data(), j.size()}, VISE_EVENT_EMIT_DEFERRED | VISE_EVENT_EMIT_EXCLUDE_SELF);
            }
        }
        for (int id : gone) g_api.mapMarkerRemove(id);
        for (auto& [n, m] : fresh) {
            const int id = g_api.mapMarkerAdd(m.at, m.style);
            if (!id) continue; // no game yet: the next frame
            if (m.label) g_api.mapMarkerName(id, m.label);
            g_api.mapMarkerColour(id, 0x3E772F40);
            const std::lock_guard<std::mutex> l(g_lock);
            if (const auto q = g_marks.find(n); q != g_marks.end()) q->second.id = id; else g_unmark.push_back(id);
        }
    }
}
inline void make_loop() // makes one thing at a time; ViceHook's calls wait a few frames for each
{
    for (;; g_api.scriptWait(0)) {
        Wanted w;
        {
            const std::lock_guard<std::mutex> l(g_lock);
            if (g_new.empty()) continue;
            w = g_new.front();
            g_new.pop_front();
        }
        const uint64_t model = strtoull(w.key.c_str(), nullptr, 16);
        Body b{};
        if (!model) continue;
        const BOOL ok = w.ped ? g_api.spawnPed(model, w.at, w.heading, &b) : g_api.spawnObject(model, w.at, &b);
        if (!ok) logf("ViceHook yapamadi: %s %s", w.ped ? "kisi" : "esya", w.key.c_str());
    }
}

// The ViceHook that runs us, or null under VISE. F: any function of the table we were given, it lies in the loader that made
// the table. That a loader is in the game says nothing: Tequila loads both when both are in its folder, and VISE brings a
// ViceHook.dll of its own for ViceHook mods.
inline HMODULE loader_of(const void* f)
{
    HMODULE m = nullptr;
    if (f && GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCWSTR>(f), &m) && m && GetProcAddress(m, "scriptRegisterAdditionalThread")) return m;
    return GetModuleHandleW(L"vise_core.dll") ? nullptr : GetModuleHandleW(L"ViceHook.dll");
}
// VH: from loader_of; SELF: our module; FOLDER: where the scripts' pictures are, with a \ at the end. False: this is not ViceHook, or an old one.
inline bool start(HMODULE vh, HMODULE self, const std::string& folder)
{
    if (!vh) return false;
    bool all = true;
#define NOSEE_FIND(n) if (g_api.n = reinterpret_cast<decltype(g_api.n)>(GetProcAddress(vh, #n)); !g_api.n) all = false, logf("ViceHook'ta %s yok", #n);
    NOSEE_FIND(scriptRegisterAdditionalThread) NOSEE_FIND(scriptWait) NOSEE_FIND(createTextureFromPixels) NOSEE_FIND(setTexturePixels) NOSEE_FIND(drawImage)
    NOSEE_FIND(layerBegin) NOSEE_FIND(layerEnd) NOSEE_FIND(phoneScreenShow) NOSEE_FIND(phoneScreenOpen) NOSEE_FIND(phoneFocusedApp) NOSEE_FIND(spawnObject)
    NOSEE_FIND(spawnPed) NOSEE_FIND(mapMarkerAdd) NOSEE_FIND(mapMarkerName) NOSEE_FIND(mapMarkerColour) NOSEE_FIND(mapMarkerRemove)
#undef NOSEE_FIND
    if (!all) return logf("ViceHook surumu eski, 0.26 veya yenisi gerekli"), false;
    g_scripts = folder;
    g_quit = false;
    static const char* const names[10] = {"draw", "live", "bye", "pic", "show", "new", "mark", "unmark", "watch", "light"};
    for (int i = 0; i < 10; ++i) {
        const std::string n = std::string("nosee_ink:vh_") + names[i];
        if (g_host->subscribe_event(g_host->ctx, {n.data(), n.size()}, &on_event, reinterpret_cast<void*>(intptr_t(i)), &g_events[i]) != VISE_OK) logf("%s dinlenemiyor", n.c_str());
    }
    if (!hook(S_LIGHTS, reinterpret_cast<void*>(&h_lights), reinterpret_cast<void**>(&o_lights), "isik")) o_lights = nullptr;
    g_worker = std::thread(work);
    g_api.scriptRegisterAdditionalThread(self, show_loop);
    for (int i = 0; i < 3; ++i) g_api.scriptRegisterAdditionalThread(self, make_loop);
    logf("ViceHook uzerinde calisiyor");
    return true;
}
inline void stop()
{
    if (!g_worker.joinable()) return;
    {
        const std::lock_guard<std::mutex> l(g_lock);
        g_quit = true;
    }
    g_wake.notify_all();
    g_worker.join();
    {
        const std::lock_guard<std::mutex> l(g_lamp_lock);
        g_lamps.clear();
    }
    g_lists[0].clear(), g_lists[1].clear(), g_new.clear(), g_marks.clear(), g_pictures.clear();
    g_shown[0] = {}, g_shown[1] = {}; // ViceHook takes its textures, layers and marks back itself
    g_watch = g_phone_on = g_phone_open = false;
}
} // namespace vicehook
