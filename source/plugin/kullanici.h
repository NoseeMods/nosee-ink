// Nosee Ink: the player's own pictures. They lie in <vodka>\nosee_ink\User, a folder in there is a pack. A thread of
// its own turns each new one into a tattoo (resim.h) and keeps the result in <vodka>\nosee_ink\kullanici:
//   <id>.gri, <id>.renk   the ink, like the files in 'maske'          <id>.bilgi   its proportions, title and small picture
// The id comes from what is in the picture file, so a picture may be renamed or moved, and a tattoo made with it stays
// when the picture is deleted. The small pictures go onto sheets in scripts\nosee_ink, for the panel.
#pragma once
#include "resim.h"
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#pragma comment(lib, "normaliz.lib")
#pragma comment(lib, "shell32.lib")
#include <shellapi.h>

namespace kullanici {

constexpr size_t kMax = 288;                    // designs; two sheets
constexpr int kAcross = 12, kDown = 12;         // small pictures on a sheet
constexpr uint64_t kBiggest = 64ull << 20;      // bytes of a picture file
constexpr char kKind[8] = {'N', 'I', 'N', 'K', 'U', '1', 0, 0};

struct Info { float ratio = 1; int dark = 0; char title[88]{}; }; // of <id>.bilgi, after kKind; the small picture follows
struct Item { std::string id, title, pack; float ratio = 1; };
struct Sheet { std::string file; int rows = 1; };                  // file: in scripts\nosee_ink
struct Found {
    std::vector<Item> items;             // the n-th has the n-th place on the sheets
    std::vector<Sheet> sheets;
    std::vector<std::string> problems;   // for the player
    int left = 0;                        // still to be done
    bool operator==(const Found& o) const
    {
        auto same = [](const Item& a, const Item& b) { return a.id == b.id && a.title == b.title && a.pack == b.pack; };
        return left == o.left && problems == o.problems && std::equal(items.begin(), items.end(), o.items.begin(), o.items.end(), same) &&
               std::equal(sheets.begin(), sheets.end(), o.sheets.begin(), o.sheets.end(), [](const Sheet& a, const Sheet& b) { return a.file == b.file; });
    }
};

inline std::wstring wide(const std::string& s, UINT page)
{
    std::wstring w(size_t(std::max(0, MultiByteToWideChar(page, 0, s.data(), int(s.size()), nullptr, 0))), 0);
    MultiByteToWideChar(page, 0, s.data(), int(s.size()), w.data(), int(w.size()));
    return w;
}
inline std::string utf8(const std::wstring& w)
{
    std::string s(size_t(std::max(0, WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr))), 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), int(s.size()), nullptr, nullptr);
    return s;
}
// A name as the panel can write it: plain letters and the Turkish ones; others lose their marks or go.
inline std::string name_of(std::wstring w, size_t most, const char* none)
{
    auto form = [](NORM_FORM f, const std::wstring& a) {
        const int n = a.empty() ? 0 : NormalizeString(f, a.data(), int(a.size()), nullptr, 0);
        std::wstring o(size_t(std::max(0, n)), 0);
        const int m = n > 0 ? NormalizeString(f, a.data(), int(a.size()), o.data(), n) : 0;
        o.resize(size_t(std::max(0, m)));
        return o;
    };
    size_t d = 0; // "01 - " in front only puts the files in order
    while (d < w.size() && w[d] >= L'0' && w[d] <= L'9') ++d;
    if (d && d < w.size()) {
        const size_t rest = w.find_first_not_of(L" _", d);
        if (rest != std::wstring::npos && (w[rest] == L'-' || w[rest] == L'.') && rest + 1 < w.size()) w.erase(0, rest + 1);
    }
    std::wstring o;
    for (wchar_t c : form(NormalizationC, w)) {
        if (wcschr(L"çÇğĞıİöÖşŞüÜ", c) && c) o += c;
        else for (wchar_t p : form(NormalizationKD, std::wstring(1, c))) {
            if (p == L'_' || p == L'|' || p == L'"' || p == L'\\' || p == L'>') p = L' ';
            if (p < 32 || p > 126 || (p == L' ' && (o.empty() || o.back() == L' '))) continue;
            o += p;
        }
    }
    if (o.size() > most) o.resize(most);
    while (!o.empty() && o.back() == L' ') o.pop_back();
    return o.empty() ? none : utf8(o);
}

