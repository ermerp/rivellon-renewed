#include "core/update.h"

#include <optional>
#include <vector>

#include <windows.h>
#include <winhttp.h>

namespace ddmod::update {

std::string TagOf(const std::string& json) {
    const std::string name = "\"tag_name\"";
    std::size_t at = json.find(name);
    if (at == std::string::npos) return {};
    at = json.find('"', at + name.size());
    if (at == std::string::npos) return {};
    const std::size_t end = json.find('"', at + 1);
    if (end == std::string::npos || end - at > 16) return {};
    const std::string tag = json.substr(at + 1, end - at - 1);
    return tag.empty() || tag.find_first_not_of("v0123456789.") != std::string::npos ? std::string() : tag;
}

std::string NewestRelease() {
    std::string body;
    const HINTERNET session = WinHttpOpen(L"" DDMOD_FILE_STEM L"/" DDMOD_VERSION, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                          WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return {};
    WinHttpSetTimeouts(session, 4000, 4000, 4000, 4000);
    const HINTERNET server = WinHttpConnect(session, L"api.github.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    const HINTERNET request = server ? WinHttpOpenRequest(server, L"GET", L"/repos/ermerp/rivellon-renewed/releases/latest", nullptr,
                                                          WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)
                                     : nullptr;
    if (request && WinHttpSendRequest(request, L"Accept: application/vnd.github+json\r\n", static_cast<DWORD>(-1), nullptr, 0, 0, 0) &&
        WinHttpReceiveResponse(request, nullptr)) {
        DWORD status = 0, size = sizeof(status);
        WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size, nullptr);
        char buffer[4096];
        DWORD got = 0;
        while (status == 200 && body.size() < 1 << 20 && WinHttpReadData(request, buffer, sizeof(buffer), &got) && got > 0) body.append(buffer, got);
    }
    if (request) WinHttpCloseHandle(request);
    if (server) WinHttpCloseHandle(server);
    WinHttpCloseHandle(session);
    return TagOf(body);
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
