#pragma once

#include <windows.h>

namespace ddmod::features {

// Part of [Fixes] AltTabFlash (docs/re/input.md): when the game comes back from being minimized, Windows
// does not notice that it fills the screen again and leaves the taskbar on top of it until the next change
// of window.

// For each WM_ACTIVATE of the game window; acts on the first one that brings the minimized window back.
// Only asks Windows, from a thread of its own, to treat the window as full screen. Does nothing for a
// window that has a frame or is smaller than the screen.
void TaskbarOnActivate(HWND window, WPARAM wParam);

// True once for the activation that ends being minimized. `minimized` is the memory between the calls.
bool ReturnsFromMinimized(WPARAM wParam, bool& minimized);

}  // namespace ddmod::features
