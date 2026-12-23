#include "best.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdio>

#include "../sdk/trml.hpp"
#include "games.h"

namespace best {

namespace {

constexpr int MOST = 32;
std::atomic<int> g_ticks[2][MOST + 1];           // [1]: in New Game+
std::wstring g_folder, g_file;
const char* const* g_names = nullptr;
int g_levels = 0;
bool g_readable = true;                           // else it is left as it is: what is in it is not known

bool write() {
    if (!g_readable) return false;
    std::string s = "; The best times of each level: its number, with a + in New Game+, the time in ticks (30 a second), then what that is and\r\n"
                    "; the level's name, which are not read. To forget a time delete its line while the game is closed.\r\n";
    for (int i = 1; i <= g_levels; ++i)
        for (const int plus : {0, 1})
            if (const int t = g_ticks[plus][i]) s += std::to_string(i) + (plus ? "+ " : " ") + std::to_string(t) + "  " + text(t) + "  " + g_names[i - 1] + "\r\n";
    CreateDirectoryW(g_folder.c_str(), nullptr);
    const std::wstring part = g_file + L".new";   // (so that the old file stays whole whatever happens)
    const HANDLE h = CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0;
    const bool ok = WriteFile(h, s.data(), static_cast<DWORD>(s.size()), &n, nullptr) && n == s.size();
    CloseHandle(h);
    return ok && MoveFileExW(part.c_str(), g_file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}

}  // namespace

std::string text(int ticks) {
    const int s = ticks / tomb::TICKS, tenth = ticks % tomb::TICKS * 10 / tomb::TICKS;
    char b[48];
    if (s >= 3600) snprintf(b, sizeof b, "%d:%02d:%02d.%d", s / 3600, s / 60 % 60, s % 60, tenth);
    else snprintf(b, sizeof b, "%d:%02d.%d", s / 60, s % 60, tenth);
    return b;
}

void open(const std::wstring& folder, const char* const* names, int levels) {
    g_folder = folder;
    g_file = folder + L"\\times.txt";
    g_names = names;
    g_levels = levels;
    for (auto& category : g_ticks)
        for (auto& t : category) t = 0;
    const HANDLE h = CreateFileW(g_file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        const DWORD e = GetLastError();
        g_readable = e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
    } else {
        std::string s(0x10000, 0);
        DWORD n = 0;
        g_readable = ReadFile(h, s.data(), static_cast<DWORD>(s.size()), &n, nullptr);
        CloseHandle(h);
        s.resize(g_readable ? n : 0);
        for (size_t at = 0; at < s.size();) {
            const size_t end = std::min(s.find('\n', at), s.size());
            const std::string line = s.substr(at, end - at);
            int level = 0, t = 0, n1 = 0;
            const bool numbered = sscanf(line.c_str(), "%d%n", &level, &n1) == 1 && level >= 1 && level <= levels;
            const bool plus = numbered && line[static_cast<size_t>(n1)] == '+';
            if (numbered && sscanf(line.c_str() + n1 + plus, " %d", &t) == 1 && t > 0) g_ticks[plus][level] = t;
            at = end + 1;
        }
    }
    if (!g_readable) trml::log("times.txt cannot be read: new best times are not kept");
}

int ticks(int level, bool plus) { return level >= 1 && level <= MOST ? g_ticks[plus][level].load() : 0; }

bool add(int level, bool plus, int t) {
    if (level < 1 || level > g_levels || t <= 0) return false;
    const int was = g_ticks[plus][level];
    if (was && was <= t) return false;
    g_ticks[plus][level] = t;
    const bool kept = write();
    trml::log("level %d in %s, the best time so far%s%s", level, text(t).c_str(), plus ? " in New Game+" : "", kept ? "" : "; it could not be written to times.txt");
    return true;
}

}  // namespace best
