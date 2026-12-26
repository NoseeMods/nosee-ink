// Nosee Ink: reads single entries from the game's own archives (RPF9). Only reads; nothing of the game is ever changed.
//
// The layout is that of vicerpf's docs/FORMAT.md (MIT, github.com/0x000NULL/vicerpf). The keys are taken from the player's
// own game_scarlett_master.exe while this runs and are written down nowhere. The same as kurucu\modeller\rpf9.py.
#pragma once
#include "oyun_deseni.h"
#include <map>

namespace rpf {
using oyun_deseni::File;
using Bytes = std::vector<uint8_t>;

inline uint32_t crc32(const uint8_t* p, size_t n, uint32_t c = 0)
{
    static const auto t = [] {
        std::array<uint32_t, 256> o{};
        for (uint32_t i = 0; i < 256; ++i) { uint32_t v = i; for (int k = 0; k < 8; ++k) v = v & 1 ? v >> 1 ^ 0xEDB88320u : v >> 1; o[i] = v; }
        return o;
    }();
    c = ~c;
    while (n--) c = c >> 8 ^ t[(c ^ *p++) & 255];
    return ~c;
}
template <class T> T at(const Bytes& b, uint64_t o) // zero beyond the end: what is read is checked where it matters
{
    T v{};
    if (o <= b.size() && b.size() - o >= sizeof v) memcpy(&v, b.data() + o, sizeof v);
    return v;
}
inline bool inflate_raw(const uint8_t* p, size_t n, Bytes& out)
{
    Bytes b(n + 2);
    b[0] = 0x78; b[1] = 0x9C;
    memcpy(b.data() + 2, p, n);
    return oyun_deseni::inflate_zlib(b.data(), b.size(), out);
}

struct Key { uint32_t round[60]; const uint8_t* last; };
struct Tables { const uint8_t* in; const uint8_t* t; }; // 16 x 256 bytes, then 16 x 256 words
struct Exe { // what the game's program tells: the keys and the tables of its cipher
    Bytes rd;
    std::map<uint32_t, Key> keys;
    std::vector<uint32_t> sets;
    int dec = -1, enc = -1; // which of the sets
    std::map<int, std::array<uint8_t, 16>> iv;
    Tables set(int i) const { return {rd.data() + sets[size_t(i)], rd.data() + sets[size_t(i)] + 0x1000}; }
    bool open(const std::wstring& game)
    {
        const File f(game + L"\\game_scarlett_master.exe");
        Bytes h(0x1000);
        if (!f.read(0, h.data(), h.size())) return false;
        const uint32_t pe = at<uint32_t>(h, 0x3C), n = at<uint16_t>(h, pe + 6), opt = at<uint16_t>(h, pe + 20);
        uint64_t va = 0;
        for (uint32_t i = 0; i < n; ++i) {
            const uint32_t s = pe + 24 + opt + i * 40;
            if (s + 40 > h.size() || memcmp(h.data() + s, ".rdata", 6)) continue;
            const uint32_t size = at<uint32_t>(h, s + 16);
            if (size > 256u << 20) return false;
            rd.assign(size, 0);
            va = at<uint64_t>(h, pe + 48) + at<uint32_t>(h, s + 12);
            for (size_t o = 0; o < size; o += 16u << 20) if (!f.read(at<uint32_t>(h, s + 20) + o, rd.data() + o, (std::min)(size_t(size) - o, size_t(16) << 20))) return false;
        }
        if (rd.size() < 0x10000) return false;
        for (size_t o = 0; o + 24 <= rd.size(); o += 8) {
            const uint64_t a = at<uint64_t>(rd, o);
            if (uint32_t(a) != 2u << 24 || at<uint64_t>(rd, o + 16) != 4340) continue;
            const uint64_t k = at<uint64_t>(rd, o + 8) - va;
            if (k >= rd.size() || rd.size() - k <= 4340) continue;
            const uint32_t magic = at<uint32_t>(rd, k);
            if (magic != 0x4E3B9B8E && magic != 0x2718CE5D) continue;
            Key q;
            memcpy(q.round, rd.data() + k + 4, sizeof q.round);
            q.last = rd.data() + k + 244;
            keys[uint32_t(a >> 32)] = q;
        }
        // The tables start with sixteen orders of the numbers 0 to 255, one after the other.
        int run = 0;
        size_t before = 0;
        bool any = false;
        for (size_t o = 0; o + 16 <= rd.size(); o += 16) {
            uint64_t seen[4]{};
            bool good = true;
            for (size_t i = 0; i < 16 && good; ++i) { uint64_t &w = seen[rd[o + i] >> 6], b = 1ull << (rd[o + i] & 63); good = !(w & b); w |= b; }
            run = good ? run + 1 : 0;
            if (run < 256) continue;
            const size_t s = o - 255 * 16;
            if ((any && s - before < 0x1000) || s + 0x5000 > rd.size()) continue;
            bool all = true;
            for (size_t t = 0; t < 16 && all; ++t) {
                uint64_t m[4]{};
                for (size_t i = 0; i < 256; ++i) m[rd[s + t * 256 + i] >> 6] |= 1ull << (rd[s + t * 256 + i] & 63);
                all = m[0] == ~0ull && m[1] == ~0ull && m[2] == ~0ull && m[3] == ~0ull;
            }
            if (all) sets.push_back(uint32_t(s)), before = s, any = true;
        }
        return !keys.empty() && !sets.empty();
    }
};

inline void block(const uint8_t* x, const Key& k, const Tables& ts, bool dec, uint8_t* out) // AES-256 with the game's own order of the tables
{
    uint32_t s[4], n[4];
    for (int w = 0; w < 4; ++w) {
        s[w] = 0;
        for (int i = 0; i < 4; ++i) s[w] = s[w] << 8 | ts.in[(4 * w + i) * 256 + x[4 * w + i]];
        s[w] ^= k.round[w];
    }
    const int mul = dec ? 13 : 5, sign = dec ? 3 : 1;
    for (int r = 0, q = 4; r < 13; ++r, q += 4) {
        for (int c = 0; c < 4; ++c) {
            uint32_t a = k.round[q + c], v;
            for (int i = 0; i < 4; ++i) { memcpy(&v, ts.t + (size_t((4 * c + mul * i) % 16) * 256 + (s[(c + sign * i) % 4] >> (24 - 8 * i) & 255)) * 4, 4); a ^= v; }
            n[c] = a;
        }
        memcpy(s, n, sizeof s);
    }
    for (int i = 0; i < 16; ++i) out[i] = k.last[i * 256 + (s[(i / 4 + sign * (i % 4)) % 4] >> (24 - 8 * (i % 4)) & 255)];
}
inline void cbc(uint8_t* p, size_t n, const Key& k, const Tables& t, const uint8_t* iv)
{
    uint8_t last[16], now[16], o[16];
    memcpy(last, iv, 16);
    for (size_t i = 0; i + 16 <= n; i += 16) {
        memcpy(now, p + i, 16);
        block(now, k, t, true, o);
        for (int j = 0; j < 16; ++j) p[i + j] = o[j] ^ last[j];
        memcpy(last, now, 16);
    }
}
inline void ctr(Bytes& d, const Key& k, const Tables& t, const uint8_t* iv, uint64_t head, uint64_t each, uint64_t skip, uint64_t tail)
{
    const uint64_t n = d.size();
    head = (std::min)(head, n);
    const uint64_t end = (std::max)(n > tail ? n - tail : 0, head);
    auto span = [&](uint64_t a, uint64_t b) {
        for (uint64_t i = a / 16; i * 16 < b; ++i) {
            uint8_t c[16], o[16];
            uint64_t carry = i;
            for (int j = 15; j >= 0; --j) { carry += iv[j]; c[j] = uint8_t(carry); carry >>= 8; }
            block(c, k, t, false, o);
            for (uint64_t q = (std::max)(a, i * 16); q < (std::min)(b, i * 16 + 16); ++q) d[q] ^= o[q - i * 16];
        }
    };
    span(0, head);
    if (each) for (uint64_t p = head; p < end; p += each + skip) span(p, (std::min)(p + each, end));
    span(end, n);
}

constexpr uint64_t NAME = 0x73BCB72DCE74F11F, LOC24 = 0x33F70DFAF2C50989, LOCRSC = 0xBA180AFB232D1B4B, LOC16 = 0x4EAA16DD829995BC, CIPHER = 0x286030A358A789FB, CHUNKS = 0xE0C12D7A5D4884C5;

class Archive {
    std::shared_ptr<File> f;
    Exe* x = nullptr;
    uint64_t base = 0;
    Bytes toc;
    uint32_t n = 0, w = 1;
    struct Col { uint64_t index, step, data; uint32_t size; };
    std::map<uint64_t, Col> cols;
    struct Place { uint64_t off = 0, stored = 0, size = 0; int kind = 0; uint32_t sys = 0; bool resource = false, packed = false; };

