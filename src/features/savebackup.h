#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ddmod::features {

// One copy of the player's savegames, made at the first start with a version of the mod that changes
// what is written into saves (docs/versions/v0.04.md). The copy is the folder
// "savegames-backup-v<version>" beside "savegames" in the game folder; once it is there, the mod never
// touches it again. "savegames" itself is only read.
//
// The copy has an upper limit. Above it only whole saves are copied, the newest first, up to the first
// that does not fit; a text file in the copy names what was left out.

// The last version that changed what is written into saves - not MOD_VERSION. Raise it only when that
// happens again: players then get a new copy, beside the older ones.
inline constexpr const wchar_t* kSavesChangedIn = L"0.04";

inline constexpr std::uint64_t kDefaultMaxMB = 2048;

struct SaveBackupResult {
    enum class Outcome {
        Off,          // switched off in the INI
        NotRun,       // the loader never called RunSaveBackup
        AlreadyDone,  // the folder is there from an earlier start
        NothingToDo,  // no savegames yet: the folder now says so, later starts copy nothing
        Copied,
        Failed,       // nothing is left behind that looks like a copy; the next start tries again
    };
    enum class Reason { None, NoSpace, NoAccess, InUse, Changed, Link, Leftover, Other };

    Outcome outcome = Outcome::NotRun;
    Reason reason = Reason::None;
    unsigned long error = 0;     // Windows error code, 0 if none
    std::wstring where;          // the file or folder it failed at
    std::filesystem::path target;
    std::size_t files = 0;    // copied, or to be copied
    std::uint64_t bytes = 0;  // the same
    std::size_t saves = 0;    // savegames there are; of them left out:
    std::size_t savesLeftOut = 0;
    std::size_t othersLeftOut = 0;  // files and folders in "savegames" that are no saves
    std::wstring list;              // the text file in the copy that names what was left out
    double seconds = 0.0;
    bool noSaves = false;  // looked, and there were none
};

// Lets the unit tests stand in for the disk and step in between two files.
struct SaveBackupProbes {
    std::function<std::uint64_t()> freeBytes;
    std::function<void(std::size_t filesDone)> afterFile;
    int renameTries = 20;  // of the finished copy, a quarter of a second apart
};

// [General] SaveBackupMaxMB in bytes, 0 = no limit; empty if the text is no whole number of MB.
std::optional<std::uint64_t> ParseSaveBackupLimit(std::string_view text);

// Copies <gameDir>\savegames unless that was done before, at most maxBytes of it (0 = all). The newest
// save is copied whatever its size. Blocks until it is finished.
SaveBackupResult BackUpSaves(const std::filesystem::path& gameDir, const std::wstring& version, std::uint64_t maxBytes = 0,
                             const SaveBackupProbes& probes = {});

// For RivellonRenewed.exe: like BackUpSaves, but if there is a copy of this version already and the saves
// changed since, makes a further one beside it ("savegames-backup-v<version>-2", "-3", ...). AlreadyDone: the
// newest copy holds everything that would be copied. `target` names the copy meant.
SaveBackupResult BackUpChangedSaves(const std::filesystem::path& gameDir, const std::wstring& version, std::uint64_t maxBytes = 0,
                                    const SaveBackupProbes& probes = {});
// The copy of `version` with the highest number; empty if there is none.
std::filesystem::path NewestSaveCopy(const std::filesystem::path& gameDir, const std::wstring& version);

// A copy made for version `oldest` or a later one, by the mod or by RivellonRenewed.exe, which copies at
// every installation and update; empty if there is none.
std::filesystem::path FindSaveCopy(const std::filesystem::path& gameDir, const std::string& oldest);
// There is such a folder, and it is not only the note that there were no saves.
bool HoldsSaves(const std::filesystem::path& copy);

// What the player reads at the start, one string per line; empty if there is nothing to say.
std::vector<std::wstring> SaveBackupNotice(const SaveBackupResult& result);

// Reads [General] SaveBackup and SaveBackupMaxMB, copies and logs. Called from InitializeASI: on the game's main thread
// before any code of the game has run, and outside the loader lock.
void RunSaveBackup();

// Shows the notice of this start; call before the overlay is installed.
void ShowSaveBackupNotice();

}  // namespace ddmod::features
