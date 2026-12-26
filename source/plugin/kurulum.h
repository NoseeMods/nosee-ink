// Nosee Ink: the first start after the mod was installed by copying its folders, with no setup program.
//
// What needs the player's own game is made here and stays on this computer: the models of the two studios from the list of
// differences in nosee_ink.dat (arac\fark_yap.py), the surface tattoos are put on (the same as kurucu\modeller\govde.py,
// byte for byte), and the sheets with small pictures of the game's own tattoos (like onizleme.py). The studios have to be
// there before VISE looks for files, so they are made while the plugin starts; the sheets follow on a thread of their own.
#pragma once
#include "paket.h"
#include "resim.h"
#include <shellapi.h>
#include <bcrypt.h>
#include <atomic>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <thread>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "bcrypt.lib")

namespace kurulum {
using rpf::Bytes;
using Say = std::function<void(const std::string&)>;

inline bool write(const std::wstring& path, const void* p, size_t n) // whole or not at all
{
    const std::wstring tmp = path + L".yeni";
    FILE* f = nullptr;
    if (_wfopen_s(&f, tmp.c_str(), L"wb") || !f) return false;
    bool ok = fwrite(p, 1, n, f) == n;
    ok = !fclose(f) && ok;
    if (ok && MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) return true;
    DeleteFileW(tmp.c_str());
    return false;
}
inline std::string text_of(const std::wstring& path, size_t most = size_t(1) << 20)
{
    std::string s;
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") || !f) return s;
    char b[4096];
    for (size_t n; s.size() < most && (n = fread(b, 1, sizeof b, f)) != 0;) s.append(b, n);
    fclose(f);
    return s;
}
inline bool there(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }

// --- where the game is ------------------------------------------------------------------------------------------

inline bool is_game(const std::wstring& p) { return !p.empty() && there(p + L"\\packs.rpf") && there(p + L"\\levels.rpf") && there(p + L"\\game_scarlett_master.exe"); }
inline std::wstring in_or_near(std::wstring p) // the folder itself, one named "game" in it, or one above
{
    while (!p.empty() && (p.back() == L'\\' || p.back() == L'/' || p.back() == L'"' || p.back() == L' ')) p.pop_back();
    if (is_game(p)) return p;
    if (is_game(p + L"\\game")) return p + L"\\game";
    const size_t s = p.find_last_of(L"\\/");
    return s != std::wstring::npos && is_game(p.substr(0, s)) ? p.substr(0, s) : L"";
}
inline std::wstring toml_game(const std::wstring& root) // LarpMoreBetter writes it into its lmb.toml
{
    for (const std::wstring& d : {root, root + L"\\.."}) {
        const std::string t = text_of(d + L"\\lmb.toml");
        size_t p = t.find("game_dir");
        if (p == std::string::npos || (p = t.find('=', p)) == std::string::npos || (p = t.find_first_of("\"'", p)) == std::string::npos) continue;
        const char q = t[p];
        std::string v;
        for (++p; p < t.size() && t[p] != q && t[p] != '\n'; ++p) { if (q == '"' && t[p] == '\\' && p + 1 < t.size()) ++p; v += t[p]; }
        if (const std::wstring g = in_or_near(oyun_deseni::wide(v)); !g.empty()) return g;
    }
    return {};
}
// Any launcher: the game that runs here has its archives open. Asked on a thread that nobody waits for longer than a moment,
// as a question about some kinds of handles may not be answered at all.
inline std::wstring open_game()
{
    struct Result { std::wstring v; std::atomic<bool> done{false}; };
    auto r = std::make_shared<Result>();
    std::thread([r] {
        for (uintptr_t h = 4; h < 0x20000; h += 4) {
            const HANDLE f = reinterpret_cast<HANDLE>(h);
            DWORD flags;
            if (!GetHandleInformation(f, &flags) || GetFileType(f) != FILE_TYPE_DISK) continue;
            wchar_t b[1024];
            const DWORD n = GetFinalPathNameByHandleW(f, b, 1024, 0);
            if (!n || n >= 1024) continue;
            std::wstring p = b;
            if (p.rfind(L"\\\\?\\", 0) == 0 && p.rfind(L"\\\\?\\UNC", 0) != 0) p = p.substr(4);
            if (p.size() < 5 || _wcsicmp(p.c_str() + p.size() - 4, L".rpf")) continue;
            p = p.substr(0, p.find_last_of(L'\\'));
            if (is_game(p)) { r->v = p; break; }
        }
        r->done.store(true, std::memory_order_release);
    }).detach();
    for (int i = 0; i < 150; ++i) { if (r->done.load(std::memory_order_acquire)) return r->v; Sleep(10); }
    return {};
}
inline std::wstring find_game(const std::wstring& data, const std::wstring& root)
{
    std::string noted = text_of(data + L"oyun.txt");
    noted.resize((std::min)(noted.size(), noted.find_first_of("\r\n")));
    if (noted.rfind("\xEF\xBB\xBF", 0) == 0) noted.erase(0, 3);
    if (const std::wstring g = in_or_near(oyun_deseni::wide(noted)); !g.empty()) return g;
    if (const std::wstring g = toml_game(root); !g.empty()) return g;
    int n = 0; // what the launcher told the game when it started it
    if (wchar_t** a = CommandLineToArgvW(GetCommandLineW(), &n)) {
        std::wstring g;
        for (int i = 0; i < n && g.empty(); ++i) { std::wstring v = a[i]; if (const size_t e = v.find(L'='); e != std::wstring::npos) v = v.substr(e + 1); if (v.size() > 3) g = in_or_near(v); }
        LocalFree(a);
        if (!g.empty()) return g;
    }
    if (wchar_t* e = GetEnvironmentStringsW()) {
        std::wstring g;
        for (const wchar_t* p = e; *p && g.empty(); p += wcslen(p) + 1) if (const wchar_t* v = wcschr(p + 1, L'='); v && wcslen(v + 1) > 3 && wcslen(v + 1) < 500 && !wcschr(v + 1, L';')) g = in_or_near(v + 1);
        FreeEnvironmentStringsW(e);
        if (!g.empty()) return g;
    }
    wchar_t b[1024];
    if (const DWORD k = GetCurrentDirectoryW(1024, b); k && k < 1024) if (const std::wstring g = in_or_near(b); !g.empty()) return g;
    if (const std::wstring g = open_game(); !g.empty()) return g;
    return in_or_near(oyun_deseni::game_folder());
}

// --- the entries of the game ------------------------------------------------------------------------------------

struct Source { char file[24]; uint64_t archive, name; uint32_t kind, size, crc; };
struct Piece { uint32_t source, from, length; };
struct Model { std::string name; uint32_t size = 0, crc = 0; std::vector<Piece> pieces; };
struct Recipe {
    std::vector<Source> sources; std::vector<Model> models; Bytes own;
    bool read(const Bytes& b)
    {
        uint32_t h[5]{};
        size_t p = 20;
        if (b.size() < p) return false;
        memcpy(h, b.data(), 20);
        if (memcmp(h, "NFRK", 4) || h[1] != 1 || h[2] < 6 || h[2] > 1000 || h[3] > 1000) return false;
        auto take = [&](void* to, size_t n) { if (b.size() - p < n) return false; memcpy(to, b.data() + p, n); p += n; return true; };
        for (uint32_t i = 0; i < h[2]; ++i) {
            Source s{};
            if (!take(s.file, 24) || !take(&s.archive, 8) || !take(&s.name, 8) || !take(&s.kind, 4) || !take(&s.size, 4) || !take(&s.crc, 4)) return false;
            s.file[23] = 0;
            sources.push_back(s);
        }
        for (uint32_t i = 0; i < h[3]; ++i) {
            char n[64]; uint32_t k[3];
            if (!take(n, 64) || !take(k, 12) || k[2] > (b.size() - p) / sizeof(Piece)) return false;
            n[63] = 0;
            if (strpbrk(n, "\\/:")) return false;
            Model m{n, k[0], k[1], std::vector<Piece>(k[2])};
            if (!take(m.pieces.data(), m.pieces.size() * sizeof(Piece))) return false;
            models.push_back(std::move(m));
        }
        if (b.size() - p != h[4]) return false;
        own.assign(b.begin() + ptrdiff_t(p), b.end());
        return true;
    }
};
class Game {
    std::wstring dir;
    rpf::Exe exe;
    std::map<std::string, std::unique_ptr<rpf::Archive>> top;
    std::map<std::pair<std::string, uint64_t>, std::unique_ptr<rpf::Archive>> in;
public:
    std::string why;
    bool open(const std::wstring& game) { dir = game; return exe.open(game) || (why = "game_scarlett_master.exe could not be read", false); }
    bool read(const Source& s, Bytes& out, uint32_t& sys)
    {
        auto& t = top[s.file];
        if (!t) {
            t = std::make_unique<rpf::Archive>();
            if (!t->open(std::make_shared<rpf::File>(dir + L"\\" + oyun_deseni::wide(s.file)), exe)) return why = std::string(s.file) + " could not be opened", t = nullptr, false;
        }
        auto& a = in[{s.file, s.archive}];
        if (!a) {
            a = std::make_unique<rpf::Archive>();
            if (!t->sub(s.archive, *a)) return why = std::string("an archive in ") + s.file + " was not found", a = nullptr, false;
        }
        if (!a->read(s.name, int(s.kind), out, sys)) return why = std::string("a file in ") + s.file + " could not be read", false;
        if (out.size() != s.size || rpf::crc32(out.data(), out.size()) != s.crc) return why = "the game is another version than 1.0.2.1", false;
        return true;
    }
};

inline bool studios(Game& g, const Recipe& r, const std::wstring& to, std::string& why)
{
    std::map<uint32_t, Bytes> have;
    for (const Model& m : r.models) {
        Bytes o;
        o.reserve(m.size);
        for (const Piece& p : m.pieces) {
            const Bytes* from = &r.own;
            if (p.source != ~0u) {
                if (p.source >= r.sources.size()) return why = "nosee_ink.dat is damaged", false;
                auto [i, fresh] = have.try_emplace(p.source);
                uint32_t sys;
                if (fresh && !g.read(r.sources[p.source], i->second, sys)) return why = g.why, false;
                from = &i->second;
            }
            if (p.from > from->size() || p.length > from->size() - p.from || o.size() + p.length > m.size) return why = "nosee_ink.dat is damaged", false;
            o.insert(o.end(), from->begin() + ptrdiff_t(p.from), from->begin() + ptrdiff_t(p.from + p.length));
        }
        if (o.size() != m.size || rpf::crc32(o.data(), o.size()) != m.crc) return why = "a studio model came out wrong: " + m.name, false;
        if (!write(to + oyun_deseni::wide(m.name), o.data(), o.size())) return why = "could not write into the folder of the studios, the disk may be full or protected", false;
    }
    return true;
}

// --- the body: govde.py ------------------------------------------------------------------------------------------

using D3 = std::array<double, 3>;
using T3 = std::array<uint32_t, 3>;
using Uv = std::array<std::array<double, 2>, 6>;
struct Part { std::vector<D3> p; std::vector<T3> t; std::vector<Uv> u; };

inline D3 operator-(const D3& a, const D3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
inline D3 cross(const D3& a, const D3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
inline double length(const D3& a) { return std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); }

template <class K> std::vector<uint32_t> number(const std::vector<K>& k) // equal ones get the same number, in the order of their size
{
    std::vector<K> s = k;
    std::sort(s.begin(), s.end());
    s.erase(std::unique(s.begin(), s.end()), s.end());
    std::vector<uint32_t> o(k.size());
    for (size_t i = 0; i < k.size(); ++i) o[i] = uint32_t(std::lower_bound(s.begin(), s.end(), k[i]) - s.begin());
    return o;
}
inline std::vector<uint32_t> places(const std::vector<D3>& p, double tol)
{
    std::vector<std::array<int64_t, 3>> k(p.size());
    for (size_t i = 0; i < p.size(); ++i) for (size_t j = 0; j < 3; ++j) k[i][j] = int64_t(std::nearbyint(p[i][j] / tol));
    return number(k);
}

inline int bytes_of(uint32_t f) { switch (f) { case 0x21: case 0x26: case 0x27: case 0x28: case 0x25: return 4; case 0x42: case 0x4A: case 0x4B: return 8; case 0x8C: case 0x84: return 16; default: return 0; } }
inline bool part_of(const Bytes& b, uint32_t sys, Part& o)
{
    using rpf::at;
    if (sys < 0x40 || sys > b.size()) return false;
    const uint64_t gfx = b.size() - sys;
    struct Buffer { uint32_t place; uint64_t from, size; std::map<int, std::pair<uint32_t, uint32_t>> streams; uint32_t nv = 0; bool mesh = false; };
    std::vector<Buffer> bufs;
    std::map<uint32_t, size_t> by;
    for (uint32_t p = 0; p + 0x20 <= sys;) {
        const uint64_t to = at<uint64_t>(b, p + 0x18), off = to & 0x0FFFFFFF;
        const uint16_t k = at<uint16_t>(b, p + 0x0E);
        if (to >> 28 != 6 || at<uint16_t>(b, p + 0x0C) != 4 || (k != 8 && k != 9) || off > gfx) { p += 8; continue; }
        Buffer q{p, sys + off, uint64_t(at<uint32_t>(b, p + 8)) * 4, {}};
        q.size = (std::min)(q.size, gfx - off);
        if (q.size >= 0x80 && at<uint32_t>(b, q.from) == 0x4042) {
            q.mesh = true;
            uint32_t first = ~0u;
            for (int s = 0; s < 23; ++s) if (const uint32_t v = at<uint32_t>(b, q.from + s * 4ull)) {
                const uint32_t so = (v >> 8) * 2;
                q.streams[s] = {so, v & 255};
                if (so > 0x80 && so <= q.size) first = (std::min)(first, so);
            }
            q.nv = first == ~0u ? 0 : (first - 0x80) / 8;
        }
        by[p] = bufs.size();
        bufs.push_back(std::move(q));
        p += 0x20;
    }
    auto target = [&](uint64_t v) { const auto i = v >> 28 == 5 && (v & 0x0FFFFFFF) < sys ? by.find(uint32_t(v & 0x0FFFFFFF)) : by.end(); return i == by.end() ? -1 : int(i->second); };
    std::map<int, int> geo; // the points' buffer -> the triangles'
    for (uint32_t p = 0; p + 0x40 <= sys; p += 8) {
        const int v = target(at<uint64_t>(b, p));
        if (v < 0 || !bufs[size_t(v)].mesh || geo.count(v)) continue;
        const uint64_t h = at<uint64_t>(b, p + 0x38);
        if (h >> 28 != 5 || (h & 0x0FFFFFFF) >= sys) continue;
        const int i = target(at<uint64_t>(b, h & 0x0FFFFFFF));
        if (i >= 0 && !bufs[size_t(i)].mesh) geo[v] = i;
    }
    static constexpr int kStreams[6] = {3, 4, 14, 15, 16, 17};
    for (const auto& [vi, ii] : geo) {
        const Buffer &v = bufs[size_t(vi)], &x = bufs[size_t(ii)];
        const uint32_t nv = v.nv, start = uint32_t(o.p.size());
        if (!nv || nv > 200000 || 0x80 + nv * 8ull > v.size) return false;
        float base[3], step[3];
        for (int k = 0; k < 3; ++k) base[k] = at<float>(b, v.from + 0x60 + k * 4ull), step[k] = at<float>(b, v.from + 0x70 + k * 4ull);
        static constexpr int kAxes[3][3] = {{2, 1, 0}, {2, 0, 1}, {0, 1, 2}};
        const uint32_t mode = at<uint32_t>(b, v.from + 0x6C);
        const int* axis = kAxes[mode < 2 ? mode : 2];
        for (uint32_t i = 0; i < nv; ++i) {
            const uint64_t q = at<uint64_t>(b, v.from + 0x80 + i * 8ull);
            const double raw[3] = {double((q >> 16 & 0xFFFF) << 8 | (q & 0xFF)), double((q >> 32 & 0xFFFF) << 8 | (q >> 8 & 0xFF)), double(q >> 48)};
            D3 p{};
            for (int k = 0; k < 3; ++k) p[size_t(axis[k])] = double(float(raw[k] * double(step[k]) + double(base[k])));
            o.p.push_back(p);
        }
        std::vector<Uv> uv(nv);
        for (Uv& u : uv) for (auto& c : u) c = {-99., -99.};
        for (size_t k = 0; k < 6; ++k) if (const auto s = v.streams.find(kStreams[k]); s != v.streams.end()) {
            const int each = bytes_of(s->second.second);
            if (!each || s->second.first + uint64_t(each) * nv > v.size) return false;
            if (each == 4) for (uint32_t i = 0; i < nv; ++i) for (size_t c = 0; c < 2; ++c) uv[i][k][c] = at<int16_t>(b, v.from + s->second.first + i * 4ull + c * 2) / 8192.;
            else if (each == 8) for (uint32_t i = 0; i < nv; ++i) for (size_t c = 0; c < 2; ++c) uv[i][k][c] = double(at<float>(b, v.from + s->second.first + i * 8ull + c * 4));
        }
        for (Uv& u : uv) { for (auto& c : u) if (c[0] <= -4.5 || c[1] <= -4.5) c = {-99., -99.}; o.u.push_back(u); }
        const uint32_t meshlets = at<uint16_t>(b, x.from), nt = at<uint32_t>(b, x.from + 4), nr = at<uint32_t>(b, x.from + 8);
        const uint64_t tris = 0x0C + 16ull * meshlets, remap = tris + 4ull * nt;
        if (nt > 1u << 22 || nr > 1u << 24 || remap + 2ull * nr > x.size) return false;
        std::vector<uint32_t> starts;
        for (uint32_t m = 0, wrap = 0, last = 0; m < meshlets; ++m) { const uint32_t s = at<uint16_t>(b, x.from + 0x0C + 16ull * m + 4); if (s < last) wrap += 0x10000; last = s; starts.push_back(s + wrap); }
        for (uint32_t t = 0; t < nt; ++t) {
            const uint32_t w = at<uint32_t>(b, x.from + tris + 4ull * t);
            if (w >> 21 >= starts.size()) return false;
            T3 q{};
            for (uint32_t k = 0; k < 3; ++k) {
                const uint32_t r = starts[w >> 21] + (w >> 7 * k & 127);
                if (r >= nr) return false;
                const uint32_t p = at<uint16_t>(b, x.from + remap + 2ull * r);
                if (p >= nv) return false;
                q[k] = start + p;
            }
            o.t.push_back(q);
        }
    }
    return !o.p.empty() && !o.t.empty();
}
inline void sieve(Part& o) // leaves out the islands no tattoo can be drawn on, see ayikla() in govde.py
{
    const std::vector<uint32_t> w = places(o.p, 2e-4);
    std::vector<std::array<int64_t, 3>> k(o.p.size());
    for (size_t i = 0; i < k.size(); ++i) k[i] = {int64_t(w[i]), int64_t(std::nearbyint(o.u[i][1][0] * 4096)), int64_t(std::nearbyint(o.u[i][1][1] * 4096))};
    const std::vector<uint32_t> n = number(k);
    std::vector<uint32_t> up(n.size());
    for (size_t i = 0; i < up.size(); ++i) up[i] = uint32_t(i);
    auto top = [&](uint32_t i) { while (up[i] != i) i = up[i] = up[up[i]]; return i; };
    for (const T3& t : o.t) for (size_t j = 1; j < 3; ++j) { const uint32_t a = top(n[t[0]]), b = top(n[t[j]]); if (a != b) up[(std::max)(a, b)] = (std::min)(a, b); }
    struct Island { double skin = 0, picture = 0; size_t many = 0; };
    std::map<uint32_t, Island> all;
    for (const T3& t : o.t) {
        Island& i = all[top(n[t[0]])];
        const double ax = o.u[t[1]][1][0] - o.u[t[0]][1][0], ay = o.u[t[1]][1][1] - o.u[t[0]][1][1], bx = o.u[t[2]][1][0] - o.u[t[0]][1][0], by = o.u[t[2]][1][1] - o.u[t[0]][1][1];
        i.skin += length(cross(o.p[t[1]] - o.p[t[0]], o.p[t[2]] - o.p[t[0]])) / 2;
        i.picture += std::abs(ax * by - ay * bx) / 2;
        ++i.many;
    }
    std::vector<T3> keep;
    for (const T3& t : o.t) { const Island& i = all[top(n[t[0]])]; const double r = std::sqrt(i.skin / (std::max)(i.picture, 1e-12)); if (r > .6 && r < 2 && i.many > 200) keep.push_back(t); }
    o.t = std::move(keep);
}
inline bool character(const Bytes (&file)[3], const uint32_t (&sys)[3], Bytes& out)
{
    std::vector<D3> P; std::vector<T3> T; std::vector<Uv> U; std::vector<uint32_t> C;
    for (uint32_t c = 0; c < 3; ++c) {
        Part o;
        if (!part_of(file[c], sys[c], o)) return false;
        const std::vector<uint32_t> w = places(o.p, 2e-4);
        std::erase_if(o.t, [&](const T3& t) { return w[t[0]] == w[t[1]] || w[t[1]] == w[t[2]] || w[t[0]] == w[t[2]]; });
        if (c < 2) sieve(o);
        const uint32_t n = uint32_t(P.size());
        P.insert(P.end(), o.p.begin(), o.p.end()); U.insert(U.end(), o.u.begin(), o.u.end()); C.insert(C.end(), o.p.size(), c);
        for (T3 t : o.t) { for (uint32_t& v : t) v += n; T.push_back(t); }
    }
    std::vector<uint32_t> w = places(P, 2e-4);
    {
        std::vector<std::array<uint32_t, 2>> k(w.size());
        for (size_t i = 0; i < k.size(); ++i) k[i] = {w[i], C[i]};
        w = number(k);
    }
    std::vector<D3> f(T.size());
    double longest = 0;
    for (size_t i = 0; i < T.size(); ++i) {
        f[i] = cross(P[T[i][1]] - P[T[i][0]], P[T[i][2]] - P[T[i][0]]);
        for (size_t k = 0; k < 3; ++k) longest = (std::max)(longest, length(P[T[i][k]] - P[T[i][(k + 2) % 3]]));
    }
    if (longest >= .08) return false; // torn
    for (uint32_t c = 0; c < 3; ++c) { // the outer side is where the triangles face
        D3 mid{}; double many = 0, sum = 0;
        auto centre = [&](const T3& t) { D3 m; for (size_t k = 0; k < 3; ++k) m[k] = (P[t[0]][k] + P[t[1]][k] + P[t[2]][k]) / 3; return m; };
        for (const T3& t : T) if (C[t[0]] == c) { const D3 m = centre(t); for (size_t k = 0; k < 3; ++k) mid[k] += m[k]; ++many; }
        for (double& v : mid) v /= (std::max)(many, 1.);
        for (size_t i = 0; i < T.size(); ++i) if (C[T[i][0]] == c) { const D3 d = centre(T[i]) - mid; sum += d[0] * f[i][0] + d[1] * f[i][1] + d[2] * f[i][2]; }
        if (sum < 0) for (size_t i = 0; i < T.size(); ++i) if (C[T[i][0]] == c) { std::swap(T[i][1], T[i][2]); for (double& v : f[i]) v *= -1; }
    }
    const std::vector<uint32_t> spot = places(P, 6e-4);
    std::vector<D3> N(P.size(), D3{});
    for (size_t k = 0; k < 3; ++k) for (size_t i = 0; i < T.size(); ++i) for (size_t j = 0; j < 3; ++j) N[spot[T[i][k]]][j] += f[i][j];
    for (D3& n : N) { const double l = length(n) + 1e-20; for (double& v : n) v /= l; }
    auto put = [&](const auto& v) { const auto* p = reinterpret_cast<const uint8_t*>(&v); out.insert(out.end(), p, p + sizeof v); };
    put(uint32_t(P.size())); put(uint32_t(T.size()));
    for (size_t i = 0; i < P.size(); ++i) {
        for (double v : P[i]) put(float(v));
        for (double v : N[spot[i]]) put(float(v));
        put(C[i]); put(w[i]);
        for (const auto& u : U[i]) for (double v : u) put(float(v));
    }
    for (const T3& t : T) put(t);
    return true;
}
inline bool body(Game& g, const Recipe& r, Bytes& out, std::string& why)
{
    static constexpr uint8_t head[8] = {'N', 'I', 'N', 'K', 1, 0, 0, 0};
    out.assign(head, head + 8);
    for (size_t s = 0; s < 2; ++s) {
        Bytes b[3]; uint32_t sys[3]{};
        for (size_t c = 0; c < 3; ++c) if (!g.read(r.sources[s * 3 + c], b[c], sys[c])) return why = g.why, false;
        if (!character(b, sys, out)) return why = "the characters' models are not what they should be", false;
    }
    return true;
}

// --- the small pictures: onizleme.py ------------------------------------------------------------------------------

constexpr int kAcross = 12, kCell = resim::kCell;
inline bool small_picture(uint64_t name, const oyun_deseni::Recipe& r, uint8_t* sheet, int cell)
{
    oyun_deseni::Picture p;
    if (!oyun_deseni::read(name, p)) return false;
    const int x0 = int(std::nearbyint(double(r.box[0]) * p.w)), x1 = int(std::nearbyint(double(r.box[2]) * p.w)), y0 = int(std::nearbyint(double(r.box[1]) * p.h)), y1 = int(std::nearbyint(double(r.box[3]) * p.h));
    const int w = x1 - x0, h = y1 - y0;
    if (w < 1 || h < 1 || x0 < 0 || y0 < 0 || x1 > p.w || y1 > p.h) return false;
    const double ratio = double(w) / h;
    const int tw = ratio >= 1 ? kCell : (std::max)(1, int(std::nearbyint(kCell * ratio))), th = ratio >= 1 ? (std::max)(1, int(std::nearbyint(kCell / ratio))) : kCell;
    // each small point is the mean of the ones it covers, first across, then down
    struct Span { int a; std::vector<float> k; };
    auto spans = [](int n, int m) {
        std::vector<Span> o;
        const double s = double(n) / m, half = (std::max)(s, 1.) / 2;
        for (int i = 0; i < m; ++i) {
            const double c = (i + .5) * s;
            const int a = (std::max)(0, int(c - half + .5)), b = (std::min)(n, int(c + half + .5));
            Span q{a, {}};
            for (int j = a; j < b; ++j) { const double d = (j - c + .5) / (std::max)(s, 1.); q.k.push_back(d > -.5 && d <= .5 ? 1.f : 0.f); }
            float sum = 0;
            for (float v : q.k) sum += v;
            if (sum > 0) for (float& v : q.k) v /= sum;
            o.push_back(std::move(q));
        }
        return o;
    };
    const auto sx = spans(w, tw), sy = spans(h, th);
    const oyun_deseni::Inks inks(r);
    std::vector<std::array<float, 4>> across(size_t(tw) * h), line(static_cast<size_t>(w));
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            std::array<float, 4> q = inks.point(p.px[size_t(y0 + y) * p.w + x0 + x]);
            if (r.black) q[0] = q[1] = q[2] = 14.f / 255 * q[3];
            line[size_t(x)] = q;
        }
        for (int x = 0; x < tw; ++x) { std::array<float, 4> s{}; for (size_t j = 0; j < sx[size_t(x)].k.size(); ++j) for (size_t c = 0; c < 4; ++c) s[c] += line[size_t(sx[size_t(x)].a) + j][c] * sx[size_t(x)].k[j]; across[size_t(y) * tw + x] = s; }
    }
    const int left = cell % kAcross * kCell + (kCell - tw) / 2, top = cell / kAcross * kCell + (kCell - th) / 2;
    for (int y = 0; y < th; ++y) for (int x = 0; x < tw; ++x) {
        std::array<float, 4> s{};
        const Span& q = sy[size_t(y)];
        for (size_t j = 0; j < q.k.size(); ++j) for (size_t c = 0; c < 4; ++c) s[c] += across[(size_t(q.a) + j) * tw + x][c] * q.k[j];
        uint8_t* o = sheet + (size_t(top + y) * kAcross * kCell + left + x) * 4;
        for (size_t c = 0; c < 3; ++c) o[c] = uint8_t(std::nearbyint(std::clamp(s[c] / (std::max)(s[3], 1e-3f), 0.f, 1.f) * 255));
        o[3] = uint8_t(std::nearbyint(std::clamp(s[3], 0.f, 1.f) * 255));
    }
    return true;
}
struct Little { uint64_t name; oyun_deseni::Recipe r; };
// Makes the sheets that are not there yet, one after the other. False when it was told to stop or could not write.
inline bool sheets(const std::vector<Little>& all, const std::wstring& dir, const std::atomic<bool>& stop, const Say& say)
{
    const size_t each = size_t(kAcross) * kAcross;
    bool ok = true;
    const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    for (size_t s = 0; s * each < all.size() && !stop; ++s) {
        const std::wstring path = dir + L"oyun" + std::to_wstring(s + 1) + L".png";
        if (there(path)) continue;
        std::vector<uint8_t> px(each * kCell * kCell * 4, 0);
        std::atomic<size_t> next{s * each};
        std::vector<std::thread> t;
        for (int k = 0; k < 2; ++k) t.emplace_back([&] {
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
            for (size_t i; !stop && (i = next++) < (std::min)(all.size(), (s + 1) * each);) try { small_picture(all[i].name, all[i].r, px.data(), int(i - s * each)); } catch (const std::exception&) {}
        });
        for (auto& x : t) x.join();
        if (stop) { ok = false; break; }
        const std::wstring tmp = path + L".yeni";
        if (!resim::save_png(tmp, px, kAcross * kCell, kAcross * kCell) || !MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(tmp.c_str()); say("a sheet of small pictures could not be written"); ok = false; break; }
    }
    if (com) CoUninitialize();
    return ok && !stop;
}

