#include "features/updatenotice.h"

#include <thread>

#include <windows.h>

#include "core/config.h"
#include "core/log.h"
#include "core/update.h"
#include "overlay/overlay.h"

namespace ddmod::features {

std::vector<std::wstring> UpdateNotice(const std::string& version, const std::string& language, int system) {
    const std::wstring wide(version.begin(), version.end());
    const auto is = [&](const char* code, int number) { return language == code || (language == "auto" && system == number); };
    if (is("de", LANG_GERMAN)) return {L"Neue Version " + wide + L" verfügbar", L"Öffne RivellonRenewed.exe im Spielordner"};
    if (is("fr", LANG_FRENCH)) return {L"Nouvelle version " + wide + L" disponible", L"Ouvrez RivellonRenewed.exe dans le dossier du jeu"};
    return {L"New version " + wide + L" available", L"Open RivellonRenewed.exe in the game folder"};
}

void StartUpdateNotice(bool clicks) {
    if (!config::GetBool("General", "UpdateCheck", true)) {
        log::Info("Update check: off ([General] UpdateCheck=0)");
        return;
    }
    if (overlay::StatusOff()) {
        log::Info("Update check: not made, nothing would be shown ([Overlay] Status=off)");
        return;
    }
    std::thread([clicks, language = config::GetString("General", "ProgramLanguage", "auto")] {
        const std::string newest = update::NewestRelease();
        if (newest.empty()) {
            log::Info("Update check: no answer from GitHub");
        } else if (!update::Newer(newest, DDMOD_VERSION)) {
            log::Info("Update check: {} is the newest release, nothing to do", newest);
        } else {
            log::Info("Update check: {} is out, shown until the first click in the menu", newest);
            overlay::ShowUntilClick(UpdateNotice(newest, language, PRIMARYLANGID(GetUserDefaultUILanguage())), clicks ? 0 : 15);
        }
    }).detach();
}

}  // namespace ddmod::features
