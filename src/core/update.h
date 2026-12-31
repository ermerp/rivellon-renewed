#pragma once

#include <string>
#include <string_view>

namespace ddmod::update {

// The tag of the newest release on GitHub ("v0.05"), empty without internet or on any error.
// Blocks for some seconds at most; sends nothing but the name and version of the mod.
std::string NewestRelease();

// The value of "tag_name" in GitHub's answer, only if it looks like a version.
std::string TagOf(const std::string& json);

// Compares versions such as "v0.10" and "0.9". False if one of them does not look like a version.
bool Newer(std::string_view candidate, std::string_view than);

}  // namespace ddmod::update
