// Nosee Ink: tattoos anywhere on the body of Jason and Lucia (GTA VI 1.0.2.1, VISE 0.6 plugin).
// This file is the session: entering and leaving, the tattoo being placed, the camera, saving. scripts\nosee_ink.luau
// draws the panel, reads the keys and moves the game's camera; both talk over the VISE event bus:
//   script -> plugin  "nosee_ink:cmd"    {act = hello | enter | exit | pick (n) | move | ok | flip | back | undo | clear | erase_game | return_game | folder (the player's own pictures) |
//                                          swap (n: another design in the same place) | part (d: 1 or -1, the next or the last part of the body) | near (in the panel: the body from close by or whole) |
//                                          view (the camera comes back from the player) | look (n: that tattoo, -1: the body) |
//                                          edit (n, v: that tattoo is taken up again) | drop (n, v: that tattoo is removed) | drop_game (h)}
//                                          move: x y rot grow zoom fade = keys held for long, with an s in front = single steps, fast, menu = 1 while it is open
//   plugin -> script  "nosee_ink:state"  {mode, side, count, erased, note, designs}   when something changed
//   plugin -> script  "nosee_ink:mine" and "nosee_ink:designs"   {v, i, of, text}   the tattoos on the body and the designs, see send_list
//   plugin -> script  "nosee_ink:user"   {v, i, of, text}   the player's own designs, see send_user
//   plugin -> script  "nosee_ink:cam"    {p, f, u, size, ang, ink, bad, flip, free, n, dist, hair, edit, part, price, need}   every frame while tattooing, in the ped's own space
//   plugin -> script  "nosee_ink:kit"    {m, b, prices, partner}   what the player owns: the machine, the uses left in each bottle; see send_kit
//   plugin -> script  "nosee_ink:pay"    {sum, what}   something was bought and is in the list: the script takes the money
//   plugin -> script  "nosee_ink:art" {n, back, c}   the drawing on the skin: strokes, strokes taken back, the colour picked
//   plugin -> script  "nosee_ink:wet" {t}            what was just drawn and is not on the skin yet: "x y radius colour ..."
//   plugin -> script  "nosee_ink:inks"   {inks}   while placing: the inks of the design, see send_inks; "tint" (n, c) changes one
//   plugin -> script  "nosee_ink:keys"   {m, p, l, r, d, x, y, w}   every frame while tattooing: our keys as bits: held, pressed, held for long, pressed or repeating (tuslar.h);
//                                          the device used last; in the panel how far the mouse and its wheel went
#include "deri.h"
#include "giysi.h"
#include "girdiler.h"
#include "poz.h"
#include "tuslar.h"
#include "yol.h"
#include "fare.h"
#include "kullanici.h"
#include "oyun_deseni.h"
#include "boya.h"
#include "atolye.h"
#include "cizim.h"
#include "mercek.h"
#include "isaret.h"
#include "vicehook.h"
#include "beden.h"
#include "kurulum.h"
#include <filesystem>
#include <fstream>
#include <tuple>
#include <deque>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>

