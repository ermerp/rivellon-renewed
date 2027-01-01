// Entry point of RivellonRenewed.asi. Loaded into div.exe by Ultimate ASI Loader (installed as winmm.dll).

#include <cstdint>
#include <string>
#include <vector>

#include <windows.h>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/scanner.h"
#include "game/configfile.h"
#include "game/exe.h"
#include "game/textlanguage.h"
#include "features/deathanimation.h"
#include "features/frostweapons.h"
#include "features/exploits.h"
#include "features/dgvoodoo.h"
#include "features/dialogfixes.h"
#include "features/disguise.h"
#include "features/equipmentclick.h"
#include "features/displayscaling.h"
#include "features/fog.h"
#include "features/shadows.h"
#include "features/itemskills.h"
#include "features/light.h"
#include "features/loadfileleak.h"
#include "features/goldcount.h"
#include "features/highlightcrash.h"
#include "features/loadwindowpause.h"
#include "features/patrol.h"
#include "features/pauselog.h"
#include "features/regionfix.h"
#include "features/minimap.h"
#include "features/movement.h"
#include "features/moviescreen.h"
#include "features/movievolume.h"
#include "features/notresponding.h"
#include "features/objectuse.h"
#include "features/patchedsaves.h"
#include "features/resolution.h"
#include "features/savebackup.h"
#include "features/shortlabels.h"
#include "features/shroud.h"
#include "features/sight.h"
#include "features/skilldamage.h"
#include "features/skilltables.h"
#include "features/skillsteps.h"
#include "features/skilltext.h"
#include "features/startuplogo.h"
#include "features/storyfixes.h"
#include "features/talk.h"
#include "features/updatenotice.h"
#include "fonts/families.h"
#include "fonts/fontcolors.h"
#include "fonts/fonthook.h"
#include "fonts/fontmode.h"
#include "fonts/glyphtable.h"
#include "fonts/spacing.h"
#include "game/fontlog.h"
#include "game/mainmenu.h"
#include "game/window.h"
#include "input/input.h"
#include "overlay/overlay.h"