struct File { std::wstring path; std::string title, pack, shown; uint64_t size = 0, time = 0; };

inline bool read(const std::wstring& path, std::vector<uint8_t>& out) // fails while it is still being written
{
    const HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER n{};
    DWORD got = 0;
    bool ok = GetFileSizeEx(h, &n) && uint64_t(n.QuadPart) <= kBiggest;
    if (ok) {
        out.resize(size_t(n.QuadPart));
        ok = out.empty() || (ReadFile(h, out.data(), DWORD(out.size()), &got, nullptr) && got == out.size());
    }
    CloseHandle(h);
    return ok;
}
inline bool write(const std::wstring& path, std::initializer_list<std::pair<const void*, size_t>> parts) // whole or not at all
{
    const std::wstring tmp = path + L".yeni";
    FILE* f = nullptr;
    if (_wfopen_s(&f, tmp.c_str(), L"wb") || !f) return false;
    bool ok = true;
    for (const auto& [p, n] : parts) ok = ok && fwrite(p, 1, n, f) == n;
    ok = !fclose(f) && ok;
    if (ok && MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) return true;
    DeleteFileW(tmp.c_str());
    return false;
}
inline bool info_of(const std::wstring& store, const std::string& id, Info& i, std::vector<uint8_t>* thumb = nullptr)
{
    std::vector<uint8_t> b;
    constexpr size_t head = sizeof kKind + sizeof(Info), px = size_t(resim::kCell) * resim::kCell * 4;
    if (!read(store + wide(id, CP_UTF8) + L".bilgi", b) || b.size() != head + px || memcmp(b.data(), kKind, sizeof kKind)) return false;
    memcpy(&i, b.data() + sizeof kKind, sizeof i);
    i.title[sizeof i.title - 1] = 0;
    if (thumb) thumb->assign(b.begin() + ptrdiff_t(head), b.end());
    return i.ratio > .02f && i.ratio < 50;
}

// Looks at the folder and makes what is new; everything here runs on its thread. The parts in the middle are told to
// 'say' too, so the first ones can be used while the rest is being made.
class Reader {
    std::wstring home, user, store, sheets;
    std::map<std::wstring, std::pair<File, std::string>> known; // path -> as it was, its id; or an empty id and why not in 'why'
    std::map<std::wstring, std::string> why;
    std::map<std::string, std::vector<uint8_t>> thumbs;
    std::map<std::string, Info> infos;

