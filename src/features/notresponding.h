#pragma once

#include <windows.h>

namespace ddmod::features {

// Loading without "not responding" ([Fixes] NotResponding, docs/re/input.md). The game fetches no window
// messages while it loads. After about 5 seconds Windows takes it for hung: a grey copy takes the place of
// the window and offers to close the game, and a window in front of it stays there until loading is done.
// The mod looks for messages whenever the game reads from a file and has not fetched any for a second.
// Only what Windows sends directly arrives that way; keys and clicks stay in the queue for the game. The
// one such message the game acts on, WM_ACTIVATE, is kept until the game fetches messages itself, because
// it would reset the graphics in the middle of loading.

// Applies the key; on Windows only (Wine/Proton has no such copies). Before the game's first window.
void ApplyNotRespondingFix(bool wine);

// The part that fetches messages: after hooks::Init.
bool InstallLoadingMessages();

// For the game's imports and the tests.
bool InstallLoadingMessagesAt(HMODULE module, void* windowProc);

}  // namespace ddmod::features
