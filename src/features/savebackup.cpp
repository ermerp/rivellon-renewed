#include "features/savebackup.h"

#include <algorithm>
#include <chrono>
#include <exception>
#include <string_view>

#include <windows.h>

#include "core/config.h"
#include "core/log.h"
#include "core/paths.h"
#include "overlay/overlay.h"

namespace ddmod::features {
namespace {

using Outcome = SaveBackupResult::Outcome;
using Reason = SaveBackupResult::Reason;

// The work folder "<target>-incomplete" holds this file and the unfinished copy in a subfolder. Only
// the subfolder is renamed to the target, so the file never ends up in a finished copy. It marks the
// work folder as the mod's own: without it, a folder of that name is not removed.
constexpr const wchar_t* kMarkerName = L"RivellonRenewed-unfinished-copy.txt";
constexpr std::string_view kMarkerText =
    "Rivellon Renewed was copying the folder savegames and was interrupted. This copy is not complete.\r\n"
    "The mod removes this folder at the next start and copies again.\r\n";
constexpr const wchar_t* kCopyName = L"savegames";
// Stands in the target folder instead of a copy if there was nothing to copy.
constexpr const wchar_t* kNoSavesName = L"no-savegames.txt";
constexpr std::string_view kNoSavesText =
    "There were no savegames when the game was first started with this version of Rivellon Renewed,\r\n"
    "so there was nothing to copy. This folder tells the mod not to copy later ones.\r\n";
// Stays free on the disk, so that the game can still save afterwards.
constexpr std::uint64_t kSpareBytes = 256ull << 20;

struct Failure {
    Reason reason = Reason::Other;
    DWORD error = 0;
    std::wstring where;
};

Reason ReasonOf(DWORD error) {
    switch (error) {
        case ERROR_DISK_FULL:
        case ERROR_HANDLE_DISK_FULL:
        case ERROR_DISK_QUOTA_EXCEEDED: return Reason::NoSpace;
        case ERROR_ACCESS_DENIED:
        case ERROR_WRITE_PROTECT:
        case ERROR_PRIVILEGE_NOT_HELD: return Reason::NoAccess;
        case ERROR_SHARING_VIOLATION:
        case ERROR_LOCK_VIOLATION: return Reason::InUse;
        default: return Reason::Other;
    }
}

[[noreturn]] void Fail(const std::wstring& where, DWORD error = GetLastError()) {
    throw Failure{ReasonOf(error), error, where};
}

// Absolute path in the form that has no length limit and takes every name literally.
std::wstring Unlimited(const std::filesystem::path& path) {
    std::wstring full = std::filesystem::absolute(path).wstring();
    if (full.starts_with(L"\\\\?\\")) return full;
    if (full.starts_with(L"\\\\")) return L"\\\\?\\UNC" + full.substr(1);
    return L"\\\\?\\" + full;
}

bool IsMissing(DWORD error) { return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND; }

// Symbolic links and junctions, also those without a tag. Other reparse points (compressed or cloud
// files) are normal files.
bool IsLink(const WIN32_FIND_DATAW& data) {
    return (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
           (data.dwReserved0 == 0 || IsReparseTagNameSurrogate(data.dwReserved0));
}

// The entry itself, not what a link points to; false if there is none.
bool Lookup(const std::wstring& path, WIN32_FIND_DATAW& data) {
    const HANDLE search = FindFirstFileW(path.c_str(), &data);
    if (search != INVALID_HANDLE_VALUE) {
        FindClose(search);
        return true;
    }
    if (const DWORD error = GetLastError(); !IsMissing(error)) Fail(path, error);
    return false;
}

struct Entry {
    std::wstring name;  // relative to the listed folder
    bool folder = false;
    std::uint64_t size = 0;
    FILETIME created{};
    FILETIME written{};
};

struct Listing {
    std::vector<Entry> entries;  // a folder comes before what is in it
    std::size_t files = 0;
    std::uint64_t bytes = 0;
};

void AddEntries(const std::wstring& root, const std::wstring& below, Listing& out) {
    const std::wstring folder = root + L"\\" + below;
    WIN32_FIND_DATAW data{};
    const HANDLE search = FindFirstFileW((folder + L"*").c_str(), &data);
    if (search == INVALID_HANDLE_VALUE) {
        if (GetLastError() == ERROR_FILE_NOT_FOUND) return;  // nothing in it
        Fail(folder);
    }
    std::vector<Entry> found;
    DWORD error = 0;
    std::wstring link;
    do {
        const std::wstring_view name = data.cFileName;
        if (name == L"." || name == L"..") continue;
        if (IsLink(data)) link = folder + data.cFileName;
        const bool isFolder = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        const std::uint64_t size = (static_cast<std::uint64_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
        found.push_back({below + data.cFileName, isFolder, isFolder ? 0 : size, data.ftCreationTime, data.ftLastWriteTime});
    } while (link.empty() && FindNextFileW(search, &data));
    if (link.empty()) error = GetLastError();
    FindClose(search);
    if (!link.empty()) throw Failure{Reason::Link, 0, link};
    if (error != ERROR_NO_MORE_FILES) Fail(folder, error);

    // The order of a folder's entries depends on the file system.
    std::ranges::sort(found, {}, &Entry::name);
    for (Entry& entry : found) {
        const std::wstring name = entry.name;
        const bool isFolder = entry.folder;
        if (!isFolder) {
            ++out.files;
            out.bytes += entry.size;
        }
        out.entries.push_back(std::move(entry));
        if (isFolder) AddEntries(root, name + L"\\", out);
    }
}

Listing List(const std::wstring& root) {
    Listing out;
    AddEntries(root, L"", out);
    return out;
}

// The first name that is not the same in both; empty if none. `times`: also compare when files were
// last written.
std::wstring Difference(const Listing& a, const Listing& b, bool times) {
    for (std::size_t i = 0; i < std::max(a.entries.size(), b.entries.size()); ++i) {
        if (i >= a.entries.size()) return b.entries[i].name;
        const Entry& x = a.entries[i];
        if (i >= b.entries.size()) return x.name;
        const Entry& y = b.entries[i];
        if (x.name != y.name || x.folder != y.folder || x.size != y.size) return x.name;
        if (times && !x.folder && CompareFileTime(&x.written, &y.written) != 0) return x.name;
    }
    return {};
}

void MakeFolder(const std::wstring& path) {
    if (!CreateDirectoryW(path.c_str(), nullptr)) Fail(path);
}

void WriteNew(const std::wstring& path, std::string_view text) {
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) Fail(path);
    DWORD written = 0;
    const bool good = WriteFile(file, text.data(), static_cast<DWORD>(text.size()), &written, nullptr) &&
                      written == text.size() && FlushFileBuffers(file);
    const DWORD error = GetLastError();
    CloseHandle(file);
    if (!good) Fail(path, error);
}

// Waits until the file is on the disk: after a power cut it could otherwise have its size, but not its
// content. A write-protected file cannot be opened for that and is left to Windows.
void Flush(const std::wstring& path) {
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    const bool good = FlushFileBuffers(file) != FALSE;
    const DWORD error = GetLastError();
    CloseHandle(file);
    if (!good) Fail(path, error);
}

// A folder's time changes with every file put into it, so it is set at the end.
void SetFolderTime(const std::wstring& path, const Entry& entry) {
    const HANDLE folder = CreateFileW(path.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                      OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (folder == INVALID_HANDLE_VALUE) return;
    SetFileTime(folder, &entry.created, nullptr, &entry.written);
    CloseHandle(folder);
}

void RemoveFile(const std::wstring& path) {
    SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);  // a copied write protection
    if (!DeleteFileW(path.c_str())) Fail(path);
}

void RemoveFolder(const std::wstring& path) {
    if (!RemoveDirectoryW(path.c_str())) Fail(path);
}

// Removes the work folder of an earlier try, but nothing the mod did not put there: a folder without
// the marker goes only if it is empty (stopped before the marker was written), a link never, and a
// foreign file beside the copy keeps the folder.
void RemoveWork(const std::wstring& work) {
    WIN32_FIND_DATAW data{};
    if (!Lookup(work, data)) return;
    if (IsLink(data) || !(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) throw Failure{Reason::Leftover, 0, work};
    const std::wstring marker = work + L"\\" + kMarkerName;
    const std::wstring copy = work + L"\\" + kCopyName;
    if (Lookup(marker, data)) {
        if (Lookup(copy, data)) {
            if (IsLink(data) || !(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) throw Failure{Reason::Leftover, 0, copy};
            const Listing old = List(copy);
            for (auto entry = old.entries.rbegin(); entry != old.entries.rend(); ++entry) {
                const std::wstring path = copy + L"\\" + entry->name;
                entry->folder ? RemoveFolder(path) : RemoveFile(path);
            }
            RemoveFolder(copy);
        }
        // Without this check the marker would be gone and the folder still there.
        const Listing rest = List(work);
        if (rest.entries.size() > 1) throw Failure{Reason::Leftover, 0, work};
        RemoveFile(marker);
    }
    if (!RemoveDirectoryW(work.c_str())) throw Failure{Reason::Leftover, GetLastError(), work};
}

std::uint64_t FreeBytes(const std::wstring& folder) {
    ULARGE_INTEGER available{};
    if (!GetDiskFreeSpaceExW((folder + L"\\").c_str(), &available, nullptr, nullptr)) return UINT64_MAX;  // the copy will tell
    return available.QuadPart;
}

void Copy(const std::wstring& game, const std::wstring& saves, const std::wstring& copy, const Listing& source,
          const SaveBackupProbes& probes) {
    const std::uint64_t available = probes.freeBytes ? probes.freeBytes() : FreeBytes(game);
    if (available < source.bytes + kSpareBytes) throw Failure{Reason::NoSpace, 0, game};

    std::size_t done = 0;
    for (const Entry& entry : source.entries) {
        const std::wstring to = copy + L"\\" + entry.name;
        if (entry.folder) {
            MakeFolder(to);
            continue;
        }
        const std::wstring from = saves + L"\\" + entry.name;
        if (!CopyFileW(from.c_str(), to.c_str(), TRUE)) Fail(from);
        Flush(to);
        if (probes.afterFile) probes.afterFile(++done);
    }
    if (const std::wstring name = Difference(source, List(copy), false); !name.empty()) {
        throw Failure{Reason::Changed, 0, copy + L"\\" + name};
    }
    if (const std::wstring name = Difference(source, List(saves), true); !name.empty()) {
        throw Failure{Reason::Changed, 0, saves + L"\\" + name};
    }
    for (auto entry = source.entries.rbegin(); entry != source.entries.rend(); ++entry) {
        if (entry->folder) SetFolderTime(copy + L"\\" + entry->name, *entry);
    }
}

// Only one process at a time: the game itself refuses a second start, but only after this point.
class OneAtATime {
public:
    OneAtATime() : mutex_(CreateMutexW(nullptr, FALSE, L"RivellonRenewed-SaveBackup")) {
        if (mutex_) WaitForSingleObject(mutex_, INFINITE);
    }
    ~OneAtATime() {
        if (!mutex_) return;
        ReleaseMutex(mutex_);
        CloseHandle(mutex_);
    }
    OneAtATime(const OneAtATime&) = delete;
    OneAtATime& operator=(const OneAtATime&) = delete;

private:
    HANDLE mutex_;
};

void Run(const std::filesystem::path& gameDir, const SaveBackupProbes& probes, SaveBackupResult& result) {
    const std::wstring game = Unlimited(gameDir);
    const std::wstring target = Unlimited(result.target);
    const std::wstring work = target + L"-incomplete";
    const std::wstring copy = work + L"\\" + kCopyName;
    const std::wstring saves = game + L"\\savegames";

    WIN32_FIND_DATAW data{};
    if (Lookup(target, data)) {
        if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) throw Failure{Reason::Other, ERROR_ALREADY_EXISTS, target};
        result.outcome = Outcome::AlreadyDone;
        try {
            RemoveWork(work);  // stopped right after the copy was finished
        } catch (const Failure&) {
        }
        return;
    }

    Listing source;
    if (Lookup(saves, data)) {
        if (IsLink(data)) throw Failure{Reason::Link, 0, saves};
        if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) throw Failure{Reason::Other, ERROR_DIRECTORY, saves};
        source = List(saves);
    }
    result.files = source.files;
    result.bytes = source.bytes;
    result.noSaves = source.files == 0;

    try {
        RemoveWork(work);
    } catch (Failure& failure) {
        failure.reason = Reason::Leftover;
        throw;
    }
    if (source.files > 0) {
        log::Info("Save backup: copying savegames ({} files, {:.1f} MB) to {}", source.files, source.bytes / 1048576.0,
                  paths::ToUtf8(result.target));
    }
    MakeFolder(work);
    try {
        WriteNew(work + L"\\" + kMarkerName, kMarkerText);
        MakeFolder(copy);
        if (source.files > 0) {
            Copy(game, saves, copy, source, probes);
        } else {
            WriteNew(copy + L"\\" + kNoSavesName, kNoSavesText);
        }
        // Only now does it get the name of a finished copy.
        if (!MoveFileExW(copy.c_str(), target.c_str(), MOVEFILE_WRITE_THROUGH)) Fail(target);
    } catch (const Failure&) {
        try {
            RemoveWork(work);  // gives the disk space back; else the next start does it
        } catch (const Failure&) {
        }
        throw;
    }
    result.outcome = source.files > 0 ? Outcome::Copied : Outcome::NothingToDo;
    try {
        RemoveWork(work);
    } catch (const Failure&) {
    }
}

const char* LogText(Reason reason) {
    switch (reason) {
        case Reason::NoSpace: return "not enough free disk space";
        case Reason::NoAccess: return "no access";
        case Reason::InUse: return "a file is in use by another program";
        case Reason::Changed: return "a file changed while it was copied";
        case Reason::Link: return "a link to another folder or file, which the mod does not follow";
        case Reason::Leftover: return "a folder or file the mod did not make is in the way";
        default: return "unexpected error";
    }
}

const wchar_t* PlayerText(Reason reason) {
    switch (reason) {
        case Reason::NoSpace: return L"not enough free disk space";
        case Reason::NoAccess: return L"no access to the folder";
        case Reason::InUse: return L"a file is in use";
        case Reason::Changed: return L"a file changed meanwhile";
        case Reason::Link: return L"it contains a link";
        case Reason::Leftover: return L"another folder is in the way";
        default: return L"see RivellonRenewed.log";
    }
}

// Without the "\\?\" that is only there for Windows.
std::string Readable(const std::wstring& path) {
    if (path.starts_with(L"\\\\?\\UNC\\")) return paths::ToUtf8(L"\\" + path.substr(7));
    return paths::ToUtf8(path.starts_with(L"\\\\?\\") ? path.substr(4) : path);
}

SaveBackupResult g_result;

}  // namespace

SaveBackupResult BackUpSaves(const std::filesystem::path& gameDir, const std::wstring& version,
                             const SaveBackupProbes& probes) {
    SaveBackupResult result;
    result.target = gameDir / (L"savegames-backup-v" + version);
    const auto start = std::chrono::steady_clock::now();
    const OneAtATime lock;
    try {
        Run(gameDir, probes, result);
    } catch (const Failure& failure) {
        result.outcome = Outcome::Failed;
        result.reason = failure.reason;
        result.error = failure.error;
        result.where = failure.where;
    }
    result.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return result;
}

std::vector<std::wstring> SaveBackupNotice(const SaveBackupResult& result) {
    switch (result.outcome) {
        case Outcome::Copied:
            return {L"Your savegames were copied once, to the folder", result.target.filename().wstring()};
        case Outcome::Failed:
        case Outcome::NotRun: {
            if (result.noSaves) return {};
            const wchar_t* why =
                result.outcome == Outcome::Failed ? PlayerText(result.reason) : L"see RivellonRenewed.log";
            return {L"Your savegames could not be copied:", why,
                    L"Before you load or save, please quit the game",
                    L"and copy the folder savegames yourself."};
        }
        default: return {};
    }
}

void RunSaveBackup() {
    if (!config::GetBool("General", "SaveBackup", true)) {
        g_result.outcome = Outcome::Off;
        log::Info("Save backup: off ([General] SaveBackup=0)");
        return;
    }
    try {
        g_result = BackUpSaves(paths::ExePath().parent_path(), kSavesChangedIn);
    } catch (const std::exception& e) {
        g_result.outcome = Outcome::Failed;
        log::Warn("Save backup: {}", e.what());
    }
    const std::string target = paths::ToUtf8(g_result.target);
    switch (g_result.outcome) {
        case Outcome::AlreadyDone:
            log::Info("Save backup: already made, {}", target);
            break;
        case Outcome::NothingToDo:
            log::Info("Save backup: no savegames yet, nothing to copy; noted in {}", target);
            break;
        case Outcome::Copied:
            log::Info("Save backup: finished, {} files, {:.1f} MB in {:.1f} s, {}", g_result.files,
                      g_result.bytes / 1048576.0, g_result.seconds, target);
            break;
        default:
            log::Warn("Save backup: savegames NOT copied after {:.1f} s: {} (error {}) at {}. The next start tries again; "
                      "copy the folder savegames by hand before you load or save.",
                      g_result.seconds, LogText(g_result.reason), g_result.error, Readable(g_result.where));
            break;
    }
}

void ShowSaveBackupNotice() {
    if (g_result.outcome == Outcome::NotRun) {
        // Another ASI loader. Too late for a copy now: the game is running.
        const std::filesystem::path game = paths::ExePath().parent_path();
        std::error_code ignored;
        if (!config::GetBool("General", "SaveBackup", true) || !std::filesystem::exists(game / L"savegames", ignored) ||
            std::filesystem::exists(game / (std::wstring(L"savegames-backup-v") + kSavesChangedIn), ignored)) {
            return;
        }
        log::Warn("Save backup: savegames NOT copied, the ASI loader did not call InitializeASI");
    }
    const bool failed = g_result.outcome != Outcome::Copied;
    overlay::ShowStartNotice(SaveBackupNotice(g_result), failed ? 30 : 15, failed);
}

}  // namespace ddmod::features
