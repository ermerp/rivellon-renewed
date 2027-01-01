#pragma once

#include <string>
#include <vector>

namespace ddmod::features {

// The button "Mod settings" below the banner in the main menu ([Overlay] MenuButtons): ends the game and opens
// RivellonRenewed.exe on its settings. False if there is none: switched off, no clicks reported, movies or the
// menu not noticed, the program is missing, or the game cannot be ended. Call after overlay::Install.
bool AddSettingsButton(bool clicks, bool movies);

// The buttons' words. `language` and `system` as in UpdateNotice; `version` empty: the settings button.
std::wstring ButtonText(const std::string& version, const std::string& language, int system);

// Asks GitHub in the background for a newer release ([General] UpdateCheck) and names it below the
// start banner until the first click in the main menu. The game never waits for it; without internet
// nothing happens. `clicks`: the input hook reports clicks; else the notice goes by time. `movies`: the overlay
// knows when a movie plays; else a click on the notice does nothing, because the one that skips a movie could
// end the game. `button`: as a second button below the settings button, which opens the program on the new
// version, instead of the lines. Call after overlay::Install.
void StartUpdateNotice(bool clicks, bool movies, bool button);

// What a click on the notice does. Open: starts RivellonRenewed.exe and ends the game; Folder: nothing, it is
// named instead (no clicks, movies not noticed, or the game cannot be ended); Web: there is no such program in the game folder.
enum class UpdateWay { Open, Folder, Web };

// The lines. `language`: [General] ProgramLanguage; auto = `system`, Windows' primary language number.
std::vector<std::wstring> UpdateNotice(const std::string& version, const std::string& language, int system, UpdateWay way);

}  // namespace ddmod::features
