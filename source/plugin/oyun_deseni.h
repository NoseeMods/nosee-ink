// Nosee Ink: the game's own tattoos as designs. Nothing of them is copied or shipped: 'oyun_desenleri.txt' only says which
// picture in the game's files is a tattoo, and the picture is read from there when the design is first needed.
//
// A picture lies in a texture store (.ttpf in <game>\data\ttdb\peds): a table of parts (deflated), a table of pictures
// (size, format, first page) and their names, and the pixels as BC7 or BC3 blocks in the GPU's tiled order.
// Most tattoos are no pictures but ink maps: red says how much of the second ink, blue of the third, the rest is the
// first; green is the shade (128: as it is). The inks' colours stand in the layer, as hue, saturation, value.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace oyun_deseni {

// --- deflate --------------------------------------------------------------------------------------------------

struct Bits {
    const uint8_t* p; const uint8_t* end;
    uint64_t v = 0; int n = 0; bool over = false;
    void fill() { while (n <= 56) { if (p < end) v |= uint64_t(*p++) << n; else if (n < 16) { over = over || n == 0; break; } else break; n += 8; } }
    uint32_t get(int k) { if (!k) return 0; if (n < k) fill(); if (n < k) { over = true; return 0; } const uint32_t r = uint32_t(v & ((1ull << k) - 1)); v >>= k; n -= k; return r; }
};
struct Huff {
    std::array<uint16_t, 1 << 15> t{}; // the next 15 bits -> symbol << 4 | length; 0: none
    bool make(const uint8_t* len, int count)
    {
        int c[16]{}, next[16]{};
        for (int i = 0; i < count; ++i) ++c[len[i]];
        c[0] = 0;
        int code = 0;
        for (int b = 1; b < 16; ++b) next[b] = code = (code + c[b - 1]) << 1;
        t.fill(0);
        for (int i = 0; i < count; ++i) if (const int l = len[i]) {
            const int k = next[l]++;
            if (k >> l) return false;
            int r = 0;
            for (int b = 0; b < l; ++b) r |= (k >> b & 1) << (l - 1 - b);
            for (int j = r; j < 1 << 15; j += 1 << l) t[size_t(j)] = uint16_t(i << 4 | l);
        }
        return true;
    }
    int read(Bits& b) const
    {
        if (b.n < 15) b.fill();
        const uint16_t e = t[size_t(b.v & 0x7FFF)];
        const int l = e & 15;
        if (!l || l > b.n) { b.over = true; return -1; }
        b.v >>= l; b.n -= l;
        return e >> 4;
    }
};
inline bool inflate_zlib(const uint8_t* in, size_t n, std::vector<uint8_t>& out) // appends
{
    static const uint16_t lb[] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258}, le[] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
    static const uint16_t db[] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577}, de[] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
    constexpr size_t kMost = size_t(64) << 20;
    if (n < 2 || (in[0] & 15) != 8 || (in[0] * 256 + in[1]) % 31 || in[1] & 32) return false;
    Bits b{in + 2, in + n};
    const size_t first = out.size();
    auto lit = std::make_unique<Huff>(), dist = std::make_unique<Huff>();
    for (bool last = false; !last;) {
        last = b.get(1);
        const uint32_t kind = b.get(2);
        if (b.over || kind == 3) return false;
        if (!kind) {
            b.get(b.n & 7);
            const uint32_t len = b.get(16), inv = b.get(16);
            if (b.over || (len ^ inv) != 0xFFFF) return false;
            for (uint32_t i = 0; i < len; ++i) out.push_back(uint8_t(b.get(8)));
            if (b.over || out.size() - first > kMost) return false;
            continue;
        }
        uint8_t len[320]{};
        int nl = 288, nd = 30;
        if (kind == 1) {
            for (int i = 0; i < 288; ++i) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            for (int i = 0; i < 30; ++i) len[288 + i] = 5;
        } else {
            nl = int(b.get(5)) + 257; nd = int(b.get(5)) + 1;
            const int nc = int(b.get(4)) + 4;
            static const uint8_t order[] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
            uint8_t cl[19]{};
            for (int i = 0; i < nc; ++i) cl[order[i]] = uint8_t(b.get(3));
            if (nl > 286 || nd > 30 || !lit->make(cl, 19)) return false;
            for (int i = 0; i < nl + nd;) {
                const int s = lit->read(b);
                if (s < 0) return false;
                if (s < 16) { len[i++] = uint8_t(s); continue; }
                if (s == 16 && !i) return false;
                const uint8_t with = s == 16 ? len[i - 1] : 0;
                int k = s == 16 ? 3 + int(b.get(2)) : s == 17 ? 3 + int(b.get(3)) : 11 + int(b.get(7));
                if (i + k > nl + nd) return false;
                while (k--) len[i++] = with;
            }
        }
        if (!lit->make(len, nl) || !dist->make(len + nl, nd)) return false;
        for (;;) {
            const int s = lit->read(b);
            if (s < 0) return false;
            if (s < 256) { out.push_back(uint8_t(s)); continue; }
            if (s == 256) break;
            if (s > 285) return false;
            const uint32_t l = lb[s - 257] + b.get(le[s - 257]);
            const int d = dist->read(b);
            if (d < 0 || d > 29) return false;
            const size_t back = db[d] + b.get(de[d]);
            if (b.over || back > out.size() - first || out.size() - first > kMost) return false;
            for (uint32_t i = 0; i < l; ++i) out.push_back(out[out.size() - back]);
        }
    }
    return true;
}

