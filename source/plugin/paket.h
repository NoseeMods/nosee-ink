// Nosee Ink: everything the mod brings in one file, nosee_ink.dat, so that it can be installed by copying folders.
//
//   'NDAT', u32 version, u32 entries, u32 crc32 of the table; then the table, then the data
// The designs' masks are 1024 x 1024 points. Each is told by its neighbours (as in LOCO-I), and what is left is written
// bit by bit with an arithmetic coder whose chances learn as it goes. Nothing is lost.
#pragma once
#include "rpf.h"

namespace paket {
using rpf::Bytes;
enum Kind : uint32_t { PLAIN, DEFLATED, MASK, DYE };
struct Entry { char name[64]; uint32_t kind, size, stored, crc; uint64_t from; };
static_assert(sizeof(Entry) == 88);
constexpr uint32_t kVersion = 1, kSide = 1024;

struct Chance { uint16_t a = 32768, b = 32768; // one learns fast, one slowly
    uint32_t p() const { return (uint32_t(a) + b) >> 1; }
    void learn(int bit) { if (bit) a = uint16_t(a + ((65535 - a) >> 4)), b = uint16_t(b + ((65535 - b) >> 7)); else a = uint16_t(a - (a >> 4)), b = uint16_t(b - (b >> 7)); } };
struct Reader { const uint8_t* p; const uint8_t* end; uint32_t lo = 0, hi = ~0u, x = 0;
    Reader(const uint8_t* s, size_t n) : p(s), end(s + n) { for (int i = 0; i < 4; ++i) x = x << 8 | next(); }
    uint32_t next() { return p < end ? *p++ : 0; }
    int bit(Chance& c, int) {
        const uint32_t mid = lo + uint32_t(uint64_t(hi - lo) * (std::clamp(c.p(), 64u, 65472u)) >> 16);
        const int b = x <= mid;
        if (b) hi = mid; else lo = mid + 1;
        c.learn(b);
        while (!((lo ^ hi) >> 24)) lo <<= 8, hi = hi << 8 | 255, x = x << 8 | next();
        return b;
    } };
struct Writer { Bytes& o; uint32_t lo = 0, hi = ~0u;
    int bit(Chance& c, int b) {
        const uint32_t mid = lo + uint32_t(uint64_t(hi - lo) * (std::clamp(c.p(), 64u, 65472u)) >> 16);
        if (b) hi = mid; else lo = mid + 1;
        c.learn(b);
        while (!((lo ^ hi) >> 24)) o.push_back(uint8_t(hi >> 24)), lo <<= 8, hi = hi << 8 | 255;
        return b;
    }
    void end() { for (int i = 0; i < 4; ++i) o.push_back(uint8_t(lo >> 24)), lo <<= 8; } };

// One way for both directions: with a Writer px is read, with a Reader it is filled. planes: 1 or 4 bytes a point.
template <class Coder> void points(Coder& k, uint8_t* px, int planes)
{
    constexpr int S = int(kSide), kBusy = 12, kNear = 4;
    std::vector<Chance> none(size_t(4) * kBusy * kNear * 3), tree(size_t(4) * kBusy * kNear * 256);
    std::vector<int> before(size_t(S) + 2), now(size_t(S) + 2);
    std::vector<int16_t> row[4], up[4], left[4]; // the planes as they are coded: opacity, green, red and blue less green; how far each point was off
    for (int c = 0; c < 4; ++c) row[c].assign(size_t(S) + 2, 0), up[c].assign(size_t(S) + 2, 0), left[c].assign(size_t(S) + 2, 0);
    static constexpr int order[4] = {3, 1, 0, 2};
    static const auto level = [] { std::array<uint8_t, 1024> t{}; for (int i = 0; i < 1024; ++i) { int l = 0; for (int e : {0, 1, 2, 4, 7, 12, 20, 34, 60, 110, 200}) l += i > e; t[size_t(i)] = uint8_t(l); } return t; }();
    for (int y = 0; y < S; ++y) {
        for (int c = 0; c < planes; ++c) std::swap(row[c], up[c]), row[c][0] = up[c][1];
        for (int x = 0; x < S; ++x) {
            uint8_t* p = px + (size_t(y) * S + size_t(x)) * size_t(planes);
            int off = 0, green = 0;
            for (int c = 0; c < planes; ++c) {
                uint8_t& v = planes == 1 ? *p : p[order[c]];
                const size_t i = size_t(x) + 1;
                const int w = row[c][i - 1], n = up[c][i], nw = x ? up[c][i - 1] : n, ne = x + 1 < S ? up[c][i + 1] : n;
                const int guess = nw >= (std::max)(w, n) ? (std::min)(w, n) : nw <= (std::min)(w, n) ? (std::max)(w, n) : w + n - nw;
                const int busy = level[size_t(std::abs(w - nw) + std::abs(n - nw) + std::abs(ne - n)) & 1023];
                const int kind = c * kBusy * kNear + busy * kNear + (c == 0 ? (planes == 1 && x > 1 ? level[size_t(std::abs(left[0][i - 1]))] / 3 : 0) : off);
                const int mean = c > 1 ? green : 0;
                const int side = (w == guess) + (n == guess);
                int d = 0; // how far off, 0 to 255 in a ring
                if constexpr (requires { k.o; }) d = (v - mean - guess) & 255;
                if (k.bit(none[size_t(kind) * 3 + size_t(side)], d != 0)) {
                    const int z = d < 128 ? 2 * d - 1 : 2 * (255 - d) ; // 1, 255, 2, 254 ... as 1, 0, 3, 2 ...
                    int node = 1;
                    for (int b = 7; b >= 0; --b) node = node * 2 + k.bit(tree[size_t(kind) * 256 + size_t(node)], z >> b & 1);
                    const int q = node & 255;
                    d = q & 1 ? (q + 1) / 2 : 255 - q / 2;
                }
                const int plane = (guess + d) & 255; // what the plane holds, in the ring
                v = uint8_t(plane + mean);
                row[c][i] = int16_t(plane);
                left[c][i] = int16_t(d < 128 ? d : d - 256);
                if (c == 1) green = v;
                off = (std::min)(3, d ? 1 + (std::abs(int(left[c][i])) > 3) + (std::abs(int(left[c][i])) > 16) : 0);
            }
        }
    }
}
inline Bytes press(const Bytes& px, int planes) { Bytes o; Writer w{o}; Bytes c = px; points(w, c.data(), planes); w.end(); return o; }

class Store {
    std::unique_ptr<rpf::File> f;
    std::unordered_map<std::string, Entry> at;
public:
    uint32_t mark = 0; // tells this file from every other one
    bool open(const std::wstring& path)
    {
        f = std::make_unique<rpf::File>(path);
        uint32_t h[4]{};
        if (!f->read(0, h, 16) || memcmp(h, "NDAT", 4) || h[1] != kVersion || !h[2] || h[2] > 10000) return false;
        std::vector<Entry> e(h[2]);
        if (!f->read(16, e.data(), e.size() * sizeof(Entry)) || rpf::crc32(reinterpret_cast<const uint8_t*>(e.data()), e.size() * sizeof(Entry)) != h[3]) return false;
        for (Entry& x : e) { x.name[63] = 0; at[x.name] = x; }
        uint64_t end = 0;
        for (const Entry& x : e) end = (std::max)(end, uint64_t(x.from) + x.stored);
        uint8_t last; // a copy that was broken off
        if (!f->read(end - 1, &last, 1)) return false;
        mark = h[3];
        return true;
    }
    bool has(const std::string& n) const { return at.count(n) != 0; }
    template <class F> void each(F&& f2) const { for (const auto& [n, e] : at) f2(n, e); }
    bool read(const std::string& name, Bytes& out) const
    {
        const auto i = at.find(name);
        if (i == at.end()) return false;
        const Entry& e = i->second;
        if (e.stored > 256u << 20 || e.size > 256u << 20) return false;
        Bytes b(e.stored);
        if (!b.empty() && !f->read(e.from, b.data(), b.size())) return false;
        out.clear();
        if (e.kind == PLAIN) out = std::move(b);
        else if (e.kind == DEFLATED) { if (!oyun_deseni::inflate_zlib(b.data(), b.size(), out)) return false; }
        else {
            const int planes = e.kind == DYE ? 4 : 1;
            if (e.size != kSide * kSide * uint32_t(planes)) return false;
            out.resize(e.size);
            Reader r(b.data(), b.size());
            points(r, out.data(), planes);
        }
        return out.size() == e.size && rpf::crc32(out.data(), out.size()) == e.crc;
    }
};
} // namespace paket
