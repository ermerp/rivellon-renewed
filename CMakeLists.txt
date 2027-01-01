cmake_minimum_required(VERSION 3.24)

project(ddmod LANGUAGES C CXX)

# Public name of the mod and the stem of every file it puts into the game folder:
# <stem>.asi, <stem>.ini, <stem>.log and the folder <stem>\ (fonts, logs of older starts).
set(MOD_NAME "Rivellon Renewed")
set(MOD_FILE_STEM "RivellonRenewed")
# Release version as players see it (log, overlay banner, release zip RivellonRenewed-<version>.zip).
set(MOD_VERSION "0.05")

# OFF builds the mod and its program without any internet code: no question for a new version, no
# download (Nexus Mods does not allow files that update themselves).
option(MOD_ONLINE "Look for new versions on GitHub, download them on request" ON)
# Where new versions are looked for and what a download address must begin with; other values only for tests.
set(MOD_UPDATE_API "https://api.github.com/repos/ermerp/rivellon-renewed/releases/latest" CACHE STRING "")
set(MOD_UPDATE_FILES "https://github.com/ermerp/rivellon-renewed/releases/download/" CACHE STRING "")

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "Divine Divinity is a 32-bit game - configure with -A Win32 (or an x86 toolchain).")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Static CRT, so the plugin does not depend on a VC++ redistributable (also under Proton).
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# Reproducible builds: no time stamps in objects and binaries, so the same commit gives the same
# RivellonRenewed.asi and release zip on every build in the same folder (tools/release/New-Release.ps1;
# anonymous namespace names depend on the absolute source path).
add_compile_options(/Brepro)
add_link_options(/Brepro)

# --- MinHook (BSD-2-Clause), pinned to the commit of release v1.3.4 ---
# Only the sources are fetched; we build them ourselves instead of using MinHook's own
# CMakeLists, so the static CRT and x86 settings match ddmod exactly.
include(FetchContent)
FetchContent_Declare(minhook
    GIT_REPOSITORY https://github.com/TsudaKageyu/minhook.git
    GIT_TAG        c3fcafdc10146beb5919319d0683e44e3c30d537  # v1.3.4
    SOURCE_SUBDIR  do-not-add  # skip MinHook's CMakeLists.txt
)
FetchContent_MakeAvailable(minhook)

add_library(minhook STATIC
    ${minhook_SOURCE_DIR}/src/buffer.c
    ${minhook_SOURCE_DIR}/src/hook.c
    ${minhook_SOURCE_DIR}/src/trampoline.c
    ${minhook_SOURCE_DIR}/src/hde/hde32.c
)
target_include_directories(minhook PUBLIC ${minhook_SOURCE_DIR}/include)
target_compile_options(minhook PRIVATE /W3)

# --- stb_truetype (public domain / MIT), pinned commit of the stb repository ---
# Only the header stb_truetype.h is used (outlines of the bundled faces, src/text/ttface.cpp).
FetchContent_Declare(stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG        9f755b604db3492df2cbeb39bf84b81e3e3932e3  # 2026-11-12, stb_truetype v1.28
    SOURCE_SUBDIR  do-not-add  # header-only, no CMakeLists.txt
)
FetchContent_MakeAvailable(stb)

# --- ddmod core (shared by the plugin and the unit tests) ---
add_library(ddmod_core STATIC
    src/core/paths.cpp
    src/core/update.cpp
    src/core/log.cpp
    src/core/config.cpp
    src/core/sha256.cpp
    src/core/pattern.cpp
    src/core/scanner.cpp
    src/core/hooks.cpp
    src/core/patch.cpp
    src/core/tempcopy.cpp
    src/core/imports.cpp
    src/game/exe.cpp
    src/game/configfile.cpp
    src/game/window.cpp
    src/game/fontlog.cpp
    src/game/story.cpp
    src/game/dialogs.cpp
    src/game/textlanguage.cpp
    src/input/keys.cpp
    src/input/input.cpp
    src/fonts/fontchain.cpp
    src/fonts/fonthook.cpp
    src/fonts/fontcolors.cpp
    src/fonts/fontmode.cpp
    src/fonts/families.cpp
    src/fonts/familypaint.cpp
    src/fonts/glyphtable.cpp
    src/fonts/spacing.cpp
    src/text/style.cpp
    src/text/face.cpp
    src/text/gdiface.cpp
    src/text/ttface.cpp
    src/text/symbols.cpp
    src/features/dgvoodoo.cpp
    src/features/displayscaling.cpp
    src/features/fog.cpp
    src/features/shadows.cpp
    src/features/movement.cpp
    src/features/resolution.cpp
    src/features/shortlabels.cpp
    src/features/sight.cpp
    src/features/skilltext.cpp
    src/features/light.cpp
    src/features/talk.cpp
    src/features/updatenotice.cpp
    src/features/itemskills.cpp
    src/features/skillsteps.cpp
    src/features/skilldamage.cpp
    src/features/skilltables.cpp
    src/features/disguise.cpp
    src/features/deathanimation.cpp
    src/features/frostweapons.cpp
    src/features/regionfix.cpp
    src/features/exploits.cpp
    src/features/storyfixes.cpp
    src/features/loadfileleak.cpp
    src/features/objectuse.cpp
    src/features/goldcount.cpp
    src/features/equipmentclick.cpp
    src/features/highlightcrash.cpp
    src/features/loadwindowpause.cpp
    src/features/patrol.cpp
    src/features/pauselog.cpp
    src/features/patchedsaves.cpp
    src/features/savebackup.cpp
    src/features/savebackupstart.cpp
    src/features/dialogfixes.cpp
    src/features/moviescreen.cpp
    src/features/movievolume.cpp
    src/features/startuplogo.cpp
    src/features/notresponding.cpp
    src/features/taskbar.cpp
    src/features/minimap.cpp
    src/features/shroud.cpp
    src/game/mainmenu.cpp
    src/overlay/surface.cpp
    src/overlay/glyphs.cpp
    src/overlay/fnt.cpp
    src/overlay/d3d6.cpp
    src/overlay/banner.cpp
    src/overlay/overlay.cpp
)
target_include_directories(ddmod_core PUBLIC src)
target_include_directories(ddmod_core PRIVATE ${stb_SOURCE_DIR})
target_compile_definitions(ddmod_core PUBLIC
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    UNICODE
    _UNICODE
    DDMOD_VERSION="${MOD_VERSION}"
    DDMOD_NAME="${MOD_NAME}"
    DDMOD_FILE_STEM="${MOD_FILE_STEM}"
    DDMOD_ONLINE=$<BOOL:${MOD_ONLINE}>
)
target_compile_definitions(ddmod_core PRIVATE DDMOD_UPDATE_API="${MOD_UPDATE_API}" DDMOD_UPDATE_FILES="${MOD_UPDATE_FILES}")
target_compile_options(ddmod_core PUBLIC /W4 /permissive- /utf-8)
target_link_libraries(ddmod_core PUBLIC minhook ole32 $<$<BOOL:${MOD_ONLINE}>:winhttp>)