// ViceHook: vicerpf_mods.dll loads the studios. 0.1.0 to 0.2.4 crash as soon as a file of the game is replaced; the ViceHook
// 0.28.1 zip has 0.2.2. The same list as in setup.py.
inline bool loader_fits(const std::wstring& mods)
{
    const std::string b = text_of(mods + L"\\vicerpf_mods.dll", 64u << 20);
    if (b.empty()) return false;
    uint8_t h[32]{};
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char*>(b.data())), ULONG(b.size()), h, 32)) return false;
    char t[17];
    for (int i = 0; i < 8; ++i) snprintf(t + i * 2, 3, "%02x", h[i]);
    for (const char* old : {"0d09b392b65ce32c", "7914c16d3349c9a1", "6e7fdf778cfdf6bf", "342c9e718b0dc962", "2726fcc232bed546", "525e9577c5acf8c3", "e4d6ed852ab97eef"}) if (!strcmp(t, old)) return false;
    return true;
}

// --- all of it ----------------------------------------------------------------------------------------------------

struct Places { std::wstring root, data, scripts, stream; }; // each but root with a \ at its end
inline Places places_in(const std::wstring& root, bool vise)
{
    return {root, root + L"\\nosee_ink\\", root + L"\\scripts\\nosee_ink\\", root + (vise ? L"\\mods\\stream\\nosee_ink\\" : L"\\loose\\nosee_ink\\stream\\")};
}
inline constexpr const wchar_t* kDone = L"hazir.txt"; // says which nosee_ink.dat the files were made from
enum Result { NOTHING, MADE, FAILED };
// NOTHING: all of it is there already. The player's tattoos, settings and pictures are never touched.
inline Result first_start(const Places& at, const paket::Store& store, const Say& say)
{
    char mark[40];
    snprintf(mark, sizeof mark, "%08x", store.mark);
    Bytes b;
    Recipe r;
    if (!store.read("studyo.fark", b) || !r.read(b)) return say("nosee_ink.dat is damaged, install the mod again"), FAILED;
    std::error_code no;
    bool whole = text_of(at.data + kDone).rfind(mark, 0) == 0;
    static constexpr const char* kPlain[] = {"tasarimlar.txt", "oyun_desenleri.txt", "nosee_ink.ttpf"};
    for (const char* n : kPlain) whole = whole && there(at.data + oyun_deseni::wide(n));
    whole = whole && there(at.data + L"govde.bin");
    for (const Model& m : r.models) whole = whole && std::filesystem::file_size(at.stream + oyun_deseni::wide(m.name), no) == m.size && !no;
    if (whole) return NOTHING;
    say("first start: the studios are being made from your game, this takes some seconds");
    std::filesystem::create_directories(at.data, no);
    std::filesystem::create_directories(at.stream, no);
    std::filesystem::create_directories(at.scripts, no);
    for (const char* n : kPlain) if (!store.read(n, b) || !write(at.data + oyun_deseni::wide(n), b.data(), b.size())) return say(std::string(n) + " could not be written, the disk may be full or protected"), FAILED;
    for (int i = 1; DeleteFileW((at.scripts + L"oyun" + std::to_wstring(i) + L".png").c_str()); ++i) {} // of an older version
    const std::wstring dir = find_game(at.data, at.root);
    if (dir.empty()) return say("the game's folder was not found. Write its path (the folder with packs.rpf) into nosee_ink\\oyun.txt and start the game again"), FAILED;
    Game g;
    std::string why;
    if (!g.open(dir)) return say(g.why), FAILED;
    if (!studios(g, r, at.stream, why) || !body(g, r, b, why)) return say(why), FAILED;
    if (!write(at.data + L"govde.bin", b.data(), b.size())) return say("govde.bin could not be written"), FAILED;
    std::string utf8(size_t(WideCharToMultiByte(CP_UTF8, 0, dir.data(), int(dir.size()), nullptr, 0, nullptr, nullptr)), 0);
    WideCharToMultiByte(CP_UTF8, 0, dir.data(), int(dir.size()), utf8.data(), int(utf8.size()), nullptr, nullptr);
    utf8 += '\n';
    if (!write(at.data + L"oyun.txt", utf8.data(), utf8.size()) || !write(at.data + kDone, mark, strlen(mark))) return say("the folder nosee_ink cannot be written to"), FAILED;
    return MADE;
}
} // namespace kurulum
