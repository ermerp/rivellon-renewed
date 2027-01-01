#pragma once

namespace ddmod::features {

// Loading without "not responding" ([Fixes] NotResponding, docs/re/input.md). The game fetches no window
// messages while it loads. After about 5 seconds, when somebody comes back to the window, Windows puts a
// grey copy in its place and offers to close the game. The mod asks Windows not to do that; the real
// window stays with its last picture until the game goes on.

// Applies the key; on Windows only (Wine/Proton has no such copies). Holds until the game ends.
void ApplyNotRespondingFix(bool wine);

}  // namespace ddmod::features