    bool list(const std::wstring& dir, const std::wstring& pack, int deep, std::vector<File>& out) const
    {
        WIN32_FIND_DATAW d;
        const HANDLE h = FindFirstFileExW((dir + L"*").c_str(), FindExInfoBasic, &d, FindExSearchNameMatch, nullptr, 0);
        if (h == INVALID_HANDLE_VALUE) return false;
        do {
            const std::wstring n = d.cFileName;
            if (n == L"." || n == L".." || (d.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))) continue;
            if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (deep < 3 && !(d.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) list(dir + n + L"\\", deep ? pack : n, deep + 1, out);
                continue;
            }
            const size_t dot = n.find_last_of(L'.');
            if (dot == std::wstring::npos) continue;
            std::wstring e = n.substr(dot);
            for (wchar_t& c : e) if (c >= L'A' && c <= L'Z') c += 32;
            bool fits = false;
            for (const wchar_t* k : {L".png", L".jpg", L".jpeg", L".jfif", L".bmp", L".webp", L".gif", L".tif", L".tiff"}) fits |= e == k;
            if (!fits) continue;
            File f;
            f.path = dir + n;
            f.title = name_of(n.substr(0, dot), 40, "Untitled");
            f.shown = name_of(L" " + n.substr(0, dot), 22, "Untitled");
            f.pack = pack.empty() ? "General" : name_of(pack, 24, "Untitled");
            f.size = uint64_t(d.nFileSizeHigh) << 32 | d.nFileSizeLow;
            f.time = uint64_t(d.ftLastWriteTime.dwHighDateTime) << 32 | d.ftLastWriteTime.dwLowDateTime;
            out.push_back(std::move(f));
        } while (FindNextFileW(h, &d) && out.size() < 5000);
        FindClose(h);
        return true;
    }
    // The id, or why there is none. False: later, the file is still being written.
    bool take(const File& f, std::string& id, std::string& no)
    {
        if (f.size > kBiggest) return no = "file is too large", true;
        std::vector<uint8_t> file;
        if (!read(f.path, file) || file.empty()) return false;
        uint64_t h = 14695981039346656037ull;
        for (uint8_t c : file) h = (h ^ c) * 1099511628211ull;
        char b[24];
        snprintf(b, sizeof b, "u_%016llx", static_cast<unsigned long long>(h));
        const std::string n = b;
        Info i;
        std::vector<uint8_t> thumb;
        const std::wstring at = store + wide(n, CP_UTF8);
        if (!info_of(store, n, i, &thumb) || GetFileAttributesW((at + L".gri").c_str()) == INVALID_FILE_ATTRIBUTES) {
            resim::Picture p;
            resim::Tattoo t;
            if (!resim::open(file, p)) return no = "cannot be opened, it may be damaged", true;
            if (!resim::make(p, t)) return no = "no drawing in the picture", true;
            i = {};
            i.ratio = t.ratio;
            i.dark = t.dark;
            snprintf(i.title, sizeof i.title, "%s", f.title.c_str());
            DeleteFileW((at + L".renk").c_str());
            if (!write(at + L".gri", {{t.ink.data(), t.ink.size()}}) || (!t.dye.empty() && !write(at + L".renk", {{t.dye.data(), t.dye.size() * 4}})) ||
                !write(at + L".bilgi", {{kKind, sizeof kKind}, {&i, sizeof i}, {t.thumb.data(), t.thumb.size()}})) return no = "could not be saved, the disk may be full", true;
            thumb = std::move(t.thumb);
        }
        thumbs[n] = std::move(thumb);
        infos[n] = i;
        id = n;
        return true;
    }
    void put_on_sheets(Found& f)
    {
        constexpr size_t row = size_t(resim::kCell) * 4, across = row * kAcross;
        for (size_t first = 0; first < f.items.size(); first += kAcross * kDown) {
            const size_t n = std::min(f.items.size() - first, size_t(kAcross * kDown));
            Sheet s;
            s.rows = int((n + kAcross - 1) / kAcross);
            uint64_t h = 14695981039346656037ull;
            for (size_t i = 0; i < n; ++i) for (char c : f.items[first + i].id) h = (h ^ uint8_t(c)) * 1099511628211ull;
            char b[48];
            snprintf(b, sizeof b, "kullanici_%016llx.png", static_cast<unsigned long long>(h)); // another name for other pictures: VISE keeps the old one
            s.file = b;
            const std::wstring path = sheets + wide(s.file, CP_UTF8);
            if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
                std::vector<uint8_t> px(across * resim::kCell * size_t(s.rows), 0);
                for (size_t i = 0; i < n; ++i) {
                    const std::vector<uint8_t>& t = thumbs[f.items[first + i].id];
                    if (t.size() != row * resim::kCell) continue;
                    for (size_t y = 0; y < size_t(resim::kCell); ++y) memcpy(&px[(i / kAcross * resim::kCell + y) * across + i % kAcross * row], &t[y * row], row);
                }
                const std::wstring tmp = path + L".yeni";
                if (!resim::save_png(tmp, px, resim::kCell * kAcross, resim::kCell * s.rows) || !MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
                    DeleteFileW(tmp.c_str());
                    f.problems.push_back("Previews could not be saved");
                }
            }
            f.sheets.push_back(s);
        }
    }
    void sweep(const std::wstring& dir, const wchar_t* what, const std::set<std::string>& keep) const // files whose name up to the dot is not in 'keep'
    {
        WIN32_FIND_DATAW d;
        const HANDLE h = FindFirstFileW((dir + what).c_str(), &d);
        if (h == INVALID_HANDLE_VALUE) return;
        do {
            const std::wstring n = d.cFileName;
            if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !keep.count(utf8(n.substr(0, n.find(L'.'))))) DeleteFileW((dir + n).c_str());
        } while (FindNextFileW(h, &d));
        FindClose(h);
    }