// --- blocks of 4 x 4 pixels -----------------------------------------------------------------------------------

using Px = std::array<uint8_t, 4>;

inline void bc1_colours(const uint8_t* s, Px* out, bool four)
{
    const uint32_t a = uint32_t(s[0] | s[1] << 8), b = uint32_t(s[2] | s[3] << 8);
    int c[4][3];
    auto wide = [](uint32_t v, int* o) { const int r = v >> 11, g = v >> 5 & 63, l = v & 31; o[0] = r << 3 | r >> 2; o[1] = g << 2 | g >> 4; o[2] = l << 3 | l >> 2; };
    wide(a, c[0]); wide(b, c[1]);
    const bool f = four || a > b;
    for (int k = 0; k < 3; ++k) {
        c[2][k] = f ? (2 * c[0][k] + c[1][k]) / 3 : (c[0][k] + c[1][k]) / 2;
        c[3][k] = f ? (c[0][k] + 2 * c[1][k]) / 3 : 0;
    }
    const uint32_t ix = s[4] | s[5] << 8 | s[6] << 16 | uint32_t(s[7]) << 24;
    for (int i = 0; i < 16; ++i) {
        const int k = ix >> 2 * i & 3;
        out[i] = {uint8_t(c[k][0]), uint8_t(c[k][1]), uint8_t(c[k][2]), uint8_t(!f && k == 3 ? 0 : 255)};
    }
}
inline void bc3(const uint8_t* s, Px* out)
{
    bc1_colours(s + 8, out, true);
    int a[8] = {s[0], s[1]};
    if (a[0] > a[1]) for (int i = 1; i < 7; ++i) a[i + 1] = ((7 - i) * a[0] + i * a[1]) / 7;
    else { for (int i = 1; i < 5; ++i) a[i + 1] = ((5 - i) * a[0] + i * a[1]) / 5; a[6] = 0; a[7] = 255; }
    uint64_t ix = 0;
    for (int i = 0; i < 6; ++i) ix |= uint64_t(s[2 + i]) << 8 * i;
    for (int i = 0; i < 16; ++i) out[i][3] = uint8_t(a[ix >> 3 * i & 7]);
}

