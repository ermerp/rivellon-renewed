#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

// New versions on GitHub. With MOD_ONLINE=OFF (CMake) nothing here touches the internet.
namespace ddmod::update {

constexpr bool kOnline = DDMOD_ONLINE != 0;

struct Release {
    std::string tag;  // "v0.05"; empty without internet or on any error
    // The one-file program of that release; empty if it has none that can be checked.
    std::string url;
    std::string sha256;  // upper-case hex
    std::uint64_t size = 0;
};

// The newest release. Blocks for some seconds at most; sends nothing but the name and version of the mod.
Release NewestRelease();

// GitHub's answer: the tag only if it looks like a version; the program only with an address that begins
// with `files`, a SHA-256 and a sensible size.
Release ReleaseOf(const std::string& json, std::string_view files);

// Compares versions such as "v0.10" and "0.9". False if one of them does not look like a version.
bool Newer(std::string_view candidate, std::string_view than);

// The program of `release`, only if size and SHA-256 are right, else empty. `goOn` gets the bytes so far
// and stops the download by returning false.
std::string Download(const Release& release, const std::function<bool(std::uint64_t)>& goOn);

}  // namespace ddmod::update
