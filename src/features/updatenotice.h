#pragma once

#include <string>
#include <vector>

namespace ddmod::features {

// Asks GitHub in the background for a newer release ([General] UpdateCheck) and names it below the
// start banner until the first click in the main menu. The game never waits for it; without internet
// nothing happens. `clicks`: the input hook reports clicks; else the notice goes by time. `movies`: the overlay
// knows when a movie plays; else a click on the notice does nothing, because the one that skips a movie could
// end the game. Call after overlay::Install.
void StartUpdateNotice(bool clicks, bool movies);

// What a click on the notice does. Open: starts RivellonRenewed.exe and ends the game; Folder: nothing, it is
// named instead (no clicks, movies not noticed, or the game cannot be ended); Web: there is no such program in the game folder.
enum class UpdateWay { Open, Folder, Web };

// The lines. `language`: [General] ProgramLanguage; auto = `system`, Windows' primary language number.
std::vector<std::wstring> UpdateNotice(const std::string& version, const std::string& language, int system, UpdateWay way);

}  // namespace ddmod::features
