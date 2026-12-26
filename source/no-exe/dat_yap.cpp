#define _CRT_SECURE_NO_WARNINGS
// On the developer's machine: dat_yap <list> <out>. List: a line "kind|name|file" for each entry; kind: 0 as it is, 1 deflated already
// (the first four bytes tell the real size), 2 a mask, 3 a coloured mask. Reads everything back afterwards and compares.
#include "paket.h"
#include <atomic>
#include <mutex>
#include <chrono>
#include <thread>
using namespace paket;
static Bytes load(const std::string& p) { Bytes b; if (FILE* f = fopen(p.c_str(), "rb")) { fseek(f, 0, SEEK_END); b.resize(size_t(ftell(f))); fseek(f, 0, SEEK_SET); if (fread(b.data(), 1, b.size(), f) != b.size()) b.clear(); fclose(f); } return b; }
int main(int argc, char** argv)
{
    if (argc < 3) return 2;
    SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);
    struct Job { uint32_t kind; std::string name, file; Bytes raw, out; };
    std::vector<Job> jobs;
    FILE* l = fopen(argv[1], "rb");
    if (!l) return 2;
    char line[1000], n[200], p[700]; unsigned k;
    while (fgets(line, sizeof line, l)) if (sscanf(line, "%u|%199[^|]|%699[^\r\n]", &k, n, p) == 3) jobs.push_back({k, n, p, {}, {}});
    fclose(l);
    std::atomic<size_t> next{0}; std::atomic<int> bad{0};
    std::vector<std::thread> t;
    for (int i = 0; i < 8; ++i) t.emplace_back([&] { for (size_t j; (j = next++) < jobs.size();) {
        Job& q = jobs[j];
        q.raw = load(q.file);
        if (q.raw.empty() || q.name.size() > 63) { ++bad; printf("okunamadi: %s\n", q.file.c_str()); continue; }
        if (q.kind == DEFLATED) { q.out.assign(q.raw.begin() + 4, q.raw.end()); q.raw.clear(); if (!oyun_deseni::inflate_zlib(q.out.data(), q.out.size(), q.raw)) ++bad; }
        else q.out = q.kind == PLAIN ? q.raw : press(q.raw, q.kind == DYE ? 4 : 1);
    } });
    for (auto& x : t) x.join();
    if (bad) return 1;
    std::vector<Entry> e;
    uint64_t at = 16 + jobs.size() * sizeof(Entry);
    for (const Job& q : jobs) { Entry x{}; snprintf(x.name, 64, "%s", q.name.c_str()); x.kind = q.kind; x.size = uint32_t(q.raw.size()); x.stored = uint32_t(q.out.size()); x.crc = rpf::crc32(q.raw.data(), q.raw.size()); x.from = at; at += x.stored; e.push_back(x); }
    const uint32_t h[4] = {0x5441444E, kVersion, uint32_t(e.size()), rpf::crc32(reinterpret_cast<const uint8_t*>(e.data()), e.size() * sizeof(Entry))};
    FILE* o = fopen(argv[2], "wb");
    if (!o) return 1;
    fwrite(h, 16, 1, o); fwrite(e.data(), sizeof(Entry), e.size(), o);
    for (const Job& q : jobs) fwrite(q.out.data(), 1, q.out.size(), o);
    if (fclose(o)) return 1;
    Store s;
    const std::string w = argv[2];
    if (!s.open(std::wstring(w.begin(), w.end()))) return puts("acilamadi"), 1;
    double worst = 0, sum = 0; int many = 0;
    for (size_t j = 0; j < jobs.size(); ++j) {
        if (j % 6 && jobs[j].kind > 1) continue; // one of six after the other for the time it takes
        Bytes b; const auto a = std::chrono::steady_clock::now();
        if (!s.read(jobs[j].name, b) || b != jobs[j].raw) ++bad, printf("ayni degil: %s\n", jobs[j].name.c_str());
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); worst = (std::max)(worst, ms); sum += ms; ++many;
    }
    next = 0; t.clear(); // and all of them together
    for (int i = 0; i < 8; ++i) t.emplace_back([&] { for (size_t j; (j = next++) < jobs.size();) { static std::mutex m; Bytes b, c; Reader r(jobs[j].out.data(), jobs[j].out.size()); if (jobs[j].kind < 2) continue; b.resize(jobs[j].raw.size()); points(r, b.data(), jobs[j].kind == DYE ? 4 : 1); if (b != jobs[j].raw) ++bad; } });
    for (auto& x : t) x.join();
    uint64_t g = 0, r = 0; for (const Job& q : jobs) (q.kind == DYE ? r : g) += q.out.size();
    printf("%zu parca, %.1f MB (renkli %.1f), okuma ortalama %.0f ms en cok %.0f ms, hata %d\n", jobs.size(), at / 1e6, r / 1e6, sum / many, worst, int(bad));
    return bad != 0;
}
