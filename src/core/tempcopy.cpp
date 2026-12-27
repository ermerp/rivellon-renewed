#include "core/tempcopy.h"

#include <cwchar>
#include <fstream>
#include <iterator>
#include <optional>
#include <system_error>

#include <windows.h>

#include "core/paths.h"

namespace ddmod::tempcopy {
namespace {

namespace fs = std::filesystem;

constexpr std::uintmax_t kMaxSize = 64u << 20;

std::vector<fs::path> Dirs() {
    std::vector<fs::path> dirs;
    wchar_t temp[MAX_PATH + 1] = {};
    const DWORD length = GetTempPathW(static_cast<DWORD>(std::size(temp)), temp);
    if (length > 0 && length < std::size(temp)) dirs.emplace_back(temp);
    dirs.push_back(paths::ModDir() / paths::kFileStem);
    return dirs;
}

// The game opens files by their name in the system's code page.
std::optional<std::string> GameName(const fs::path& path) {
    char name[MAX_PATH] = {};
    BOOL replaced = FALSE;
    const int length = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, path.c_str(), -1, name,
                                           static_cast<int>(std::size(name)), nullptr, &replaced);
    if (length <= 0 || replaced) return std::nullopt;
    return std::string(name);
}

// Is the copy one of another program that still runs (a second game)? The process number ends its name.
bool OwnerRuns(const std::wstring& name, std::size_t prefixLength) {
    const DWORD id = wcstoul(name.c_str() + prefixLength, nullptr, 10);
    if (id == 0 || id == GetCurrentProcessId()) return false;  // our own number: left by an earlier process
    const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id);
    if (!process) return GetLastError() == ERROR_ACCESS_DENIED;
    DWORD code = 0;
    const bool runs = !GetExitCodeProcess(process, &code) || code == STILL_ACTIVE;
    CloseHandle(process);
    return runs;
}

}  // namespace

Copy::Copy(const std::wstring& prefix, const std::vector<std::uint8_t>& data) {
    for (const fs::path& dir : Dirs()) {
        const fs::path path = dir / (prefix + std::to_wstring(GetCurrentProcessId()) + L".tmp");
        const auto name = GameName(path);
        if (!name) continue;
        path_ = path;
        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
        file.close();
        if (file) {
            name_ = *name;
            return;
        }
        Remove();
    }
}

Copy::~Copy() { Remove(); }

void Copy::Remove() {
    std::error_code ignored;
    if (!path_.empty()) fs::remove(path_, ignored);
    path_.clear();
}

void RemoveOld(const std::wstring& prefix) {
    for (const fs::path& dir : Dirs()) {
        WIN32_FIND_DATAW found{};
        const HANDLE search = FindFirstFileW((dir / (prefix + L"*.tmp")).c_str(), &found);
        if (search == INVALID_HANDLE_VALUE) continue;
        do {
            if (OwnerRuns(found.cFileName, prefix.size())) continue;
            std::error_code ignored;
            fs::remove(dir / found.cFileName, ignored);
        } while (FindNextFileW(search, &found));
        FindClose(search);
    }
}

std::vector<std::uint8_t> ReadAll(const char* path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) return {};
    const std::streamoff size = file.tellg();
    if (size <= 0 || static_cast<std::uintmax_t>(size) > kMaxSize) return {};
    std::vector<std::uint8_t> data(static_cast<std::size_t>(size));
    file.seekg(0);
    file.read(reinterpret_cast<char*>(data.data()), size);
    if (!file) return {};
    return data;
}

std::string ForLog(const char* path) {
    std::string text(path);
    for (char& c : text) {
        if (static_cast<unsigned char>(c) >= 0x80) c = '?';
    }
    return text;
}

}  // namespace ddmod::tempcopy
