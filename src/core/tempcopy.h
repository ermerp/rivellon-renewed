#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace ddmod::tempcopy {

// Temporary files that hold a corrected copy of a game file while the game reads it. They lie in the
// user's temporary folder, else in the mod's own folder.

// A file that exists as long as the object. `prefix`: start of its name, one per kind of copy.
class Copy {
public:
    Copy(const std::wstring& prefix, const std::vector<std::uint8_t>& data);
    ~Copy();
    Copy(const Copy&) = delete;
    Copy& operator=(const Copy&) = delete;

    // Its path in the system's code page, as the game opens files; nullptr if no copy was possible.
    const char* GamePath() const { return name_.empty() ? nullptr : name_.c_str(); }

private:
    void Remove();
    std::filesystem::path path_;
    std::string name_;
};

// Deletes copies a crash has left behind, but not those of a second game that still runs.
void RemoveOld(const std::wstring& prefix);

// A whole file, by the game's path; empty if it cannot be read, is empty or larger than 64 MB.
std::vector<std::uint8_t> ReadAll(const char* path);

// The path as it may stand in the log (the game's code page may hold anything).
std::string ForLog(const char* path);

}  // namespace ddmod::tempcopy