namespace {

// "1.0.0.62" from the version resource of the host executable, or "unknown".
std::string ExeFileVersion() {
    const std::wstring exe = ddmod::paths::ExePath().wstring();
    DWORD ignored = 0;
    const DWORD size = GetFileVersionInfoSizeW(exe.c_str(), &ignored);
    if (size == 0) return "unknown";
    std::vector<std::uint8_t> data(size);
    if (!GetFileVersionInfoW(exe.c_str(), 0, size, data.data())) return "unknown";
    VS_FIXEDFILEINFO* info = nullptr;
    UINT infoLen = 0;
    if (!VerQueryValueW(data.data(), L"\\", reinterpret_cast<void**>(&info), &infoLen) || !info) return "unknown";
    return std::format("{}.{}.{}.{}", HIWORD(info->dwFileVersionMS), LOWORD(info->dwFileVersionMS),
                       HIWORD(info->dwFileVersionLS), LOWORD(info->dwFileVersionLS));
}

bool RunningUnderWine() {
    const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    return ntdll && GetProcAddress(ntdll, "wine_get_version") != nullptr;
}

void OnTestHotkey() { ddmod::log::Info("Test hotkey pressed"); }

// Deferred start, on the watcher thread once the game window exists. Nothing here may run
// from DllMain (docs/re/input.md): hooks are only installed when the game is up.
void OnGameWindow(HWND window) {
    using namespace ddmod;
    if (hooks::Init()) log::Info("Hook manager ready (MinHook)");
    features::CheckRendererModes();
    const bool overlay = config::GetBool("Features", "Overlay", true);
    const bool inputHook = config::GetBool("Features", "InputHook", true);
    if (inputHook) {
        input::RegisterHotkey("TestHotkey", "Ctrl+Shift+F3", &OnTestHotkey);
        if (overlay) input::RegisterHotkey("ToggleFps", "Ctrl+Shift+F2", &overlay::ToggleFps);
        if (overlay) {
            input::AddLeftButtonObserver([](unsigned, int x, int y) { overlay::OnLeftButton(x, y); });
            input::SetEnterObserver(&overlay::OnEnter);
        }
        input::Install(window);
    } else {
        log::Info("Input hook disabled ([Features] InputHook=0)");
    }
    features::ShowSaveBackupNotice();  // before the first frame with the overlay, so it gets its whole time
    if (overlay) {
        const int* const movieFlag = features::MoviePlayingFlag();
        overlay::SetMovieFlag(movieFlag);
        if (overlay::Install()) {
            const bool buttons = features::AddSettingsButton(inputHook, movieFlag != nullptr);
            features::StartUpdateNotice(inputHook, movieFlag != nullptr, buttons);
        }
    } else {
        log::Info("Overlay disabled ([Features] Overlay=0)");
    }
}

void Startup(HMODULE self) {
    using namespace ddmod;
    paths::Init(self);
    config::Load(paths::ConfigFile());

    const auto level = log::ParseLevel(config::GetString("General", "LogLevel", "info"), log::Level::Info);
    log::Open(paths::LogFile(), level, config::GetInt("General", "LogHistory", 20));

    log::Info("{} {} loaded", DDMOD_NAME, DDMOD_VERSION);
    log::Info("Host: {} (file version {})", paths::ToUtf8(paths::ExePath()), ExeFileVersion());
    log::Info("Platform: {}", RunningUnderWine() ? "Wine/Proton" : "Windows");
    if (config::Exists()) {
        log::Info("Config: {}", paths::ToUtf8(config::File()));
    } else {
        log::Warn("Config not found ({}), using defaults", paths::ToUtf8(config::File()));
    }

    // Before the first window and before anything reads the screen size.
    features::ApplyDisplayScaling(RunningUnderWine());
    features::ApplyNotRespondingFix(RunningUnderWine());

    game::IdentifyExe(paths::ExePath());
    game::IdentifyTextLanguage(paths::ExePath().parent_path());
    // dgVoodoo reads its config when the renderer plugin loads DDraw.dll, after this point.
    features::ApplyDgVoodooSettings(paths::ModDir() / L"dgVoodoo.conf");

    std::size_t codeBytes = 0;
    int codeSections = 0;
    for (const auto& section : scanner::Sections(GetModuleHandleW(nullptr))) {
        if (!section.executable) continue;
        codeBytes += section.bytes.size();
        ++codeSections;
    }
    log::Info("Scanner: {} code bytes in {} executable section(s) of div.exe", codeBytes, codeSections);

    // The game creates its fonts within its first ~200 ms, long before the game window exists, so
    // the font hooks go in right here. Only the loading thread runs at this point.
    bool fontHook = config::GetBool("Features", "FontHook", true);
    bool keptLetters = false;  // the texts need letters the mod's fonts lack
    // Not for the Russian edition 1.0061: the font code below knows it by its EXE.
    if (fontHook && game::Exe().edition != game::Edition::Russian &&
        !fonts::FontsCover(game::Texts(), fonts::ConfiguredRenderer() != fonts::Renderer::Glyphs)) {
        log::Info("Game texts: the mod's fonts lack letters of this language - the letters stay as without the mod "
                  "(as with [Features] FontHook=0)");
        fontHook = false;
        keptLetters = true;
    }
    const bool debug = log::Enabled(log::Level::Debug);
    // The glyph renderer replaces the glyphs of the bitmap fonts, so it keeps the game on its
    // bitmap path (no font mode, no GDI colors).
    if ((fontHook || keptLetters || debug) && hooks::Init()) {
        fonts::Install(fontHook);
        if (fontHook && fonts::ConfiguredRenderer() == fonts::Renderer::Glyphs) {
            const bool glyphs = fonts::InstallGlyphTable();
            fonts::InstallSpacing();
            // Labels too wide for the menu face (a workaround until the menus get an own layout).
            if (glyphs && fonts::ConfiguredSettings(fonts::Family::Menu).enabled) {
                if (config::GetBool("Fonts", "ShortLabels", true)) {
                    features::InstallShortLabels();
                } else {
                    log::Info("Short labels off ([Fonts] ShortLabels=0) - original menu texts");
                }
            }
        } else if (fontHook) {
            // Switches the game to its GDI text path in memory (config.lcl stays untouched).
            fonts::InstallFontMode();
            fonts::InstallFontColors();
            fonts::InstallSpacing();
        }
        // A translation patch that draws with Windows fonts (Korean) takes the game's glaring colors
        // for them. With the game's bitmap fonts the hooked function is never called.
        if (keptLetters) fonts::InstallFontColors();
        if (debug) game::InstallFontLog();
    }
    // The game reads config.lcl and config.div right after start, too.
    if (hooks::Init()) {
        features::InstallFog();
        features::InstallResolution();
        features::InstallStartupLogo();
        game::InstallConfigHooks();
    }
    // Code changes in memory are safest while only the loading thread runs.
    if (hooks::Init()) {
        features::InstallShadows();
        features::InstallWalkRadius();
        features::InstallDoubleClickRun();
        if (debug) features::InstallRunLog();
        features::InstallSight();
        features::InstallSkillText();
        features::InstallLightCircle();
        features::InstallInsideFloor();
        features::InstallTalkDistance();
        features::InstallMinimap();
        features::InstallReveal();
        features::InstallItemSkillFix();
        features::InstallSkillStepFix();
        features::InstallDeathAnimationFix();
        features::InstallFrostWeapons();
        features::InstallSkillDamage();
        features::InstallSkillTables();
        features::InstallDisguise();
        features::InstallSplitCancelFix();  // before SplitNumber: both read the OK handler
        features::InstallSplitNumberFix();
        features::InstallPauseDuplicationFix();
        features::InstallResurrectFix();
        features::InstallMovieFix();
        features::InstallAltTabFlashFix(RunningUnderWine());
        features::InstallMovieVolume();
        features::InstallMovieScreen();
        game::InstallMainMenuWatch();
        features::InstallMissedIntro();  // after the line above: uses its hook of the video player
        features::InstallStoryFixes();
        features::InstallRegionFix();
        features::InstallObjectUseFixes();
        features::InstallGoldCountFix();
        features::InstallEquipmentClickFix();
        features::InstallHighlightCrashFix();
        features::InstallLoadFileLeakFix();
        features::InstallLoadWindowPauseFix();
        if (debug) features::InstallPauseLog();  // after the fix: its hook changes code the fix looks for
        features::InstallPatrolFix();
        features::InstallPatchedSavesFix();
        features::InstallDialogFixes();
        features::InstallLoadingMessages();  // last: changes imports other fixes look at
    }
    if (game::WatchForMainWindow(&OnGameWindow)) log::Info("Waiting for the game window");
}

void Shutdown() {
    ddmod::input::Uninstall();
    ddmod::hooks::Shutdown();
    ddmod::log::Info("{} unloading", DDMOD_NAME);
    ddmod::log::Close();
}

}  // namespace

// Ultimate ASI Loader calls this export right after it has loaded the plugin: on the main thread, before
// the game's own code runs and after DllMain has returned, so outside the loader lock.
extern "C" __declspec(dllexport) void InitializeASI() { ddmod::features::RunSaveBackup(); }

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
    switch (reason) {
        case DLL_PROCESS_ATTACH:
            DisableThreadLibraryCalls(instance);
            Startup(instance);
            break;
        case DLL_PROCESS_DETACH:
            // reserved != nullptr: process is terminating, other threads are already gone.
            if (reserved == nullptr) Shutdown();
            else ddmod::log::Close();
            break;
        default:
            break;
    }
    return TRUE;
}
