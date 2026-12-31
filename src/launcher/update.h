#pragma once

#include <string>

namespace ddmod::launcher {

// The tag of the newest release on GitHub ("v0.05"), empty without internet or on any error.
// Blocks for some seconds at most; sends nothing but the name and version of the mod.
std::string NewestRelease();

// The value of "tag_name" in GitHub's answer, only if it looks like a version.
std::string TagOf(const std::string& json);

}  // namespace ddmod::launcher
