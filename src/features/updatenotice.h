#pragma once

#include <string>
#include <vector>

namespace ddmod::features {

// Asks GitHub in the background for a newer release ([General] UpdateCheck) and names it below the
// start banner until the first click in the main menu. The game never waits for it; without internet
// nothing happens. `clicks`: the input hook reports clicks; else the notice goes by time. Call after
// overlay::Install.
void StartUpdateNotice(bool clicks);

// The lines. `language`: [General] ProgramLanguage; auto = `system`, Windows' primary language number.
std::vector<std::wstring> UpdateNotice(const std::string& version, const std::string& language, int system);

}  // namespace ddmod::features