// BC7: which pixels belong to which of two or three groups, and the pixel of the later groups that has one bit less.
constexpr uint16_t kTwo[64] = {
    0xcccc,0x8888,0xeeee,0xecc8,0xc880,0xfeec,0xfec8,0xec80,0xc800,0xffec,0xfe80,0xe800,0xffe8,0xff00,0xfff0,0xf000,
    0xf710,0x008e,0x7100,0x08ce,0x008c,0x7310,0x3100,0x8cce,0x088c,0x3110,0x6666,0x366c,0x17e8,0x0ff0,0x718e,0x399c,
    0xaaaa,0xf0f0,0x5a5a,0x33cc,0x3c3c,0x55aa,0x9696,0xa55a,0x73ce,0x13c8,0x324c,0x3bdc,0x6996,0xc33c,0x9966,0x0660,
    0x0272,0x04e4,0x4e40,0x2720,0xc936,0x936c,0x39c6,0x639c,0x9336,0x9cc6,0x817e,0xe718,0xccf0,0x0fcc,0x7744,0xee22};
constexpr uint32_t kThree[64] = { // two bits a pixel
    0xaa685050,0x6a5a5040,0x5a5a4200,0x5450a0a8,0xa5a50000,0xa0a05050,0x5555a0a0,0x5a5a5050,0xaa550000,0xaa555500,0xaaaa5500,0x90909090,0x94949494,0xa4a4a4a4,0xa9a59450,0x2a0a4250,
    0xa5945040,0x0a425054,0xa5a5a500,0x55a0a0a0,0xa8a85454,0x6a6a4040,0xa4a45000,0x1a1a0500,0x0050a4a4,0xaaa59090,0x14696914,0x69691400,0xa08585a0,0xaa821414,0x50a4a450,0x6a5a0200,
    0xa9a58000,0x5090a0a8,0xa8a09050,0x24242424,0x00aa5500,0x24924924,0x24499224,0x50a50a50,0x500aa550,0xaaaa4444,0x66660000,0xa5a0a5a0,0x50a050a0,0x69286928,0x44aaaa44,0x66666600,
    0xaa444444,0x54a854a8,0x95809580,0x96969600,0xa85454a8,0x80959580,0xaa141414,0x96960000,0xaaaa1414,0xa05050a0,0xa0a5a5a0,0x96000000,0x40804080,0xa9a8a9a8,0xaaaaaa44,0x2a4a5254};
constexpr uint8_t kLess2[64] = {
    15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,2,8,2,2,8,8,15,2,8,2,2,8,8,2,2,
    15,15,6,8,2,8,15,15,2,8,2,2,2,15,15,6,6,2,6,8,15,15,2,2,15,15,15,15,15,2,2,15};
constexpr uint8_t kLess3a[64] = {
    3,3,15,15,8,3,15,15,8,8,6,6,6,5,3,3,3,3,8,15,3,3,6,10,5,8,8,6,8,5,15,15,
    8,15,3,5,6,10,8,15,15,3,15,5,15,15,15,15,3,15,5,5,5,8,5,10,5,10,8,13,15,12,3,3};
constexpr uint8_t kLess3b[64] = {
    15,8,8,3,15,15,3,8,15,15,15,15,15,15,15,8,15,8,15,3,15,8,15,8,3,15,6,10,15,15,10,8,
    15,3,15,10,10,8,9,10,6,15,8,15,3,6,6,8,15,3,15,15,15,15,15,15,15,15,15,15,3,15,15,8};