namespace {
using namespace yer;

constexpr const char* kVersion = "0.3.10.4";
constexpr float kFrame = 1024.f / 976.f; // the picture has an empty border inside its texture
constexpr float kWhole = 2.9f;           // metres to the camera that shows the whole body
constexpr float kOpacity = 0.95f;        // of a new tattoo; most of the game's own have this

struct Design { std::string name, title, group; uint64_t texture; float ratio; std::shared_ptr<tuval::Mask> mask; bool user = false; std::shared_ptr<oyun_deseni::Recipe> game; boya::Inks inks; std::shared_ptr<const cizim::Ops> drawn = nullptr; }; // drawn: made by the player on the skin, see cizim.h; inks: found together with the mask; mask: read when first needed; user: made of the player's own picture; game: a tattoo of the game, read from its files
struct Tattoo {
    int design = 0;
    Spot at;
    float size = 0.16f, opacity = kOpacity;
    int flip = 0; // the picture is mirrored, left to right
    int wrap = 0; // on an arm or a leg: once round it, end to end
    float wide = 0, tall = 0; // -1 to 1: half to twice as wide or as long as the design is
    uint32_t hide = 0; // parts of the body it is not shown on: a bit for each of kParts
    boya::Tint tint{}; // other colours for the inks of the design
};
enum Mode { OFF, PANEL, PLACE, DRAW };

std::vector<Design> g_designs;
std::vector<Tattoo> g_done[2];
Mesh g_body[2];
Tattoo g_new;
float g_lost = 0;      // how much of the one being placed found no skin
uint32_t g_change[2]{};  // counts the changes to g_done
Mode g_mode = OFF;
int g_side = -1;
bool g_dead = false, g_mounted = false, g_models = false, g_dirty = false, g_tell = true, g_hello = false, g_dress = false, g_faced = false;
double g_retry = 0, g_since_input = 9, g_hold = 0, g_log_in = 0, g_wait = 0;
float g_angle = 0;
enum Work { NONE, ERASE, RETURN };
double g_keep = 0;    // seconds until we look whether the game has put erased tattoos on again
double g_fresh = 60;  // seconds left in which the player may still be dressed from a save that was just loaded
Work g_work = NONE;   // the game's own tattoos are being taken off or put back
HMODULE g_self = nullptr;
bool g_menu = false; // the Nosee Mod Menu is open
double g_check = 0;   // then: seconds until the result is looked at
std::string g_note = "";
poz::Frame g_frame;
// The T is only followed roughly (to_ped is up to 3 cm off at shoulders and thighs): enough to place a tattoo, but a line
// has to be under the pointer. So while drawing the body is held in its rest pose, where nothing has to be guessed.
bool posed_now() { return g_mode != DRAW && poz::g_known.load(std::memory_order_acquire); }
struct { float x = 0, y = 0, rot = 0, grow = 0, zoom = 0, fade = 0, wide = 0, tall = 0; bool fast = false; } g_in; // keys held for long
struct { float x = 0, y = 0, rot = 0, grow = 0, zoom = 0, fade = 0, wide = 0, tall = 0; } g_step;                      // single presses: one step each
struct { float wide = 0, tall = 0; } g_pull; // which end moves when it is stretched. 0: both, 1: only the right or the upper one, -1: only the left or the lower one
struct { V3 p, look, up{0, 0, 1}, n{0, 1, 0}, cup{0, 0, 1}, out, focus; float dist = 0.9f; bool set = false, free = false, rest = false; float yaw = 0, pitch = 0, wait = 0; } g_cam;
struct { float x = 0, y = 0, wheel = 0; } g_slide, g_point; // the mouse since it was last used: on the skin, and on the panel
struct { bool set = false; Tattoo t; } g_last[2];           // where the last one was put, or left when the player went back
struct { int at = -1; Tattoo was; } g_edit;                 // a finished one that is being changed: its number and how it was
double g_spin = 0;                     // seconds the tattoo has been turning
float g_panel = 744;                   // how much of the screen's left the panel covers, in 1080ths of the height; below 0: of its right
int g_look = -1;                       // the finished tattoo the camera shows while the list is open
double g_mouse[2]{};                   // for the log: how far the mouse went

void emit(const char* name, const std::string& json)
{
    g_host->emit_event(g_host->ctx, {name, strlen(name)}, {json.data(), json.size()}, VISE_EVENT_EMIT_DEFERRED | VISE_EVENT_EMIT_EXCLUDE_SELF);
}
void note(const char* s) { g_note = s; g_tell = true; }

// VISE drops an event whose data is large or has many values. So a list goes as text, one line for each thing, in
// pieces that are sent one after another: {v, i, of, text}. The script puts them together.
constexpr size_t kPiece = 900;
std::deque<std::pair<const char*, std::string>> g_queue;
void send_list(const char* name, uint32_t v, const std::vector<std::string>& lines)
{
    std::erase_if(g_queue, [name](const auto& q) { return !strcmp(q.first, name); });
    std::vector<std::string> pieces(1);
    for (const std::string& l : lines) {
        if (pieces.back().size() + l.size() > kPiece) pieces.emplace_back();
        pieces.back() += l + "\\n"; // escaped, as JSON wants it
    }
    for (size_t i = 0; i < pieces.size(); ++i)
        g_queue.emplace_back(name, "{\"v\":" + std::to_string(v) + ",\"i\":" + std::to_string(i + 1) + ",\"of\":" + std::to_string(pieces.size()) + ",\"text\":\"" + pieces[i] + "\"}");
}
void send_queued()
{
    for (int k = 0; k < 2 && !g_queue.empty(); ++k) {
        emit(g_queue.front().first, g_queue.front().second);
        g_queue.pop_front();
    }
}

// What part of the body a tattoo is on. Lengths are measured from the top of the part, so they fit both bodies.
std::string where_of(const Mesh& m, const V3 p, const V3 n, int cat)
{
    static float top[2][kCats]{}, wide[2]{};
    const int k = &m == &g_body[1];
    if (!wide[k]) for (size_t i = 0; i < m.p.size(); ++i) {
        top[k][m.cat[i]] = std::max(top[k][m.cat[i]], m.p[i].z);
        wide[k] = std::max(wide[k], std::fabs(m.p[i].x));
    }
    const bool front = n.y < 0;
    const std::string side = p.x > 0 ? "Left " : "Right ";
    if (cat == 2) return p.z < top[k][2] - 0.235f ? "Neck" : front && p.y < 0 ? "Face" : "Head";
    if (cat == 1) return side + (p.z < -0.93f ? "foot" : p.z < -0.56f ? "calf" : p.z < -0.44f ? "knee" : p.z < -0.14f ? "thigh" : "hip");
    const float out = std::fabs(p.x) / wide[k], down = top[k][0] - p.z;
    if (out > 0.86f) return side + "hand";
    if (out > 0.61f) return side + "forearm";
    if (out > 0.38f) return side + "upper arm";
    if (down < 0.07f) return "Neck";
    if (out > 0.29f && down < 0.25f) return side + "shoulder";
    if (down > 0.56f) return side + "hip";
    if (std::fabs(n.x) > 0.8f) return side + "side";
    return down < 0.31f ? front ? "Chest" : "Back" : front ? "Stomach" : "Lower back";
}
std::string where_is(const Mesh& m, const Spot& s)
{
    const Hit h = nearest(m, s.p, s.n);
    return where_of(m, s.p, s.n, h.tri < 0 ? 0 : m.t[size_t(h.tri)].cat);
}
// The places the player can jump to, in this order, and the side of each that is looked at. The spot is the middle of
// all the skin with that name facing there.
struct Part { const char* name; V3 to; };
constexpr Part kParts[] = {
    {"Chest", {0, -1, 0}}, {"Stomach", {0, -1, 0}}, {"Left side", {1, 0, 0}}, {"Right side", {-1, 0, 0}}, {"Back", {0, 1, 0}}, {"Lower back", {0, 1, 0}},
    {"Neck", {0, 1, 0}}, {"Face", {0.75f, -0.66f, 0}}, {"Head", {1, 0, 0}},
    {"Left shoulder", {0.75f, 0, 0.66f}}, {"Left upper arm", {0.75f, 0, 0.66f}}, {"Left forearm", {0.75f, 0, 0.66f}}, {"Left hand", {0.75f, 0, 0.66f}},
    {"Right shoulder", {-0.75f, 0, 0.66f}}, {"Right upper arm", {-0.75f, 0, 0.66f}}, {"Right forearm", {-0.75f, 0, 0.66f}}, {"Right hand", {-0.75f, 0, 0.66f}},
    {"Left hip", {1, 0, 0}}, {"Left thigh", {0.5f, -0.86f, 0}}, {"Left knee", {0, -1, 0}}, {"Left calf", {0.6f, 0.8f, 0}}, {"Left foot", {0, -0.6f, 0.8f}},
    {"Right hip", {-1, 0, 0}}, {"Right thigh", {-0.5f, -0.86f, 0}}, {"Right knee", {0, -1, 0}}, {"Right calf", {-0.6f, 0.8f, 0}}, {"Right foot", {0, -0.6f, 0.8f}}};
constexpr int kPartCount = int(std::size(kParts));
static_assert(kPartCount <= 31);
const std::vector<uint8_t>& regions_of(const Mesh& m) // of each node its part, as a place in kParts
{
    static std::vector<uint8_t> all[2];
    std::vector<uint8_t>& out = all[&m == &g_body[1]];
    if (!out.empty()) return out;
    out.assign(m.np.size(), 31);
    for (size_t i = 0; i < m.p.size(); ++i) {
        const std::string n = where_of(m, m.p[i], m.n[i], int(m.cat[i]));
        for (int k = 0; k < kPartCount; ++k) if (n == kParts[k].name) out[m.node[i]] = uint8_t(k);
    }
    return out;
}
const std::vector<Spot>& parts_of(const Mesh& m) // up is zero where a body has no such skin
{
    static std::vector<Spot> all[2];
    std::vector<Spot>& out = all[&m == &g_body[1]];
    if (!out.empty()) return out;
    std::vector<std::string> name(m.p.size());
    for (size_t i = 0; i < name.size(); ++i) name[i] = where_of(m, m.p[i], m.n[i], int(m.cat[i]));
    for (const Part& k : kParts) {
        const V3 to = norm(k.to);
        V3 mid;
        int n = 0;
        for (size_t i = 0; i < name.size(); ++i) if (dot(m.n[i], to) > 0.6f && name[i] == k.name) mid = mid + m.p[i], ++n;
        Spot s;
        s.up = {};
        if (n) {
            mid = mid * (1 / float(n));
            size_t best = 0;
            float least = FLT_MAX;
            for (size_t i = 0; i < name.size(); ++i) if (dot(m.n[i], to) > 0.6f && name[i] == k.name && len(m.p[i] - mid) < least) least = len(m.p[i] - mid), best = i;
            Spot t;
            if (place(m, m.p[best], m.n[best], upright(m, m.p[best], m.n[best]), t)) s = t;
        }
        out.push_back(s);
    }
    return out;
}
int user_design(const std::string& id) // -1: not here yet
{
    for (size_t i = g_designs.size(); i--;) {
        if (!g_designs[i].user) break;
        if (g_designs[i].name == id) return int(i);
    }
    return -1;
}
void send_mine() // design|title|where|size, and g|hash|where for the game's own
{
    std::vector<std::string> l;
    if (g_side >= 0) for (const Tattoo& t : g_done[g_side]) {
        const Design& d = g_designs[size_t(t.design)];
        char b[24];
        snprintf(b, sizeof b, "|%.4f", t.size);
        l.push_back(std::to_string(d.group == "-" ? -1 : t.design) + "|" + d.title + "|" + where_is(g_body[g_side], t.at) + b);
    }
    if (g_mode != OFF) for (const giysi::Own& o : giysi::g_own) l.push_back("g|" + std::to_string(o.hash) + "|" + o.where);
    send_list("nosee_ink:mine", g_side < 0 ? 0 : g_change[g_side], l);
}
void send_designs() // title|group
{
    std::vector<std::string> l;
    for (const Design& d : g_designs) {
        if ((d.group == "-" && !d.game) || d.user) break; // no longer offered, kept at the end for tattoos that have them
        l.push_back(d.title + "|" + d.group);
    }
    send_list("nosee_ink:designs", 1, l);
}
kullanici::Found g_user; // the player's own designs, as last read from the folder
uint32_t g_user_version = 0;
void send_user() // d|design|title|pack for each, in their order on the sheets; s|file|rows for each sheet; w|how many are still to be made; p|what is wrong
{
    std::vector<std::string> l;
    for (const kullanici::Item& i : g_user.items) l.push_back("d|" + std::to_string(user_design(i.id)) + "|" + i.title + "|" + i.pack);
    for (const kullanici::Sheet& s : g_user.sheets) l.push_back("s|" + s.file + "|" + std::to_string(s.rows));
    if (g_user.left) l.push_back("w|" + std::to_string(g_user.left));
    for (size_t i = 0; i < g_user.problems.size() && i < 20; ++i) l.push_back("p|" + g_user.problems[i]);
    send_list("nosee_ink:user", g_user_version, l);
}
void take_user() // what the thread has found
{
    {
        std::lock_guard l(kullanici::g_shared.m);
        if (g_user_version == kullanici::g_shared.version) return;
        g_user_version = kullanici::g_shared.version;
        g_user = kullanici::g_shared.found;
    }
    for (Design& d : g_designs) if (d.user) d.group = "-";
    for (const kullanici::Item& i : g_user.items) {
        const int n = user_design(i.id);
        if (n < 0) g_designs.push_back({i.id, i.title, "User>" + i.pack, 0, i.ratio, nullptr, true});
        else g_designs[size_t(n)].title = i.title, g_designs[size_t(n)].group = "User>" + i.pack;
    }
    logf("kullanici gorselleri: %zu, siradaki %d, sorunlu %zu", g_user.items.size(), g_user.left, g_user.problems.size());
    for (const std::string& p : g_user.problems) logf("  %s", p.c_str());
    send_user();
    g_tell = true; // titles in the list of the tattoos on the body
}

void send_kit();
void send_state()
{
    send_mine();
    send_kit();
    const std::string j = "{\"mode\":" + std::to_string(int(g_mode)) + ",\"side\":" + std::to_string(g_side) + ",\"count\":" +
                    std::to_string(g_side < 0 ? 0 : g_done[g_side].size()) + ",\"erased\":" + std::to_string(g_side < 0 ? 0 : giysi::g_erased[g_side].size()) + ",\"note\":\"" + g_note + "\"}";
    emit("nosee_ink:state", j);
    g_tell = false;
}

// --- the machine, the ink, the prices ---------------------------------------------------------------------------

atolye::Kit g_kit;       // of the save that is played
bool g_prices = true;    // the artist wants money
void send_kit()
{
    std::string b;
    for (int n : g_kit.ink) b += (b.empty() ? "" : ",") + std::to_string(n);
    emit("nosee_ink:kit", "{\"m\":" + std::to_string(int(g_kit.machine)) + ",\"b\":\"" + b + "\",\"prices\":" + std::to_string(int(g_prices)) + ",\"partner\":" + std::to_string(int(g_on_partner)) + "}");
}
void pay(int sum, const char* what) { if (sum > 0) emit("nosee_ink:pay", "{\"sum\":" + std::to_string(sum) + ",\"what\":\"" + what + "\"}"); }
uint32_t need_of(const Tattoo& t) { return atolye::needs(g_designs[size_t(t.design)].inks, t.tint); }
int price_of(const Tattoo& t) // what the artist asks for it
{
    static std::map<int, atolye::Shape> known;
    const Design& d = g_designs[size_t(t.design)];
    auto k = known.find(t.design);
    if (k == known.end()) {
        if (!d.mask) return 0;
        k = known.emplace(t.design, atolye::shape_of(*d.mask)).first;
    }
    const float w = d.ratio >= 1 ? t.size : t.size * d.ratio;
    return atolye::price(k->second, w * std::exp2(t.wide), w / d.ratio * std::exp2(t.tall), d.inks.size());
}
// For the one being placed: what is to be paid, and which bottles are missing. One that is only changed costs nothing.
int price_now() { return g_mode == PLACE && g_edit.at < 0 && g_prices && !g_on_partner ? price_of(g_new) : 0; }
uint32_t missing_now() { return g_mode == PLACE && g_edit.at < 0 && g_on_partner ? g_kit.missing(need_of(g_new)) : 0; }

// --- files ----------------------------------------------------------------------------------------------------

// Installed by copying folders, with no setup program: everything lies in one file and the rest is made here, see kurulum.h.
std::unique_ptr<paket::Store> g_store;
int g_closed = 0;                  // why there are no studios although the plugin runs; 5 to 9, see desk.CLOSED in nosee_ink.luau
std::thread g_sheet_maker;
std::atomic<bool> g_sheet_stop{false};
std::vector<kurulum::Little> g_little;
int g_sheets_told = -1;

void make_sheets() // the small pictures of the game's own tattoos, while the game runs
{
    if (!g_store) return;
    for (const Design& d : g_designs) if (d.game) g_little.push_back({strtoull(d.name.c_str() + 2, nullptr, 16), *d.game});
    const std::wstring dir = kurulum::places_in(oyun_deseni::wide(g_dir.substr(0, g_dir.size() - strlen("\\nosee_ink\\"))), true).scripts;
    g_sheet_maker = std::thread([dir] {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
        try { kurulum::sheets(g_little, dir, g_sheet_stop, [](const std::string& s) { logf("%s", s.c_str()); }); } catch (const std::exception&) {}
    });
}
void tell_sheets(double dt) // how many are there: a script that asks for one too early never gets it
{
    if (g_little.empty()) return;
    static double wait = 0;
    if ((wait -= dt) > 0) return;
    wait = 1;
    const std::string dir = g_dir.substr(0, g_dir.size() - strlen("nosee_ink\\")) + "scripts\\nosee_ink\\oyun";
    const int all = int((g_little.size() + 143) / 144);
    int n = (std::max)(g_sheets_told, 0);
    while (n < all && GetFileAttributesA((dir + std::to_string(n + 1) + ".png").c_str()) != INVALID_FILE_ATTRIBUTES) ++n;
    if (n == g_sheets_told) return;
    g_sheets_told = n;
    emit("nosee_ink:sheets", "{\"n\":" + std::to_string(n) + "}");
}

// The game's own tattoos, see oyun_deseni.h. They come after the mod's, before those that are no longer offered. One whose
// picture is not in the game's files (another version of the game) is left out.
void load_game_designs()
{
    FILE* f = fopen((g_dir + "oyun_desenleri.txt").c_str(), "rb");
    if (!f) return;
    std::vector<Design> l;
    size_t missing = 0;
    uint64_t any = 0;
    for (const Design& d : g_designs) if (d.texture) { any = d.texture; break; }
    if (any && (oyun_deseni::open(oyun_deseni::noted_folder(g_dir)) || oyun_deseni::open(oyun_deseni::game_folder()))) {
        char line[320], name[64], title[80], group[80];
        while (fgets(line, sizeof line, f)) {
            Design d;
            auto r = std::make_shared<oyun_deseni::Recipe>();
            int black = 0;
            float dark = 0;
            if (sscanf(line, "%63[^|]|%f|%79[^|]|%79[^|]|%x %x %x|%f %f %f %f|%d %f", name, &d.ratio, title, group, &r->ink[0], &r->ink[1], &r->ink[2],
                       &r->box[0], &r->box[1], &r->box[2], &r->box[3], &black, &dark) < 12 || !(d.ratio > 0.02f && d.ratio < 50.f)) continue;
            r->black = std::clamp(black, 0, 2);
            r->dark = std::isfinite(dark) ? std::clamp(dark, 0.f, .95f) : 0.f;
            d.name = name; d.title = title; d.group = group; d.texture = any; d.game = r;
            if (!oyun_deseni::has(strtoull(name + 2, nullptr, 16))) { ++missing; d.group = "-"; } // keeps its place on the sheets of small pictures
            l.push_back(std::move(d));
        }
    } else logf("oyunun dovme dosyalari bulunamadi, In-Game kategorisi olmayacak");
    fclose(f);
    logf("oyun dovmeleri: %zu, eksik %zu", l.size(), missing);
    const auto at = std::find_if(g_designs.begin(), g_designs.end(), [](const Design& d) { return d.group == "-"; });
    g_designs.insert(at, std::make_move_iterator(l.begin()), std::make_move_iterator(l.end()));
}
bool load_designs()
{
    FILE* f = fopen((g_dir + "tasarimlar.txt").c_str(), "rb");
    if (!f) return false;
    char line[320], name[64], title[80], group[80];
    while (fgets(line, sizeof line, f)) {
        Design d;
        unsigned long long h = 0;
        title[0] = group[0] = 0;
        if (sscanf(line, "%63[^|]|%llx|%f|%79[^|\r\n]|%79[^\r\n]", name, &h, &d.ratio, title, group) < 3 || !h || !(d.ratio > 0.02f && d.ratio < 50.f)) continue;
        d.name = name; d.title = title[0] ? title : name; d.group = group; d.texture = h;
        for (std::string* t : {&d.title, &d.group}) for (char& c : *t) if (c == '"' || c == '\\' || uint8_t(c) < 32) c = ' ';
        g_designs.push_back(d);
    }
    fclose(f);
    load_game_designs();
    return !g_designs.empty();
}
int design_named(const char* n)
{
    for (size_t i = 0; i < g_designs.size(); ++i) if (g_designs[i].name == n) return int(i);
    return -1;
}

bool ready(int design) // its mask is in memory
{
    Design& d = g_designs[size_t(design)];
    if (d.mask) return true;
    if (d.game) {
        std::vector<uint8_t> black;
        std::vector<oyun_deseni::Px> dye;
        auto m = std::make_shared<tuval::Mask>();
        try {
            if (!oyun_deseni::make(strtoull(d.name.c_str() + 2, nullptr, 16), *d.game, 1024, 24, black, dye) || !m->build(std::move(black), 1024)) return logf("oyun dovmesi okunamadi: %s", d.name.c_str()), false;
            if (!dye.empty()) m->build_dye(std::move(dye));
        } catch (const std::exception&) { return logf("oyun dovmesi icin bellek yok: %s", d.name.c_str()), false; }
        d.mask = m;
        d.inks = boya::find(*m);
        // There are two thousand of them: of those that are on no body only the last few stay in memory.
        static std::deque<int> recent;
        recent.push_back(design);
        for (size_t k = recent.size(); recent.size() > 12 && k--;) {
            const int old = recent.front();
            recent.pop_front();
            bool worn = old == design || (g_mode != OFF && old == g_new.design);
            for (const auto& done : g_done) for (const Tattoo& t : done) worn = worn || t.design == old;
            if (worn) recent.push_back(old); else g_designs[size_t(old)].mask = nullptr;
        }
        return true;
    }
    if (g_store && !d.user && g_store->has(d.name + ".gri")) {
        rpf::Bytes b;
        auto m = std::make_shared<tuval::Mask>();
        if (!g_store->read(d.name + ".gri", b) || !m->build(std::move(b), 1024)) return logf("maske bozuk: %s", d.name.c_str()), false;
        if (g_store->has(d.name + ".renk")) {
            std::vector<std::array<uint8_t, 4>> dye(1024 * 1024);
            const bool whole = g_store->read(d.name + ".renk", b) && b.size() == dye.size() * 4;
            if (whole) memcpy(dye.data(), b.data(), b.size());
            if (!whole || !m->build_dye(std::move(dye))) logf("renk dosyasi bozuk: %s", d.name.c_str());
        }
        d.mask = m;
        d.inks = boya::find(*m);
        return true;
    }
    std::vector<uint8_t> px(1024 * 1024);
    const std::string file = g_dir + (d.user ? "kullanici\\" : "maske\\") + d.name;
    FILE* f = fopen((file + ".gri").c_str(), "rb");
    if (!f) return logf("maske yok: %s", d.name.c_str()), false;
    const bool all = fread(px.data(), 1, px.size(), f) == px.size();
    fclose(f);
    auto m = std::make_shared<tuval::Mask>();
    if (!all || !m->build(std::move(px), 1024)) return logf("maske bozuk: %s", d.name.c_str()), false;
    if (FILE* c = fopen((file + ".renk").c_str(), "rb")) { // its coloured ink
        std::vector<std::array<uint8_t, 4>> dye(1024 * 1024);
        const bool whole = fread(dye.data(), 4, dye.size(), c) == dye.size();
        fclose(c);
        if (!whole || !m->build_dye(std::move(dye))) logf("renk dosyasi bozuk: %s", d.name.c_str());
    }
    d.mask = m;
    d.inks = boya::find(*m);
    return true;
}

// The player's own designs come after the others and are never taken out again: tattoos know them by their number.
int add_user(const std::string& id) // from what was kept of the picture; it may be gone by now
{
    kullanici::Info i;
    if (!kullanici::info_of(kullanici::wide(g_dir, CP_ACP) + L"kullanici\\", id, i)) return -1;
    g_designs.push_back({id, i.title[0] ? i.title : "Untitled", "-", 0, i.ratio, nullptr, true});
    return int(g_designs.size()) - 1;
}

// --- drawings: a design each, made by the player on the skin; its file is nosee_ink/cizimler/<name>.ciz
std::string drawing_file(const std::string& name) { return g_dir + "cizimler\\" + name + ".ciz"; }
int design_of_drawing(const std::string& name, std::shared_ptr<const cizim::Ops> ops)
{
    static const auto none = [] { auto m = std::make_shared<tuval::Mask>(); m->build(std::vector<uint8_t>(64 * 64, 0), 64); return m; }();
    g_designs.push_back({name, "My drawing", "-", 0, 1, none, true, nullptr, {}, std::move(ops)}); // it has no picture, so an empty one stands there
    return int(g_designs.size()) - 1;
}
int add_drawing(const std::string& name) // -1: its file is missing or damaged
{
    std::ifstream f(drawing_file(name), std::ios::binary);
    const std::vector<uint8_t> b{std::istreambuf_iterator<char>(f), {}};
    auto ops = std::make_shared<cizim::Ops>();
    if (!f || !cizim::unpack(b, *ops)) return logf("cizim okunamadi: %s", name.c_str()), -1;
    for (auto& o : *ops) if (o->s) { // the designs that were pressed on
        int d = design_named(o->s->name.c_str());
        if (d < 0 && o->s->name.starts_with("u_")) d = add_user(o->s->name);
        if (d < 0 || !ready(d)) { logf("cizimdeki tasarim yok: %s", o->s->name.c_str()); continue; }
        auto s = std::make_shared<cizim::Stencil>(*o->s);
        s->ratio = g_designs[size_t(d)].ratio, s->mask = g_designs[size_t(d)].mask, s->inks = g_designs[size_t(d)].inks;
        auto n = std::make_shared<cizim::Op>(*o);
        n->s = std::move(s);
        o = std::move(n);
    }
    return design_of_drawing(name, std::move(ops));
}

std::vector<std::string> g_unknown; // saved tattoos whose design is not installed: kept in the file as they are
std::string save_file() { return g_dir + "dovmelerim.txt"; } // of all saves that have no list of their own yet
std::string lists() { return g_dir + "kayitlar\\"; }
std::string list_file(uint32_t id) { char n[16]; snprintf(n, sizeof n, "%08x.txt", id); return lists() + n; }

std::string tattoo_text()
{
    std::string text = "# Nosee Ink 3: karakter tasarim yer(3) disari(3) yukari(3) boy opaklik ayna sar en uzunluk gizli renkler(4)\n";
    char b[400];
    for (int s = 0; s < 2; ++s)
        for (const Tattoo& t : g_done[s]) {
            snprintf(b, sizeof b, "%d %s %.5f %.5f %.5f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.3f %d %d %.2f %.2f %u %x %x %x %x\n", s, g_designs[size_t(t.design)].name.c_str(), t.at.p.x, t.at.p.y,
                    t.at.p.z, t.at.n.x, t.at.n.y, t.at.n.z, t.at.up.x, t.at.up.y, t.at.up.z, t.size, t.opacity, t.flip, t.wrap, t.wide, t.tall, t.hide, t.tint[0], t.tint[1], t.tint[2], t.tint[3]);
            text += b;
        }
    for (const std::string& u : g_unknown) text += u;
    return text + g_kit.text();
}
std::string whole_text() // the tattoos, and the game's own that were taken off: e = which, k = out of which outfits
{
    std::string text = tattoo_text();
    char b[64];
    for (int s = 0; s < 2; ++s) {
        for (const giysi::Item& i : giysi::g_erased[s]) snprintf(b, sizeof b, "e %d %08x %08x\n", s, i.hash, i.state), text += b;
        for (const giysi::Page& p : giysi::g_pages[s]) snprintf(b, sizeof b, "k %d %08x %08x %08x\n", s, p.name, p.item.hash, p.item.state), text += b;
    }
    return text;
}
bool read_list(const std::string& path) // adds to what is there
{
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    char line[400], name[64];
    int made = 3; // the version of the file: what older ones wrote for "as it comes" becomes today's opacity
    while (fgets(line, sizeof line, f)) {
        Tattoo t;
        V3 p, n, u;
        int s = 0;
        giysi::Page g;
        if (line[0] == '#') { sscanf(line, "# Nosee Ink %d:", &made); continue; }
        if (g_kit.read(line)) continue;
        if (line[0] == 'e') { if (sscanf(line, "e %d %x %x", &s, &g.item.hash, &g.item.state) == 3 && (s == 0 || s == 1)) giysi::g_erased[s].push_back(g.item); continue; }
        if (line[0] == 'k') { if (sscanf(line, "k %d %x %x %x", &s, &g.name, &g.item.hash, &g.item.state) == 4 && (s == 0 || s == 1)) giysi::g_pages[s].push_back(g); continue; }
        if (sscanf(line, "%d %63s %f %f %f %f %f %f %f %f %f %f %f %d %d %f %f %u %x %x %x %x", &s, name, &p.x, &p.y, &p.z, &n.x, &n.y, &n.z, &u.x, &u.y, &u.z, &t.size, &t.opacity, &t.flip, &t.wrap, &t.wide, &t.tall, &t.hide, &t.tint[0], &t.tint[1], &t.tint[2], &t.tint[3]) < 13 ||
            (s != 0 && s != 1) || !(t.size >= 0.02f && t.size <= 0.7f)) continue;
        t.design = design_named(name);
        if (t.design < 0 && !strncmp(name, "u_", 2)) t.design = add_user(name);
        if (t.design < 0 && !strncmp(name, "c_", 2)) t.design = add_drawing(name);
        if ((made == 1 && t.opacity == 0.92f) || (made == 2 && t.opacity == 0.8f)) t.opacity = kOpacity;
        t.opacity = std::clamp(t.opacity, 0.1f, 1.f);
        t.hide &= (1u << kPartCount) - 1;
        for (uint32_t& c : t.tint) c = c & boya::kSet ? c & 0x1FFFFFF : 0;
        for (float* v : {&t.wide, &t.tall}) *v = std::isfinite(*v) ? std::clamp(*v, -1.f, 1.f) : 0.f;
        if (t.design < 0 || !ready(t.design)) { g_unknown.push_back(line); continue; }
        if (place(g_body[s], p, n, u, t.at)) g_done[s].push_back(t);
    }
    fclose(f);
    return true;
}
void load_tattoos() { read_list(save_file()); }

// Every save has tattoos of its own: isaret.h keeps in it which of the lists is worn there. A save from before this was
// so has none (0) and shows the one list all saves shared, until something is changed in it.
uint32_t g_list = 0;              // the list that is shown
uint32_t g_sent = 0;              // the one the save was just told, until that can be read back from it
std::vector<uint32_t> g_told;     // what may still be read meanwhile
double g_told_for = 0;
int g_told_times = 0;
bool g_lists = false;             // the save can be read, so every save gets its own

bool keep_all()
{
    if (!g_lists) return giysi::write_erased() && giysi::write_pages();
    const uint32_t id = isaret::keep(lists(), whole_text());
    if (!id) return logf("dovme listesi yazilamadi"), false;
    if (id == (g_sent ? g_sent : g_list)) return true;
    if (g_told.empty()) g_told.push_back(g_list);
    g_told.push_back(id);
    g_sent = id;
    g_told_for = 0;
    g_told_times = 0;
    const bool ok = isaret::write(id);
    logf("kayda yazildi: liste %08x (%zu + %zu dovme)%s", id, g_done[0].size(), g_done[1].size(), ok ? "" : ", oyun simdi almadi");
    return true;
}
bool save_tattoos() { return g_lists ? keep_all() : isaret::put(save_file(), tattoo_text()); }

// --- skin -----------------------------------------------------------------------------------------------------

// Painting takes a few frames' time, so it is done on a thread of its own: one order at a time, always the newest.
struct Order {
    int side = 0;
    uint32_t change = 0; // of 'done'
    std::vector<Tattoo> done;
    bool placing = false, fine = true; // fine: at full size
    Tattoo now;
    struct Of { float ratio = 1; std::shared_ptr<tuval::Mask> mask; boya::Inks inks; std::shared_ptr<const cizim::Ops> drawn; };
    std::map<int, Of> ink; // of each design in it: g_designs may grow meanwhile
    bool drawing = false;
    cizim::Ops ops;        // the drawing that is being made
    uint32_t upto = 0;     // dabs made so far, see g_art
    bool quick = false;    // parts of the body on which nothing has changed keep the picture made before
};
struct Result {
    deri::Paint paint[kCats];
    float lost = 0, ms = 0;
    uint32_t touch = 0; // parts of the body the tattoo being placed lies on, the hidden ones too
    uint32_t upto = 0, leaked = 0; // of the drawing: dabs that are in it; the stroke with a bucket that found no edge
};
struct {
    std::mutex m;
    std::condition_variable cv;
    Order order;
    Result result;
    uint32_t asked = 0, done = 0; // numbers of the last order and of the last one finished
    bool started = false;
} g_bench;
uint32_t g_order = 0;             // the order we wait for; 0: none

// The design in the colours chosen for it. The last few are kept: while a tattoo is moved its own is used again and again.
std::shared_ptr<tuval::Mask> tinted(const Order::Of& d, const boya::Tint& t)
{
    if (!boya::any(t) || d.inks.empty()) return d.mask;
    struct Made { std::shared_ptr<tuval::Mask> from, mask; boya::Tint tint; };
    static std::deque<Made> made; // used by the bench's own thread only
    for (size_t i = 0; i < made.size(); ++i) if (made[i].from == d.mask && made[i].tint == t) {
        const Made m = made[i];
        made.erase(made.begin() + ptrdiff_t(i));
        made.push_back(m);
        return m.mask;
    }
    std::shared_ptr<tuval::Mask> m;
    try { m = boya::make(*d.mask, d.inks, t); } catch (const std::bad_alloc&) {}
    if (!m) return d.mask;
    if (made.size() >= 6) made.pop_front();
    made.push_back({d.mask, m, t});
    return m;
}

Result work(const Order& o)
{
    static struct {
        tuval::Map map[2][kCats];
        tuval::Sheet base[kCats]; // the finished tattoos
        cizim::Canvas canvas;     // the drawing that is being made
        int side = -1;
        uint32_t change = 0;
        deri::Paint last[kCats];  // what came out the last time
        int kind = -1;            // and of what: 0 the finished ones alone, 1 with one being placed, 2 with a drawing; -1: nothing yet
        bool under[kCats]{};      // the one being placed lay on that part
        uint32_t rim[kCats]{};    // see colour_dye
    } bench[2]; // draft and fine
    auto& [map, base, canvas, side, change, last, kind, under, rim] = bench[o.fine];
    const int n = o.fine ? tuval::kFine : tuval::kDraft;
    const double t0 = now_ms();
    const Mesh& m = g_body[o.side];
    if (map[o.side][0].at.empty()) for (int c = 0; c < kCats; ++c) map[o.side][c].build(m, c, n);
    const std::vector<uint8_t>& region = regions_of(m);
    std::shared_ptr<tuval::Mask> mask; // of the last look
    auto look = [&](const Tattoo& t) {
        const float ratio = o.ink.at(t.design).ratio;
        mask = tinted(o.ink.at(t.design), t.tint);
        const float w = (ratio >= 1 ? t.size : t.size * ratio) * kFrame;
        return tuval::Look{t.at, w * std::exp2(t.wide), w / ratio * std::exp2(t.tall), t.opacity, t.flip != 0, mask.get(), t.wrap != 0, &region, t.hide, nullptr};
    };
    auto press = [&](const cizim::Stencil& s, float alpha, tuval::Sheet (&to)[kCats]) {
        const std::shared_ptr<tuval::Mask> ink = tinted({s.ratio, s.mask, s.inks, nullptr}, s.tint);
        const float w = (s.ratio >= 1 ? s.size : s.size * s.ratio) * kFrame;
        tuval::paint(m, map[o.side], tuval::Look{s.at, w, w / s.ratio, alpha, false, ink.get(), false, &region, 0, nullptr}, to);
    };
    if (side != o.side || change != o.change) {
        for (auto& s : base) s.clear();
        for (const Tattoo& t : o.done) {
            const auto& drawn = o.ink.at(t.design).drawn;
            if (!drawn) { tuval::paint(m, map[o.side], look(t), base); continue; }
            cizim::Canvas c;
            c.bring(m, map[o.side], *drawn, press);
            c.over(base);
        }
        side = o.side;
        change = o.change;
        kind = -1;
    }
    Result r;
    const int what = o.drawing ? 2 : o.placing ? 1 : 0;
    bool again[kCats], on[kCats]{}; // which parts are made anew; the one being placed may lie there
    if (o.drawing) canvas.bring(m, map[o.side], o.ops, press);
    if (o.placing) {
        const tuval::Look now = look(o.now);
        cizim::around(m, o.now.at.p, std::hypot(now.w, now.h) * .7f + .03f, [&](uint32_t t) { on[m.t[t].cat] = true; });
    }
    for (int c = 0; c < kCats; ++c) again[c] = !o.quick || kind != what || (o.drawing ? canvas.changed[c].any() : on[c] || under[c]);
    // A line touches a few rows of the picture: only those are made anew.
    if (o.drawing) for (int c = 0; c < kCats; ++c) {
        const int from = canvas.changed[c].from, to = std::min(canvas.changed[c].to, n);
        if (!again[c] || !o.quick || kind != what || to - from > n * 3 / 4) continue;
        const size_t first = size_t(from) * size_t(n), count = size_t(to - from) * size_t(n), all = size_t(n) * size_t(n);
        tuval::Sheet rows;
        if (!base[c].ink.empty()) rows.ink.assign(base[c].ink.begin() + ptrdiff_t(first), base[c].ink.begin() + ptrdiff_t(first + count));
        if (!base[c].dye.empty()) rows.dye.assign(base[c].dye.begin() + ptrdiff_t(first), base[c].dye.begin() + ptrdiff_t(first + count));
        canvas.over(c, rows, first, count);
        deri::Paint& p = last[c];
        std::vector<uint32_t> px;
        tuval::colour(rows, px);
        if (px.empty() && !p.px.empty()) px.assign(count, tuval::kInk);
        if (!px.empty() && p.px.empty()) p.px.assign(all + size_t(n) * tuval::kSpare, tuval::kInk);
        std::copy(px.begin(), px.end(), p.px.begin() + ptrdiff_t(px.empty() ? 0 : first));
        if (rows.dye.empty() && !p.dye.empty()) rows.dye.assign(count, tuval::Dye{});
        const uint32_t colour = tuval::colour_dye(rows, px, p.dye.empty() ? nullptr : &rim[c]);
        if (!px.empty() && p.dye.empty()) p.dye.assign(all + size_t(n) * tuval::kSpare, rim[c] = colour);
        std::copy(px.begin(), px.end(), p.dye.begin() + ptrdiff_t(px.empty() ? 0 : first));
        static uint64_t made = 0;
        p.n = n;
        if (!p.px.empty() || !p.dye.empty()) p.id = (++made * 0x9E3779B97F4A7C15ull) | 2;
        again[c] = false;
    }
    tuval::Sheet sheet[kCats];
    for (int c = 0; c < kCats; ++c) if (again[c]) sheet[c] = base[c];
    if (o.placing) {
        tuval::Look now = look(o.now);
        now.touch = &r.touch;
        r.lost = tuval::paint(m, map[o.side], now, sheet);
        for (int c = 0; c < kCats; ++c) if (!again[c] && sheet[c].any()) { // it reaches farther than thought
            Order whole = o;
            whole.quick = false;
            return work(whole);
        }
    }
    if (o.drawing) {
        canvas.over(sheet, again);
        std::fill(canvas.changed, canvas.changed + kCats, cizim::Canvas::Rows{0, 0});
        r.upto = o.upto;
        r.leaked = o.fine ? canvas.leaked : 0; // the draft may have a hole that is none
    } else if (!canvas.made.empty()) canvas.clear(); // its pictures are large
    for (int c = 0; c < kCats; ++c) {
        if (!again[c]) { r.paint[c] = last[c]; continue; }
        if (!sheet[c].any()) continue;
        tuval::colour(sheet[c], r.paint[c].px);
        rim[c] = tuval::colour_dye(sheet[c], r.paint[c].dye);
        r.paint[c].n = n;
        uint64_t h = 14695981039346656037ull;
        for (const auto* v : {&r.paint[c].px, &r.paint[c].dye}) { h = (h ^ v->size()) * 1099511628211ull; for (uint32_t p : *v) h = (h ^ p) * 1099511628211ull; }
        r.paint[c].id = h | 2; // 1: no ink
        const size_t whole = size_t(n) * size_t(n + tuval::kSpare);
        if (!r.paint[c].px.empty()) r.paint[c].px.resize(whole, tuval::kInk);
        if (!r.paint[c].dye.empty()) r.paint[c].dye.resize(whole, rim[c]);
    }
    for (int c = 0; c < kCats; ++c) { if (again[c]) last[c] = r.paint[c]; under[c] = on[c]; }
    kind = what;
    r.ms = float(now_ms() - t0);
    return r;
}
void work_bench()
{
    std::unique_lock l(g_bench.m);
    for (;;) {
        g_bench.cv.wait(l, [] { return g_bench.asked != g_bench.done; });
        const uint32_t n = g_bench.asked;
        const Order o = std::move(g_bench.order);
        l.unlock();
        Result r = work(o);
        l.lock();
        g_bench.result = std::move(r);
        g_bench.done = n;
    }
}

// Every tick: orders the picture of how things are now, and puts it on the skin when it is ready. While the skin is still
// busy with the last one, the newest waits.
Result g_next;
bool g_ready = false; // g_next is not on the skin yet
float g_paint_ms = 0;
uint32_t g_touch = 0; // see Result
// The one of the two who is not played stands beside the player in the pause menu: painted once the player's own are done.
Result g_next_other;
bool g_ready_other = false;
int g_order_side = 0;          // whose picture was ordered
int64_t g_other_change = -1;   // the g_change it was painted from; -1: not painted
void drop_order() { g_order = 0; g_ready = g_ready_other = false; g_other_change = -1; }
bool g_fine = true;     // the last one ordered was at full size
double g_since_order = 0;
double g_still = 0;     // seconds since the tattoo last changed
cizim::Ops drawing_now();
void drawing_shown(const Result& r, bool on_skin);
bool line_grows();
uint32_t g_dabs = 0; // made since the start: tells which of them a picture of the skin has
bool up_to_date() { return !g_dirty && !g_order && !g_ready && g_fine; }
void refresh(double dt)
{
    if (g_order) {
        std::lock_guard l(g_bench.m);
        if (g_bench.done != g_order) return;
        const bool mine = g_order_side == g_side;
        (mine ? g_next : g_next_other) = std::move(g_bench.result);
        g_order = 0;
        (mine ? g_ready : g_ready_other) = true;
        if (mine) g_paint_ms = g_next.ms;
        if (mine && g_mode == PLACE) g_lost = g_next.lost, g_touch = g_next.touch;
        if (mine && g_mode == DRAW) drawing_shown(g_next, false);
    }
    // The next one is painted while the skin takes this one in.
    if (g_ready && (deri::settled(g_side) || (g_wait += dt) > 0.5) && deri::show(g_side, g_next.paint, g_designs[0].texture, g_mode != OFF)) {
        g_ready = false;
        g_wait = 0;
        if (g_mode == DRAW) drawing_shown(g_next, true);
    }
    if (g_ready_other && deri::show(1 - g_side, g_next_other.paint, g_designs[0].texture, false, deri::g_other)) g_ready_other = false, g_next_other = {};
    // A picture at full size takes four times as long to make and to hand over: only once the tattoo stands still.
    // While drawing it is always at full size, or everything would blur with every line: only the part of the body that is
    // drawn on is made anew, a few times a second, and the script shows the line until then.
    g_still = g_dirty ? 0 : g_still + dt;
    g_since_order += dt;
    // Not while a line is being drawn: handing a picture over takes 10 ms and more, and the hand feels every one of them.
    if (g_mode == DRAW && g_dirty && (g_since_order < 0.15 || line_grows())) return;
    const bool fine = g_mode != PLACE || (!g_dirty && g_still > 0.15);
    const bool mine = !g_ready && (g_dirty || (fine && !g_fine));
    const int other = 1 - g_side;
    if (!mine) {
        if (g_ready || g_ready_other || g_mode != OFF || g_other_change == int64_t(g_change[other])) return;
        if (g_done[other].empty() && g_other_change < 0) { g_other_change = g_change[other]; return; }
    }
    const int side = mine ? g_side : other;
    std::lock_guard l(g_bench.m);
    if (g_bench.asked != g_bench.done) return; // still at one nobody wants any more
    if (!g_bench.started) {
        try { std::thread(work_bench).detach(); } catch (...) { return; }
        g_bench.started = true;
    }
    g_bench.order = {side, g_change[side], g_done[side], g_mode == PLACE, fine, g_new, {}, g_mode == DRAW, g_mode == DRAW ? drawing_now() : cizim::Ops{}, g_dabs, g_mode == DRAW};
    for (const Tattoo& t : g_bench.order.done) if (g_designs[size_t(t.design)].mask || ready(t.design)) g_bench.order.ink[t.design] = {g_designs[size_t(t.design)].ratio, g_designs[size_t(t.design)].mask, g_designs[size_t(t.design)].inks, g_designs[size_t(t.design)].drawn};
    regions_of(g_body[side]); // made here, the other thread only reads it
    if (g_mode == PLACE) g_bench.order.ink[g_new.design] = {g_designs[size_t(g_new.design)].ratio, g_designs[size_t(g_new.design)].mask, g_designs[size_t(g_new.design)].inks, nullptr};
    if (!++g_bench.asked) ++g_bench.asked;
    g_order = g_bench.asked;
    g_order_side = side;
    if (mine) g_dirty = false, g_fine = fine, g_since_order = 0;
    else g_other_change = g_change[side];
    g_bench.cv.notify_one();
}

// The parts of the body for the list of them: which the tattoo lies on and where it is switched off.
void send_areas()
{
    static uint32_t hide = 0, touch = 0;
    static int left = 0;
    if (g_mode != PLACE) { left = 0; return; }
    if (hide == g_new.hide && touch == g_touch && --left > 0) return;
    hide = g_new.hide, touch = g_touch, left = 60;
    std::string names;
    for (const Part& k : kParts) names += (names.empty() ? "" : "|") + std::string(k.name);
    emit("nosee_ink:areas", "{\"hide\":" + std::to_string(hide) + ",\"touch\":" + std::to_string(touch) + ",\"names\":\"" + names + "\"}");
}

// The inks of the design being placed: what they are and what they were changed to, as red << 16 | green << 8 | blue; -1: not changed.
void send_inks()
{
    static std::string last;
    static int left = 0;
    if (g_mode != PLACE) { left = 0; return; }
    std::string t;
    const boya::Inks& inks = g_designs[size_t(g_new.design)].inks;
    for (size_t i = 0; i < inks.size() && i < size_t(boya::kMost); ++i) {
        uint32_t c = 0;
        for (float v : inks[i].c) c = c << 8 | uint32_t(std::clamp(v, 0.f, 1.f) * 255 + .5f);
        t += (t.empty() ? "" : "|") + std::to_string(c) + ":" + (g_new.tint[i] ? std::to_string(g_new.tint[i] & 0xFFFFFF) : "-1");
    }
    if (t == last && --left > 0) return;
    last = t, left = 60;
    emit("nosee_ink:inks", "{\"inks\":\"" + t + "\"}");
}

// --- camera ---------------------------------------------------------------------------------------------------

struct View { V3 p, n, right, up; }; // the tattoo on the body in the ped's space; right and up: a step along the surface there
View view_of(const Spot& s)
{
    const bool posed = posed_now(); // also while the pose starts over on other clothes
    const V3 up = any_up(s.n), right = cross(up, s.n);
    const float e = 0.006f;
    View v;
    v.p = poz::to_ped(g_frame, s.p, posed);
    v.right = (poz::to_ped(g_frame, s.p + right * e, posed) - v.p) * (1 / e);
    v.up = (poz::to_ped(g_frame, s.p + up * e, posed) - v.p) * (1 / e);
    v.n = norm(cross(v.right, v.up));
    return v;
}

void move_zoom(float dt)
{
    g_cam.dist = std::clamp(g_cam.dist * std::exp(-g_in.zoom * dt * 1.2f) * std::pow(0.95f, g_step.zoom), 0.28f, 3.2f);
    g_step.zoom = 0;
}
// Which way the tattoo goes is told by the body alone, never by the camera: up is what looks up while the player stands
// there, as a picture at angle 0 stands; right is the right of someone who looks at that skin.
V3 along_skin(const Spot& s, V3 u) // the way on the skin at rest that ends up along u where the body stands
{
    const View v = view_of(s);
    const V3 up = any_up(s.n);
    // In the T the skin at the shoulder is pulled askew: the way on the skin at rest that ends up along u there.
    const float rr = dot(v.right, v.right), uu = dot(v.up, v.up), ru = dot(v.right, v.up), r = dot(v.right, u), t = dot(v.up, u), d = rr * uu - ru * ru;
    if (!(d > 1e-4f)) return {};
    return norm(cross(up, s.n) * ((r * uu - t * ru) / d) + up * ((t * rr - r * ru) / d)) * len(u);
}
V3 up_at(const Spot& s) { return along_skin(s, seen_up(view_of(s).n, g_frame.turn({0, 1, 0}))); } // on the skin at rest. Its length tells how clear it is
bool g_dragged = false;                 // the mouse moved it a moment ago
float g_rest = 0;
V3 g_ahead;                             // up, carried along the skin while a key or the mouse keeps the tattoo moving
// The four ways of the body stay what they are, but which of them is W is seen on the screen: the one that goes up there. So
// turning the camera a little changes nothing, and seen from behind or from above W still goes up. Chosen at the press.
int g_quarter = 0;
V3 quarter(V3 up, V3 n, int k) { return k == 0 ? up : k == 1 ? cross(up, n) : k == 2 ? up * -1.f : cross(n, up); }
int quarter_seen(const Spot& at, V3 up)
{
    if (!g_cam.set) return 0;
    const View v = view_of(at);
    const V3 f = norm(g_cam.look - g_cam.p), sky = norm(flat(g_cam.up, f)), side = cross(f, sky), a = any_up(at.n), b = cross(a, at.n);
    if (dot(v.n, norm(g_cam.p - v.p)) < 0.05f) return g_quarter; // turned away: nothing to see there
    auto seen = [&](V3 w, V3 to) { // how much of a step along the skin goes that way on the screen
        const V3 s = v.up * dot(w, a) + v.right * dot(w, b);
        const float x = dot(s, side), y = dot(s, sky), l = std::sqrt(x * x + y * y);
        return l > 1e-4f ? dot(s, to) / l : 0.f;
    };
    int best = g_quarter;
    float most = -9;
    for (int k = 0; k < 4; ++k) {
        const V3 u = quarter(up, at.n, k);
        const float s = seen(u, sky) + seen(cross(u, at.n), side) + (k == g_quarter ? 0.15f : 0.f); // halfway between two it stays
        if (s > most) most = s, best = k;
    }
    return best;
}
V3 body_way(float kx, float ky, bool goes_on)
{
    const Spot& at = g_new.at;
    const V3 u = up_at(at), was = flat(g_ahead, at.n);
    const float clear = len(u);
    // Over the top of the head or of a shoulder what was up points down. While it moves it keeps its way.
    V3 up = clear > 0.05f ? u * (1 / clear) : any_up(at.n);
    if (goes_on && len(was) > 0.1f && (clear < 0.35f || dot(norm(was), up) < 0)) up = norm(was);
    g_ahead = up;
    if (!goes_on) g_quarter = quarter_seen(at, up);
    up = quarter(up, at.n, g_quarter);
    return norm(cross(up, at.n) * kx + up * ky);
}
float angle_of(const Spot& s);
constexpr float kReach = 0.9f;          // metres: the usual distance of the camera. Zoom does not change how fast it goes
constexpr float kHigh = 0.72794f; // of what the camera sees, one metre away: 2 tan(FOV / 2), see the script
// A key pressed once makes one step: 2 mm at the usual distance, one degree, a millimetre of size, one per cent. With
// Shift larger ones. Held down it goes on by itself, faster and faster. The mouse takes the tattoo along as far as it
// moves on the screen.
void move_new(float dt)
{
    const float big = g_in.fast ? 5.f : 1.f;
    const bool stick = !g_menu && (kol::g_now.lx != 0 || kol::g_now.ly != 0);
    if (stick) g_in.x = kol::g_now.lx, g_in.y = kol::g_now.ly;
    auto slide = [](V3 dir, float way, bool upright = true) { // the tattoo stands as it stood, wherever on the body it goes. Returns the way made
        const V3 from = dir, n = g_new.at.n;
        const float made = walk(g_body[g_side], g_new.at, dir, way);
        const V3 a = norm(flat(from, n)), b = norm(flat(dir, g_new.at.n)); // up turns with the way it went
        g_ahead = b * dot(g_ahead, a) + cross(g_new.at.n, b) * dot(g_ahead, cross(n, a));
        if (made <= 0) return 0.f;
        if (upright) steady(g_new.at, up_at(g_new.at), g_angle, made);
        g_dirty = true;
        return made;
    };
    const bool go = g_in.x != 0 || g_in.y != 0, tap = g_step.x != 0 || g_step.y != 0;
    const bool held = go && g_hold > 0;
    g_hold = go ? g_hold + dt : 0;
    if (go || tap) {
        const float kx = go ? g_in.x : g_step.x, ky = go ? g_in.y : g_step.y, far_push = std::sqrt(kx * kx + ky * ky);
        V3 dir = body_way(kx, ky, held);
        const float speed = kReach * (0.10f + 0.28f * std::min(float(g_hold) / 0.5f, 1.f)) * (g_in.fast ? 2.f : 1.f);
        const float push = stick ? std::min(1.f, far_push) : 1.f; // a little push moves it slowly
        const float way = go ? speed * push * push * dt : kReach * 0.0022f * big * far_push;
        slide(dir, std::min(way, 0.05f));
    }
    if (const float px = std::sqrt(g_slide.x * g_slide.x + g_slide.y * g_slide.y); px > 0) {
        V3 dir = body_way(g_slide.x / px, g_slide.y / px, g_dragged);
        slide(dir, std::min(px * kHigh * kReach / 1080, 0.2f));
        g_dragged = true;
        g_rest = 0;
    } else if ((g_rest += dt) > 0.4f) g_dragged = false;
    auto spin = [](float degrees) {
        g_new.at.up = norm(flat(turn(g_new.at.up, g_new.at.n, -degrees / 57.29578f), g_new.at.n));
        g_angle = std::remainder(g_angle + degrees, 360.f);
        g_dirty = true;
    };
    g_spin = g_in.rot != 0 ? g_spin + dt : 0;
    if (g_in.rot != 0) spin(g_in.rot * (35.f + 105.f * std::min(float(g_spin), 1.f)) * dt * (g_in.fast ? 2.f : 1.f));
    if (g_step.rot != 0) spin(std::round(g_angle) + g_step.rot * big - g_angle);
    auto change = [](float& v, float to, float lo, float hi) {
        const float was = v;
        v = std::clamp(to, lo, hi);
        g_dirty |= v != was;
    };
    if (g_slide.wheel != 0) change(g_new.size, g_new.size * std::pow(1.04f, g_slide.wheel), 0.03f, 0.55f);
    if (const float pull = g_menu ? 0.f : kol::g_now.rt - kol::g_now.lt; pull != 0) change(g_new.size, g_new.size * std::exp(pull * std::fabs(pull) * dt * 1.2f), 0.03f, 0.55f);
    if (g_in.grow != 0) change(g_new.size, g_new.size * std::exp(g_in.grow * dt * (g_in.fast ? 1.6f : 0.8f)), 0.03f, 0.55f);
    if (g_step.grow != 0) change(g_new.size, (std::round(g_new.size * 1000) + g_step.grow * (g_in.fast ? 10.f : 1.f)) / 1000, 0.03f, 0.55f);
    if (g_in.fade != 0) change(g_new.opacity, g_new.opacity + g_in.fade * dt * (g_in.fast ? 0.8f : 0.4f), 0.1f, 1.f);
    if (g_step.fade != 0) change(g_new.opacity, (std::round(g_new.opacity * 100) + g_step.fade * big) / 100, 0.1f, 1.f);
    for (const auto& [v, on, step] : {std::tuple{&g_new.wide, g_in.wide, g_step.wide}, {&g_new.tall, g_in.tall, g_step.tall}}) {
        const float was = *v;
        if (on != 0) change(*v, *v + on * dt * (g_in.fast ? 1.f : 0.5f), -1.f, 1.f);
        if (step != 0) change(*v, (std::round(*v * 20) + step * (g_in.fast ? 4.f : 1.f)) / 20, -1.f, 1.f);
        // One end stays where it is: the middle goes half as far as the picture has grown. Where the skin ends it does not grow on.
        const bool tall = v == &g_new.tall;
        if (const float pull = tall ? g_pull.tall : g_pull.wide; pull != 0 && *v != was) {
            const float ratio = g_designs[size_t(g_new.design)].ratio, w = ratio >= 1 ? g_new.size : g_new.size * ratio;
            const float way = (tall ? w / ratio : w) * (std::exp2(*v) - std::exp2(was)) / 2 * pull;
            const Spot at = g_new.at;
            const V3 up = norm(flat(at.up, at.n)), to = tall ? up : cross(up, at.n), ahead = g_ahead;
            // Turned upright on the way, the end that has to stay would swing round the middle.
            if (slide(way < 0 ? to * -1 : to, std::fabs(way), false) < std::fabs(way) * 0.95f) g_new.at = at, g_ahead = ahead, *v = was;
            else g_angle = angle_of(g_new.at);
        }
    }
    g_step = {0, 0, 0, 0, g_step.zoom};
    g_slide = {};
}

// While placing, the mouse, or the right stick, turns the camera round the tattoo as it turns the game's own, and with the
// right button down the mouse moves the tattoo. The wheel makes the tattoo larger, with Shift it turns it, with the right
// button it brings the camera closer. In the panel mouse and wheel belong to the pointer, which the script draws, and the
// right button turns the camera.
void aim(V3 d) // the free camera looks from there
{
    d = norm(d);
    g_cam.yaw = std::atan2(d.y, d.x);
    g_cam.pitch = std::clamp(std::asin(std::clamp(d.z, -1.f, 1.f)), -1.45f, 1.45f);
}
void free_camera();
// While a tattoo is placed the camera always looks at it. Which side it looks from is the player's, or with g_auto it turns
// by itself so that it faces the skin.
bool g_auto = false;
std::string settings_file() { return g_dir + "ayarlar.txt"; }
void load_settings()
{
    int on = 0, prices = 1;
    if (FILE* f = fopen(settings_file().c_str(), "rb")) {
        if (fscanf(f, "auto_camera %d", &on) != 1) on = 0;
        if (fscanf(f, " prices %d", &prices) != 1) prices = 1; // written by a version before 0.3.10
        fclose(f);
    }
    g_auto = on == 1;
    g_prices = prices != 0;
}
void store_settings()
{
    if (FILE* f = fopen(settings_file().c_str(), "wb")) {
        fprintf(f, "auto_camera %d\nprices %d\n", int(g_auto), int(g_prices));
        fclose(f);
    } else logf("ayarlar.txt yazilamadi");
}
void change_auto()
{
    g_auto = !g_auto;
    if (g_cam.free == g_auto) free_camera();
    store_settings();
}
void turn_camera(float dt, uint32_t held)
{
    int mx = fare::g_dx.exchange(0), my = fare::g_dy.exchange(0);
    const float wheel = float(fare::g_wheel.exchange(0)) / 120;
    if (g_menu) return;
    if (wheel != 0 || std::abs(mx) + std::abs(my) > 1) tuslar::g_device = kol::NO_PAD;
    const float k = fare::per_pixel();
    const bool right = held & tuslar::bit_of(VK_RBUTTON);
    if (g_mode == PLACE) {
        if (right) g_slide.x += float(mx) * k, g_slide.y -= float(my) * k, mx = my = 0, g_step.zoom += wheel * 3;
        else if (held & tuslar::bit_of(VK_LSHIFT)) g_step.rot += wheel;
        else g_slide.wheel += wheel;
        if (g_cam.wait > 0) mx = my = 0; // the hand still moves from choosing the design, the camera is on its way
    } else if (g_mode == DRAW) { // as in the panel, and the wheel brings the camera closer; with Shift it is for the brush
        if (held & tuslar::bit_of(VK_LSHIFT)) g_point.wheel += wheel; else g_step.zoom += wheel * 3;
        if (held & tuslar::bit_of(VK_MBUTTON)) g_slide.x += float(mx) * k, g_slide.y += float(my) * k, mx = my = 0;
        else if (!right) g_point.x += float(mx) * k, g_point.y += float(my) * k, mx = my = 0;
        const kol::State& p = kol::g_now; // the left stick leads the pointer, the triggers change the brush
        const float push = std::sqrt(p.lx * p.lx + p.ly * p.ly), speed = 900 * push * dt * (held & tuslar::bit_of(VK_LSHIFT) ? .3f : 1.f);
        g_point.x += p.lx * speed, g_point.y -= p.ly * speed;
        g_point.wheel += (p.rt - p.lt) * dt * 9;
        g_cam.free = true;
    } else if (right) g_step.zoom += wheel * 3;
    else g_point.x += float(mx) * k, g_point.y += float(my) * k, g_point.wheel += wheel, mx = my = 0;
    if (g_mode == PLACE) {
        if (g_auto) return;
        if (!g_cam.free && g_cam.wait <= 0) free_camera(); // it has shown the tattoo from the front, now it is the player's
    }
    const kol::State& pad = kol::g_now;
    const bool stick = pad.rx != 0 || pad.ry != 0;
    if (!stick) g_cam.rest = false;
    if (stick && !g_cam.free && !g_cam.rest) free_camera(); // the button gives it back, and the stick has to be let go first
    if (!g_cam.free) return;
    const float by[2] = {float(mx) * 0.0028f + pad.rx * std::fabs(pad.rx) * 2.6f * dt, float(my) * 0.0028f - pad.ry * std::fabs(pad.ry) * 2.f * dt};
    g_mouse[0] += std::fabs(by[0]);
    g_mouse[1] += std::fabs(by[1]);
    g_cam.yaw = std::remainder(g_cam.yaw - by[0], 6.2831853f);
    g_cam.pitch = std::clamp(g_cam.pitch + by[1], -1.45f, 1.45f);
}
void free_camera()
{
    if (g_mode == OFF) return;
    g_cam.free = !g_cam.free;
    g_cam.rest = !g_cam.free;
    if (!g_cam.free) g_cam.wait = 0.6f;
    const bool placing = g_mode == PLACE && len(g_cam.out) > 0.5f; // it may still be on its way: from where it is going
    const V3 d = placing ? g_cam.out * g_cam.dist : g_cam.p - g_cam.look;
    if (g_cam.free && len(d) > 0.05f) {
        aim(d);
        g_cam.dist = len(d);
    } else if (!g_cam.free && g_mode == PLACE) g_cam.dist = std::min(g_cam.dist, 1.4f);
    else if (!g_cam.free && g_look < 0) g_cam.dist = kWhole;
    logf("kamera %s", g_cam.free ? "oyuncuda" : "dovmeyi izliyor");
}

// The body as it stands, in points about 4 cm apart: what may be between the camera and the tattoo.
struct Point { V3 p, n; bool head; };
std::vector<Point> g_cloud;
void see_body()
{
    static int side = -1;
    static bool posed = false, faced = false;
    const bool now = posed_now();
    if (!g_cloud.empty() && side == g_side && posed == now && faced == g_faced) return;
    side = g_side, posed = now, faced = g_faced;
    g_cloud.clear();
    const Mesh& m = g_body[g_side];
    float top = -9;
    for (const V3& p : m.p) top = std::max(top, p.z);
    std::vector<uint64_t> seen;
    for (size_t i = 0; i < m.p.size(); ++i) {
        const V3 p = m.p[i];
        const uint64_t at = uint64_t(int(std::floor(p.x * 25)) + 512) << 40 | uint64_t(int(std::floor(p.y * 25)) + 512) << 20 | uint64_t(int(std::floor(p.z * 25)) + 512);
        const V3 n = m.n[i]; // two surfaces facing each other close together, as between the legs, are two points
        const uint64_t way = std::fabs(n.x) > std::fabs(n.y) ? (n.x > 0 ? 0u : 1u) : (n.y > 0 ? 2u : 3u);
        seen.push_back(at << 3 | way << 1 | (p.z > top - 0.22f)); // sorted out below
    }
    std::vector<uint32_t> order(seen.size());
    for (uint32_t i = 0; i < order.size(); ++i) order[i] = i;
    std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) { return seen[a] < seen[b]; });
    for (size_t i = 0; i < order.size(); ++i)
        if (!i || seen[order[i]] != seen[order[i - 1]]) {
            const V3 at = poz::to_ped(g_frame, m.p[order[i]], now);
            g_cloud.push_back({at, norm(poz::to_ped(g_frame, m.p[order[i]] + m.n[order[i]] * 0.004f, now) - at), (seen[order[i]] & 1) != 0});
        }
}
// How much is in the way when the place is looked at from there: 0 nothing, 1 it is hidden.
// What is close by is the tattoo's own part of the body, except between the legs: the other leg counts however close.
float hidden(V3 p, V3 n, V3 dir, float dist, float size, bool on_head)
{
    float most = 0;
    for (const Point& q : g_cloud) {
        if (q.head && on_head) continue;
        const V3 d = q.p - p;
        const float s = dot(d, dir), r = q.head && !giysi::g_hairless ? 0.10f : 0.03f; // hair stands off the head
        if (s > dist + 0.12f || s < (p.z < -0.08f && q.p.z < -0.08f && p.x * q.p.x < 0 && dot(q.n, n) < -0.2f ? 0.004f : 0.06f)) continue;
        const float room = r + size * 0.35f * std::max(0.f, 1 - s / dist), off = len(d - dir * s);
        if (off < room + 0.04f) most = std::max(most, 1 - poz::smooth(room, room + 0.04f, off));
    }
    return most;
}
V3 follow(V3 d, V3 from, V3 to) // turned as the skin under it turned
{
    const V3 ax = cross(from, to);
    const float s = len(ax);
    return s < 1e-6f ? d : norm(turn(d, ax * (1 / s), std::atan2(s, dot(from, to))));
}
// Where to look from: as straight at the skin as can be, but not from high above or below, and past whatever is in front.
V3 best_view(const View& v, float dist, float size, V3 now)
{
    see_body();
    bool on_head = false;
    for (const Point& q : g_cloud) on_head |= q.head && len(q.p - v.p) < 0.06f;
    const V3 a = norm(std::fabs(v.n.z) < 0.9f ? flat({0, 0, 1}, v.n) : flat(g_frame.turn({0, -1, 0}), v.n)), b = cross(a, v.n);
    const V3 front = g_frame.turn({0, -1, 0});
    V3 best = v.n;
    float least = 1e9f;
    auto weigh = [&](V3 d, float tilt) {
        float cost = tilt + 4 * std::max(0.f, std::fabs(d.z) - 0.7f) + 0.1f * (1 - dot(d, front));
        if (v.p.z + d.z * dist < -0.9f) cost += 2; // under the floor
        if (len(now) > 0.5f) cost += 0.35f * std::acos(std::clamp(dot(d, now), -1.f, 1.f)); // it stays unless another is clearly better
        if (cost < least) cost += 3 * hidden(v.p, v.n, d, dist, size, on_head);
        if (cost < least) least = cost, best = d;
    };
    weigh(v.n, 0);
    if (len(now) > 0.5f) {
        const float t = std::acos(std::clamp(dot(now, v.n), -1.f, 1.f));
        if (t < 1.3f) weigh(now, t);
    }
    for (float t : {0.28f, 0.56f, 0.82f, 1.05f, 1.25f}) for (int i = 0; i < 12; ++i) {
        const float w = float(i) * 0.5235988f;
        weigh(norm(v.n * std::cos(t) + (a * std::cos(w) + b * std::sin(w)) * std::sin(t)), t);
    }
    return best;
}