    uint64_t word(uint64_t o, uint32_t size) const { uint64_t v = 0; if (o + size <= toc.size()) memcpy(&v, toc.data() + o, size); else v = ~0ull; return v; }
    uint64_t value(uint32_t i, uint64_t col) const // where it stands; 0: none
    {
        const auto c = cols.find(col);
        if (c == cols.end()) return 0;
        const uint64_t v = word(c->second.index + i * c->second.step, w);
        if (v == (1ull << 8 * w) - 1 || v == ~0ull) return 0;
        const uint64_t o = c->second.data + v * c->second.size;
        return o + c->second.size <= toc.size() ? o : 0;
    }
    Place place(uint32_t i) const
    {
        Place p;
        if (const uint64_t v = value(i, LOC24)) {
            const uint64_t a = at<uint64_t>(toc, v), b = at<uint64_t>(toc, v + 8), c = at<uint64_t>(toc, v + 16);
            p.off = (a & ((1ull << 40) - 1)) << 4; p.stored = (b & ((1ull << 40) - 1)) << 4; p.size = c & ((1ull << 44) - 1); p.kind = toc[v + 5]; p.packed = toc[v + 6] != 0;
        } else if (const uint64_t r = value(i, LOCRSC)) {
            const uint32_t a = at<uint32_t>(toc, r), b = at<uint32_t>(toc, r + 4);
            p.sys = a & 0x7FFFFFF0; p.off = uint64_t(at<uint32_t>(toc, r + 12)) << 4; p.stored = uint64_t(at<uint32_t>(toc, r + 8)) << 4;
            p.size = uint64_t(b & ~15u) + p.sys; p.kind = toc[r + 16]; p.packed = toc[r + 17] != 0; p.resource = true;
        } else if (const uint64_t s = value(i, LOC16)) {
            p.off = uint64_t(at<uint32_t>(toc, s + 4)) << 4; p.stored = uint64_t(at<uint32_t>(toc, s)) << 4; p.size = at<uint64_t>(toc, s + 8) & ((1ull << 48) - 1); p.kind = toc[s + 14]; p.packed = toc[s + 15] != 0;
        } else p.kind = -1;
        return p;
    }
    int64_t find(uint64_t name, int kind) const
    {
        for (uint32_t i = 0; i < n; ++i) if (const uint64_t o = value(i, NAME); o && at<uint64_t>(toc, o) == name && place(i).kind == kind) return i;
        return -1;
    }
    bool settle(int kind, const Key& key, const uint8_t* first) const // which tables, and what the first block is mixed with: its plain text has a known shape
    {
        for (size_t s = 0; s < x->sets.size(); ++s) {
            uint8_t d[16];
            block(first, key, x->set(int(s)), true, d);
            for (size_t o = 0; o + 16 <= x->rd.size(); o += 16) {
                const uint8_t* r = x->rd.data() + o;
                uint8_t p[16];
                for (int j = 0; j < 16; ++j) p[j] = r[j] ^ d[j];
                if (p[1] || p[2] || p[3] || p[4] || p[5] || p[6] || p[7] || p[9] || p[10] || p[11] || p[14] || p[15] || !p[0] || p[0] > 32 || !p[8] || p[8] > 32 || p[13] > 15 || p[12] & 7) continue;
                if (x->dec < 0) x->dec = int(s);
                memcpy(x->iv[kind].data(), r, 16);
                return true;
            }
        }
        return false;
    }
    bool unpack(const Bytes& raw, uint64_t ch, uint64_t size, bool packed, Bytes& out) const
    {
        out.clear();
        if (!ch) {
            if (packed) return inflate_raw(raw.data(), raw.size(), out);
            out.assign(raw.begin(), raw.begin() + ptrdiff_t((std::min)(uint64_t(raw.size()), size)));
            return true;
        }
        out.reserve(size_t(size));
        const uint32_t rel = at<uint32_t>(toc, ch), many = at<uint16_t>(toc, ch + 4);
        const int form = ch + 7 < toc.size() ? toc[ch + 7] : 0;
        uint64_t pos = 0;
        for (uint32_t i = 0; i < many; ++i) {
            const uint64_t d = at<uint64_t>(toc, ch + rel + i * 8ull);
            uint64_t pad, st, sz, cod;
            if (form == 2) { pad = d >> 58 & 15; st = (d >> 28 & 0xFFFFFF0) - pad; sz = (d & 0xFFFFFF) << 4; cod = d >> 62; }
            else if (form == 3) { st = 0x10000 - (d >> 16 & 0xFFFF); pad = d >> 16 & 15; sz = 0x10000 - (d & 0xFFFF); cod = d >> 60 & 3; }
            else { pad = d >> 52 & 15; st = (d >> 24 & 0xFFFFFF0) - pad; sz = d & 0xFFFFFFF; cod = d >> 56 & 3; }
            if (st > raw.size() || pos > raw.size() - st) return false;
            if (cod == 3) { if (!oyun_deseni::inflate_zlib(raw.data() + pos, size_t(st), out)) return false; }
            else out.insert(out.end(), raw.begin() + ptrdiff_t(pos), raw.begin() + ptrdiff_t(pos + (std::min)(st, sz)));
            pos += st + pad;
        }
        return true;
    }

public:
    bool open(std::shared_ptr<File> file, Exe& exe, uint64_t from = 0)
    {
        f = std::move(file); x = &exe; base = from;
        Bytes h(0x40);
        if (!f->read(base, h.data(), h.size()) || memcmp(h.data(), "9FPR", 4)) return false;
        const uint32_t total = at<uint32_t>(h, 4), tocend = at<uint32_t>(h, 8), na = at<uint16_t>(h, 0x1A), body = at<uint32_t>(h, 0x1C), nc = at<uint16_t>(h, 0x20), nt = at<uint16_t>(h, 0x22), rest = at<uint32_t>(h, 0x30);
        n = at<uint32_t>(h, 0x24); w = h[0x2C];
        const int ciph = h[0x2E];
        if (total < 0x40 || total > 512u << 20 || tocend > total || nt > nc || (w != 1 && w != 2 && w != 4)) return false;
        toc.resize(total);
        if (!f->read(base, toc.data(), total)) return false;
        const uint64_t aend = (0x40ull + na * 8 + 15) & ~15ull, stop = aend + body - rest;
        if (stop < 0x40 || stop > tocend) return false;
        if (ciph) {
            const int kind = ciph >> 1;
            const auto key = x->keys.find(kind == 4 ? 0x10000001u : 1u);
            if (key == x->keys.end() || (!x->iv.count(kind) && !settle(kind, key->second, toc.data() + 0x40))) return false;
            cbc(toc.data() + 0x40, size_t(stop - 0x40), key->second, x->set(x->dec), x->iv[kind].data());
        }
        for (uint32_t i = 0; i < na; ++i) {
            const uint64_t o = 0x40ull + i * 8;
            if (at<uint16_t>(toc, o) != 1) continue;
            const uint64_t c = aend + at<uint32_t>(toc, o + 4);
            const auto key = x->keys.find(at<uint32_t>(toc, c));
            if (key == x->keys.end() || x->dec < 0 || c + 22 > toc.size()) return false;
            uint8_t iv[16];
            memcpy(iv, toc.data() + c + 6, 16);
            cbc(toc.data() + stop, size_t(tocend - stop), key->second, x->set(x->dec), iv);
            cbc(toc.data() + tocend, size_t(total - tocend), key->second, x->set(x->dec), iv);
            break;
        }
        const uint64_t c = (aend + body + 15) & ~15ull, d = (c + nc * 24ull + w - 1) & ~uint64_t(w - 1);
        const uint32_t nm = nc - nt;
        const uint64_t e = (d + uint64_t(n) * nm * w + 7) & ~7ull, et = (tocend + uint64_t(n) * nt * w + 7) & ~7ull;
        for (uint32_t i = 0; i < nc; ++i) {
            const uint64_t o = c + i * 24ull;
            const bool late = i >= nm;
            cols[at<uint64_t>(toc, o)] = {late ? tocend + (i - nm) * uint64_t(w) : d + i * uint64_t(w), uint64_t(late ? nt : nm) * w, (late ? et : e) + at<uint32_t>(toc, o + 12), at<uint16_t>(toc, o + 16)};
        }
        return cols.count(NAME) != 0;
    }
    bool sub(uint64_t name, Archive& out) const { const int64_t i = find(name, 0); return i >= 0 && out.open(f, *x, base + place(uint32_t(i)).off); }
    // The entry, unpacked; sys: how much of it is the first of the two blocks of a resource
    bool read(uint64_t name, int kind, Bytes& out, uint32_t& sys) const
    {
        const int64_t i = find(name, kind);
        if (i < 0) return false;
        const Place p = place(uint32_t(i));
        if (p.stored > 512ull << 20 || p.stored < 16) return false;
        Bytes raw(size_t(p.stored));
        if (!f->read(base + p.off, raw.data(), raw.size())) return false;
        if (p.resource) raw.erase(raw.begin(), raw.begin() + 16);
        sys = p.sys;
        const uint64_t cv = value(uint32_t(i), CIPHER), ch = value(uint32_t(i), CHUNKS);
        if (!cv) return unpack(raw, ch, p.size, p.packed, out) && out.size() == p.size;
        const auto key = x->keys.find(at<uint32_t>(toc, cv));
        if (key == x->keys.end()) return false;
        for (int s = 0; s < int(x->sets.size()); ++s) {
            if (x->enc >= 0 && s != x->enc) continue;
            Bytes b = raw;
            ctr(b, key->second, x->set(s), toc.data() + cv + 6, at<uint64_t>(toc, cv + 0x18), at<uint64_t>(toc, cv + 0x20), at<uint64_t>(toc, cv + 0x28), at<uint64_t>(toc, cv + 0x30));
            if (unpack(b, ch, p.size, p.packed, out) && out.size() == p.size) { x->enc = s; return true; }
        }
        return false;
    }
};
} // namespace rpf