inline void bc7(const uint8_t* s, Px* out)
{
    struct Mode { int groups, part, rot, sel, colour, alpha, each, shared, ix, ix2; };
    static constexpr Mode kModes[8] = {{3,4,0,0,4,0,1,0,3,0},{2,6,0,0,6,0,0,1,3,0},{3,6,0,0,5,0,0,0,2,0},{2,6,0,0,7,0,1,0,2,0},
                                       {1,0,2,1,5,6,0,0,2,3},{1,0,2,0,7,8,0,0,2,2},{1,0,0,0,7,7,1,0,4,0},{2,6,0,0,5,5,1,0,2,0}};
    static constexpr int kW2[] = {0,21,43,64}, kW3[] = {0,9,18,27,37,46,55,64}, kW4[] = {0,4,9,13,17,21,26,30,34,38,43,47,51,55,60,64};
    uint64_t lo, hi;
    memcpy(&lo, s, 8); memcpy(&hi, s + 8, 8);
    auto get = [&](int k) {
        if (!k) return 0;
        const int r = int(lo & ((1u << k) - 1));
        lo = lo >> k | hi << (64 - k); hi >>= k;
        return r;
    };
    int m = 0;
    while (m < 8 && !get(1)) ++m;
    if (m == 8) { std::fill(out, out + 16, Px{}); return; }
    const Mode& q = kModes[m];
    const int part = get(q.part), rot = get(q.rot), sel = get(q.sel), ends = q.groups * 2;
    int e[6][4];
    for (int c = 0; c < 3; ++c) for (int i = 0; i < ends; ++i) e[i][c] = get(q.colour);
    for (int i = 0; i < ends; ++i) e[i][3] = q.alpha ? get(q.alpha) : 255;
    int cb = q.colour, ab = q.alpha;
    if (q.each || q.shared) {
        int p[6];
        if (q.each) for (int i = 0; i < ends; ++i) p[i] = get(1);
        else for (int i = 0; i < ends; i += 2) p[i] = p[i + 1] = get(1);
        for (int i = 0; i < ends; ++i) for (int c = 0; c < (q.alpha ? 4 : 3); ++c) e[i][c] = e[i][c] << 1 | p[i];
        ++cb; if (ab) ++ab;
    }
    auto wide = [](int v, int bits) { v <<= 8 - bits; return v | v >> bits; };
    for (int i = 0; i < ends; ++i) {
        for (int c = 0; c < 3; ++c) e[i][c] = wide(e[i][c], cb);
        if (ab) e[i][3] = wide(e[i][3], ab);
    }
    int group[16], one[16], two[16]{};
    for (int i = 0; i < 16; ++i) group[i] = q.groups == 1 ? 0 : q.groups == 2 ? kTwo[part] >> i & 1 : int(kThree[part] >> 2 * i & 3);
    const int l1 = q.groups == 2 ? kLess2[part] : q.groups == 3 ? kLess3a[part] : -1, l2 = q.groups == 3 ? kLess3b[part] : -1;
    for (int i = 0; i < 16; ++i) one[i] = get(q.ix - (!i || i == l1 || i == l2));
    if (q.ix2) for (int i = 0; i < 16; ++i) two[i] = get(q.ix2 - !i);
    auto weight = [](int i, int bits) { return bits == 2 ? kW2[i] : bits == 3 ? kW3[i] : kW4[i]; };
    for (int i = 0; i < 16; ++i) {
        int wc = weight(one[i], q.ix), wa = wc;
        if (q.ix2) { wa = weight(two[i], q.ix2); if (sel) std::swap(wc, wa); }
        const int *a = e[group[i] * 2], *b = e[group[i] * 2 + 1];
        for (size_t c = 0; c < 4; ++c) { const int w = c == 3 ? wa : wc; out[i][c] = uint8_t((a[c] * (64 - w) + b[c] * w + 32) >> 6); }
        if (rot) std::swap(out[i][3], out[i][size_t(rot - 1)]);
    }
}

// --- the stores -----------------------------------------------------------------------------------------------

struct Entry { uint8_t file; uint32_t d[4]; uint32_t next; }; // next: the page where the picture behind this one starts
struct Store { std::wstring path; std::vector<uint64_t> parts; };
struct {
    std::vector<Store> stores;
    std::unordered_map<uint64_t, Entry> at;
} g_index;