void move_camera(float dt)
{
    g_cam.wait = std::max(0.f, g_cam.wait - dt);
    V3 look, from, up{0, 0, 1};
    const bool listed = g_mode == PANEL && g_look >= 0 && g_look < int(g_done[g_side].size());
    const bool draw = g_mode == DRAW, close = g_mode == PLACE || listed || draw;
    if (draw) {
        look = g_cam.focus;
        from = look + g_frame.turn({0, -1, 0}) * g_cam.dist; // free: see below
    } else if (close) {
        const View v = view_of(listed ? g_done[g_side][size_t(g_look)].at : g_new.at);
        // Up on the screen is carried along the skin and then turns slowly towards the world's up, so that it never flips.
        g_cam.cup = norm(carry(g_cam.cup, g_cam.n, v.n));
        const bool fresh = len(g_cam.out) < 0.5f;
        const float size = listed ? g_done[g_side][size_t(g_look)].size : g_new.size;
        const V3 before = fresh ? V3{} : follow(g_cam.out, g_cam.n, v.n);
        const V3 goal = best_view(v, g_cam.dist, size, before);
        g_cam.out = fresh ? goal : norm(before + (goal - before) * (1 - std::exp(-5 * dt)));
        g_cam.n = v.n;
        const V3 out = g_cam.out;
        V3 t = flat({0, 0, 1}, out); // the way on the skin that looks upright from there
        t = t - out * (dot(t, v.n) / std::max(0.3f, dot(out, v.n)));
        if (len(t) > 0.25f) {
            const float a = std::atan2(dot(cross(g_cam.cup, t), v.n), dot(g_cam.cup, t));
            const float most = listed ? 9.f : 1.8f * dt;
            if (std::fabs(a) < 1.6f || g_hold == 0) g_cam.cup = norm(turn(g_cam.cup, v.n, std::clamp(a, -most, most)));
        }
        look = v.p;
        from = v.p + out * g_cam.dist;
        up = norm(flat(g_cam.cup, out));
    } else { // the whole body
        look = {0, 0, -0.06f};
        from = look + g_frame.turn({0, -1, 0}) * g_cam.dist;
    }
    if (g_cam.free) {
        if (!close) g_cam.dist = std::max(g_cam.dist, 1.f); // not inside the body
        const V3 out{std::cos(g_cam.pitch) * std::cos(g_cam.yaw), std::cos(g_cam.pitch) * std::sin(g_cam.yaw), std::sin(g_cam.pitch)};
        from = look + out * g_cam.dist;
        up = norm(flat({0, 0, 1}, out));
    }
    { // in the middle of what the panel leaves free
        const V3 out = norm(from - look), aside = cross(norm(flat(up, out)), out) * (g_panel / 2 / 1080 * kHigh * g_cam.dist);
        look = look - aside;
        from = from - aside;
    }
    const float k = g_cam.set ? 1 - std::exp(-dt * (g_cam.free ? 16.f : close ? 9.f : 5.f)) : 1.f;
    g_cam.look = g_cam.look + (look - g_cam.look) * k;
    V3 go = (from - g_cam.p) * k;
    const float most = 3.f * dt; // between fingers the skin turns at once, the camera does not
    if (g_cam.set && g_mode == PLACE && !g_cam.free && len(go) > most) go = norm(go) * most;
    g_cam.p = g_cam.p + go;
    g_cam.up = norm(g_cam.up + (up - g_cam.up) * k);
    g_cam.set = true;
    const V3 f = norm(g_cam.look - g_cam.p), u = norm(flat(g_cam.up, f));
    static Spot named;
    static std::string part;
    static int named_side = -1;
    if (g_mode == PLACE && (part.empty() || named_side != g_side || len(named.p - g_new.at.p) > 0.002f)) named = g_new.at, named_side = g_side, part = where_is(g_body[g_side], named);
    char b[720];
    snprintf(b, sizeof b, "{\"px\":%.5f,\"py\":%.5f,\"pz\":%.5f,\"fx\":%.6f,\"fy\":%.6f,\"fz\":%.6f,\"ux\":%.6f,\"uy\":%.6f,\"uz\":%.6f,\"size\":%.4f,\"ang\":%.1f,\"ink\":%.3f,\"bad\":%d,\"flip\":%d,\"wrap\":%d,\"wide\":%.2f,\"tall\":%.2f,\"free\":%d,\"auto\":%d,\"n\":%d,\"dist\":%.3f,\"hair\":%d,\"edit\":%d,\"part\":\"%s\",\"price\":%d,\"need\":%u}",
             g_cam.p.x, g_cam.p.y, g_cam.p.z, f.x, f.y, f.z, u.x, u.y, u.z, g_new.size, g_angle, g_new.opacity, g_mode == PLACE && g_lost > 0.35f, g_new.flip, g_new.wrap && limb_of(g_body[g_side], g_new.at) >= 0, g_new.wide + 0.001f, g_new.tall + 0.001f, int(g_cam.free), int(g_auto),
             g_new.design, g_cam.dist, int(!giysi::g_hairless), int(g_edit.at >= 0), g_mode == PLACE ? part.c_str() : "", price_now(), missing_now());
    emit("nosee_ink:cam", b);
    send_areas();
    send_inks();
}

