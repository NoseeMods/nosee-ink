// Nosee Ink: undresses the player down to the game's own underwear for a tattoo and dresses them again afterwards.
// What was worn is written to a file first, so it also comes back after a crash.
#pragma once
#include "oyun.h"
#include "dovme_kategorileri.h"
#include <algorithm>

namespace giysi {

struct Item { uint32_t hash, state; bool operator==(const Item&) const = default; };
using Outfit = std::vector<Item>;

// Taken off. Hair, beard and make-up stay; the own underwear and swimwear make place for the pieces of the game that
// cover the least skin: a string bikini for Lucia, a thong for Jason, by the area of their meshes.
constexpr uint32_t kOff[] = {
    joaat("tshirts"), joaat("tanktops"), joaat("shirts"), joaat("jackets"), joaat("hoodies"), joaat("sweatshirts"), joaat("dress"),
    joaat("pants"), joaat("shorts"), joaat("skirts"), joaat("hats"), joaat("shoes"), joaat("boots"), joaat("socks"), joaat("gloves"),
    joaat("gilets"), joaat("vests"), joaat("bagstraps"), joaat("backpacks"), joaat("helmets"), joaat("masks"), joaat("wraps"),
    joaat("bandanas"), joaat("shades"), joaat("specs"), joaat("goggles"), joaat("headphones"), joaat("fullbody"), joaat("costume"),
    joaat("bodysuit"), joaat("basetops"), joaat("basebottoms"), joaat("necklaces"), joaat("watches"), joaat("bracelets"),
    joaat("beltattachments"), joaat("aprons"), joaat("cape"), joaat("neckwear")};
static_assert(joaat("tshirts") == 0xb7174333 && joaat("shoes") == 0xd7c6badd && joaat("fullbody") == 0xac82ad6b);
constexpr uint32_t kBras = joaat("bras"), kUndies = joaat("undies"), kSwim = joaat("swimsuit");
static_assert(kBras == 0xa997270c && kUndies == 0x768bc00a && kSwim == 0x1fa32872);
constexpr uint32_t kPlain = 0x44e21c90, kStockBra = 0xb257723e, kStockUndies[2] = {0x6a65df4b, 0x6d0bf389};

inline uint32_t category_of(uint32_t h)
{
    Lock lock(D_CATLOCK);
    uintptr_t p = 0, dense = 0, groups = 0;
    uint32_t n = 0, ng = 0;
    uint8_t ready = 0;
    if (!lock.held || !rd(g_base + D_CATALOG, p) || !p || !rd(p + 0x0C, n) || !rd(p + 0x10, dense) || !rd(p + 0x18, ng) ||
        !rd(p + 0x20, groups) || !rd(p + 0x28, ready) || ready != 1 || !ng || (ng & (ng - 1)) || n > 1000000) return 0;
    for (uint32_t i = 0; i < ng && i < 64; ++i) {
        uint8_t g[0xD0];
        if (!rd(groups + size_t(((h >> 7) + i) & (ng - 1)) * 0xD0, g)) return 0;
        bool gap = false;
        for (int k = 0; k < 16; ++k) {
            if (g[k] >= 0x80) gap = true;
            else if (g[k] == (h & 0x7F) && get<uint32_t>(g, size_t(0x10 + k * 12)) == h) {
                const uint32_t at = get<uint32_t>(g, size_t(0x14 + k * 12));
                uint32_t c = 0;
                return at < n && rd(dense + size_t(at) * 0x58 + 24, c) ? c : 0;
            }
        }
        if (gap) return 0;
    }
    return 0;
}

inline Outfit undressed(const Outfit& worn, const std::vector<uint32_t>& cats, int side)
{
    Outfit o;
    for (size_t i = 0; i < worn.size(); ++i) {
        const uint32_t c = cats[i];
        if (std::find(std::begin(kOff), std::end(kOff), c) != std::end(kOff)) continue;
        if (c == kBras || c == kUndies || c == kSwim) continue;
        o.push_back(worn[i]);
    }
    if (side == 1) o.push_back({kStockBra, kPlain});
    o.push_back({kStockUndies[side], kPlain});
    return o;
}

inline constexpr uint32_t kNone = 0xFFFFFFFF;
inline bool valid(uint32_t c) { return (c & 0xFFFF) != 0xFFFF; }
inline void release(uint32_t& c) { if (valid(c)) Call(0x8D7FC24751107432, {c}); c = kNone; }
inline uint32_t fresh() { return Call(0xF3C87E2F9F2FF6B1).u32(kNone); }

inline uintptr_t seh_entry(uint32_t c)
{
    __try { return game<uintptr_t (*)(uint32_t)>(S_OUTFIT)(c); } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
inline int seh_request(uint32_t c)
{
    uint64_t done[4]{}, failed[4]{};
    __try { return game<uint8_t (*)(uint32_t, int32_t, const uint64_t*, const uint64_t*)>(S_REQUEST)(c, 6, done, failed) ? 1 : 0; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
inline bool items_of(uint32_t c, Outfit& out)
{
    Lock lock(D_OUTFITLOCK);
    const uintptr_t e = lock.held ? seh_entry(c) : 0;
    uint32_t n = 0;
    uintptr_t at = 0;
    if (!e || !rd(e + 76, n) || !rd(e + 80, at) || !n || n >= 256 || !at) return false;
    out.resize(n);
    return rd(at, out.data(), n * sizeof(Item));
}
inline bool worn_by(const Ped& p, Outfit& out)
{
    uint32_t c = fresh();
    const bool ok = valid(c) && Call(0xB50C7619AE6B8700, {p.lo, p.hi, c}).yes() && items_of(c, out);
    release(c);
    return ok;
}

struct Job {
    bool on = false;
    Ped ped;
    uint32_t coll = kNone;
    uint64_t id[2]{};
    double t = 0;
    bool dress = false; // the player's own clothes, at the end
};
inline Job g_job;
inline Outfit g_worn[2], g_bare[2]; // worn before; and what was put on instead. Empty: nothing to give back

inline void stop() { release(g_job.coll); g_job.on = false; }
inline bool put_on(const Ped& p, const Outfit& o, bool dress = false)
{
    stop();
    g_job.dress = dress;
    g_job.coll = fresh();
    if (!valid(g_job.coll)) return false;
    for (const Item& i : o) Call(0x702229C7017811F7, {g_job.coll, uint64_t(i.state) << 32 | i.hash});
    const int r = seh_request(g_job.coll);
    Call id(0xAFA09F8BEEEE7FB7, {g_job.coll});
    if (r != 1 || !id.ok || id.c.return_count < 2) {
        logf("kiyafet istegi olmadi (%d)", r);
        stop();
        return false;
    }
    g_job.id[0] = id.c.returns[0];
    g_job.id[1] = id.c.returns[1] & 0xFFFFFFFF;
    g_job.ped = p;
    g_job.t = 0;
    g_job.on = true;
    return true;
}
enum Step { IDLE, BUSY, DONE, FAILED };
inline Step step(double dt)
{
    if (!g_job.on) return IDLE;
    g_job.t += dt;
    if (!(subject() == g_job.ped) || g_job.t > 12) return stop(), FAILED;
    if (!quiet() || !Call(0xFCB8DFE9665755DB, {g_job.id[0], g_job.id[1]}).yes()) return BUSY;
    const bool ok = Call(0x33E80177B03DA5B6, {g_job.ped.lo, g_job.ped.hi, g_job.id[0], g_job.id[1], 0}).yes();
    logf("kiyafet giydirildi: %d, %.0f ms", ok, g_job.t * 1000);
    stop();
    return ok ? DONE : FAILED;
}

inline std::string file() { return g_dir + "kiyafet_yedegi.txt"; }
inline bool store()
{
    if (g_worn[0].empty() && g_worn[1].empty()) return DeleteFileA(file().c_str()), true;
    FILE* f = fopen(file().c_str(), "wb");
    if (!f) return false;
    for (int s = 0; s < 2; ++s) {
        for (const Item& i : g_worn[s]) fprintf(f, "%d w %08x %08x\n", s, i.hash, i.state);
        for (const Item& i : g_bare[s]) fprintf(f, "%d b %08x %08x\n", s, i.hash, i.state);
    }
    const bool ok = !ferror(f);
    return !fclose(f) && ok;
}
inline void recall()
{
    FILE* f = fopen(file().c_str(), "rb");
    if (!f) return;
    int s; char k; Item i;
    while (fscanf(f, "%d %c %x %x", &s, &k, &i.hash, &i.state) == 4)
        if (s == 0 || s == 1) (k == 'w' ? g_worn : g_bare)[s].push_back(i);
    fclose(f);
}
inline bool same(Outfit a, Outfit b)
{
    auto less = [](const Item& x, const Item& y) { return x.hash < y.hash; };
    std::sort(a.begin(), a.end(), less);
    std::sort(b.begin(), b.end(), less);
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const Item& x, const Item& y) { return x.hash == y.hash; });
}

inline Outfit g_other;          // what was on before a change of the hair: that is still worn when the game refuses
// Is what we dressed the player in still on? The game may add or drop a piece of its own meanwhile (seen in the game: the
// clothes did not come back), so our plain underwear tells, unless the player's own outfit has the same.
inline bool undressed_still(const Outfit& now, int side)
{
    if (same(now, g_bare[side]) || same(now, g_other)) return true;
    auto has = [](const Outfit& o, uint32_t h) { return std::any_of(o.begin(), o.end(), [h](const Item& i) { return i.hash == h; }); };
    std::string s;
    for (const Item& i : now) if (!has(g_bare[side], i.hash)) { char b[16]; snprintf(b, sizeof b, " +%08x", i.hash); s += b; }
    for (const Item& i : g_bare[side]) if (!has(now, i.hash)) { char b[16]; snprintf(b, sizeof b, " -%08x", i.hash); s += b; }
    const bool still = has(now, kStockUndies[side]) && !has(g_worn[side], kStockUndies[side]);
    logf("giydirdigimizden farkli (%s):%s", still ? "yine de soyunuk" : "baska kiyafet", s.substr(0, 400).c_str());
    return still;
}

// --- the game's own tattoos: they are worn like clothes, each in a wardrobe category of its own part of the body ---

// Taken off with "erase". Kept in a file, so that they can also be brought back.
inline Outfit g_erased[2];
inline std::string erased_file() { return g_dir + "oyun_dovmeleri_yedegi.txt"; }
inline bool is_tattoo(uint32_t category) { return std::binary_search(std::begin(kTattooCats), std::end(kTattooCats), category); }
inline const char* where_of(uint32_t category)
{
    for (const auto& p : kTattooPlaces) if (p.category == category) return p.where;
    return "";
}
struct Own { uint32_t hash; const char* where; };
inline std::vector<Own> g_own; // the game's tattoos on the player, looked at when the session began
inline bool holds(const Outfit& o, uint32_t h) { return std::any_of(o.begin(), o.end(), [h](const Item& i) { return i.hash == h; }); }

inline bool (*g_keep_all)() = nullptr; // writes these two lists together with the tattoos, for the save the player is in
inline bool write_erased()
{
    const std::string tmp = erased_file() + ".yeni";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return false;
    for (int s = 0; s < 2; ++s)
        for (const Item& i : g_erased[s]) fprintf(f, "%d %08x %08x\n", s, i.hash, i.state);
    const bool ok = !ferror(f);
    return !fclose(f) && ok && MoveFileExA(tmp.c_str(), erased_file().c_str(), MOVEFILE_REPLACE_EXISTING);
}
inline bool store_erased() { return g_keep_all ? g_keep_all() : write_erased(); }
inline void recall_erased()
{
    FILE* f = fopen(erased_file().c_str(), "rb");
    if (!f) return;
    int s; Item i;
    while (fscanf(f, "%d %x %x", &s, &i.hash, &i.state) == 3)
        if ((s == 0 || s == 1) && !holds(g_erased[s], i.hash)) g_erased[s].push_back(i);
    fclose(f);
}

// The game keeps several outfits of each character, by name, and writes them into the save. It dresses the character
// from them, so a tattoo is only gone when it is out of these too. They are changed with the game's own functions.
constexpr uint32_t kPeople[2] = {joaat("player_jason"), joaat("player_lucia")};
static_assert(kPeople[0] == 0x072B3FF4 && kPeople[1] == 0xD058819F);
struct Saved { uint32_t name, coll; };
inline std::vector<Saved> saved_outfits(int side)
{
    std::vector<Saved> out;
    uintptr_t people = 0, list = 0;
    uint16_t n = 0, k = 0;
    if (!rd(g_base + D_PEOPLE, people) || !people || !rd(g_base + D_PEOPLE + 8, n)) return out;
    for (uint32_t i = 0; i < n && i < 512; ++i) {
        const uintptr_t at = people + i * 0x948ull;
        uint32_t who = 0;
        if (!rd(at, who)) return out;
        if (who != kPeople[side]) continue;
        if (!rd(at + 0x10, list) || !list || !rd(at + 0x18, k) || k > 256) return out;
        for (uint32_t j = 0; j < k; ++j) {
            Saved s{};
            if (rd(list + j * 16ull, s) && s.name && valid(s.coll)) out.push_back(s);
        }
        break;
    }
    return out;
}
struct Page { uint32_t name; Item item; }; // which of them a tattoo was taken out of
inline std::vector<Page> g_pages[2];
inline std::string pages_file() { return g_dir + "oyun_dovmeleri_kayit.txt"; }
inline bool write_pages()
{
    const std::string tmp = pages_file() + ".yeni";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return false;
    for (int s = 0; s < 2; ++s)
        for (const Page& p : g_pages[s]) fprintf(f, "%d %08x %08x %08x\n", s, p.name, p.item.hash, p.item.state);
    const bool ok = !ferror(f);
    return !fclose(f) && ok && MoveFileExA(tmp.c_str(), pages_file().c_str(), MOVEFILE_REPLACE_EXISTING);
}
inline bool store_pages() { return g_keep_all ? g_keep_all() : write_pages(); }
inline void recall_pages()
{
    FILE* f = fopen(pages_file().c_str(), "rb");
    if (!f) return;
    int s; Page p;
    while (fscanf(f, "%d %x %x %x", &s, &p.name, &p.item.hash, &p.item.state) == 4)
        if (s == 0 || s == 1) g_pages[s].push_back(p);
    fclose(f);
}
// Takes the erased tattoos out of the saved outfits. Returns how many places they were in.
inline int out_of_save(int side)
{
    const std::vector<Saved> all = saved_outfits(side);
    if (all.empty()) return logf("kayitli kiyafet bulunamadi"), 0;
    std::vector<Page> found;
    Outfit o;
    for (const Saved& s : all) if (items_of(s.coll, o))
        for (const Item& i : o) if (holds(g_erased[side], i.hash)) found.push_back({s.name, i});
    if (found.empty()) return 0;
    const auto before = g_pages[side];
    for (const Page& p : found) {
        std::erase_if(g_pages[side], [&](const Page& q) { return q.name == p.name && q.item.hash == p.item.hash; });
        g_pages[side].push_back(p);
    }
    if (!store_pages()) return g_pages[side] = before, logf("kayit yedegi yazilamadi, kayda dokunulmadi"), 0;
    int left = 0;
    for (const Page& p : found) for (const Saved& s : all)
        if (s.name == p.name) Call(0x015459341C6A1F83, {s.coll, p.item.hash}); // _REMOVE_OUTFIT_COLLECTION_ITEM
    for (const Saved& s : all) if (items_of(s.coll, o)) left += int(std::count_if(o.begin(), o.end(), [side](const Item& i) { return holds(g_erased[side], i.hash); }));
    logf("oyun kaydindan cikarildi: %zu kiyafette %zu dovme, kalan %d", all.size(), found.size(), left);
    return int(found.size());
}
inline void into_save(int side, uint32_t hash) // back into the outfits it was in
{
    const std::vector<Saved> all = saved_outfits(side);
    for (const Page& p : g_pages[side]) if (p.item.hash == hash) for (const Saved& s : all)
        if (s.name == p.name) Call(0x702229C7017811F7, {s.coll, uint64_t(p.item.state) << 32 | hash});
}
// One that is worn and in the save again was got anew in a studio of the game: it is no longer ours. Seen twice, a few
// seconds apart. Many at once are no visit to a studio but an older save that was loaded: true, take them off.
inline bool forget_new_ones(const Ped& p, int side)
{
    static std::vector<uint32_t> before;
    std::vector<uint32_t> now;
    Outfit o, worn;
    if (!worn_by(p, worn)) return false;
    for (const Saved& s : saved_outfits(side)) if (items_of(s.coll, o))
        for (const Item& i : g_erased[side]) if (holds(o, i.hash) && holds(worn, i.hash) && std::find(now.begin(), now.end(), i.hash) == now.end()) now.push_back(i.hash);
    if (now.size() > 3) return before.clear(), true;
    const size_t n = std::erase_if(g_erased[side], [&](const Item& i) {
        return std::find(now.begin(), now.end(), i.hash) != now.end() && std::find(before.begin(), before.end(), i.hash) != before.end(); });
    before = now;
    if (n && store_erased()) logf("silinen %zu dovme oyunda yeniden yaptirilmis, birakildi", n);
    return false;
}

inline size_t without_erased(Outfit& o, int side) { return std::erase_if(o, [side](const Item& i) { return holds(g_erased[side], i.hash); }); }

// Undress. False: not possible right now.
inline bool strip(const Ped& p, int side)
{
    Outfit worn;
    if (!quiet() || !worn_by(p, worn)) return false;
    without_erased(worn, side);
    if (g_worn[side].empty() || !same(worn, g_bare[side])) g_worn[side] = worn; // else still undressed from last time
    without_erased(g_worn[side], side);
    std::vector<uint32_t> cats;
    std::string s;
    for (const Item& i : worn) {
        cats.push_back(category_of(i.hash));
        char b[32];
        snprintf(b, sizeof b, " %08x:%08x", i.hash, cats.back());
        s += b;
    }
    for (size_t at = 0; at < s.size(); at += 486) logf("uzerindekiler (%zu):%s", worn.size(), s.substr(at, 486).c_str());
    if (std::count(cats.begin(), cats.end(), 0u) == ptrdiff_t(cats.size())) return false; // the wardrobe is not loaded yet
    g_own.clear();
    for (size_t i = 0; i < worn.size(); ++i) if (is_tattoo(cats[i])) g_own.push_back({worn[i].hash, where_of(cats[i])});
    g_bare[side] = undressed(worn, cats, side);
    if (!store()) { // without the note a crash would leave the player undressed
        logf("kiyafet yedegi yazilamadi, soyma yapilmadi");
        g_worn[side].clear();
        return false;
    }
    return put_on(p, g_bare[side]);
}

// Hides the hair, or shows it again, while undressed.
constexpr uint32_t kHair = joaat("hair");
static_assert(kHair == 0x864b03ae);
inline bool g_hairless = false;
enum Hair { HAIR_OFF, HAIR_ON, HAIR_NONE, HAIR_LATER };
inline Hair change_hair(const Ped& p, int side)
{
    Outfit worn;
    if (g_job.on || g_worn[side].empty() || !quiet() || !worn_by(p, worn)) return HAIR_LATER;
    const Outfit before = worn;
    const bool had = std::erase_if(worn, [](const Item& i) { return category_of(i.hash) == kHair; }) > 0;
    if (!had) for (const Item& i : g_worn[side]) if (category_of(i.hash) == kHair) worn.push_back(i);
    if (same(worn, before)) return HAIR_NONE;
    const Outfit bare = g_bare[side];
    g_bare[side] = worn;
    if (!store() || !put_on(p, worn)) {
        g_bare[side] = bare;
        store();
        return HAIR_LATER;
    }
    g_other = before;
    g_hairless = had;
    return had ? HAIR_OFF : HAIR_ON;
}

enum Change { STARTED, NOTHING, NOT_NOW, NO_FILE };
// How many of the game's tattoos are worn; -1: not known right now.
inline int count_tattoos(const Ped& p, Outfit& worn, std::vector<uint32_t>& cats)
{
    worn.clear();
    cats.clear();
    if (!quiet() || !worn_by(p, worn)) return -1;
    int n = 0;
    size_t unknown = 0;
    for (const Item& i : worn) {
        cats.push_back(category_of(i.hash));
        n += is_tattoo(cats.back());
        unknown += !cats.back();
    }
    return unknown == worn.size() ? -1 : n; // no category at all: the wardrobe is not loaded yet
}
inline Change erase_tattoos(const Ped& p, int side)
{
    Outfit worn, rest;
    std::vector<uint32_t> cats;
    const int n = count_tattoos(p, worn, cats);
    if (n < 0) return NOT_NOW;
    std::string s;
    const Outfit before = g_erased[side];
    for (size_t i = 0; i < worn.size(); ++i) {
        char b[32];
        snprintf(b, sizeof b, " %08x:%08x%s", worn[i].hash, cats[i], is_tattoo(cats[i]) ? "*" : "");
        s += b;
        if (!is_tattoo(cats[i])) rest.push_back(worn[i]);
        else if (!holds(g_erased[side], worn[i].hash)) g_erased[side].push_back(worn[i]);
    }
    for (size_t at = 0; at < s.size(); at += 480) logf("oyun dovmeleri (* silinecek):%s", s.substr(at, 480).c_str());
    if (!n) return NOTHING;
    if (!store_erased()) return g_erased[side] = before, NO_FILE;
    out_of_save(side);
    return put_on(p, rest) ? STARTED : NOT_NOW;
}
inline Change return_tattoos(const Ped& p, int side)
{
    Outfit worn;
    std::vector<uint32_t> cats;
    if (g_erased[side].empty()) return NOTHING;
    if (count_tattoos(p, worn, cats) < 0) return NOT_NOW;
    size_t added = 0;
    for (const Item& i : g_erased[side]) {
        const uint32_t c = category_of(i.hash); // a part of the body that has a newer tattoo keeps that one
        if (!c || std::find(cats.begin(), cats.end(), c) != cats.end()) continue;
        worn.push_back(i);
        cats.push_back(c);
        into_save(side, i.hash);
        ++added;
    }
    return !added ? NOTHING : put_on(p, worn) ? STARTED : NOT_NOW;
}
// Right after a save was loaded: it may be from before the tattoos were erased.
inline bool keep_erased(const Ped& p, int side)
{
    Outfit worn;
    if (g_erased[side].empty() || g_job.on || !quiet() || !worn_by(p, worn)) return false;
    const int saved = out_of_save(side);
    const size_t n = without_erased(worn, side);
    if (n) logf("silinen %zu dovme yine giyili (kayitta %d): cikariliyor", n, saved);
    return n && !worn.empty() && put_on(p, worn);
}
// Erases a single one, also while undressed for a tattoo.
inline Change erase_one(const Ped& p, int side, uint32_t hash)
{
    Outfit worn;
    if (g_job.on || !quiet() || !worn_by(p, worn)) return NOT_NOW;
    const auto it = std::find_if(worn.begin(), worn.end(), [hash](const Item& i) { return i.hash == hash; });
    if (it == worn.end() || !is_tattoo(category_of(hash))) return NOTHING;
    const Outfit before = g_erased[side];
    if (!holds(before, hash)) g_erased[side].push_back(*it);
    if (!store_erased()) return g_erased[side] = before, NO_FILE;
    out_of_save(side);
    worn.erase(it);
    std::erase_if(g_own, [hash](const Own& o) { return o.hash == hash; });
    if (!g_worn[side].empty()) {
        without_erased(g_worn[side], side);
        without_erased(g_bare[side], side);
        store();
    }
    return put_on(p, worn) ? STARTED : NOT_NOW;
}
// After a change; what was brought back is forgotten. Returns the number still worn, -1: not known yet.
inline int after_change(const Ped& p, int side, bool brought_back)
{
    Outfit worn;
    std::vector<uint32_t> cats;
    const int n = count_tattoos(p, worn, cats);
    if (n < 0) return n;
    if (brought_back && std::erase_if(g_erased[side], [&](const Item& i) { return holds(worn, i.hash); })) store_erased();
    return n;
}

} // namespace giysi
