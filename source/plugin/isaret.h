// Which save the player is in. The game keeps a few thousand numbers of its own in every save; this one is in all of
// them, always 0, and neither the game's program nor its scripts use it. We keep in it which list of tattoos belongs to
// the save: it is saved, loaded and copied with everything else, so nothing has to be known about the save files.
#pragma once
#include "oyun.h"

namespace isaret {
inline uint64_t* id()
{
    alignas(16) static uint64_t stat[4];
    stat[0] = 0x0ECB9857; // the number
    stat[1] = 0x898AF4D3; // its owner
    stat[2] = stat[3] = 0;
    return stat;
}
inline bool read(uint32_t& v)
{
    alignas(16) static int64_t out[2];
    out[0] = 0;
    if (!Call(0x37FD10C1898043D5, {uint64_t(id()), uint64_t(out)}).yes()) return false;
    v = uint32_t(out[0]);
    return true;
}
inline bool write(uint32_t v) { return Call(0x6A19A1115B220A20, {uint64_t(id()), v}).yes(); } // read() has it from the next frame on
inline uint32_t name_of(const std::string& text) // of a list, from what is in it; never 0
{
    uint32_t h = 2166136261u;
    for (unsigned char c : text) h = (h ^ c) * 16777619u;
    return h ? h : 1;
}
inline bool whole(const std::string& path, std::string& text)
{
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    text.clear();
    char b[4096];
    for (size_t n; (n = fread(b, 1, sizeof b, f)) > 0;) text.append(b, n);
    const bool ok = !ferror(f);
    fclose(f);
    return ok;
}
inline bool put(const std::string& path, const std::string& text)
{
    const std::string tmp = path + ".yeni";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return false;
    const bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
    return !fclose(f) && ok && MoveFileExA(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
}
// Files are only added, never changed or removed: an older save may still belong to one. Returns 0 when it cannot be written.
inline uint32_t keep(const std::string& dir, const std::string& text)
{
    CreateDirectoryA(dir.c_str(), nullptr);
    uint32_t v = name_of(text);
    for (int i = 0; i < 64; ++i, v += v == 0xFFFFFFFF ? 2 : 1) {
        char n[16];
        snprintf(n, sizeof n, "%08x.txt", v);
        std::string there;
        if (GetFileAttributesA((dir + n).c_str()) == INVALID_FILE_ATTRIBUTES) return put(dir + n, text) ? v : 0;
        if (whole(dir + n, there) && there == text) return v;
    }
    return 0;
}
} // namespace isaret