// --- the session ----------------------------------------------------------------------------------------------

bool fit_to_start(const Ped& p)
{
    return p && Call(0x4C80A64DFE011982, {p.lo, p.hi}).yes() && !Call(0x18AFB44582A4E077, {p.lo, p.hi}).yes() && quiet();
}
void undo_edit() // the one being changed goes back as it was
{
    if (g_edit.at < 0) return;
    std::vector<Tattoo>& d = g_done[g_side];
    d.insert(d.begin() + std::min(g_edit.at, int(d.size())), g_edit.was);
    g_edit.at = -1;
    ++g_change[g_side];
}
bool mount_designs();
yol::Why g_file = yol::GOOD;      // what came of the design file
const char* no_design_file()
{
    if (g_closed == 5) return "Your game's folder was not found: write it into nosee_ink/oyun.txt and restart the game";
    if (g_closed) return "Nosee Ink could not be made ready from your game: vise.log or ViceHook.log says why";
    if (g_file == yol::MISSING) return "nosee_ink.ttpf is missing in the nosee_ink folder: install the mod again";
    if (g_file == yol::DAMAGED) return "nosee_ink.ttpf is damaged: install the mod again";
    const char d = g_dir.empty() ? 0 : char(g_dir[0] & ~32); // LarpMoreBetter shows the game its own G: and T:, not the real drives
    return d == 'G' || d == 'T' ? "The design file could not be loaded: move the launcher to another drive than G: or T:" : "The game could not open the design file: vise.log or ViceHook.log says what was tried";
}
void enter()
{
    if (g_mode != OFF) return;
    if (g_dead && !g_closed && mount_designs()) g_mounted = true, g_dead = false; // asked for: once more
    if (g_dead) return note(no_design_file());
    const Ped p = subject();
    if (g_side < 0 || !g_models || !g_mounted) return note("The game is still loading, try again shortly");
    if (!g_body[g_side].ready() || g_designs.empty()) return note("Mod files are missing");
    if (!fit_to_start(p)) return note("Not now: you must be on foot and free to move");
    if (giysi::g_job.on || g_work) return note("Clothes are changing, try again shortly");
    if (!giysi::strip(p, g_side)) return note("Clothes cannot change right now, try again shortly");
    g_mode = PANEL;
    g_dress = false;
    giysi::g_hairless = false;
    giysi::g_other.clear();
    g_faced = false;
    g_frame = {};
    g_cam = {};
    g_cam.dist = kWhole;
    g_slide = g_point = {};
    g_edit.at = -1;
    g_look = -1;
    g_mouse[0] = g_mouse[1] = 0;
    g_since_input = 0;
    g_dirty = true;
    g_menu = false;
    tuslar::take(g_self);
    kullanici::open(true);
    poz::g_known = false;
    poz::g_restarts = 0;
    if (!poz::begin(p, deri::g_entity.load())) logf("T pozu kurulamadi, onsuz devam");
    logf("dovme modu acildi (%s)", g_side ? "Lucia" : "Jason");
    note("");
}
// The other of the two takes the player's place in everything here: skin, clothes, pose and camera, see subject(). The change
// itself is the one the game makes when the player switches characters, on_tick sees another body and another side. Asked
// again by the script until the session is on.
double g_partner_left = 0;      // seconds until the player is it again although nothing began or the clothes did not come back
void enter_partner()
{
    if (g_mode != OFF) return;
    if (g_dead) return note(no_design_file());
    if (!g_kit.machine) return note("You need a tattoo machine first: it is under Supplies in a studio");
    if (!partner()) return note("Your partner is not with you");
    if (!g_on_partner) {
        if (g_dress || giysi::g_job.on || g_work) return note("Clothes are changing, try again shortly");
        if (!fit_to_start(player())) return note("Not now: you must be on foot and free to move");
        g_on_partner = true;
        g_tell = true;
    }
    g_partner_left = 10;
    if (g_side >= 0 && g_side == 1 - player_side() && !g_dress) enter();
}
bool partner_done(double dt) // true: back to the player
{
    if (!g_on_partner) return false;
    if (!partner() || !player()) return true;
    if (g_mode != OFF) { g_partner_left = 15; return false; }
    if ((g_partner_left -= dt) <= 0) return true;
    return g_partner_left < 9 && !g_dress && !giysi::g_job.on && !g_work; // the script asks twice a second while it still wants it
}
// Undressed and left so: the game was closed, or the characters were switched meanwhile. They get their clothes back.
bool partner_waits(double dt)
{
    static double wait = 0;
    if (g_on_partner || g_mode != OFF || g_side < 0 || g_dress || g_work || giysi::g_job.on || giysi::g_worn[1 - g_side].empty()) return wait = 5, false;
    if ((wait -= dt) > 0) return false;
    wait = 30;
    return partner() && quiet();
}
void buy(int n) // -1: the machine, else a bottle
{
    if (g_mode != PANEL || g_on_partner || n < -1 || n >= atolye::kBottles) return;
    if (n < 0 && g_kit.machine) return note("You have a tattoo machine already");
    if (n >= 0 && g_kit.ink[size_t(n)] >= atolye::kMostUses) return note("You have enough of this ink");
    const atolye::Kit was = g_kit;
    if (n < 0) g_kit.machine = true; else g_kit.ink[size_t(n)] = std::min(g_kit.ink[size_t(n)] + atolye::kUses, atolye::kMostUses);
    if (!save_tattoos()) { g_kit = was; return note("It could not be saved, so it was not sold"); }
    pay(n < 0 ? atolye::kMachinePrice : atolye::kBottlePrice, "supplies");
    note(n < 0 ? "Tattoo machine bought" : (std::string(atolye::kNames[n]) + " ink bought").c_str());
}
void end_drawing();
void go_drawing(const Tattoo* t);
void leave()
{
    if (g_mode == OFF) return;
    undo_edit();
    if (g_mode == DRAW) end_drawing();
    g_mode = OFF;
    g_dirty = true;
    g_dress = true;
    kullanici::open(false);
    poz::end();
    deri::describe();
    logf("dovme modu kapandi: baskasina gitmeyen tus %u, poz %u kez (%d yeniden), liste %u, pisirme %u, bekleyen %u, hata %u", tuslar::g_kept.load(), poz::g_runs.load(), poz::g_restarts, deri::g_lists.load(), deri::g_bakes.load(),
         deri::g_pending.load(), deri::g_faults.load());
    note("");
}
void show_list(uint32_t id) // another save was loaded
{
    leave();
    for (int s = 0; s < 2; ++s) g_done[s].clear(), giysi::g_erased[s].clear(), giysi::g_pages[s].clear(), ++g_change[s];
    g_unknown.clear();
    g_kit = {};
    const bool own = id && read_list(list_file(id));
    if (!own) load_tattoos(), giysi::recall_erased(), giysi::recall_pages();
    logf("bu kaydin dovmeleri: liste %08x%s, Jason %zu, Lucia %zu, silinen %zu", id, own ? "" : id ? " YOK, ortak liste" : " (ortak)", g_done[0].size(), g_done[1].size(), giysi::g_erased[0].size() + giysi::g_erased[1].size());
    g_list = id;
    g_sent = 0;
    g_told.clear();
    g_look = -1;
    g_dirty = g_tell = true;
}
void follow_save(double dt, bool now)
{
    static double wait = 0;
    g_told_for += dt;
    if ((wait -= dt) > 0 && !now) return;
    wait = 0.2;
    uint32_t v = 0;
    if (!isaret::read(v)) return;
    if (!g_lists) g_lists = true, logf("kayitlarin dovmeleri ayri");
    if (!g_told.empty()) {
        if (v == g_sent) { // the save has it
            g_list = v;
            if (g_told_for > 1) g_sent = 0, g_told.clear();
            return;
        } else if (std::find(g_told.begin(), g_told.end(), v) != g_told.end()) {
            if (g_told_for < 1) return;
            g_told_for = 0;
            if (++g_told_times <= 20) { isaret::write(g_sent); return; }
            logf("oyun listeyi kayda almadi: %08x", g_sent);
            note("The game did not take the tattoos into its save");
            g_list = v; // they stay on until a save is loaded
            g_sent = 0;
            g_told.clear();
            return;
        }
    }
    if (v != g_list) show_list(v);
}
void face_it() // the camera starts over at the tattoo
{
    const View v = view_of(g_new.at);
    g_cam.n = v.n;
    g_cam.out = {};
    g_cam.cup = norm(flat({0, 0, 1}, v.n));
    g_cam.free = false;
    g_cam.wait = 0.6f;
    g_hold = 0;
    g_dirty = true;
}
float angle_of(const Spot& s) // how far the picture is turned from upright
{
    const V3 u = up_at(s);
    return angle_to(s, len(u) > 0.05f ? u : any_up(s.n));
}
void take_up(const Tattoo& t, float dist)
{
    g_new = t;
    drop_order();
    g_lost = 0;
    g_touch = 0;
    g_angle = angle_of(t.at);
    g_mode = PLACE;
    face_it();
    g_cam.dist = dist;
    g_look = -1;
    g_step = {};
    g_slide = {};
    note("");
}
void pick(int i)
{
    if (g_mode != PANEL || i < 0 || i >= int(g_designs.size())) return;
    if (!ready(i)) return note("The file of this design is missing");
    Tattoo t;
    if (g_last[g_side].set) t = g_last[g_side].t;
    else if (!start(g_body[g_side], t.at)) return note("No place to start was found");
    t.design = i;
    t.wide = t.tall = 0;
    t.tint = {};
    take_up(t, std::clamp(t.size * 5.6f, 0.6f, 1.6f));
}
void swap_design(int i) // another design where this one is
{
    if (g_mode != PLACE || i < 0 || i >= int(g_designs.size()) || i == g_new.design) return;
    if (!ready(i)) return note("The file of this design is missing");
    // A colour stays while one design of one ink follows another; else the inks have nothing to do with each other.
    if (g_designs[size_t(g_new.design)].inks.size() != 1 || g_designs[size_t(i)].inks.size() != 1) g_new.tint = {};
    g_new.design = i;
    g_new.wide = g_new.tall = 0; // they belong to the design
    g_dirty = true;
}
void next_part(int by)
{
    if (g_mode != PLACE || !by) return;
    const std::vector<Spot>& all = parts_of(g_body[g_side]);
    const std::string now = where_is(g_body[g_side], g_new.at);
    int at = by > 0 ? kPartCount - 1 : 0;
    for (int i = 0; i < kPartCount; ++i) if (now == kParts[i].name) at = i;
    for (int k = 0; k < kPartCount; ++k) {
        at = (at + (by > 0 ? 1 : kPartCount - 1)) % kPartCount;
        if (len(all[size_t(at)].up) < 0.5f) continue;
        g_new.at = all[size_t(at)];
        if (const V3 u = up_at(g_new.at); len(u) > 0.05f) g_new.at.up = norm(u);
        g_new.at.up = norm(flat(turn(g_new.at.up, g_new.at.n, -g_angle / 57.29578f), g_new.at.n)); // turned as it was
        face_it();
        g_cam.set = false; // a cut: on its way there the camera would go through the body
        return;
    }
}
void edit(int i, uint32_t change)
{
    if (g_mode != PANEL || change != g_change[g_side] || i < 0 || i >= int(g_done[g_side].size())) return;
    const Tattoo t = g_done[g_side][size_t(i)];
    if (!ready(t.design)) return note("The file of this design is missing");
    if (g_designs[size_t(t.design)].drawn && !g_kit.machine) return note("You need a tattoo machine first: it is under Supplies");
    g_edit.at = i;
    g_edit.was = t;
    g_done[g_side].erase(g_done[g_side].begin() + i);
    ++g_change[g_side];
    if (g_designs[size_t(t.design)].drawn) return go_drawing(&t);
    take_up(t, std::clamp(t.size * 5.6f, 0.6f, 1.6f));
}
void back() // another design may be tried in the same place
{
    if (g_mode != PLACE && g_mode != DRAW) return;
    if (g_mode == DRAW) end_drawing();
    else if (g_edit.at < 0) g_last[g_side].set = true, g_last[g_side].t = g_new;
    undo_edit();
    g_mode = PANEL;
    g_cam.dist = kWhole;
    g_cam.free = false;
    g_dirty = true;
    note("");
}
void confirm()
{
    if (g_mode != PLACE) return;
    if (g_touch && !(g_touch & ~g_new.hide)) return note("Switched off on every body area it is on");
    logf("dovme islendi: %s yer %.3f %.3f %.3f boy %.3f opaklik %.2f kayip %.2f", g_designs[size_t(g_new.design)].name.c_str(), g_new.at.p.x, g_new.at.p.y,
         g_new.at.p.z, g_new.size, g_new.opacity, g_lost);
    const int sum = price_now();
    if (const uint32_t none = missing_now()) {
        std::string s;
        for (int i = 0; i < atolye::kBottles; ++i) if (none >> i & 1) s += (s.empty() ? "" : ", ") + std::string(atolye::kNames[i]);
        return note(("Out of ink: " + s + ". A studio has it under Supplies").c_str());
    }
    std::vector<Tattoo>& d = g_done[g_side];
    const bool was = g_edit.at >= 0;
    if (g_on_partner && !was) g_kit.use(need_of(g_new));
    d.insert(was ? d.begin() + std::min(g_edit.at, int(d.size())) : d.end(), g_new);
    g_edit.at = -1;
    if (!was) g_last[g_side].set = true, g_last[g_side].t = {}, g_last[g_side].t.at = g_new.at;
    ++g_change[g_side];
    g_mode = PANEL;
    g_cam.dist = kWhole;
    g_cam.free = false;
    g_dirty = true;
    const bool ok = save_tattoos();
    if (ok) pay(sum, "tattoo");
    note(!ok ? "Tattoo done, but it could not be saved" : was ? "Tattoo changed" : g_lists ? "Tattoo done, it is part of your next save" : "Tattoo done");
}
void hair()
{
    if (g_mode == OFF || g_work || g_side < 0) return;
    switch (giysi::change_hair(subject(), g_side)) {
    case giysi::HAIR_OFF: return note("Hair hidden");
    case giysi::HAIR_ON: return note("Hair is back");
    case giysi::HAIR_NONE: return note("No hair to hide");
    default: return note("Hair cannot change right now, try again shortly");
    }
}
void look_at(int i)
{
    if (g_mode != PANEL || i == g_look) return;
    g_look = i >= 0 && i < int(g_done[g_side].size()) ? i : -1;
    g_cam.out = {};
    if (g_look < 0 && !g_cam.free) g_cam.dist = kWhole;
    if (g_look >= 0 && !g_cam.free) g_cam.dist = std::clamp(g_done[g_side][size_t(g_look)].size * 3.2f, 0.45f, 1.6f);
}
void drop(int i, uint32_t change) // change: of the list the player was looking at
{
    if (g_mode == PLACE || g_mode == DRAW || g_side < 0 || change != g_change[g_side] || i < 0 || i >= int(g_done[g_side].size())) return;
    g_done[g_side].erase(g_done[g_side].begin() + i);
    g_look = -1;
    ++g_change[g_side];
    g_dirty = true;
    note(save_tattoos() ? "Tattoo removed" : "Removed, but it could not be saved");
}
void drop_game(uint32_t hash)
{
    if (g_mode != PANEL) return;
    switch (giysi::erase_one(subject(), g_side, hash)) {
    case giysi::STARTED: g_fresh = 30; logf("oyun dovmesi silindi: %08x", hash); return note("In-game tattoo removed");
    case giysi::NOTHING: return note("You no longer have this tattoo");
    case giysi::NO_FILE: return note("The backup could not be written, nothing was removed");
    default: return note("Clothes are changing, try again shortly");
    }
}

