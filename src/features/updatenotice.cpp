#include "features/updatenotice.h"

#include <cstdint>
#include <filesystem>
#include <thread>

#include <windows.h>

#include "core/config.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/scanner.h"
#include "core/update.h"
#include "game/exe.h"
#include "game/mainmenu.h"
#include "overlay/overlay.h"

namespace ddmod::features {

namespace {

// The main loop's "are there more messages? else is the game to end?"; its flag is what the menu's Quit sets, too.
constexpr const char* kQuitPattern = "85 C0 75 ?? 39 1D ?? ?? ?? ?? 0F 85 ?? ?? ?? ?? 38 1D ?? ?? ?? ?? 75";
constexpr std::uint32_t kQuitRva = 0xDF7B;
constexpr std::size_t kQuitOperand = 6;
int* g_quit = nullptr;

std::filesystem::path Program() { return paths::ExePath().parent_path() / (std::wstring(paths::kFileStem) + L".exe"); }

// The program first, then the end of the game: so Steam sees no gap, and on the Steam Deck the program comes
// up in the game's place. The notice is gone after the first click or Enter, so no game is being played.
void OpenProgram(const wchar_t* page) {
    static bool opened = false;  // a second click before the game is gone
    if (opened) return;
    const std::filesystem::path program = Program();
    std::wstring command = L"\"" + program.native() + L"\" --page " + page;
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(program.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, program.parent_path().c_str(), &startup, &process)) {
        log::Warn("Main menu: {} does not start (error {})", paths::ToUtf8(program), GetLastError());
        return;
    }
    AllowSetForegroundWindow(process.dwProcessId);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    log::Info("Main menu: {} started, the game ends", paths::ToUtf8(program.filename()));
    opened = true;
    *g_quit = 1;
}

void OpenSettings() { OpenProgram(L"settings"); }
void OpenUpdate() { OpenProgram(L"update"); }

void FindQuitFlag() {
    if (g_quit) return;
    if (const std::uintptr_t loop = game::Resolve({"QuitFlag", kQuitPattern, 0, kQuitRva})) {
        g_quit = reinterpret_cast<int*>(scanner::ReadU32(loop + kQuitOperand));
    }
}

bool Is(const std::string& language, int system, const char* code, int number) {
    return language == code || (language == "auto" && system == number);
}

}  // namespace

std::vector<std::wstring> UpdateNotice(const std::string& version, const std::string& language, int system, UpdateWay way) {
    const std::wstring wide(version.begin(), version.end());
    const auto is = [&](const char* code, int number) { return Is(language, system, code, number); };
    const std::wstring web = L"github.com/ermerp/rivellon-renewed";
    const auto lines = [&](std::wstring first, const wchar_t* open, const wchar_t* folder) {
        return std::vector<std::wstring>{std::move(first), way == UpdateWay::Open ? open : way == UpdateWay::Folder ? folder : web};
    };
    if (is("de", LANG_GERMAN)) return lines(L"Neue Version " + wide + L" verfügbar", L"Zum Aktualisieren hier klicken (beendet das Spiel)", L"Öffne RivellonRenewed.exe im Spielordner");
    if (is("fr", LANG_FRENCH)) return lines(L"Nouvelle version " + wide + L" disponible", L"Cliquez ici pour mettre à jour (quitte le jeu)", L"Ouvrez RivellonRenewed.exe dans le dossier du jeu");
    return lines(L"New version " + wide + L" available", L"Click here to update (closes the game)", L"Open RivellonRenewed.exe in the game folder");
}

std::wstring ButtonText(const std::string& version, const std::string& language, int system) {
    const std::wstring wide(version.begin(), version.end());
    if (Is(language, system, "de", LANG_GERMAN)) return version.empty() ? L"Mod-Einstellungen" : L"Update auf " + wide;
    if (Is(language, system, "fr", LANG_FRENCH)) return version.empty() ? L"Réglages du mod" : L"Mise à jour " + wide;
    return version.empty() ? L"Mod settings" : L"Update to " + wide;
}

bool AddSettingsButton(bool clicks, bool movies) {
    if (!config::GetBool("Overlay", "MenuButtons", true)) {
        log::Info("Main menu: no buttons ([Overlay] MenuButtons=0)");
        return false;
    }
    if (overlay::StatusOff()) return false;
    FindQuitFlag();
    std::error_code ec;
    if (!clicks || !movies || !g_quit || !game::MainMenuKnown() || !std::filesystem::exists(Program(), ec)) {
        log::Info("Main menu: no buttons ({})", !clicks ? "needs [Features] InputHook=1" : !std::filesystem::exists(Program(), ec) ? "RivellonRenewed.exe is missing" : "this version of the game is different");
        return false;
    }
    overlay::AddMenuButton({ButtonText("", config::GetString("General", "ProgramLanguage", "auto"), PRIMARYLANGID(GetUserDefaultUILanguage())), false, &OpenSettings});
    log::Info("Main menu: button for the mod's settings until a game begins ([Overlay] MenuButtons=1)");
    return true;
}

void StartUpdateNotice(bool clicks, bool movies, bool button) {
    if (!update::kOnline) return;
    if (!config::GetBool("General", "UpdateCheck", true)) {
        log::Info("Update check: off ([General] UpdateCheck=0)");
        return;
    }
    if (overlay::StatusOff()) {
        log::Info("Update check: not made, nothing would be shown ([Overlay] Status=off)");
        return;
    }
    FindQuitFlag();
    std::thread([clicks, movies, button, language = config::GetString("General", "ProgramLanguage", "auto")] {
        const std::string newest = update::NewestRelease().tag;
        if (newest.empty()) {
            log::Info("Update check: no answer from GitHub");
        } else if (!update::Newer(newest, DDMOD_VERSION)) {
            log::Info("Update check: {} is the newest release, nothing to do", newest);
        } else {
            log::Info("Update check: {} is out, shown in the main menu", newest);
            if (button) {
                overlay::AddMenuButton({ButtonText(newest, language, PRIMARYLANGID(GetUserDefaultUILanguage())), true, &OpenUpdate});
                return;
            }
            std::error_code ec;
            const UpdateWay way = !std::filesystem::exists(Program(), ec) ? UpdateWay::Web : clicks && movies && g_quit ? UpdateWay::Open : UpdateWay::Folder;
            overlay::ShowUntilClick(UpdateNotice(newest, language, PRIMARYLANGID(GetUserDefaultUILanguage()), way), clicks ? 0 : 15,
                                    way == UpdateWay::Open ? &OpenUpdate : nullptr);
        }
    }).detach();
}

}  // namespace ddmod::features