# --- Setup (finds the game, installs, uninstalls; used by the program and the unit tests) ---
add_library(ddmod_setup STATIC
    src/setup/inifile.cpp
    src/setup/settingtexts.cpp
    src/setup/setup.cpp
)
target_link_libraries(ddmod_setup PUBLIC ddmod_core shell32 advapi32)

# --- RivellonRenewed.asi ---
add_library(ddmod SHARED
    src/proxy/dllmain.cpp
)
target_link_libraries(ddmod PRIVATE ddmod_core version)

# Ultimate ASI Loader picks up *.asi files.
set_target_properties(ddmod PROPERTIES OUTPUT_NAME "${MOD_FILE_STEM}" SUFFIX ".asi")

# --- RivellonRenewed.exe: installs, updates and removes the mod, changes its settings ---
add_executable(ddmod_launcher WIN32
    src/launcher/main.cpp
    src/launcher/ui.cpp
    src/launcher/texts.cpp
    src/launcher/canvas.cpp
    src/launcher/flags.cpp
    src/launcher/keys.cpp
    src/launcher/deckinput.cpp
    src/launcher/launcher.rc
)
# rc.exe's files are not followed by every generator.
set_source_files_properties(src/launcher/launcher.rc PROPERTIES OBJECT_DEPENDS
    "${CMAKE_SOURCE_DIR}/assets/launcher/settings.txt;${CMAKE_SOURCE_DIR}/assets/launcher/icon.ico")
target_include_directories(ddmod_launcher PRIVATE ${stb_SOURCE_DIR})
target_link_libraries(ddmod_launcher PRIVATE ddmod_setup ole32)
set_target_properties(ddmod_launcher PROPERTIES OUTPUT_NAME "${MOD_FILE_STEM}")
# Makes the one-file download out of it and an unpacked release (tools/release).
add_executable(ddmod_pack tools/launcher/pack.cpp)
target_link_libraries(ddmod_pack PRIVATE ddmod_setup)

# --- Unit tests (run natively, no game needed): ctest -C Release --test-dir build ---
enable_testing()
add_executable(ddmod_tests tests/main.cpp src/launcher/keys.cpp src/launcher/deckinput.cpp src/launcher/ui.cpp
               src/launcher/texts.cpp src/launcher/canvas.cpp src/launcher/flags.cpp)
target_include_directories(ddmod_tests PRIVATE ${stb_SOURCE_DIR})
target_link_libraries(ddmod_tests PRIVATE ddmod_core ddmod_setup)
# Lets the tests load the bundled font from assets/fonts.
target_compile_definitions(ddmod_tests PRIVATE DDMOD_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
# Six parts that do not depend on each other: ctest -C Release -j 6
foreach(part RANGE 1 6)
  add_test(NAME ddmod_tests_${part} COMMAND ddmod_tests ${part}/6)
endforeach()

# --- Developer tools (not shipped) ---
# Font comparison sheet for design decisions: build/Release/ddmod_fontpreview.exe
add_executable(ddmod_fontpreview tools/fontpreview/main.cpp tools/fontpreview/scale.cpp tools/fontpreview/scene.cpp
               tools/fontpreview/arrows.cpp tools/fontpreview/labels.cpp)
target_link_libraries(ddmod_fontpreview PRIVATE ddmod_core gdiplus)
# Function coverage of div.exe at runtime (docs/re/coverage.md): build/Release/ddmod_coverage.asi
add_library(ddmod_coverage SHARED tools/coverage/coverage.cpp)
target_compile_options(ddmod_coverage PRIVATE /W4 /permissive-)
target_compile_definitions(ddmod_coverage PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
set_target_properties(ddmod_coverage PROPERTIES SUFFIX ".asi")
# Bug research probe, logs game state per tick (docs/dev/steam-deck.md): build/Release/ddmod_probe.asi
add_library(ddmod_probe SHARED tools/probe/probe.cpp tools/probe/story.cpp tools/probe/skills.cpp
    tools/probe/scripts.cpp)
target_link_libraries(ddmod_probe PRIVATE ddmod_core)
set_target_properties(ddmod_probe PROPERTIES SUFFIX ".asi")