struct File { // closes itself
    HANDLE h;
    explicit File(const std::wstring& p) : h(CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr)) {}
    File(const File&) = delete;
    ~File() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
    bool read(uint64_t at, void* to, size_t n) const
    {
        LARGE_INTEGER o;
        o.QuadPart = LONGLONG(at);
        DWORD got = 0;
        return h != INVALID_HANDLE_VALUE && n < 1u << 30 && SetFilePointerEx(h, o, nullptr, FILE_BEGIN) && ReadFile(h, to, DWORD(n), &got, nullptr) && got == n;
    }
};

inline std::wstring wide(const std::string& v)
{
    std::wstring w(size_t(std::max(0, MultiByteToWideChar(CP_UTF8, 0, v.data(), int(v.size()), nullptr, 0))), 0);
    MultiByteToWideChar(CP_UTF8, 0, v.data(), int(v.size()), w.data(), int(w.size()));
    return w;
}
// Where the game is, as our setup wrote it down (UTF-8, one line). This is the only way under launchers other than Vodka's.
inline std::wstring noted_folder(const std::string& ours)
{
    char b[1024];
    FILE* f = fopen((ours + "oyun.txt").c_str(), "rb");
    if (!f) return {};
    std::string v(b, fread(b, 1, sizeof b, f));
    fclose(f);
    v.resize((std::min)(v.size(), v.find_first_of("\r\n")));
    return wide(v);
}
// Where Vodka's launcher says that it is.
inline std::wstring game_folder()
{
    wchar_t dir[MAX_PATH]{};
    if (!GetEnvironmentVariableW(L"APPDATA", dir, MAX_PATH)) return {};
    const File f(std::wstring(dir) + L"\\app.skuza.vodka\\launcher-config.json");
    LARGE_INTEGER n{};
    if (f.h == INVALID_HANDLE_VALUE || !GetFileSizeEx(f.h, &n) || n.QuadPart < 1 || n.QuadPart > 1 << 20) return {};
    std::string t(size_t(n.QuadPart), 0), v;
    if (!f.read(0, t.data(), t.size())) return {};
    size_t p = t.find("\"gameDir\"");
    if (p == std::string::npos || (p = t.find(':', p)) == std::string::npos || (p = t.find('"', p)) == std::string::npos) return {};
    for (++p; p < t.size() && t[p] != '"'; ++p) {
        if (t[p] == '\\' && ++p >= t.size()) return {};
        v += t[p];
    }
    return wide(v);
}

inline bool open(const std::wstring& game) // reads the tables of the stores; true if there is any
{
    const std::wstring dir = game + L"\\data\\ttdb\\peds\\";
    std::vector<std::wstring> names;
    WIN32_FIND_DATAW d;
    const HANDLE h = game.empty() ? INVALID_HANDLE_VALUE : FindFirstFileW((dir + L"*.ttpf").c_str(), &d);
    if (h == INVALID_HANDLE_VALUE) return false;
    do names.push_back(dir + d.cFileName); while (FindNextFileW(h, &d) && names.size() < 200);
    FindClose(h);
    std::sort(names.begin(), names.end());
    for (const std::wstring& n : names) {
        const File f(n);
        uint32_t head[4]{};
        if (!f.read(0, head, 16) || memcmp(head, "RDS5", 4) || head[1] < 3 || head[1] > 1u << 22) continue;
        Store s{n, std::vector<uint64_t>(head[1])};
        if (!f.read(16, s.parts.data(), s.parts.size() * 8)) continue;
        const uint64_t at = (s.parts[0] & 0xFFFFFFFF) << 8;
        if (!f.read(at, head, 16) || memcmp(head, "ETPF", 4) || !head[2] || head[2] > 1u << 20) continue;
        std::vector<std::array<uint32_t, 4>> e(head[2]);
        std::vector<uint64_t> name(head[2]);
        if (!f.read(at + 16, e.data(), e.size() * 16) || !f.read(at + 16 + e.size() * 16, name.data(), name.size() * 8)) continue;
        std::vector<uint32_t> pages;
        for (const auto& x : e) pages.push_back(x[2] & 0x1FFFFF);
        pages.push_back(uint32_t(s.parts.back() >> 30 & 0x3FFFFF));
        std::sort(pages.begin(), pages.end());
        for (size_t i = 0; i < e.size(); ++i) {
            Entry o{uint8_t(g_index.stores.size()), {e[i][0], e[i][1], e[i][2], e[i][3]}, 0};
            const auto next = std::upper_bound(pages.begin(), pages.end(), e[i][2] & 0x1FFFFF);
            o.next = next == pages.end() ? pages.back() : *next;
            g_index.at.emplace(name[i], o);
        }
        g_index.stores.push_back(std::move(s));
    }
    return !g_index.at.empty();
}
inline bool has(uint64_t name) { return g_index.at.count(name) != 0; }

