#include "core/config.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <iterator>

#include <windows.h>

namespace ddmod::config {
namespace {

std::filesystem::path g_file;
bool g_exists = false;

std::string ToLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string_view Trim(std::string_view s) {
    const auto first = s.find_first_not_of(" \t");
    if (first == std::string_view::npos) return {};
    const auto last = s.find_last_not_of(" \t");
    return s.substr(first, last - first + 1);
}

// The INI is reached through the wide functions: the game folder may hold letters the system code page
// lacks, and path::string() throws then. Section, key and value stay text in the system code page.
std::wstring Widen(const char* text) {
    const int len = MultiByteToWideChar(CP_ACP, 0, text, -1, nullptr, 0);
    if (len <= 1) return {};
    std::wstring out(static_cast<std::size_t>(len), L'\0');
    MultiByteToWideChar(CP_ACP, 0, text, -1, out.data(), len);
    out.pop_back();  // the terminator
    return out;
}

std::string Narrow(const wchar_t* text, int length) {
    const int len = WideCharToMultiByte(CP_ACP, 0, text, length, nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<std::size_t>(len), '\0');
    WideCharToMultiByte(CP_ACP, 0, text, length, out.data(), len, nullptr, nullptr);
    return out;
}

// Returns false if the key is missing (or empty).
bool Read(const char* section, const char* key, std::string& out) {
    if (!g_exists) return false;
    wchar_t buffer[1024];
    const DWORD len = GetPrivateProfileStringW(Widen(section).c_str(), Widen(key).c_str(), L"", buffer,
                                               static_cast<DWORD>(std::size(buffer)), g_file.c_str());
    if (len == 0) return false;
    out = CleanValue(Narrow(buffer, static_cast<int>(len)));
    return !out.empty();
}

}  // namespace

void Load(const std::filesystem::path& iniFile) {
    g_file = iniFile;
    std::error_code ec;
    g_exists = std::filesystem::is_regular_file(iniFile, ec);
}

bool Exists() { return g_exists; }

const std::filesystem::path& File() { return g_file; }

std::string_view CleanValue(std::string_view raw) {
    raw = Trim(raw);
    // Windows takes one pair of quotation marks away, so a value read through it has none any more.
    if (raw.size() >= 2 && raw.front() == raw.back() && (raw.front() == '"' || raw.front() == '\'')) raw = raw.substr(1, raw.size() - 2);
    return Trim(raw.substr(0, raw.find(';')));
}

std::string GetString(const char* section, const char* key, const char* fallback) {
    std::string value;
    return Read(section, key, value) ? value : std::string(fallback);
}

int GetInt(const char* section, const char* key, int fallback) {
    std::string value;
    if (!Read(section, key, value)) return fallback;
    int result = fallback;
    const auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), result);
    return (ec == std::errc() && ptr == value.data() + value.size()) ? result : fallback;
}

std::optional<bool> ParseBool(std::string_view text) {
    const std::string v = ToLower(std::string(text));
    if (v == "1" || v == "true" || v == "on" || v == "yes") return true;
    if (v == "0" || v == "false" || v == "off" || v == "no") return false;
    return std::nullopt;
}

bool GetBool(const char* section, const char* key, bool fallback) {
    std::string value;
    if (!Read(section, key, value)) return fallback;
    return ParseBool(value).value_or(fallback);
}

bool SetString(const char* section, const char* key, const char* value) {
    if (!g_exists) return false;
    return WritePrivateProfileStringW(Widen(section).c_str(), Widen(key).c_str(), Widen(value).c_str(),
                                      g_file.c_str()) != FALSE;
}

}  // namespace ddmod::config