void change_game_tattoos(Work w)
{
    if (g_mode != OFF || g_side < 0) return;
    const Ped p = subject();
    if (g_work || g_dress || giysi::g_job.on) return note("Clothes are changing, try again shortly");
    if (!fit_to_start(p)) return note("Not now: you must be on foot and free to move");
    switch (w == ERASE ? giysi::erase_tattoos(p, g_side) : giysi::return_tattoos(p, g_side)) {
    case giysi::STARTED: g_work = w; g_check = 0; return note(w == ERASE ? "Removing" : "Bringing back");
    case giysi::NOTHING: return note(w == ERASE ? "This character has no in-game tattoos" : "There are no tattoos to bring back");
    case giysi::NO_FILE: return note("The backup could not be written, nothing was removed");
    default: return note("Not possible right now, try again shortly");
    }
}
// The game may refuse or undo the change, so the result is read back from the player a moment later.
void check_game_tattoos(giysi::Step s, double dt)
{
    if (s == giysi::FAILED) { // what was to be erased stays on the list, keep_erased() tries again
        if (g_work == ERASE) g_keep = 6, g_fresh = 60;
        note(g_work == ERASE ? "The game refused, it will be tried again by itself" : "The game refused the change");
        g_work = NONE;
        return;
    }
    if (s == giysi::DONE) { g_check = 1.0; return; }
    if (g_check <= 0 || (g_check -= dt) > 0) return;
    const int left = giysi::after_change(subject(), g_side, g_work == RETURN);
    if (left < 0) { g_check = 0.5; return; }
    logf("oyun dovmeleri: is %d, uzerinde kalan %d, yedekte %zu", int(g_work), left, giysi::g_erased[g_side].size());
    g_keep = 4;
    g_fresh = g_work == ERASE ? 30 : 0;
    if (g_work == ERASE) giysi::out_of_save(g_side); // the game may have noted the old look in between
    note(g_work == RETURN ? "Tattoos are back" : left ? "Some tattoos could not be removed, see the log" : "In-game tattoos removed");
    g_work = NONE;
}

double number(const std::string& j, const char* key, double none = 0)
{
    const std::string k = std::string("\"") + key + "\":";
    const size_t p = j.find(k);
    if (p == std::string::npos) return none;
    const char* s = j.c_str() + p + k.size();
    if (!strncmp(s, "true", 4)) return 1;
    char* e = nullptr;
    const double v = strtod(s, &e);
    return e == s || !std::isfinite(v) ? none : v;
}
// --- drawing on the skin ----------------------------------------------------------------------------------------
// The script tells where the pointer is and which brush it has; here a line of sight goes from the camera through that
// place to the skin as it stands, and what it meets there is remembered as a place on the body at rest.