struct Picture { int w = 0, h = 0; std::vector<Px> px; };

inline bool read(uint64_t name, Picture& out)
{
    const auto it = g_index.at.find(name);
    if (it == g_index.at.end()) return false;
    const Entry& e = it->second;
    const Store& s = g_index.stores[e.file];
    const int w = int(e.d[0] & 0x3FFF) + 1, h = int(e.d[0] >> 14 & 0x3FFF) + 1, format = int(e.d[1] >> 3 & 127), tiling = int(e.d[1] >> 24 & 15);
    const bool b7 = format >= 97 && format <= 99, b3 = format >= 76 && format <= 78, b1 = format >= 70 && format <= 72;
    if ((!b7 && !b3 && !b1) || w > 4096 || h > 4096) return false;
    const size_t each = b1 ? 8 : 16, tile = tiling ? 4096 : 65536;
    const char* pattern = tiling ? b1 ? "xyyxxyxyx" : "yyxxyxyx" : b1 ? "xyxxyyxyxyxyx" : "xyxyyxyxyxyx"; // whose bit, from the lowest
    int nx = 0, ny = 0;
    for (const char* c = pattern; *c; ++c) ++(*c == 'x' ? nx : ny);
    const int bw = (w + 3) / 4, bh = (h + 3) / 4, px = (bw + (1 << nx) - 1) >> nx, py = (bh + (1 << ny) - 1) >> ny;
    const size_t need = size_t(px) * py * tile, whole = size_t(e.next - (e.d[2] & 0x1FFFFF)) * 4096;
    if (whole < need || whole > size_t(64) << 20) return false;
    // Its parts, unpacked one after the other; the largest picture is the last of it.
    auto page_of = [&](size_t i) { return uint32_t(s.parts[i] >> 30 & 0x3FFFFF); };
    const File f(s.path);
    std::vector<uint8_t> all, raw;
    all.reserve(whole + 65536);
    size_t lo = 1, hi = s.parts.size();
    while (lo < hi) { const size_t mid = (lo + hi) / 2; if (page_of(mid) < (e.d[2] & 0x1FFFFF)) lo = mid + 1; else hi = mid; }
    for (size_t i = lo; i + 1 < s.parts.size() && page_of(i) < e.next; ++i) {
        const uint64_t a = (s.parts[i] & 0xFFFFFF) << 8, b = (s.parts[i + 1] & 0xFFFFFF) << 8, pad = s.parts[i] >> 52;
        const int codec = int(s.parts[i] >> 26 & 15);
        if (b < a + pad || b - a > size_t(64) << 20 || (codec != 0 && codec != 8)) return false;
        raw.resize(size_t(b - a - pad));
        if (!f.read(a, raw.data(), raw.size())) return false;
        if (codec == 8) { if (!inflate_zlib(raw.data(), raw.size(), all)) return false; }
        else all.insert(all.end(), raw.begin(), raw.end());
    }
    if (all.size() < whole) return false;
    const uint8_t* from = all.data() + whole - need;
    out.w = w; out.h = h;
    out.px.assign(size_t(w) * h, Px{});
    const size_t count = tile / each;
    for (size_t t = 0; t < size_t(px) * py; ++t) for (size_t i = 0; i < count; ++i) {
        int x = 0, y = 0, cx = 0, cy = 0;
        for (int b = 0; pattern[b]; ++b) { const int v = int(i >> b & 1); if (pattern[b] == 'x') x |= v << cx++; else y |= v << cy++; }
        x += int(t % size_t(px)) << nx; y += int(t / size_t(px)) << ny;
        if (x >= bw || y >= bh) continue;
        Px b[16];
        const uint8_t* p = from + t * tile + i * each;
        if (b7) bc7(p, b); else if (b3) bc3(p, b); else bc1_colours(p, b, false);
        for (int j = 0; j < 16; ++j) if (x * 4 + j % 4 < w && y * 4 + j / 4 < h) out.px[size_t(y * 4 + j / 4) * w + x * 4 + j % 4] = b[j];
    }
    return true;
}

