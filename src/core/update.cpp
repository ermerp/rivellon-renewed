#include "core/update.h"

#include <cctype>
#include <optional>
#include <span>
#include <vector>

#include <windows.h>
#if DDMOD_ONLINE
#include <winhttp.h>
#endif

#include "core/sha256.h"

namespace ddmod::update {

namespace {

constexpr std::uint64_t kLargest = 100u << 20;

// The value of `"name": "text"` or `"name": number` in this part of the answer. Quotes inside texts are
// escaped there, so a name in quotes is never part of the release notes.
std::string Value(std::string_view json, std::string_view name) {
    const std::string quoted = "\"" + std::string(name) + "\"";
    std::size_t at = json.find(quoted);
    if (at == json.npos) return {};
    at = json.find_first_not_of(" \t\r\n:", at + quoted.size());
    if (at == json.npos) return {};
    const bool text = json[at] == '"';
    if (text) ++at;
    const std::size_t end = json.find_first_of(text ? "\"" : ",} \r\n", at);
    return end == json.npos ? std::string() : std::string(json.substr(at, end - at));
}

#if DDMOD_ONLINE
// The answer to a GET, empty on any error or above `limit` bytes.
std::string Get(const std::string& address, std::uint64_t limit, int patience, const std::function<bool(std::uint64_t)>& goOn) {
    const std::wstring url(address.begin(), address.end());
    URL_COMPONENTS parts{sizeof(parts)};
    parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &parts)) return {};
    const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    const HINTERNET session = WinHttpOpen(L"" DDMOD_FILE_STEM L"/" DDMOD_VERSION, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                          WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return {};
    WinHttpSetTimeouts(session, patience, patience, patience, patience);
    const HINTERNET server = WinHttpConnect(session, host.c_str(), parts.nPort, 0);
    const HINTERNET request = server ? WinHttpOpenRequest(server, L"GET", parts.lpszUrlPath, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                                          parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0)
                                     : nullptr;
    std::string body;
    bool whole = false;
    if (request && WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(request, nullptr)) {
        DWORD status = 0, size = sizeof(status);
        WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size, nullptr);
        std::vector<char> buffer(64 * 1024);
        DWORD got = 0;
        while (status == 200 && WinHttpReadData(request, buffer.data(), static_cast<DWORD>(buffer.size()), &got)) {
            if (got == 0) {
                whole = true;
                break;
            }
            body.append(buffer.data(), got);
            if (body.size() > limit || (goOn && !goOn(body.size()))) break;
        }
    }
    if (request) WinHttpCloseHandle(request);
    if (server) WinHttpCloseHandle(server);
    WinHttpCloseHandle(session);
    return whole ? body : std::string();
}
#endif

}  // namespace

Release ReleaseOf(const std::string& json, std::string_view files) {
    Release r;
    r.tag = Value(json, "tag_name");
    if (r.tag.empty() || r.tag.size() > 15 || r.tag.find_first_not_of("v0123456789.") != std::string::npos) return {};
    const std::string wanted = DDMOD_FILE_STEM "-" + r.tag.substr(r.tag.front() == 'v') + ".exe";
    const std::string_view all = json;
    // One file reaches from its name to the next name.
    for (std::size_t at = all.find("\"name\""); at != all.npos;) {
        const std::size_t next = all.find("\"name\"", at + 1);
        const std::string_view file = all.substr(at, next == all.npos ? next : next - at);
        at = next;
        if (Value(file, "name") != wanted) continue;
        std::string url = Value(file, "browser_download_url"), digest = Value(file, "digest");
        const std::string size = Value(file, "size");
        if (!digest.starts_with("sha256:") || !url.starts_with(files) || url.find("..") != std::string::npos) break;
        digest.erase(0, 7);
        for (char& c : digest) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if (digest.size() != 64 || digest.find_first_not_of("0123456789ABCDEF") != std::string::npos) break;
        if (size.empty() || size.size() > 9 || size.find_first_not_of("0123456789") != std::string::npos) break;
        const std::uint64_t bytes = std::stoull(size);
        if (bytes == 0 || bytes > kLargest) break;
        r.url = std::move(url), r.sha256 = std::move(digest), r.size = bytes;
        break;
    }
    return r;
}

Release NewestRelease() {
#if DDMOD_ONLINE
    return ReleaseOf(Get(DDMOD_UPDATE_API, 1 << 20, 4000, nullptr), DDMOD_UPDATE_FILES);
#else
    return {};
#endif
}

std::string Download([[maybe_unused]] const Release& release, [[maybe_unused]] const std::function<bool(std::uint64_t)>& goOn) {
#if DDMOD_ONLINE
    if (release.url.empty()) return {};
    std::string file = Get(release.url, release.size, 20000, goOn);
    if (file.size() != release.size) return {};
    const std::span bytes(reinterpret_cast<const std::uint8_t*>(file.data()), file.size());
    if (sha256::ToHex(sha256::Of(bytes)) == release.sha256) return file;
#endif
    return {};
}

bool Newer(std::string_view candidate, std::string_view than) {
    const auto parse = [](std::string_view s) -> std::optional<std::vector<int>> {
        if (!s.empty() && (s.front() == 'v' || s.front() == 'V')) s.remove_prefix(1);
        std::vector<int> parts{0};
        bool digit = false;
        for (const char c : s) {
            if (c >= '0' && c <= '9') {
                if (parts.back() > 99999) return std::nullopt;
                parts.back() = parts.back() * 10 + (c - '0');
                digit = true;
            } else if (c == '.' && digit) {
                parts.push_back(0);
                digit = false;
            } else {
                return std::nullopt;
            }
        }
        if (!digit) return std::nullopt;
        parts.resize(4);
        return parts;
    };
    const auto a = parse(candidate), b = parse(than);
    return a && b && *a > *b;
}

}  // namespace ddmod::update