public:
    // dir: <vodka>\nosee_ink\ 
    explicit Reader(const std::wstring& dir) : home(dir), user(dir + L"User\\"), store(dir + L"kullanici\\")
    {
        std::wstring up = dir.substr(0, dir.find_last_of(L"\\/", dir.size() - 2) + 1);
        sheets = up + L"scripts\\nosee_ink\\";
    }
    const std::wstring& folder() const { return user; }
    const std::wstring& made() const { return store; }
    void prepare() const
    {
        CreateDirectoryW(store.c_str(), nullptr);
        if (!CreateDirectoryW(user.c_str(), nullptr)) return;
        static const char text[] = "\xEF\xBB\xBF" "Put your own tattoos here.\r\n\r\n"
            "- Drop a PNG, JPG or WEBP picture into this folder. The game may be running, it shows up in the menu within seconds.\r\n"
            "- Use a white or transparent background. White is not tattooed, the skin shows there.\r\n"
            "- For the best result the long side should have at least 1024 pixels.\r\n"
            "- The name of the file is the name of the tattoo. A folder in here is a pack of its own in the menu.\r\n"
            "- Delete a picture and it leaves the menu; tattoos made with it stay on the body.\r\n"
            "- 288 pictures at most.\r\n\r\n"
            "In the game: Nosee Mod Menu > Nosee Ink > Open the tattoo studio > User\r\n";
        write(user + L"README.txt", {{text, sizeof text - 1}});
    }
    // False: the folder cannot be read now.
    template <class Say> bool look(Found& out, Say say)
    {
        std::vector<File> files;
        if (!list(user, L"", 0, files)) return false;
        auto fold = [](const File& a, const File& b) { // as the Explorer sorts them; those without a folder first
            if ((a.pack == "General") != (b.pack == "General")) return a.pack == "General";
            return CompareStringEx(LOCALE_NAME_USER_DEFAULT, NORM_IGNORECASE | SORT_DIGITSASNUMBERS, a.path.c_str(), -1, b.path.c_str(), -1, nullptr, nullptr, 0) == CSTR_LESS_THAN;
        };
        std::stable_sort(files.begin(), files.end(), fold);
        std::map<std::wstring, std::pair<File, std::string>> now;
        std::map<std::wstring, std::string> now_why;
        std::vector<const File*> todo;
        for (const File& f : files) {
            const auto k = known.find(f.path);
            if (k != known.end() && k->second.first.size == f.size && k->second.first.time == f.time) {
                now[f.path] = {f, k->second.second};
                if (k->second.second.empty()) now_why[f.path] = why[f.path];
            } else todo.push_back(&f);
        }
        auto collect = [&](int left) {
            Found r;
            r.left = left;
            std::map<std::string, const File*> seen;
            size_t beyond = 0;
            for (const File& f : files) {
                const auto k = now.find(f.path);
                if (k == now.end()) continue;
                const std::string& id = k->second.second;
                if (id.empty()) { r.problems.push_back(f.shown + ": " + now_why[f.path]); continue; }
                const auto [it, first] = seen.emplace(id, &f);
                if (!first) { r.problems.push_back(f.shown + ": " + it->second->shown + " is the same picture"); continue; }
                if (r.items.size() >= kMax) { ++beyond; continue; }
                if (infos[id].dark) r.problems.push_back(f.shown + ": not a white background, comes out as a solid block");
                r.items.push_back({id, f.title, f.pack, infos[id].ratio});
            }
            if (beyond) r.problems.push_back(std::to_string(beyond) + " pictures left out, the limit is " + std::to_string(kMax));
            put_on_sheets(r);
            return r;
        };
        int left = int(todo.size());
        ULONGLONG said = GetTickCount64();
        for (const File* f : todo) {
            std::string id, no;
            bool done = false;
            try { done = take(*f, id, no); } catch (const std::exception&) { id.clear(); no = "picture is too large"; done = true; }
            --left;
            if (!done) continue; // again at the next look
            now[f->path] = {*f, id};
            if (id.empty()) now_why[f->path] = no;
            if (left && GetTickCount64() - said > 4000) { say(collect(left)); said = GetTickCount64(); }
        }
        out = collect(0);
        known = std::move(now);
        why = std::move(now_why);
        for (auto t = thumbs.begin(); t != thumbs.end();) t = std::none_of(known.begin(), known.end(), [&](const auto& k) { return k.second.second == t->first; }) ? thumbs.erase(t) : std::next(t);
        return true;
    }
    // Once, before the game shows any: what neither the folder nor a tattoo needs. used: ids of the tattoos.
    void clean(const Found& f, std::set<std::string> used) const
    {
        for (const auto& [path, k] : known) used.insert(k.second);
        sweep(store, L"u_*", used);
        std::set<std::string> s;
        for (const Sheet& x : f.sheets) s.insert(x.file.substr(0, x.file.find('.')));
        sweep(sheets, L"kullanici_*", s);
    }
};