// --- the design -----------------------------------------------------------------------------------------------

struct Recipe {
    uint32_t ink[3]{};               // the layer's colours; highest byte 0: the picture is one as it is
    float box[4] = {0, 0, 1, 1};     // the part of the picture that has something in it: left, top, right, bottom
    int black = 0;                   // of one colour: then the mod's own black ink is used; 1: as thick as the picture, 2: thinner where it is light
    float dark = 0;                  // for 2: how light the picture is where the ink is full
};

inline std::array<float, 3> colour_of(uint32_t t) // hue, saturation, value -> sRGB
{
    const float h = float(t & 255) / 255 * 6, s = float(t >> 8 & 255) / 255, v = float(t >> 16 & 255) / 255;
    std::array<float, 3> o;
    for (size_t k = 0; k < 3; ++k) {
        const float a = std::fmod(h + (k == 0 ? 5.f : k == 1 ? 3.f : 1.f), 6.f);
        o[k] = v - v * s * std::clamp(std::min(a, 4 - a), 0.f, 1.f);
    }
    return o;
}

// The dark bluish lines of a coloured picture are the game's faded black: they lose their colour. As in arac\oyun_dovmeleri.py.
inline void unblue(std::array<float, 3>& c)
{
    const float v = std::max({c[0], c[1], c[2]}), d = v - std::min({c[0], c[1], c[2]});
    if (v >= .5f || d < 1e-6f || v == c[0]) return;
    const float h = (v == c[1] ? (c[2] - c[0]) / d + 2 : (c[0] - c[1]) / d + 4) / 6;
    const float k = std::clamp((.5f - v) / .15f, 0.f, 1.f) * std::clamp((h - .40f) / .03f, 0.f, 1.f) * std::clamp((.68f - h) / .03f, 0.f, 1.f), grey = (.3f * c[0] + .59f * c[1] + .11f * c[2]) * .5f;
    for (float& x : c) x += (grey - x) * k;
}