// The body as the camera sees it: rebuilt when either has moved.
struct {
    std::vector<V3> at;                 // each vertex in the ped's space
    std::vector<V3> seen;               // on the screen: 1080ths of its height from the middle, right and down; metres away
    std::vector<uint32_t> first, tri;   // the triangles over each square of the screen
    V3 eye, f, up;
    mercek::Lens lens;                  // what the picture above was made with
    uint32_t pulls = 0;                 // and with which g_real.turn
    int side = -1;
    bool posed = false, faced = false;
} g_sight;
// What the game itself says about the picture on the screen, asked for while somebody draws: see measure().
struct {
    mercek::Lens lens;                  // not ok: our own idea of the camera has to do
    std::vector<mercek::Pull> pulls;    // empty: the bones are where they should be
    mercek::Grown grown;                // how much larger the game shows the body than the model is
    uint32_t turn = 0;                  // counts the changes of these two
    float width = 1920;                 // of the screen, in 1080ths of its height; the script knows it
    float off[2]{}, left[2]{}, bone = 0, over = 0; // for the log: our idea against the game's, what is left with the lens (pixels, average and most); metres
    size_t points = 0, bones = 0;
} g_real;
constexpr int kTile = 40, kWideTiles = 72, kHighTiles = 27; // squares of the screen
struct World { uint64_t a = 0, b = 0; }; // a place as the game's natives pass it
World pack(V3 v) { World w; float f[4] = {v.x, v.y, v.z, 0}; memcpy(&w, f, sizeof w); return w; }
V3 unpack(const World& w) { float f[4]; memcpy(f, &w, sizeof w); return {f[0], f[1], f[2]}; }
bool place(const Ped& p, V3 v, World& out) // from the ped's space into the world
{
    const World w = pack(v);
    Call c(0x4F1ED7B7E7660CD7, {p.lo, p.hi, w.a, w.b});
    if (!c.ok || c.c.return_count < 2) return false;
    out = {c.c.returns[0], c.c.returns[1]};
    const V3 o = unpack(out);
    return std::isfinite(o.x + o.y + o.z);
}
bool shown(const World& w, float& x, float& y) // where the game has it on the screen
{
    alignas(16) float sx[4] = {-1}, sy[4] = {-1};
    Call c(0x3374F13934AF2850, {w.a, w.b, reinterpret_cast<uint64_t>(sx), reinterpret_cast<uint64_t>(sy)}); // GET_SCREEN_COORD_FROM_WORLD_COORD
    if (!c.yes() || !(sx[0] > 0 && sx[0] < 1 && sy[0] > 0 && sy[0] < 1)) return false;
    x = (sx[0] - .5f) * g_real.width, y = (sy[0] - .5f) * 1080;
    return true;
}
mercek::Lens our_lens()
{
    const V3 f = norm(g_cam.look - g_cam.p);
    return mercek::wanted(g_cam.p, f, norm(flat(g_cam.up, f)), 1080 / kHigh);
}
// The line has to be under the pointer from every side. Our camera is only what we ask the game for, and the pose only what
// we give it, so both are looked up: where the bones are, and where on the screen a few points around the skin are.
void measure(const Ped& p)
{
    World o, ax[3];
    const bool there = p && place(p, {}, o) && place(p, {1, 0, 0}, ax[0]) && place(p, {0, 1, 0}, ax[1]) && place(p, {0, 0, 1}, ax[2]);
    const V3 at = unpack(o), x = unpack(ax[0]) - at, y = unpack(ax[1]) - at, z = unpack(ax[2]) - at;
    if (!there || std::fabs(len(x) - 1) > .01f || std::fabs(len(y) - 1) > .01f || std::fabs(len(z) - 1) > .01f) { g_real.lens.ok = false, g_real.points = 0; return; }

    std::vector<mercek::Pull> pulls;
    float most = 0;
    const uint32_t known = poz::g_rest_known.load(std::memory_order_acquire);
    if (g_mode == DRAW && poz::g_on && !poz::g_failed) for (int i = 0; i < poz::kBones; ++i) {
        if (!(known >> i & 1)) continue;
        Call c(0xCB97E35A7D305AF1, {p.lo, p.hi, uint32_t(poz::g_bone[i])}); // GET_WORLD_POSITION_OF_ENTITY_BONE
        if (!c.ok || c.c.return_count < 2) continue;
        const V3 d = unpack({c.c.returns[0], c.c.returns[1]}) - at, rest = poz::g_at_rest[i], by = V3{dot(d, x), dot(d, y), dot(d, z)} - rest;
        if (!std::isfinite(by.x + by.y + by.z)) continue;
        pulls.push_back({rest, by});
        most = std::max(most, len(by));
    }
    g_real.bones = pulls.size(), g_real.bone = most;
    if (pulls.size() >= 6 && most < .2f) { // else it is not in this pose yet: what was found last stays
        const mercek::Grown grown = mercek::grown(pulls);
        float over = 0;
        for (const mercek::Pull& q : pulls) over = std::max(over, len(q.by));
        g_real.over = over;
        if (over < .0006f) pulls.clear();
        bool same = pulls.size() == g_real.pulls.size() && std::fabs(grown.by - g_real.grown.by) < .0002f && len(grown.go - g_real.grown.go) < .0002f;
        for (size_t i = 0; same && i < pulls.size(); ++i) same = len(pulls[i].by - g_real.pulls[i].by) < .0005f;
        if (!same) g_real.grown = grown, g_real.pulls = std::move(pulls), ++g_real.turn;
    }

    const mercek::Lens ours = our_lens();
    const V3 f = norm(g_cam.look - g_cam.p), up = norm(flat(g_cam.up, f)), right = cross(f, up);
    std::vector<mercek::Seen> seen;
    for (float deep : {.75f, 1.f, 1.3f}) for (const auto& [a, b] : {std::pair{0.f, 0.f}, {-330.f, -260.f}, {330.f, -260.f}, {-330.f, 260.f}, {330.f, 260.f}}) {
        const float gone = std::max(.12f, g_cam.dist) * deep, k = gone * kHigh / 1080;
        mercek::Seen s;
        World w;
        s.p = g_cam.p + f * gone + right * (a * k) - up * (b * k);
        if (place(p, s.p, w) && shown(w, s.x, s.y)) seen.push_back(s);
    }
    g_real.points = seen.size();
    if (seen.size() < 9) { g_real.lens.ok = false; return; }
    const auto off = mercek::miss(ours, seen);
    g_real.off[0] = off[0], g_real.off[1] = off[1];
    if (!g_real.lens.ok || mercek::miss(g_real.lens, seen)[0] > .5f) g_real.lens = mercek::fit(seen);
    if (!g_real.lens.ok) return;
    const auto left = mercek::miss(g_real.lens, seen);
    g_real.left[0] = left[0], g_real.left[1] = left[1];
    if (left[0] > 2 || left[1] > 5 || off[0] > 250) g_real.lens.ok = false; // that was no camera
}
struct Touch { V3 p, n, at; float away = 0, facing = 0; }; // on the body at rest; in the ped's space; from the camera; 1: straight on

void see_skin()
{
    auto& g = g_sight;
    const Mesh& m = g_body[g_side];
    const bool posed = posed_now();
    const V3 f = norm(g_cam.look - g_cam.p), up = norm(flat(g_cam.up, f));
    const mercek::Lens lens = g_real.lens.ok ? g_real.lens : our_lens();
    const bool same = g.side == g_side && g.posed == posed && g.faced == g_faced && g.pulls == g_real.turn && g.at.size() == m.p.size();
    if (same && !memcmp(g.lens.m, lens.m, sizeof lens.m) && len(g.lens.mid - lens.mid) < 1e-6f && g.lens.span == lens.span) return;
    if (!same) {
        g.at.resize(m.p.size());
        for (size_t i = 0; i < m.p.size(); ++i) g.at[i] = mercek::pulled(g_real.pulls, g_real.grown.at(poz::to_ped(g_frame, m.p[i], posed)));
        g.pulls = g_real.turn, g.side = g_side, g.posed = posed, g.faced = g_faced;
    }
    g.lens = lens, g.eye = lens.eye, g.f = f, g.up = up;
    g.seen.resize(g.at.size());
    for (size_t i = 0; i < g.at.size(); ++i) g.seen[i] = lens.at(g.at[i]);
    auto tiles = [&](const Tri& t, auto&& go) {
        const V3 a = g.seen[t.v[0]], b = g.seen[t.v[1]], c = g.seen[t.v[2]];
        if (std::min({a.z, b.z, c.z}) <= .02f) return;
        const int x0 = std::max(0, int(std::floor(std::min({a.x, b.x, c.x}) / kTile)) + kWideTiles / 2), x1 = std::min(kWideTiles - 1, int(std::floor(std::max({a.x, b.x, c.x}) / kTile)) + kWideTiles / 2);
        const int y0 = std::max(0, int(std::floor((std::min({a.y, b.y, c.y}) + 540) / kTile))), y1 = std::min(kHighTiles - 1, int(std::floor((std::max({a.y, b.y, c.y}) + 540) / kTile)));
        for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) go(size_t(y * kWideTiles + x));
    };
    g.first.assign(kWideTiles * kHighTiles + 1, 0);
    for (const Tri& t : m.t) tiles(t, [&](size_t i) { ++g.first[i + 1]; });
    for (size_t i = 1; i < g.first.size(); ++i) g.first[i] += g.first[i - 1];
    g.tri.resize(g.first.back());
    std::vector<uint32_t> next(g.first.begin(), g.first.end() - 1);
    for (uint32_t i = 0; i < m.t.size(); ++i) tiles(m.t[i], [&](size_t k) { g.tri[next[k]++] = i; });
}
bool touch(float x, float y, Touch& out) // what the camera sees there, 1080ths from the middle of the screen
{
    see_skin();
    const auto& g = g_sight;
    const Mesh& m = g_body[g_side];
    const int tx = int(std::floor(x / kTile)) + kWideTiles / 2, ty = int(std::floor((y + 540) / kTile));
    if (tx < 0 || ty < 0 || tx >= kWideTiles || ty >= kHighTiles) return false;
    float near_ = FLT_MAX;
    V3 w;
    const Tri* hit = nullptr;
    for (uint32_t k = g.first[size_t(ty * kWideTiles + tx)]; k < g.first[size_t(ty * kWideTiles + tx) + 1]; ++k) {
        const Tri& t = m.t[g.tri[k]];
        const V3 a = g.seen[t.v[0]], b = g.seen[t.v[1]], c = g.seen[t.v[2]];
        const float d = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
        if (std::fabs(d) < 1e-6f) continue;
        float v = ((x - a.x) * (c.y - a.y) - (y - a.y) * (c.x - a.x)) / d, u = ((b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x)) / d, o = 1 - u - v;
        if (o < -1e-4f || v < -1e-4f || u < -1e-4f) continue;
        o /= a.z, v /= b.z, u /= c.z; // what is far away is closer together on the screen
        const float z = 1 / (o + v + u);
        if (z >= near_) continue;
        near_ = z, w = {o * z, v * z, u * z}, hit = &t;
    }
    if (!hit) return false;
    const uint32_t (&v)[3] = hit->v;
    out.p = m.p[v[0]] * w.x + m.p[v[1]] * w.y + m.p[v[2]] * w.z;
    out.n = norm(m.n[v[0]] * w.x + m.n[v[1]] * w.y + m.n[v[2]] * w.z);
    out.at = g.at[v[0]] * w.x + g.at[v[1]] * w.y + g.at[v[2]] * w.z;
    out.away = near_;
    const V3 rest = cross(m.p[v[1]] - m.p[v[0]], m.p[v[2]] - m.p[v[0]]), now = norm(cross(g.at[v[1]] - g.at[v[0]], g.at[v[2]] - g.at[v[0]]));
    out.facing = dot(dot(rest, out.n) < 0 ? now * -1.f : now, norm(g.eye - out.at));
    return true;
}

struct Wet { uint32_t dab; V3 at; float r; uint32_t colour; bool on; };
struct {
    cizim::Ops ops;                      // finished strokes
    std::vector<cizim::Ops> undone;      // each what one undo took away
    std::shared_ptr<cizim::Op> live;     // the one being drawn
    bool skin = false;                   // the pointer is on the skin: the script goes ahead with the line
    bool down = false, idle = false;     // the button is down; this press does nothing any more
    float x = 0, y = 0, rest = 0;        // where the pointer was; how far it has to go until the next dab
    uint32_t had = 0;                    // inks of a drawing that is being changed: they were used already
    size_t dabs = 0;
    std::deque<Wet> wet;                 // not on the skin yet
    size_t sent = 0;                     // pieces of line the script has of them
    bool gone_on = false;                // the last dab of this stroke lies just before the next one
    uint32_t next = 0, picked = 0;       // the last dab of the picture that the skin is taking in
    bool taking = false;
    int part = -1;
} g_art;

constexpr size_t kWet = 36; // that many pieces of line the script draws, then the skin takes them in
bool line_grows() { return g_art.live && g_art.live->kind == cizim::BRUSH && g_art.sent < kWet && g_art.wet.size() < 1500; }
cizim::Ops drawing_now()
{
    cizim::Ops o = g_art.ops;
    if (g_art.live) o.push_back(std::make_shared<cizim::Op>(*g_art.live)); // it still grows
    return o;
}
uint32_t inks_of(const cizim::Op& o)
{
    if (o.kind == cizim::ERASE) return 0;
    if (o.kind == cizim::STAMP) return o.s ? atolye::needs(o.s->inks, o.s->tint) : 0;
    return 1u << (cizim::black(o.colour) ? int(atolye::BLACK) : int(atolye::bottle_of(boya::colour(o.colour))));
}
uint32_t inks_of(const cizim::Ops& all) { uint32_t n = 0; for (const auto& o : all) n |= inks_of(*o); return n; }
std::string names_of(uint32_t inks)
{
    std::string s;
    for (int i = 0; i < atolye::kBottles; ++i) if (inks >> i & 1) s += (s.empty() ? "" : ", ") + std::string(atolye::kNames[i]);
    return s;
}
bool ink_there(uint32_t inks) // says so when it is not
{
    const uint32_t none = g_kit.missing(inks & ~g_art.had);
    if (none) note(("Out of ink: " + names_of(none) + ". A studio has it under Supplies").c_str());
    return !none;
}
void send_art()
{
    size_t n = g_art.live ? 1 : 0;
    for (const auto& o : g_art.ops) n += !o->on;
    emit("nosee_ink:art", "{\"n\":" + std::to_string(n) + ",\"back\":" + std::to_string(g_art.undone.size()) + ",\"c\":" + std::to_string(int(g_art.picked) - 1) + "}");
    g_art.picked = 0;
}
void send_wet() // so that the line is under the pointer at once, however long the skin takes
{
    static std::string last;
    std::string t;
    size_t sent = 0;
    if (!g_art.wet.empty()) {
        see_skin();
        struct Point { float x, y, r; uint32_t colour; bool on; }; // on: the line goes on from the one before
        static std::vector<Point> all;
        all.clear();
        for (const Wet& w : g_art.wet) {
            const V3 o = g_sight.lens.at(w.at);
            if (o.z < .05f) continue;
            Point p{o.x, o.y, w.r * g_real.grown.by * g_sight.lens.reach / o.z, w.colour, false};
            if (!all.empty() && w.on) { const Point& b = all.back(); p.on = b.colour == p.colour && std::hypot(p.x - b.x, p.y - b.y) < std::max(2.5f, 1.3f * (p.r + b.r) / 2); }
            all.push_back(p);
        }
        std::vector<std::string> lines;
        auto put = [&](const Point& p) {
            char b[80];
            snprintf(b, sizeof b, "%.1f %.1f %.1f %u %d ", p.x, p.y, p.r, p.colour, int(p.on));
            lines.push_back(b);
            ++sent;
        };
        // The game draws few things in a frame: a straight piece of the line is sent as its two ends.
        for (size_t i = 0; i < all.size();) {
            put(all[i]);
            size_t to = i + 1;
            if (to == all.size() || !all[to].on) { i = to; continue; }
            for (size_t k = to + 1; k < all.size() && k < i + 60 && all[k].on && std::fabs(all[k].r - all[i].r) < std::max(.6f, all[i].r * .12f); ++k) {
                const float dx = all[k].x - all[i].x, dy = all[k].y - all[i].y, l = std::hypot(dx, dy);
                bool straight = l > .1f;
                for (size_t m = i + 1; straight && m < k; ++m) {
                    const float x = all[m].x - all[i].x, y = all[m].y - all[i].y, along = (x * dx + y * dy) / l;
                    straight = std::fabs(x * dy - y * dx) / l < .7f && along > -.5f && along < l + .5f;
                }
                if (!straight) break;
                to = k;
            }
            i = to;
        }
        size_t from = lines.size(); // a message has room for so many: the newest
        for (size_t n = 0; from && n + lines[from - 1].size() < 1200; --from) n += lines[from - 1].size();
        for (; from < lines.size(); ++from) t += lines[from];
    }
    g_art.sent = sent;
    const std::string all = "{\"t\":\"" + t + "\",\"on\":" + (g_art.skin && g_art.live ? "1" : "0") + "}";
    if (all == last || (last.empty() && t.empty() && !g_art.live)) return;
    last = all;
    emit("nosee_ink:wet", all);
}
void drawing_shown(const Result& r, bool on_skin)
{
    if (on_skin) { g_art.next = r.upto, g_art.taking = true; return; }
    if (!r.leaked || g_art.ops.empty() || g_art.ops.back()->id != r.leaked) return;
    g_art.ops.pop_back();
    --g_art.dabs;
    g_dirty = true;
    note("That area is not closed: draw a line all round it first");
    send_art();
}
void face_body() // the camera as it was at the start
{
    g_cam.focus = {0, 0, .22f};
    g_cam.dist = 1.7f;
    g_cam.free = true;
    aim(g_frame.turn({0, -1, 0}) + V3{0, 0, .05f});
    g_art.part = -1;
}
void draw_part(int by)
{
    if (!by) return;
    const std::vector<Spot>& all = parts_of(g_body[g_side]);
    for (int k = 0; k < kPartCount; ++k) {
        g_art.part = g_art.part < 0 ? by > 0 ? 0 : kPartCount - 1 : (g_art.part + (by > 0 ? 1 : kPartCount - 1)) % kPartCount;
        const Spot& s = all[size_t(g_art.part)];
        if (len(s.up) < .5f) continue;
        const View v = view_of(s);
        g_cam.focus = v.p;
        g_cam.dist = .75f;
        aim(best_view(v, g_cam.dist, .15f, {}));
        return note(kParts[g_art.part].name);
    }
}
void end_drawing()
{
    g_art = {};
    send_wet();
}
void go_drawing(const Tattoo* t) // t: a finished one, to go on with
{
    g_art = {};
    if (t) {
        g_art.ops = *g_designs[size_t(t->design)].drawn;
        g_art.dabs = cizim::dabs(g_art.ops);
        g_art.had = inks_of(g_art.ops);
    }
    g_mode = DRAW;
    drop_order();
    g_look = -1;
    g_step = {};
    g_slide = {};
    face_body();
    if (t) {
        const View v = view_of(t->at);
        g_cam.focus = v.p;
        g_cam.dist = std::clamp(t->size * 4, .5f, 1.7f);
        aim(best_view(v, g_cam.dist, t->size, {}));
    }
    g_dirty = true;
    note("");
    send_art();
}
void start_drawing()
{
    if (g_mode != PANEL) return;
    if (!g_kit.machine) return note("You need a tattoo machine first: it is under Supplies");
    go_drawing(nullptr);
}
void move_draw(float dt)
{
    const V3 f = norm(g_cam.look - g_cam.p), up = norm(flat(g_cam.up, f)), right = cross(f, up);
    g_cam.yaw = std::remainder(g_cam.yaw + g_in.rot * 1.8f * dt + g_step.rot * .7853982f, 6.2831853f);
    const float px = kHigh * g_cam.dist / 1080; // the skin goes with the mouse
    const V3 go = right * (g_in.x * .6f * g_cam.dist * dt + g_step.x * .05f * g_cam.dist - g_slide.x * px) + up * (g_in.y * .6f * g_cam.dist * dt + g_step.y * .05f * g_cam.dist + g_slide.y * px);
    g_cam.focus = g_cam.focus + go;
    g_cam.focus = {std::clamp(g_cam.focus.x, -.95f, .95f), std::clamp(g_cam.focus.y, -.95f, .95f), std::clamp(g_cam.focus.z, -1.05f, .85f)};
    g_step = {0, 0, 0, 0, g_step.zoom};
    g_slide = {};
    if (g_art.taking && deri::settled(g_side)) {
        g_art.taking = false;
        while (!g_art.wet.empty() && int32_t(g_art.wet.front().dab - g_art.next) <= 0) g_art.wet.pop_front();
    }
    send_wet();
}