// The thread. It sleeps until the panel opens and looks every two seconds while it is open.
struct {
    std::mutex m;
    std::condition_variable cv;
    Found found;
    uint32_t version = 0;
    bool started = false, show = false;
} g_shared;
inline std::atomic<bool> g_open{false};

inline void run(std::wstring dir, std::set<std::string> used)
{
    (void)CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    Reader r(dir);
    Found last;
    bool first = true;
    auto say = [&last](const Found& f) {
        if (f == last) return;
        last = f;
        std::lock_guard l(g_shared.m);
        g_shared.found = f;
        ++g_shared.version;
    };
    for (;;) {
        bool open_folder = false;
        try {
            r.prepare();
            Found f;
            if (r.look(f, say)) {
                if (first) r.clean(f, used);
                first = false;
                say(f);
            }
        } catch (const std::exception&) {} // no memory: at the next look
        std::unique_lock l(g_shared.m);
        g_shared.cv.wait_for(l, std::chrono::seconds(2), [] { return g_shared.show; });
        g_shared.cv.wait(l, [] { return g_shared.show || g_open.load(); });
        open_folder = std::exchange(g_shared.show, false);
        l.unlock();
        if (open_folder) ShellExecuteW(nullptr, L"open", r.folder().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
}
inline bool start(const std::string& dir, std::set<std::string> used)
{
    if (g_shared.started) return true;
    try { std::thread(run, wide(dir, CP_ACP), std::move(used)).detach(); } catch (...) { return false; }
    return g_shared.started = true;
}
inline void open(bool on) // the panel
{
    { std::lock_guard l(g_shared.m); g_open = on; }
    g_shared.cv.notify_one();
}
inline void show_folder()
{
    { std::lock_guard l(g_shared.m); g_shared.show = true; }
    g_shared.cv.notify_one();
}

} // namespace kullanici