// What a point of the picture is as ink: red, green, blue (times the amount; none if the mod's black is used) and the amount.
struct Inks {
    const Recipe& r;
    std::array<std::array<float, 3>, 3> c;
    explicit Inks(const Recipe& of) : r(of) { for (size_t i = 0; i < 3; ++i) c[i] = colour_of(r.ink[i] >> 24 ? r.ink[i] : r.ink[0]); }
    std::array<float, 4> point(const Px& a) const
    {
        const float o = a[3] / 255.f;
        if (r.black == 1 || a[3] == 0) return {0, 0, 0, o};
        std::array<float, 3> q{a[0] / 255.f, a[1] / 255.f, a[2] / 255.f};
        if (r.ink[0] >> 24) {
            float two = q[0], three = q[2], shade = a[1] / 128.f;
            if (a[0] > 200 && a[1] > 200 && a[2] > 200) two = three = 0, shade = 1; // the empty ground around the ink map
            const float s = std::max(two + three, 1.f);
            for (size_t k = 0; k < 3; ++k) {
                const float m = c[0][k] * (1 - (two + three) / s) + c[1][k] * two / s + c[2][k] * three / s;
                q[k] = std::clamp(shade <= 1 ? m * shade : m + (1 - m) * (shade - 1), 0.f, 1.f);
            }
        }
        if (r.black) {
            const float light = .3f * q[0] + .59f * q[1] + .11f * q[2];
            return {0, 0, 0, o * std::clamp(1 - .95f * (light - r.dark) / (1 - r.dark), 0.f, 1.f)};
        }
        if (!(r.ink[0] >> 24)) unblue(q);
        return {q[0] * o, q[1] * o, q[2] * o, o};
    }
};

// The ink, 'size' pixels each way with 'edge' empty ones around, the box stretched over the whole of it: black, and
// coloured (times the amount) if it has any.
inline bool make(uint64_t name, const Recipe& r, int size, int edge, std::vector<uint8_t>& black, std::vector<Px>& dye)
{
    Picture p;
    if (!read(name, p)) return false;
    const Inks inks(r);
    std::vector<std::array<float, 4>> f(p.px.size()); // times the amount
    for (size_t i = 0; i < f.size(); ++i) f[i] = inks.point(p.px[i]);
    int w = p.w, h = p.h;
    const int in = size - 2 * edge;
    const float bw = r.box[2] - r.box[0], bh = r.box[3] - r.box[1];
    if (in < 1 || bw <= 0 || bh <= 0) return false;
    auto half = [&](bool across) {
        const int nw = across ? w / 2 : w, nh = across ? h : h / 2;
        std::vector<std::array<float, 4>> g(size_t(nw) * nh);
        for (int y = 0; y < nh; ++y) for (int x = 0; x < nw; ++x) for (size_t k = 0; k < 4; ++k) {
            const size_t a = across ? size_t(y) * w + size_t(x) * 2 : size_t(y) * 2 * w + x;
            g[size_t(y) * nw + x][k] = (f[a][k] + f[a + (across ? 1 : size_t(w))][k]) / 2;
        }
        f = std::move(g); w = nw; h = nh;
    };
    while (bw * w > in * 1.5f && w > 1) half(true);
    while (bh * h > in * 1.5f && h > 1) half(false);
    black.assign(size_t(size) * size, 0);
    dye.clear();
    if (!r.black) dye.assign(size_t(size) * size, Px{});
    for (int y = 0; y < in; ++y) for (int x = 0; x < in; ++x) {
        const float u = (r.box[0] + bw * (x + .5f) / in) * w - .5f, v = (r.box[1] + bh * (y + .5f) / in) * h - .5f;
        const int iu = int(std::floor(u)), iv = int(std::floor(v));
        const float au = u - iu, av = v - iv;
        std::array<float, 4> s{};
        for (int j = 0; j < 2; ++j) for (int i = 0; i < 2; ++i) {
            const auto& t = f[size_t(std::clamp(iv + j, 0, h - 1)) * w + std::clamp(iu + i, 0, w - 1)];
            const float k = (i ? au : 1 - au) * (j ? av : 1 - av);
            for (size_t c2 = 0; c2 < 4; ++c2) s[c2] += t[c2] * k;
        }
        const size_t at = size_t(y + edge) * size + x + edge;
        if (r.black) black[at] = uint8_t(s[3] * 255 + .5f);
        else for (size_t k = 0; k < 4; ++k) dye[at][k] = uint8_t(std::min(s[k], s[3]) * 255 + .5f);
    }
    return true;
}

} // namespace oyun_deseni
