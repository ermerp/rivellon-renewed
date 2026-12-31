#pragma once

#include <string>
#include <string_view>
#include <vector>

// The mod's INI as text: read with its comments, change one value, carry the player's values into
// the file of a new version. Pure functions; bytes outside ASCII pass through unchanged.
namespace ddmod::setup {

struct IniEntry {
    std::string section;
    std::string key;
    std::string value;
    std::string comment;  // the comment lines directly above, without "; ", joined by '\n'
};

std::vector<IniEntry> ParseIni(std::string_view text);

// Value of [section] key (names compared without case), or `fallback`.
std::string IniValue(const std::vector<IniEntry>& entries, std::string_view section, std::string_view key,
                     std::string_view fallback = {});

// `text` with [section] key set to `value`; every other byte stays. A missing key goes to the end
// of its section, a missing section to the end of the file.
std::string SetIniValue(std::string_view text, std::string_view section, std::string_view key, std::string_view value);

// The INI of a new version with the player's values: every key both files have takes the value of
// `old` if the player changed it, that is if it differs from `oldDefault`, the untouched file of the
// old version. Without `oldDefault` (empty) every value of `old` counts as the player's.
std::string MergeIni(std::string_view fresh, std::string_view old, std::string_view oldDefault);

}  // namespace ddmod::setup
