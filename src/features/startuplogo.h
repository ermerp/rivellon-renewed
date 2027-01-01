#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string_view>

namespace ddmod::features {

// The movies at the start ([Display] StartupLogo, docs/re/movies.md): the Larian logo at every start, the
// intro after it once. The game plays them if its settings say so (keyword "startup logo");
// the English edition switches it off in config.lcl. The mod sets the field after the game has read
// config.div, its last configuration file; while the game writes config.div the field holds the files'
// value again, so the file keeps what it says.
//
// The game itself plays the intro only while init.cfg is missing (very first start). Whoever has started an
// edition that leaves the movies out never saw it, so the mod lets it play once more, decided by a marker
// file of its own; init.cfg holds other things too and is left alone.
//
// StartupLogo: 1 = in every edition (default), 0 = as in the original (the files decide), never = not at all.

// "startup logo" in the settings object (dword, nonzero = play).
inline constexpr std::size_t kStartupLogoField = 0xCC;

// true = play, false = never, nullopt = the files decide. Invalid text gives the default (play) and `valid` = false.
std::optional<bool> ParseStartupLogo(std::string_view text, bool& valid);

// Hooks the config file reader and writer (game/configfile.h). hooks::Init must have succeeded. Exposed for
// the unit tests.
bool InstallStartupLogoAt(void* configReader, void* configWriter, bool play);

// Applies [Display] StartupLogo: registers with the config file hooks (game::InstallConfigHooks puts them in
// afterwards). Must run in DllMain, before game::InstallConfigHooks.
bool InstallStartupLogo();

// Start of the function that creates init.cfg if it is missing and then returns 1, else 0 (__cdecl, no
// arguments, called once). The intro follows the logo if it returned 1.
inline constexpr std::string_view kFirstStartPattern =
    "56 68 ?? ?? ?? ?? 68 ?? ?? ?? ?? E8 ?? ?? ?? ?? 8B F0 83 C4 08 85 F6 75 30 68 ?? ?? ?? ?? 68 ?? ?? ?? ?? "
    "E8 ?? ?? ?? ?? 8B F0 56 6A 01 6A 04 68";
inline constexpr std::uint32_t kFirstStartRva = 0xC470;

// Written into the folder RivellonRenewed when the intro begins at the start.
inline constexpr const wchar_t* kIntroMarker = L"intro-shown.txt";

// Does the intro follow the logo? `firstStart`: init.cfg was missing; `ownSetting`: the edition's own files
// switch the movies on; `shown`: the marker exists. Only for StartupLogo=1.
bool IntroDue(bool firstStart, bool ownSetting, bool shown);

// Hooks the function above; WatchMovies (features/moviescreen.h) must already call IntroBegins. Exposed for
// the unit tests, as is IntroBegins: writes the marker when the intro begins; false = do not play it.
bool InstallMissedIntroAt(void* firstStart, const std::filesystem::path& marker);
bool IntroBegins(const char* file);

// Lets the missed intro play once. Call after InstallStartupLogo and InstallMovieScreen.
bool InstallMissedIntro();

}  // namespace ddmod::features
