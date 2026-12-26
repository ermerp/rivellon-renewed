#pragma once

namespace ddmod::features {

// Windows display scaling ([Display] DpiAware). div.exe does not say that it handles scaling, so
// on a monitor above 100 % Windows gives it a smaller virtual screen and enlarges its window: the
// picture is scaled twice and gets blurred. Declaring the process DPI-aware gives it real pixels.
enum class DpiAwareness {
    PerMonitor,  // set: real pixels on every monitor, whatever its scaling
    System,      // set on old Windows versions: real pixels at the scaling of the logon
    AlreadySet,  // decided before (compatibility setting of div.exe) - left alone
    Failed,
};

// Declares the process DPI-aware. Works only before the process has created its first window.
DpiAwareness DeclareDpiAware();

// Applies [Display] DpiAware and logs the outcome; on Windows only (Wine/Proton: nothing to do).
// Call at the start, before anything reads the screen size.
void ApplyDisplayScaling(bool wine);

}  // namespace ddmod::features
