// Nosee Ink: hands a file to the game by its path.
// The game takes a path as UTF-8 (code page 65001) with at most 255 bytes and gives no reason when it fails. Ours came from
// Windows in the code page of the system: with a letter like é, ş or я in it (a user name, a desktop folder) the game looked
// for a file that is not there. So the path goes over as UTF-8, then in its short form, then as a copy in a plain folder.
#pragma once
#include <windows.h>
#include <functional>
#include <string>
#include <vector>

namespace yol {
inline std::string narrow(const std::wstring& w, UINT page, bool* lost = nullptr)
{
    BOOL bad = FALSE;
    const DWORD how = page == CP_UTF8 ? 0 : WC_NO_BEST_FIT_CHARS;
    const int n = WideCharToMultiByte(page, how, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(size_t(n > 0 ? n : 0), 0);
    if (n > 0) WideCharToMultiByte(page, how, w.data(), int(w.size()), s.data(), n, nullptr, page == CP_UTF8 ? nullptr : &bad);
    if (lost) *lost = bad != FALSE;
    return s;
}
inline std::wstring wide(const std::string& s, UINT page = CP_ACP)
{
    const int n = MultiByteToWideChar(page, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring w(size_t(n > 0 ? n : 0), 0);
    if (n > 0) MultiByteToWideChar(page, 0, s.data(), int(s.size()), w.data(), n);
    return w;
}
inline std::wstring brief(const std::wstring& w) // the 8.3 form; as it was where the drive has none
{
    wchar_t b[1024];
    const DWORD n = GetShortPathNameW(w.c_str(), b, 1024);
    return n && n < 1024 ? std::wstring(b, n) : w;
}
// For what is read with the old functions of Windows: the path in the system's code page, in short form if letters would be lost.
inline std::string ansi(const std::wstring& w)
{
    bool lost = false;
    std::string s = narrow(w, CP_ACP, &lost);
    if (!lost) return s;
    const std::string t = narrow(brief(w), CP_ACP, &lost);
    return lost ? s : t;
}
inline bool whole(const std::wstring& w, std::string& data)
{
    const HANDLE f = CreateFileW(w.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER n{};
    DWORD got = 0;
    bool ok = GetFileSizeEx(f, &n) && n.QuadPart < 64 << 20;
    if (ok) data.resize(size_t(n.QuadPart)), ok = ReadFile(f, data.data(), DWORD(data.size()), &got, nullptr) && got == data.size();
    CloseHandle(f);
    return ok;
}
inline std::wstring copy_in(const std::wstring& dir, const std::wstring& name, const std::string& data) // empty: it did not work
{
    CreateDirectoryW(dir.c_str(), nullptr);
    const std::wstring to = dir + L"\\" + name;
    std::string there;
    if (whole(to, there) && there == data) return to; // perhaps the game still holds it
    const HANDLE f = CreateFileW(to.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return {};
    DWORD put = 0;
    const bool ok = WriteFile(f, data.data(), DWORD(data.size()), &put, nullptr) && put == data.size();
    CloseHandle(f);
    return ok ? to : std::wstring();
}
enum Why { GOOD, MISSING, DAMAGED, REFUSED };
// give: hands a path to the game and says whether it took the file. told: what was tried, for the log, without the path itself.
inline Why hand_over(const std::wstring& path, const std::function<bool(const char*)>& give, std::string& told)
{
    std::string data;
    if (!whole(path, data)) return told = "not readable, error " + std::to_string(GetLastError()), MISSING;
    if (data.size() < 4096 || data.compare(0, 4, "RDS5") != 0 || data.find("ETPF") == std::string::npos) return told = "damaged, " + std::to_string(data.size()) + " bytes", DAMAGED;
    told.clear();
    std::vector<std::string> done;
    auto attempt = [&](const char* what, const std::wstring& w) {
        const std::string s = w.empty() ? std::string() : narrow(w, CP_UTF8);
        if (s.empty() || s.size() > 255) return told += std::string(what) + (s.empty() ? ": not possible; " : ": too long; "), false;
        for (const std::string& d : done) if (d == s) return false;
        done.push_back(s);
        const bool ok = give(s.c_str());
        told += std::string(what) + (ok ? ": taken" : ": refused; ");
        return ok;
    };
    if (attempt("path", path) || attempt("short path", brief(path))) return GOOD;
    for (const wchar_t* v : {L"ProgramData", L"PUBLIC", L"SystemDrive"}) { // none of these has a user's name in it
        wchar_t b[MAX_PATH];
        const DWORD n = GetEnvironmentVariableW(v, b, MAX_PATH);
        if (n && n < MAX_PATH && attempt("copy", copy_in(std::wstring(b, n) + L"\\NoseeInk", path.substr(path.find_last_of(L'\\') + 1), data))) return GOOD;
    }
    return REFUSED;
}
} // namespace yol