void lift() // the stroke is finished
{
    g_art.down = g_art.idle = false;
    if (!g_art.live) return;
    if (Touch t; touch(g_art.x, g_art.y, t)) { // for the log: where the game shows the end of the line
        World w;
        float x = 0, y = 0;
        if (place(subject(), t.at, w) && shown(w, x, y)) logf("cizgi sonu: imlec %.1f %.1f, oyunda %.1f %.1f, uzaklik %.2f", g_art.x, g_art.y, x, y, t.away);
    }
    if (!g_art.live->d.empty()) g_art.ops.push_back(std::move(g_art.live));
    g_art.live = nullptr;
    send_art();
}
void put_dab(const Touch& t, float r, V3 at)
{
    cizim::Op& o = *g_art.live;
    o.d.push_back(cizim::dab(t.p, t.n, r));
    ++g_art.dabs;
    ++g_dabs;
    if (o.kind == cizim::BRUSH) g_art.wet.push_back({g_dabs, at, r, o.colour, g_art.gone_on && o.shape != cizim::SPRAY});
    g_art.gone_on = true;
    g_dirty = true;
}
void pen(const std::string& j)
{
    if (g_mode != DRAW) return;
    if (number(j, "on") == 0) return lift();
    auto num = [&](const char* k, double lo, double hi, double none) { return float(std::clamp(number(j, k, none), lo, hi)); };
    const float x = num("x", -1400, 1400, 0), y = num("y", -540, 540, 0), px = num("r", .3, 200, 3), gap = num("gap", .02, 3, .25);
    const int tool = int(number(j, "tool"));
    const uint32_t colour = uint32_t(num("c", 0, 0xFFFFFF, 0));
    const bool first = !g_art.down;
    auto radius = [&](const Touch& t) { return px * t.away / g_sight.lens.reach / g_real.grown.by; };
    if (first) {
        g_art.down = true, g_art.idle = false, g_art.gone_on = false, g_art.rest = 0, g_art.x = x, g_art.y = y;
        Touch t;
        const bool skin = touch(x, y, t);
        if (tool == 3) { // the ink there: that of the newest stroke over it
            g_art.idle = true;
            if (!skin) return;
            for (size_t i = g_art.ops.size(); i--;) {
                const cizim::Op& o = *g_art.ops[i];
                if (o.kind != cizim::BRUSH && o.kind != cizim::FILL) continue;
                for (const cizim::Dab& d : o.d) if (len(d.at() - t.p) < (o.kind == cizim::FILL ? .02f : d.radius() + .001f)) { g_art.picked = o.colour + 1; return send_art(); }
            }
            return note("There is no ink of this drawing");
        }
        if (g_art.dabs >= cizim::kMostDabs) { g_art.idle = true; return note("This drawing is full: save it and start another one"); }
        auto o = std::make_shared<cizim::Op>();
        o->id = cizim::next_id();
        o->kind = tool == 2 ? cizim::ERASE : tool == 4 ? cizim::STAMP : tool == 5 ? cizim::FILL : cizim::BRUSH;
        o->shape = cizim::Shape(int(num("shape", 0, cizim::kShapes - 1, 0)));
        o->alpha = num("a", .02, 1, 1);
        o->colour = colour;
        if (tool == 4) {
            const int d = int(number(j, "n", -1));
            g_art.idle = true;
            if (!skin || d < 0 || d >= int(g_designs.size()) || g_designs[size_t(d)].drawn) return;
            if (!ready(d)) return note("The file of this design is missing");
            auto s = std::make_shared<cizim::Stencil>();
            const Design& of = g_designs[size_t(d)];
            s->name = of.name, s->ratio = of.ratio, s->mask = of.mask, s->inks = of.inks;
            s->at = {t.p, t.n, any_up(t.n)};
            const View v = view_of(s->at); // its up is up on the screen
            if (const V3 u = along_skin(s->at, flat(norm(flat(g_cam.up, norm(g_cam.look - g_cam.p))), v.n)); len(u) > .02f) s->at.up = norm(u);
            s->at.up = norm(flat(turn(s->at.up, t.n, -num("rot", -360, 360, 0) / 57.29578f), t.n));
            s->size = std::clamp(2 * radius(t), .02f, .55f);
            if (number(j, "own") != 0) for (size_t i = 0; i < of.inks.size() && i < size_t(boya::kMost); ++i) s->tint[i] = boya::kSet | colour;
            o->s = s;
            o->d.push_back(cizim::dab(t.p, t.n, .001f));
        } else if (tool == 5) {
            g_art.idle = true;
            if (!skin) return;
            o->d.push_back(cizim::dab(t.p, t.n, .001f));
        }
        if (!ink_there(inks_of(*o))) { g_art.idle = true; return; }
        g_art.undone.clear();
        g_art.live = std::move(o);
        if (tool == 4 || tool == 5) {
            ++g_art.dabs, ++g_dabs;
            g_dirty = true;
            g_art.ops.push_back(std::move(g_art.live));
            g_art.live = nullptr;
        }
        send_art();
    }
    if (g_art.idle || !g_art.live) return;
    const bool spray = g_art.live->kind == cizim::BRUSH && g_art.live->shape == cizim::SPRAY;
    const float step = std::max(spray ? 2.f : .6f, 2 * px * gap), way = std::hypot(x - g_art.x, y - g_art.y);
    auto here = [&](float at) {
        const float k = way > 0 ? at / way : 0, cx = g_art.x + (x - g_art.x) * k, cy = g_art.y + (y - g_art.y) * k;
        Touch t;
        if (!spray) { // skin that turns away from the camera is not drawn on
            if (g_art.skin = touch(cx, cy, t) && t.facing > .12f; g_art.skin) put_dab(t, radius(t), t.at);
            else g_art.gone_on = false;
            return;
        }
        static uint32_t seed = 2463534242u;
        auto chance = [] { seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5; return float(seed >> 8) / 16777216.f; };
        for (int i = 0; i < 4; ++i) {
            const float w = 6.2831853f * chance(), d = px * std::sqrt(chance());
            if (touch(cx + d * std::cos(w), cy + d * std::sin(w), t) && t.facing > .12f) put_dab(t, std::max(.0005f, radius(t) * (.05f + .07f * chance())), t.at);
        }
    };
    int left = 500; // a jump over the whole screen in one frame
    if (first) here(0), g_art.rest = step;
    else {
        float at = g_art.rest;
        for (; at <= way && left--; at += step) here(at);
        g_art.rest = std::max(0.f, at - way);
    }
    g_art.x = x, g_art.y = y;
    if (g_art.dabs >= cizim::kMostDabs) { lift(); g_art.down = g_art.idle = true; return note("This drawing is full: save it and start another one"); }
    if (g_art.live->d.size() >= cizim::kLong) { // copied for every picture: in pieces, only the last one is
        auto o = std::make_shared<cizim::Op>(*g_art.live);
        g_art.ops.push_back(std::move(g_art.live));
        o->id = cizim::next_id(), o->on = true;
        o->d.clear();
        g_art.live = std::move(o);
    }
}
void undo_stroke()
{
    if (g_mode != DRAW || g_art.down || g_art.ops.empty()) return;
    cizim::Ops away;
    for (bool more = true; more && !g_art.ops.empty(); g_art.ops.pop_back()) more = g_art.ops.back()->on, away.insert(away.begin(), g_art.ops.back());
    g_art.dabs -= cizim::dabs(away);
    g_art.undone.push_back(std::move(away));
    g_art.wet.clear();
    g_dirty = true;
    send_art();
}
void redo_stroke()
{
    if (g_mode != DRAW || g_art.down || g_art.undone.empty()) return;
    g_art.dabs += cizim::dabs(g_art.undone.back());
    for (auto& o : g_art.undone.back()) g_art.ops.push_back(std::move(o));
    g_art.undone.pop_back();
    g_dirty = true;
    send_art();
}
void save_drawing() // it becomes a tattoo like any other: in the list, in the save, with a name of its own
{
    if (g_mode != DRAW) return;
    lift();
    if (!cizim::any(g_art.ops)) return note("There is nothing drawn yet");
    const uint32_t need = inks_of(g_art.ops) & ~g_art.had;
    if (!ink_there(need)) return;
    const std::vector<uint8_t> b = cizim::pack(g_art.ops);
    const std::string name = cizim::name_of(b);
    int d = design_named(name.c_str());
    if (d < 0) {
        CreateDirectoryA((g_dir + "cizimler").c_str(), nullptr);
        const std::string path = drawing_file(name), tmp = path + ".yeni";
        std::ofstream f(tmp, std::ios::binary);
        f.write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size()));
        f.close();
        if (!f || !MoveFileExA(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) { DeleteFileA(tmp.c_str()); return note("The drawing could not be saved"); }
        d = design_of_drawing(name, std::make_shared<cizim::Ops>(g_art.ops));
    }
    // Its middle and its size, for the list and the camera
    V3 mid, out;
    size_t n = 0;
    for (const auto& o : g_art.ops) if (o->kind != cizim::ERASE) for (const cizim::Dab& k : o->d) mid = mid + k.at(), out = out + k.out(), ++n;
    mid = mid * (1 / float(n));
    Tattoo t;
    t.design = d, t.opacity = 1, t.size = .03f;
    const cizim::Dab* nearest_one = nullptr;
    for (const auto& o : g_art.ops) if (o->kind != cizim::ERASE) for (const cizim::Dab& k : o->d) {
        t.size = std::max(t.size, 2 * (len(k.at() - mid) + (o->s ? o->s->size / 2 : k.radius())));
        if (!nearest_one || len(k.at() - mid) < len(nearest_one->at() - mid)) nearest_one = &k;
    }
    t.size = std::clamp(t.size, .03f, .7f);
    if (!(len(out) > .3f * float(n) && place(g_body[g_side], mid, norm(out), any_up(norm(out)), t.at)) && !place(g_body[g_side], nearest_one->at(), nearest_one->out(), any_up(nearest_one->out()), t.at)) return note("The drawing could not be saved");
    std::vector<Tattoo>& all = g_done[g_side];
    const bool was = g_edit.at >= 0;
    g_kit.use(need);
    all.insert(was ? all.begin() + std::min(g_edit.at, int(all.size())) : all.end(), t);
    g_edit.at = -1;
    ++g_change[g_side];
    logf("cizim islendi: %s, %zu cizgi, %zu nokta, %.0f cm", name.c_str(), g_art.ops.size(), g_art.dabs, t.size * 100);
    end_drawing();
    g_mode = PANEL;
    g_cam.dist = kWhole;
    g_cam.free = false;
    g_dirty = true;
    note(!save_tattoos() ? "Tattoo done, but it could not be saved" : was ? "Tattoo changed" : g_lists ? "Tattoo done, it is part of your next save" : "Tattoo done");
}
void VISE_CALL on_cmd(void*, vise_str_view_t, vise_str_view_t data)
{
    const std::string j(data.data ? data.data : "", data.data ? data.len : 0);
    auto act = [&](const char* a) { return j.find(std::string("\"act\":\"") + a + "\"") != std::string::npos; };
    g_since_input = 0;
    if (act("move")) {
        auto axis = [&](const char* k) { return float(std::clamp(number(j, k), -1.0, 1.0)); };
        g_in = {axis("x"), axis("y"), axis("rot"), axis("grow"), axis("zoom"), axis("fade"), axis("wide"), axis("tall"), number(j, "fast") != 0};
        g_pull = {axis("pwide"), axis("ptall")};
        g_menu = number(j, "menu") != 0;
        if (const double w = number(j, "scr", 0); w > 1000 && w < 6000) g_real.width = float(w);
        if (const double w = number(j, "panel", -9999); w > -1500 && w < 1500) g_panel = float(w); // below 0: it is on the right
        auto steps = [&](const char* k, float& to) { to = std::clamp(to + float(std::clamp(number(j, k), -5.0, 5.0)), -20.f, 20.f); };
        steps("sx", g_step.x); steps("sy", g_step.y); steps("srot", g_step.rot); steps("sgrow", g_step.grow); steps("szoom", g_step.zoom); steps("sfade", g_step.fade); steps("swide", g_step.wide); steps("stall", g_step.tall);
    } else if (act("hello")) g_tell = g_hello = true, send_designs(), send_user();
    else if (act("enter")) { if (number(j, "partner") != 0) enter_partner(); else if (!g_on_partner) enter(); }
    else if (act("prices")) g_prices = number(j, "on") != 0, store_settings(), g_tell = true;
    else if (act("buy")) buy(int(number(j, "n", -2)));
    else if (act("draw")) start_drawing();
    else if (act("pen")) pen(j);
    else if (act("art_undo")) undo_stroke();
    else if (act("art_redo")) redo_stroke();
    else if (act("art_save")) save_drawing();
    else if (act("desk")) tuslar::g_desk.left = 0.6; // the script says so again as long as the player is there
    else if (act("exit")) leave();
    else if (act("pick")) pick(int(number(j, "n", -1)));
    else if (act("ok")) confirm();
    else if (act("folder")) kullanici::show_folder();
    else if (act("view")) { if (g_mode == DRAW) face_body(); else if (g_mode == PLACE) change_auto(); else if (g_cam.free) free_camera(); }
    else if (act("near")) { if (g_mode == PANEL && g_look < 0) g_cam.dist = g_cam.dist > 2 ? 1.5f : kWhole; }
    else if (act("swap")) swap_design(int(number(j, "n", -1)));
    else if (act("part")) { if (g_mode == DRAW) draw_part(int(number(j, "d"))); else next_part(int(number(j, "d"))); }
    else if (act("edit")) edit(int(number(j, "n", -1)), uint32_t(number(j, "v")));
    else if (act("hair")) hair();
    else if (act("look")) look_at(int(number(j, "n", -1)));
    else if (act("drop")) drop(int(number(j, "n", -1)), uint32_t(number(j, "v")));
    else if (act("drop_game")) drop_game(uint32_t(number(j, "h")));
    else if (act("flip") && g_mode == PLACE) g_new.flip ^= 1, g_dirty = true;
    else if (act("area") && g_mode == PLACE) { // n: which; on: shown there
        const int n = int(number(j, "n", -1));
        if (n < 0 || n >= kPartCount) return;
        if (number(j, "on") != 0) g_new.hide &= ~(1u << n); else g_new.hide |= 1u << n;
        g_dirty = true;
    }
    else if (act("tint") && g_mode == PLACE) { // n: which ink, -1 all of them; c: red << 16 | green << 8 | blue, -1 as it was
        const int n = int(number(j, "n", -1)), c = int(std::clamp(number(j, "c", -1), -1., double(0xFFFFFF)));
        for (int i = 0; i < int(g_designs[size_t(g_new.design)].inks.size()) && i < boya::kMost; ++i) if (n < 0 || n == i) g_new.tint[size_t(i)] = c < 0 ? 0 : boya::kSet | uint32_t(c);
        g_dirty = true;
    }
    else if (act("wrap") && g_mode == PLACE) {
        g_new.wrap ^= 1;
        g_dirty = true;
        note(g_new.wrap && limb_of(g_body[g_side], g_new.at) < 0 ? "Wrap works on arms and legs" : "");
    }
    else if (act("back")) back();
    else if ((act("undo") || act("clear")) && g_mode != PLACE && g_mode != DRAW && g_side >= 0 && !g_done[g_side].empty()) {
        if (act("clear")) g_done[g_side].clear(); else g_done[g_side].pop_back();
        ++g_change[g_side];
        g_dirty = true;
        note(save_tattoos() ? "Removed" : "Removed, but it could not be saved");
    } else if (act("erase_game")) change_game_tattoos(ERASE);
    else if (act("return_game")) change_game_tattoos(RETURN);
}

void redress(double dt)
{
    const giysi::Step s = giysi::step(dt);
    if (g_work) return check_game_tattoos(s, dt);
    if (s == giysi::DONE) giysi::g_other.clear();
    if (s == giysi::DONE && giysi::g_job.dress && g_dress && g_mode == OFF) { // the clothes are back
        g_dress = false;
        giysi::g_worn[g_side].clear();
        giysi::g_bare[g_side].clear();
        giysi::store();
    } else if (s == giysi::FAILED) {
        g_retry = 2;
        if (g_mode != OFF && !giysi::g_other.empty()) {
            giysi::g_hairless = !giysi::g_hairless;
            giysi::g_bare[g_side] = giysi::g_other;
            giysi::g_other.clear();
            giysi::store();
            note("The game did not change the hair");
        } else if (g_mode != OFF) logf("soyunma tamamlanmadi, giyinik devam");
    }
    if (s != giysi::IDLE || !g_dress || g_mode != OFF || (g_retry -= dt) > 0) return;
    g_retry = 2;
    if (giysi::g_worn[g_side].empty()) { g_dress = false; return; }
    giysi::Outfit now;
    const Ped p = subject();
    if (!p || !quiet() || !giysi::worn_by(p, now)) return;
    if (giysi::undressed_still(now, g_side)) giysi::put_on(p, giysi::g_worn[g_side], true);
    else { // something else was put on meanwhile (another save, a mission): leave that alone
        logf("uzerinde baska kiyafet var, yedek birakildi");
        g_dress = false;
        giysi::g_worn[g_side].clear();
        giysi::g_bare[g_side].clear();
        giysi::store();
    }
}

void keep_erased(double dt)
{
    if (g_mode != OFF || g_work || g_dress || giysi::g_job.on) return;
    g_fresh -= dt;
    if ((g_keep -= dt) > 0) return;
    g_keep = 4;
    const Ped p = subject();
    if (giysi::g_erased[g_side].empty() || !quiet()) return;
    if (g_fresh <= 0) {
        if (giysi::forget_new_ones(p, g_side)) g_fresh = 60, g_keep = 0;
        return;
    }
    if (fit_to_start(p)) giysi::keep_erased(p, g_side);
    else g_fresh += 4; // driving, in a scene: wait
}

