#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace ddmod::config {

// Selects the INI file; values are read on demand (no caching yet).
void Load(const std::filesystem::path& iniFile);

bool Exists();
const std::filesystem::path& File();

// What a value means: without quotation marks around it, without a comment behind it ("1 ; note") and
// without blanks. `raw`: the text after the "=". The result is a part of it.
std::string_view CleanValue(std::string_view raw);

std::string GetString(const char* section, const char* key, const char* fallback);
int GetInt(const char* section, const char* key, int fallback);
// Accepts 1/0, true/false, on/off, yes/no (case-insensitive).
std::optional<bool> ParseBool(std::string_view text);
bool GetBool(const char* section, const char* key, bool fallback);

// Writes one value into the INI file (the line of an existing key is replaced, comment lines stay);
// false if there is no INI file or it cannot be written.
bool SetString(const char* section, const char* key, const char* value);

}  // namespace ddmod::config
