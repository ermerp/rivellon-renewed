#include "features/startuplogo.h"

#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <system_error>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/paths.h"
#include "features/moviescreen.h"
#include "game/configfile.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

bool g_play = false;
std::optional<std::uint32_t> g_fromFiles;  // what config.lcl and config.div say together

std::uint32_t& Logo(void* settings) {
    return *reinterpret_cast<std::uint32_t*>(static_cast<std::uint8_t*>(settings) + kStartupLogoField);
}

bool EndsWith(const char* file, std::string_view name) {
    const std::size_t length = file ? std::strlen(file) : 0;
    return length >= name.size() && _strnicmp(file + length - name.size(), name.data(), name.size()) == 0;
}

void AfterConfigRead(void* settings, const char* file) {
    // Only after the last file: a value set before could not be told from one the file holds.
    if (!EndsWith(file, "config.div")) return;
    g_fromFiles = Logo(settings);
    Logo(settings) = g_play ? 1 : 0;
    log::Info("Startup logo: {}, the game's files say {}", g_play ? "on" : "off", *g_fromFiles ? "on" : "off");
}

void AroundConfigWrite(void* settings, bool before) {
    if (g_fromFiles) Logo(settings) = before ? *g_fromFiles : g_play ? 1 : 0;
}

using FirstStartFn = int(__cdecl*)();
FirstStartFn g_firstStart = nullptr;
std::filesystem::path g_marker;
bool g_introPending = false;  // the intro follows the logo at this start
bool g_introByMod = false;    // ... and only because of the mod

int __cdecl FirstStartDetour() {
    const int first = g_firstStart();
    if (!g_fromFiles) return first;
    std::error_code ec;
    g_introPending = IntroDue(first != 0, *g_fromFiles != 0, std::filesystem::exists(g_marker, ec));
    g_introByMod = g_introPending && !first;
    if (g_introByMod) log::Info("Startup logo: the intro follows once, this edition left it out so far");
    return g_introPending ? 1 : first;
}

bool WriteMarker() {
    std::error_code ec;
    std::filesystem::create_directories(g_marker.parent_path(), ec);
    std::ofstream out(g_marker);
    out << "The intro has played at the start of the game. This file keeps Rivellon Renewed from playing it at the "
           "start again; \"Play intro\" in the main menu always works.\n";
    out.close();
    return !out.fail();
}

}  // namespace

std::optional<bool> ParseStartupLogo(std::string_view text, bool& valid) {
    valid = true;
    if (_stricmp(std::string(text).c_str(), "never") == 0) return false;
    const std::optional<bool> on = config::ParseBool(text);
    if (on && !*on) return std::nullopt;
    valid = on.has_value();
    return true;
}

bool InstallStartupLogoAt(void* configReader, void* configWriter, bool play) {
    g_play = play;
    g_fromFiles.reset();
    game::OnConfigRead(&AfterConfigRead);
    game::OnConfigWrite(&AroundConfigWrite);
    return game::InstallConfigHooksAt(configReader, configWriter);
}

bool IntroDue(bool firstStart, bool ownSetting, bool shown) { return firstStart || (!ownSetting && !shown); }

bool IntroBegins(const char* file) {
    if (!g_introPending || !EndsWith(file, "kz.bik")) return true;
    g_introPending = false;
    if (WriteMarker()) return true;
    log::Warn("Startup logo: cannot write {} - {}", paths::ToUtf8(g_marker),
              g_introByMod ? "no intro, else it would play at every start" : "the intro may play once more at the next start");
    return !g_introByMod;
}

bool InstallMissedIntroAt(void* firstStart, const std::filesystem::path& marker) {
    g_marker = marker;
    g_introPending = g_introByMod = false;
    return hooks::CreateRaw("FirstStart", firstStart, reinterpret_cast<void*>(&FirstStartDetour),
                            reinterpret_cast<void**>(&g_firstStart)) &&
           hooks::Enable("FirstStart");
}

bool InstallMissedIntro() {
    // Edition 1.0061: the mod does not know there what the files say, and it shows the movies by itself.
    if (!g_play || game::Exe().edition == game::Edition::Russian) return false;
    const std::uintptr_t firstStart = game::Resolve({"FirstStart", kFirstStartPattern, 0, kFirstStartRva});
    if (!firstStart || !WatchMovies(&IntroBegins) ||
        !InstallMissedIntroAt(reinterpret_cast<void*>(firstStart), paths::ModDir() / paths::kFileStem / kIntroMarker)) {
        log::Warn("Startup logo: the intro plays only at the very first start, as in the original");
        return false;
    }
    return true;
}

bool InstallStartupLogo() {
    const std::string text = config::GetString("Display", "StartupLogo", "1");
    bool valid = true;
    const std::optional<bool> play = ParseStartupLogo(text, valid);
    if (!valid) log::Warn("[Display] StartupLogo=\"{}\" is not 1, 0 or never - using 1", text);
    if (!play) {
        log::Info("Startup logo: as in the original ([Display] StartupLogo=0)");
        return false;
    }
    g_play = *play;
    game::OnConfigRead(&AfterConfigRead);
    game::OnConfigWrite(&AroundConfigWrite);
    return true;
}

}  // namespace ddmod::features