bool mount(const char* path)
{
    __try { return game<uint8_t (*)(const char*)>(S_LOAD)(path) != 0; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool mount_designs()
{
    std::string told;
    g_file = yol::hand_over(yol::wide(g_dir + "nosee_ink.ttpf"), &mount, told);
    logf("tasarim dokulari: %s (%s)", g_file == yol::GOOD ? "yuklendi" : "YUKLENEMEDI", told.c_str());
    return g_file == yol::GOOD;
}
// The studios are models of our own in the place of models the game does not use. When VISE did not take them, the game's
// own ones would stand there as white blocks, one of them sixty metres long: the script must know. VISE names every file it
// puts in place and says how many it found. A linked folder it leaves out without a word, then it found fewer than there are.
// A log that says neither proves nothing: nothing is switched off then.
HMODULE g_vicehook = nullptr; // the ViceHook that runs us, null under VISE
// 0: all is well, 1: the files are not there, 2: a linked folder, 3: turned down or left out, 4: the path is too long,
// 9: the launcher is on a drive whose letter the game keeps for itself, 10: VISE could not hook the place where the game
// takes its files (its "prologue_mismatch", so far with launchers that run the game in their "Native" way), 11: the part of
// VISE that loads files does not run. In 10 VISE still counts every file as found, only none of them is ever used.
int stream_trouble(const std::string& root)
{
    if (g_vicehook) return 0;
    if (GetFileAttributesA((root + "vise_core.dll").c_str()) == INVALID_FILE_ATTRIBUTES) return 0; // ViceHook has another loader
    static const char* const kRooms[2] = {"prop_am_veh_dump_batch_slod", "prop_am_veh_flatdeck_batch_slod"};
    const std::string own = root + "mods\\stream\\nosee_ink";
    for (const char* n : kRooms) if (GetFileAttributesA((own + "\\" + n + ".zdr").c_str()) == INVALID_FILE_ATTRIBUTES) return 1;
    std::ifstream f(root + "vise.log", std::ios::binary);
    bool turned_down = false, too_long = false, hooked = false, plugins = false, vfs = false;
    long long found = -1;
    size_t read = 0;
    for (std::string l; read < (16u << 20) && std::getline(f, l); read += l.size()) {
        if (l.find("loaded plugin '") != std::string::npos) plugins = true;
        if (l.find("vise-vfs") != std::string::npos) vfs = true;
        if (l.find("[vise-vfs]") == std::string::npos) continue;
        if (l.find("hooked strPackfileManager") != std::string::npos) hooked = true;
        if (const size_t s = l.find("initial stream scan: "); s != std::string::npos) found = atoll(l.c_str() + s + 21);
        if (l.find("stream file(s) exceeding") != std::string::npos) too_long = true;
        if (l.find("[stream:") == std::string::npos || (l.find(kRooms[0]) == std::string::npos && l.find(kRooms[1]) == std::string::npos)) continue;
        if (l.find("[stream:bind_failed") != std::string::npos && l.find("reserves drive") != std::string::npos) return 9;
        if (l.find("[stream:sync_error") == std::string::npos && l.find("[stream:bind_failed") == std::string::npos && l.find("[stream:skipped_loaded") == std::string::npos) return 0;
        turned_down = true;
    }
    if (turned_down) return 3;
    if (found > 0 && !hooked) return 10;
    if (plugins && !vfs) return 11;
    long long there = 0;
    std::error_code ec;
    for (std::filesystem::recursive_directory_iterator i(root + "mods\\stream", std::filesystem::directory_options::skip_permission_denied, ec), end; !ec && i != end; i.increment(ec)) there += i->is_regular_file(ec);
    if (const DWORD a = GetFileAttributesA(own.c_str()); a & FILE_ATTRIBUTE_REPARSE_POINT) // the walk does not go into a link
        for (std::filesystem::directory_iterator i(own, ec), end; !ec && i != end; i.increment(ec)) ++there;
    if (found < 0 || found >= there) return 0;
    if (too_long) return 4;
    for (std::string d = own; d.size() > 3; d.resize(d.find_last_of('\\')))
        if (const DWORD a = GetFileAttributesA(d.c_str()); a != INVALID_FILE_ATTRIBUTES && a & FILE_ATTRIBUTE_REPARSE_POINT) return 2;
    return 3;
}
uintptr_t entity_of(const Ped& p)
{
    alignas(16) uint64_t h[2] = {p.lo, p.hi};
    return seh_ptr(S_ENTITY, uintptr_t(h));
}

void VISE_CALL on_tick(void*, double dt)
{
    dt = std::clamp(dt, 0.0, 0.25);
    send_queued();
    take_user();
    // Changed here and nowhere else, so that everything below sees one of them in the whole tick.
    static bool on_partner = false;
    if (partner_done(dt)) g_on_partner = false, g_tell = true;
    else if (partner_waits(dt)) g_on_partner = true, g_partner_left = 15;
    const bool swapped = std::exchange(on_partner, g_on_partner) != g_on_partner;
    static beden::Watch watch;
    Ped p = subject();
    const int me = p ? player_side() : -1;
    uintptr_t e = me >= 0 ? entity_of(p) : 0;
    watch.see(p, e, dt, swapped, &entity_of);
    const int side = watch.held && g_side >= 0 ? g_side : me < 0 ? -1 : g_on_partner ? 1 - me : me;
    if (!g_models) g_models = deri::read_models();
    // A few times with a pause and then never again: asked in every frame, a file that is not there makes the whole game slow.
    static int tries = 0;
    static double wait = 0;
    if (g_models && !g_mounted && !g_dead && (wait -= dt) <= 0) {
        g_mounted = mount_designs();
        wait = 2;
        if (!g_mounted && ++tries >= 4) g_dead = true, note(no_design_file());
    }
    if (g_hello && p) {
        g_hello = false;
        g_sheets_told = -1;
        const int why = g_closed ? g_closed : stream_trouble(g_dir.substr(0, g_dir.size() - strlen("nosee_ink\\")));
        if (why) logf("the studio files are not loaded (%d): %s", why, why == 1 ? "mods\\stream\\nosee_ink is not complete, run the setup again" : why == 9 ? "GTA VI keeps this drive letter for itself: move the launcher folder to C:, D:, E: or F:" : why == 10 ? "VISE could not hook the game's file loader with this launcher: update VISE, or switch the launcher from Native to its other way" : why == 11 ? "vise-vfs.asi does not run: install VISE again" : why > 4 ? "see above" : why == 2 ? "VISE skips linked folders (symlinks)" : why == 4 ? "the path of the launcher folder is too long" : "VISE left them out or turned them down, see the lines of vise-vfs");
        emit("nosee_ink:stream", "{\"why\":" + std::to_string(why) + "}");
    }
    tell_sheets(dt);
    if (!tuslar::g_block) tuslar::desk(dt);
    if (tuslar::g_desk.left > 0 && g_mode == OFF) {
        char k[80];
        snprintf(k, sizeof k, "{\"e\":%d,\"r\":%d,\"d\":%d}", tuslar::g_desk.e, tuslar::g_desk.pad, tuslar::g_device);
        emit("nosee_ink:desk", k);
    }
    if (g_dead) { if (g_tell) send_state(); return; } // still says why when somebody asks
    // A save was loaded, see beden.h: hand our pictures over again and paint anew. Without this the tattoos are gone until
    // the game is started again.
    if (watch.gone && g_mounted) g_mounted = false, tries = 0, wait = 1;
    if (watch.gone) logf("yeni beden, eskisi yok");
    if (!e || watch.gone) g_fresh = 60, g_keep = 3;
    if (e) follow_save(dt, side != g_side || watch.other);
    else g_sent = 0, g_told.clear();
    if (side != g_side || !e || watch.other) {
        if (side != g_side || g_mode != OFF || watch.gone) {
            leave();
            giysi::stop();
            g_work = NONE;
            deri::forget();
            drop_order();
            g_side = side;
            g_dress = side >= 0 && !giysi::g_worn[side].empty();
            g_dirty = side >= 0 && !g_done[side].empty();
            g_tell = true;
        }
    }
    if (g_side >= 0) deri::g_who.store(g_side, std::memory_order_release);
    deri::g_entity.store(e, std::memory_order_release);
    if (g_side < 0 || !e) { if (g_tell) send_state(); return; }

    if (g_mode != OFF) {
        g_since_input += dt;
        // The script went silent, the player died, a cutscene began: never leave the player standing there.
        const Ped self = player();
        if (g_since_input > 1.5 || Call(0x18AFB44582A4E077, {p.lo, p.hi}).yes() || (g_on_partner && Call(0x18AFB44582A4E077, {self.lo, self.hi}).yes()) || Call(0x5729033625EDA6F2).yes() || Call(0xAD6886E212DF34E0).yes()) leave();
    }
    redress(dt);
    keep_erased(dt);
    tuslar::g_placing = g_mode == PLACE || g_mode == DRAW;
    poz::g_rest.store(g_mode == DRAW, std::memory_order_release);
    const tuslar::Now keys = tuslar::tick(g_mode != OFF && !g_menu && g_since_input < 0.5, dt);
    fare::tick(g_mode != OFF, !g_menu && g_since_input < 0.5, g_self);
    if (g_mode != OFF) {
        turn_camera(float(dt), keys.held);
        char k[200];
        snprintf(k, sizeof k, "{\"m\":%u,\"p\":%u,\"l\":%u,\"r\":%u,\"d\":%d,\"x\":%.1f,\"y\":%.1f,\"w\":%.2f}", keys.held, keys.hit, keys.held_long, keys.step, tuslar::g_device, g_point.x, g_point.y, g_point.wheel);
        g_point = {};
        emit("nosee_ink:keys", k);
        if (poz::keep(p, e, dt)) g_faced = false, logf("T pozu yeni iskelete gecti (%d. kez)", poz::g_restarts);
        for (uint32_t c : kControls) Call(0xF863094301664992, {0, c, 0});
        if (!g_faced && poz::g_ready.load(std::memory_order_acquire)) {
            g_faced = true;
            g_frame = poz::facing(g_body[g_side]);
            const poz::Arm& a = poz::g_arm[0];
            logf("T pozu hazir: omuz %.2f %.2f %.2f dirsek %.2f %.2f %.2f bilek %.2f %.2f %.2f", a.s.x, a.s.y, a.s.z, a.e.x, a.e.y, a.e.z, a.w.x, a.w.y, a.w.z);
            int soft = 0;
            for (int b : poz::g_soft_bone) soft += b >= 0;
            logf("omuz kemikleri: %d / %d dondu, omuz sonra %.2f %.2f %.2f", soft, poz::kSoftBones, a.s2.x, a.s2.y, a.s2.z);
            const poz::Leg& l = poz::g_leg[0];
            if (poz::g_legs) logf("bacaklar acildi: kalca %.2f %.2f %.2f bilek %.2f %.2f %.2f, sonra %.2f %.2f %.2f", l.h.x, l.h.y, l.h.z, l.a.x, l.a.y, l.a.z, l.a2.x, l.a2.y, l.a2.z);
            else logf("bacaklar acilamadi: kemik %d %d %d", poz::g_bone[poz::L_THIGH], poz::g_bone[poz::L_CALF], poz::g_bone[poz::L_FOOT]);
        }
        if (g_since_input > 0.2) g_in = {}, g_step = {};
        if (g_mode == PLACE) move_new(float(dt));
        if (g_mode == DRAW) measure(p), move_draw(float(dt));
        else if (g_real.lens.ok || !g_real.pulls.empty() || g_real.grown.by != 1) g_real.lens.ok = false, g_real.pulls.clear(), g_real.grown = {}, ++g_real.turn;
        move_zoom(float(dt));
        move_camera(float(dt));
        if ((g_log_in -= dt) < 0) {
            g_log_in = 5;
            deri::describe();
            logf("durum: poz %u%s, liste %u, pisirme %u (son %u us), bekleyen %u, yer yok %u, hata %u, boyama %.0f ms, doku %u-%u (%u us), pisirmeye verilen %u, kucultme %d, ayni yer %u", poz::g_runs.load(), poz::g_failed.load() ? " BOZUK" : "",
                 deri::g_lists.load(), deri::g_bakes.load(), deri::g_bake_us.load(), deri::g_pending.load(), deri::g_full, deri::g_faults.load(), g_paint_ms, deri::g_made, deri::g_freed, deri::g_make_us.load(), deri::g_given.load(), deri::Full::seen.load(), deri::g_again);
            if (g_mode == DRAW) logf("olcum: nokta %zu, bizim kamera farki %.1f en cok %.1f px, olcunce %.2f en cok %.2f px (%s), kemik %zu fark %.1f mm, boy %.4f kat, kalan %.2f mm, ekran %.0f, 1 m %.1f px (bizim %.1f)", g_real.points, g_real.off[0], g_real.off[1], g_real.left[0], g_real.left[1], g_real.lens.ok ? "kullaniliyor" : "KULLANILMIYOR", g_real.bones, g_real.bone * 1000, g_real.grown.by, g_real.over * 1000, g_real.width, g_real.lens.reach, 1080 / kHigh);
            if (g_cam.free) logf("kamera oyuncuda: donus %.2f %.2f, uzaklik %.2f, fare iletisi %u/%u, tekerlek %u", g_mouse[0], g_mouse[1], g_cam.dist, fare::g_moves.load(), fare::g_seen.load(), fare::g_notches.load());
            if (g_mode == PLACE) logf("yerlestirme: %s yer %.3f %.3f %.3f boy %.2f en %.2f uzunluk %.2f sar %d aci %.0f opaklik %.2f kayip %.2f", g_designs[size_t(g_new.design)].name.c_str(), g_new.at.p.x, g_new.at.p.y, g_new.at.p.z, g_new.size, g_new.wide, g_new.tall, g_new.wrap, g_angle, g_new.opacity, g_lost);
        }
    }
    if (g_mounted && g_models) refresh(dt);
    deri::drive();
    if (g_tell) send_state();
}

bool find_dir()
{
    wchar_t b[1024];
    HMODULE self = nullptr; // pinned: the game may still hold our presets when VISE lets go of the plugin
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, reinterpret_cast<LPCSTR>(&find_dir), &self)) return false;
    g_self = self;
    const DWORD n = GetModuleFileNameW(self, b, 1024);
    if (!n || n >= 1024) return false;
    std::string up = yol::ansi(std::wstring(b, n));
    if (up.size() >= MAX_PATH) up = yol::narrow(yol::brief(std::wstring(b, n)), CP_ACP);
    for (int i = 0; i < 2; ++i) { // VISE keeps plugins in a folder of their own, ViceHook beside everything else
        const size_t s = up.find_last_of("\\/");
        if (s == std::string::npos) return false;
        up.resize(s);
        g_dir = up + "\\nosee_ink\\";
        if (GetFileAttributesA((up + "\\scripts\\nosee_ink\\nosee_ink.dat").c_str()) != INVALID_FILE_ATTRIBUTES) return true;
        if (GetFileAttributesA((g_dir + "tasarimlar.txt").c_str()) != INVALID_FILE_ATTRIBUTES) return true;
    }
    return false;
}
vise_handle_t g_tick, g_event;

// The first start after the folders were copied. False: it did not work, g_closed says why.
bool prepare()
{
    const std::wstring root = oyun_deseni::wide(g_dir.substr(0, g_dir.size() - strlen("\\nosee_ink\\")));
    const bool vise = !g_vicehook;
    const kurulum::Places at = kurulum::places_in(root, vise);
    if (!kurulum::there(at.scripts + L"nosee_ink.dat")) return true; // the setup program was here
    auto s = std::make_unique<paket::Store>();
    g_closed = 6;
    if (!s->open(at.scripts + L"nosee_ink.dat")) return logf("nosee_ink.dat is damaged or not complete, install the mod again"), false;
    if (!vise && !kurulum::loader_fits(root)) return g_closed = 7, logf("vicerpf_mods.dll is missing or older than 0.2.5: get vicerpf-modloader 0.2.5 or newer (github.com/0x000NULL/vicerpf-modloader) and put it next to ViceHook.dll"), false;
    const kurulum::Result r = kurulum::first_start(at, *s, [](const std::string& t) { if (t.find("folder was not found") != std::string::npos) g_closed = 5; logf("%s", t.c_str()); });
    if (r == kurulum::FAILED) return false;
    g_closed = r == kurulum::MADE && !vise ? 8 : 0; // ViceHook's loader has looked for files already
    if (r == kurulum::MADE) logf("the studios are ready");
    g_store = std::move(s);
    return true;
}
} // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info)
{
    if (!host || !info || !vise_host_compatible(host)) return VISE_ERR_ABI_MISMATCH;
    g_host = host;
    info->size = sizeof *info;
    info->abi_major = VISE_ABI_MAJOR;
    info->abi_minor = VISE_ABI_MINOR;
    info->name = {"Nosee Ink", 9};
    info->version = {kVersion, strlen(kVersion)};
    info->author = {"Nosee", 5};
    // Anything missing: the plugin stays loaded and does nothing.
    if (!right_game()) return VISE_OK;
    if (!find_dir()) return logf("nosee_ink klasoru yok"), VISE_OK;
    g_vicehook = vicehook::loader_of(reinterpret_cast<const void*>(host->register_tick));
    logf("yukleyici: %s%s", g_vicehook ? "ViceHook" : "VISE", g_vicehook && GetModuleHandleW(L"vise_core.dll") ? ", vise_core.dll de yuklu" : "");
    vicehook::start(g_vicehook, g_self, g_dir.substr(0, g_dir.size() - strlen("nosee_ink\\")) + "scripts\\");
    bool good = false;
    try { good = prepare(); } catch (const std::exception& e) { logf("the first start failed: %s", e.what()); }
    if (!good) { // only says why, in the game
        g_dead = true;
        if (host->subscribe_event(host->ctx, {"nosee_ink:cmd", 13}, &on_cmd, nullptr, &g_event) != VISE_OK || host->register_tick(host->ctx, &on_tick, nullptr, &g_tick) != VISE_OK) logf("VISE baglantisi kurulamadi");
        return VISE_OK;
    }
    if (!load_designs()) return logf("tasarimlar.txt okunamadi"), VISE_OK;
    if (!yer::load(g_dir + "govde.bin", g_body)) return logf("govde.bin okunamadi"), VISE_OK;
    make_sheets();
    load_tattoos();
    load_settings();
    {
        std::set<std::string> used; // their kept files stay, even with no picture in the folder
        for (const auto& done : g_done) for (const Tattoo& t : done) if (g_designs[size_t(t.design)].user) used.insert(g_designs[size_t(t.design)].name);
        for (const std::string& u : g_unknown) { char n[64] = ""; if (sscanf(u.c_str(), "%*d %63s", n) == 1) used.insert(n); }
        std::error_code no;
        for (const auto& f : std::filesystem::directory_iterator(lists(), no)) { // and those of the other saves
            std::ifstream in(f.path());
            for (std::string l; std::getline(in, l);) { char n[64] = ""; if (sscanf(l.c_str(), "%*d %63s", n) == 1 && !strncmp(n, "u_", 2)) used.insert(n); }
        }
        if (!kullanici::start(g_dir, std::move(used))) logf("kullanici gorselleri okunamayacak");
    }
    giysi::recall();
    giysi::recall_erased();
    giysi::recall_pages();
    giysi::g_keep_all = &keep_all;
    if (!deri::install()) return VISE_OK;
    if (!poz::install()) logf("T pozu olmayacak");
    if (host->subscribe_event(host->ctx, {"nosee_ink:cmd", 13}, &on_cmd, nullptr, &g_event) != VISE_OK ||
        host->register_tick(host->ctx, &on_tick, nullptr, &g_tick) != VISE_OK) logf("VISE baglantisi kurulamadi");
    logf("%s hazir: %zu tasarim, Jason %zu, Lucia %zu dovme", kVersion, g_designs.size(), g_done[0].size(), g_done[1].size());
    return VISE_OK;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*)
{
    g_sheet_stop = true;
    if (g_sheet_maker.joinable()) g_sheet_maker.join();
    vicehook::stop();
    hidkol::stop();
    poz::end();
    deri::forget();
    g_host = nullptr;
}
