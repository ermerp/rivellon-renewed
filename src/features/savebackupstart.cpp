// What the mod does with the copy of the savegames at the start of the game: settings, log, notice.
// The copying itself is in savebackup.cpp, which RivellonRenewed.exe uses too.

#include <exception>
#include <format>

#include "core/config.h"
#include "core/log.h"
#include "core/paths.h"
#include "features/savebackup.h"
#include "overlay/overlay.h"

namespace ddmod::features {
namespace {

using Outcome = SaveBackupResult::Outcome;
using Reason = SaveBackupResult::Reason;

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

std::uint64_t LimitFromIni() {
    const std::string text = config::GetString("General", "SaveBackupMaxMB", "");
    if (text.empty()) return kDefaultMaxMB << 20;
    if (const auto limit = ParseSaveBackupLimit(text)) return *limit;
    log::Warn("[General] SaveBackupMaxMB=\"{}\" is not a whole number of MB - using {}", text, kDefaultMaxMB);
    return kDefaultMaxMB << 20;
}

}  // namespace

std::vector<std::wstring> SaveBackupNotice(const SaveBackupResult& result) {
    switch (result.outcome) {
        case Outcome::Copied: {
            const std::wstring folder = result.target.filename().wstring();
            if (result.savesLeftOut + result.othersLeftOut == 0) {
                return {L"Your savegames were copied once, to the folder", folder};
            }
            std::vector<std::wstring> lines;
            if (result.savesLeftOut > 0) {
                lines = {std::format(L"Only the newest {} of your {} savegames", result.saves - result.savesLeftOut, result.saves),
                         L"were copied (size limit), to the folder", folder};
            } else {
                lines = {L"Your savegames were copied once, to the folder", folder, L"Other files or folders were left out (size limit)."};
            }
            lines.push_back(std::format(L"What is missing: see {} there.", result.list));
            return lines;
        }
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
        // RivellonRenewed.exe may have copied them when it installed this version.
        const std::filesystem::path game = paths::ExePath().parent_path();
        if (const std::filesystem::path copy = FindSaveCopy(game, paths::ToUtf8(kSavesChangedIn)); !copy.empty()) {
            g_result.outcome = Outcome::AlreadyDone;
            g_result.target = copy;
        } else {
            g_result = BackUpSaves(game, kSavesChangedIn, LimitFromIni());
        }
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
            if (!g_result.list.empty()) {
                log::Info("Save backup: left out because of [General] SaveBackupMaxMB: {} of {} savegames, {} other file(s) or "
                          "folder(s); they are named in {}",
                          g_result.savesLeftOut, g_result.saves, g_result.othersLeftOut, paths::ToUtf8(g_result.list));
            }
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
            !FindSaveCopy(game, paths::ToUtf8(kSavesChangedIn)).empty()) {
            return;
        }
        log::Warn("Save backup: savegames NOT copied, the ASI loader did not call InitializeASI");
    }
    const bool failed = g_result.outcome != Outcome::Copied;
    // Also shown with [Overlay] Status=off if something is missing in the copy.
    overlay::ShowStartNotice(SaveBackupNotice(g_result), failed ? 30 : 15, failed || !g_result.list.empty());
}

}  // namespace ddmod::features
