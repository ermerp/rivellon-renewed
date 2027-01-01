// Unit tests for the parts of the mod that do not need the game: SHA-256, pattern parsing and
// matching, PE section scanning, the MinHook wrapper, the hotkey parser, log rotation and the
// overlay's pixel, blend and glyph code, the text styles and their measurements (src/text)
// (including the ML_FONT_01 bitmap font reader), the font chain and the font mode hook (its
// signature is also checked against a working copy's div.exe if one is present).
// Exit code 0 = all passed.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <string_view>
#include <set>
#include <span>
#include <tuple>
#include <vector>

#include <windows.h>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/pattern.h"
#include "core/scanner.h"
#include "core/sha256.h"
#include "core/tempcopy.h"
#include "core/update.h"
#include "features/deathanimation.h"
#include "features/frostweapons.h"
#include "features/exploits.h"
#include "features/notresponding.h"
#include "features/taskbar.h"
#include "features/dgvoodoo.h"
#include "features/disguise.h"
#include "features/displayscaling.h"
#include "features/fog.h"
#include "features/shadows.h"
#include "features/itemskills.h"
#include "features/light.h"
#include "features/loadfileleak.h"
#include "features/equipmentclick.h"
#include "features/objectuse.h"
#include "features/goldcount.h"
#include "features/highlightcrash.h"
#include "features/loadwindowpause.h"
#include "features/patrol.h"
#include "features/pauselog.h"
#include "features/regionfix.h"
#include "features/minimap.h"
#include "features/talk.h"
#include "features/updatenotice.h"
#include "features/resolution.h"
#include "launcher/deckinput.h"
#include "launcher/keys.h"
#include "launcher/ui.h"
#include "setup/inifile.h"
#include "setup/settingtexts.h"
#include "setup/setup.h"
#include "features/savebackup.h"
#include "game/configfile.h"
#include "game/dialogs.h"
#include "game/mainmenu.h"
#include "game/story.h"
#include "features/movement.h"
#include "features/patchedsaves.h"
#include "features/shortlabels.h"
#include "features/shroud.h"
#include "features/sight.h"
#include "features/skilltext.h"
#include "features/dialogfixes.h"
#include "features/skilldamage.h"
#include "features/skilltables.h"
#include "features/skillsteps.h"
#include "core/imports.h"
#include "features/moviescreen.h"
#include "features/movievolume.h"
#include "features/startuplogo.h"
#include "features/storyfixes.h"
#include "fonts/fontchain.h"
#include "fonts/fontcolors.h"
#include "fonts/fonthook.h"
#include "fonts/families.h"
#include "fonts/fontmode.h"
#include "fonts/glyphtable.h"
#include "fonts/spacing.h"
#include "input/keys.h"
#include "overlay/banner.h"
#include "overlay/fnt.h"
#include "overlay/glyphs.h"
#include "overlay/overlay.h"
#include "overlay/surface.h"
#include "text/gdiface.h"
#include "text/ttface.h"
#include "text/style.h"
#include "text/symbols.h"

namespace {

int g_failures = 0;
int g_checks = 0;

void Check(bool condition, const char* what, int line) {
    ++g_checks;
    if (!condition) {
        ++g_failures;
        std::printf("FAILED (line %d): %s\n", line, what);
    }
}
#define CHECK(x) Check((x), #x, __LINE__)

std::span<const std::uint8_t> Bytes(std::string_view text) {
    return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

std::string HexOf(std::string_view text) { return ddmod::sha256::ToHex(ddmod::sha256::Of(Bytes(text))); }

void TestSha256() {
    using namespace ddmod::sha256;
    // FIPS 180-4 / NIST example vectors.
    CHECK(HexOf("") == "E3B0C44298FC1C149AFBF4C8996FB92427AE41E4649B934CA495991B7852B855");
    CHECK(HexOf("abc") == "BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD");
    CHECK(HexOf("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
          "248D6A61D20638B8E5C026930C3E6039A33CE45964FF2167F6ECEDD419DB06C1");

    const std::string million(1'000'000, 'a');
    CHECK(HexOf(million) == "CDC76E5C9914FB9281A1C7E284D73E67F1809A48A497200E046D39CCC7112CD0");

    // Feeding odd-sized chunks must give the same digest as one call.
    Hasher hasher;
    const auto data = Bytes(million);
    for (std::size_t pos = 0, step = 1; pos < data.size(); pos += step, step = step % 97 + 1) {
        hasher.Update(data.subspan(pos, std::min(step, data.size() - pos)));
    }
    CHECK(ToHex(hasher.Finish()) == HexOf(million));
}

void TestPatternParse() {
    using ddmod::pattern::Parse;
    const auto p = Parse("8B 0D ?? ?? ?? ?? 85 c9");
    CHECK(p.has_value());
    CHECK(p && p->size() == 8);
    CHECK(p && p->bytes[0] == 0x8B && p->bytes[7] == 0xC9);
    CHECK(p && p->wildcard[2] && p->wildcard[5] && !p->wildcard[6]);
    CHECK(Parse("  E8 ? ? ? ?  ").has_value());
    CHECK(!Parse("").has_value());
    CHECK(!Parse("?? ??").has_value());
    CHECK(!Parse("8G").has_value());
    CHECK(!Parse("123").has_value());
    CHECK(!Parse("8B0D").has_value());
}

void TestPatternFind() {
    using namespace ddmod::pattern;
    const std::uint8_t data[] = {0x55, 0x8B, 0xEC, 0x55, 0x8B, 0xEC, 0x90, 0x55, 0x55, 0x8B};
    const auto find = [&](const char* text, std::size_t max = SIZE_MAX) { return FindAll(data, *Parse(text), max); };

    CHECK(find("55 8B EC") == (std::vector<std::size_t>{0, 3}));
    CHECK(find("55 ?? EC") == (std::vector<std::size_t>{0, 3}));
    CHECK(find("?? 55") == (std::vector<std::size_t>{2, 6, 7}));  // leading wildcard
    CHECK(find("55 8B") == (std::vector<std::size_t>{0, 3, 8}));   // match ending at the last byte
    CHECK(find("8B ?? ??").size() == 2);                           // the third 8B has no room
    CHECK(find("55 55") == (std::vector<std::size_t>{7}));
    CHECK(find("55", 2) == (std::vector<std::size_t>{0, 3}));
    CHECK(find("CC").empty());
    CHECK(FindAll(std::span(data, 2), *Parse("55 8B EC")).empty());  // pattern longer than data
}

// A marker in read-only data: found with Area::Image, not with Area::Code.
extern const std::uint8_t kMarker[];
const std::uint8_t kMarker[] = {0xD1, 0x7E, 0x5A, 0x11, 0xC0, 0xDE, 0x13, 0x37, 0xFE, 0xED};

void TestScanner() {
    using namespace ddmod;
    const HMODULE self = GetModuleHandleW(nullptr);
    const auto sections = scanner::Sections(self);
    bool hasCode = false;
    for (const auto& s : sections) hasCode |= s.executable && s.name == ".text";
    CHECK(hasCode);

    const char* text = "D1 7E 5A 11 C0 DE 13 37 FE ED";
    const auto inImage = scanner::FindAll(self, *pattern::Parse(text), scanner::Area::Image);
    CHECK(inImage.size() == 1);
    CHECK(!inImage.empty() && inImage[0] == reinterpret_cast<std::uintptr_t>(kMarker));
    CHECK(scanner::FindAll(self, *pattern::Parse(text), scanner::Area::Code).empty());
    CHECK(scanner::FindUnique("marker", self, "D1 7E 5A ?? C0 DE", scanner::Area::Image) ==
          reinterpret_cast<std::uintptr_t>(kMarker));
    CHECK(scanner::FindUnique("bad", self, "XY", scanner::Area::Image) == 0);

    // call rel32 at offset 0 of the buffer; the target is 0x10 bytes past the end of the call.
    std::uint8_t call[5] = {0xE8, 0x10, 0x00, 0x00, 0x00};
    const auto base = reinterpret_cast<std::uintptr_t>(call);
    CHECK(scanner::FollowRel32(base + 1) == base + 5 + 0x10);
    const std::int32_t back = -0x20;
    std::memcpy(call + 1, &back, sizeof(back));
    CHECK(scanner::FollowRel32(base + 1) == base + 5 - 0x20);
    std::memcpy(call + 1, "\x78\x56\x34\x12", 4);
    CHECK(scanner::ReadU32(base + 1) == 0x12345678u);
}

__declspec(noinline) int __cdecl Multiply(int a, int b) { return a * b + (a ^ 7); }
__declspec(noinline) int __cdecl Subtract(int a, int b) { return (a - b) * 3 + (b | 5); }

using BinaryFn = int(__cdecl*)(int, int);
BinaryFn g_multiplyOriginal = nullptr;
BinaryFn g_subtractOriginal = nullptr;
int g_detourCalls = 0;

int __cdecl MultiplyDetour(int a, int b) {
    ++g_detourCalls;
    return g_multiplyOriginal(a, b) + 1000;
}

int __cdecl SubtractDetour(int a, int b) {
    ++g_detourCalls;
    return g_subtractOriginal(a, b) - 1000;
}

void TestHooks() {
    using namespace ddmod;
    // Call through volatile pointers so the compiler cannot fold the calls.
    BinaryFn volatile multiply = &Multiply;
    BinaryFn volatile subtract = &Subtract;
    const int plainMultiply = multiply(6, 7);
    const int plainSubtract = subtract(9, 4);

    CHECK(hooks::CreateRaw("early", reinterpret_cast<void*>(&Multiply), nullptr, nullptr) == false);  // before Init
    CHECK(hooks::Init());
    CHECK(hooks::Init());  // idempotent

    CHECK(hooks::Create("multiply", &Multiply, &MultiplyDetour, &g_multiplyOriginal));
    CHECK(!hooks::Create("multiply", &Subtract, &SubtractDetour, &g_subtractOriginal));  // duplicate name
    CHECK(!hooks::CreateRaw("null", nullptr, reinterpret_cast<void*>(&SubtractDetour), nullptr));
    CHECK(multiply(6, 7) == plainMultiply);  // created, not enabled yet

    CHECK(hooks::Enable("multiply"));
    CHECK(hooks::IsEnabled("multiply"));
    CHECK(multiply(6, 7) == plainMultiply + 1000);
    CHECK(g_detourCalls == 1);

    CHECK(hooks::Disable("multiply"));
    CHECK(!hooks::IsEnabled("multiply"));
    CHECK(multiply(6, 7) == plainMultiply);

    CHECK(hooks::Create("subtract", &Subtract, &SubtractDetour, &g_subtractOriginal));
    CHECK(!hooks::EnableGroup({"multiply", "unknown", "subtract"}));  // none of them, if one fails
    CHECK(multiply(6, 7) == plainMultiply && subtract(9, 4) == plainSubtract);
    CHECK(hooks::EnableGroup({"multiply", "subtract"}) && hooks::IsEnabled("multiply") && hooks::IsEnabled("subtract"));
    CHECK(hooks::Disable("multiply") && hooks::Disable("subtract"));
    CHECK(hooks::EnableAll());
    CHECK(multiply(6, 7) == plainMultiply + 1000);
    CHECK(subtract(9, 4) == plainSubtract - 1000);

    CHECK(hooks::Remove("subtract"));
    CHECK(subtract(9, 4) == plainSubtract);
    CHECK(!hooks::Enable("subtract"));  // gone

    hooks::Shutdown();
    CHECK(multiply(6, 7) == plainMultiply);
    CHECK(!hooks::IsEnabled("multiply"));
}

// Stand-in for the game's font setup (__thiscall, no stack arguments): records the use8bitfont
// byte it sees while it runs.
std::uint8_t g_fakeSettings[0x174] = {};
std::uint8_t* g_fakeSettingsPointer = nullptr;
int g_seenUse8BitFont = -1;

__declspec(noinline) int __fastcall FakeFontInit(void* self, void* /*edx*/) {
    g_seenUse8BitFont = g_fakeSettingsPointer ? g_fakeSettingsPointer[ddmod::fonts::kUse8BitFontField] : -2;
    return self == &g_seenUse8BitFont ? 61 : -1;
}

void TestFontModeHook() {
    using namespace ddmod;
    using FontInitFn = int(__thiscall*)(void*);
    FontInitFn volatile fontInit = reinterpret_cast<FontInitFn>(&FakeFontInit);
    CHECK(hooks::Init());
    CHECK(fonts::InstallFontModeAt(reinterpret_cast<void*>(&FakeFontInit), &g_fakeSettingsPointer));

    // Settings object not created yet: the call goes through unchanged.
    CHECK(fontInit(&g_seenUse8BitFont) == 61);
    CHECK(g_seenUse8BitFont == -2);

    // use8bitfont 1 from config.lcl: 0 while the fonts are created, 1 again afterwards.
    g_fakeSettingsPointer = g_fakeSettings;
    g_fakeSettings[fonts::kUse8BitFontField] = 1;
    CHECK(fontInit(&g_seenUse8BitFont) == 61);
    CHECK(g_seenUse8BitFont == 0);
    CHECK(g_fakeSettings[fonts::kUse8BitFontField] == 1);
    CHECK(g_fakeSettings[fonts::kUse8BitFontField - 1] == 0 && g_fakeSettings[fonts::kUse8BitFontField + 1] == 0);

    // use8bitfont 0 already: stays 0.
    g_fakeSettings[fonts::kUse8BitFontField] = 0;
    CHECK(fontInit(&g_seenUse8BitFont) == 61);
    CHECK(g_seenUse8BitFont == 0 && g_fakeSettings[fonts::kUse8BitFontField] == 0);

    hooks::Shutdown();
    g_fakeSettings[fonts::kUse8BitFontField] = 1;
    CHECK(fontInit(&g_seenUse8BitFont) == 61 && g_seenUse8BitFont == 1);
}

// Stand-ins for the game's config file reader (__thiscall, one stack argument: stores what the
// "file" says into the "no fog" dword) and writer (__thiscall, no arguments).
__declspec(noinline) int __fastcall FakeConfigReader(void* settings, void* /*edx*/, const char* file) {
    const std::uint32_t noFog = file && std::strcmp(file, "no fog") == 0;
    std::memcpy(static_cast<std::uint8_t*>(settings) + ddmod::features::kNoFogField, &noFog, 4);
    return 1;
}
int g_writerCalls = 0;
__declspec(noinline) int __fastcall FakeConfigWriter(void* /*settings*/, void* /*edx*/) {
    ++g_writerCalls;
    return 7;
}
int g_fogReported = -1;
void OnFogWrite(bool fogOn) { g_fogReported = fogOn; }

void TestFogHook() {
    using namespace ddmod;
    using ConfigReaderFn = int(__thiscall*)(void*, const char*);
    using ConfigWriterFn = int(__thiscall*)(void*);
    ConfigReaderFn volatile reader = reinterpret_cast<ConfigReaderFn>(&FakeConfigReader);
    ConfigWriterFn volatile writer = reinterpret_cast<ConfigWriterFn>(&FakeConfigWriter);
    std::uint8_t settings[0x174] = {};
    const auto noFog = [&] {
        std::uint32_t v = 0;
        std::memcpy(&v, settings + features::kNoFogField, 4);
        return v;
    };
    CHECK(reader(settings, "no fog") == 1 && noFog() == 1);

    bool valid = false;
    CHECK(features::ParseFog("1", valid) == std::optional<bool>(true) && valid);
    CHECK(features::ParseFog("Off", valid) == std::optional<bool>(false) && valid);
    CHECK(!features::ParseFog("keep", valid).has_value() && valid);
    CHECK(features::ParseFog("maybe", valid) == std::optional<bool>(true) && !valid);

    // Fog=1: "no fog" in the file is cleared after the call, the neighbors stay untouched.
    game::ClearConfigObservers();
    CHECK(hooks::Init());
    CHECK(features::InstallFogAt(reinterpret_cast<void*>(&FakeConfigReader), reinterpret_cast<void*>(&FakeConfigWriter),
                                 true, &OnFogWrite));
    settings[features::kNoFogField - 1] = 0x55;
    settings[features::kNoFogField + 4] = 0x66;
    CHECK(reader(settings, "no fog") == 1 && noFog() == 0);
    CHECK(settings[features::kNoFogField - 1] == 0x55 && settings[features::kNoFogField + 4] == 0x66);
    CHECK(reader(settings, "other") == 1 && noFog() == 0);
    // The writer reports the state before the game writes (picture settings: fog switched off).
    settings[features::kNoFogField] = 1;
    CHECK(writer(settings) == 7 && g_writerCalls == 1 && g_fogReported == 0);
    hooks::Shutdown();

    // Fog=0: set even if the file has no "no fog" line.
    CHECK(hooks::Init());
    CHECK(features::InstallFogAt(reinterpret_cast<void*>(&FakeConfigReader), nullptr, false, nullptr));
    CHECK(reader(settings, "other") == 1 && noFog() == 1);
    hooks::Shutdown();
    CHECK(reader(settings, "other") == 1 && noFog() == 0);
}

// Stand-in for the renderer's configuration apply: records the block's 3D shadows field.
int g_appliedShadows = -1;
__declspec(noinline) int __cdecl FakeApplyConfig(void* block, void* /*window*/, void* /*callback*/, int a, int b) {
    std::uint32_t v = 0;
    std::memcpy(&v, static_cast<std::uint8_t*>(block) + ddmod::features::kShadowsField, 4);
    g_appliedShadows = static_cast<int>(v);
    return a + b;
}
int g_shadowsReported = -1;
void OnShadowsChange(bool shadowsOn) { g_shadowsReported = shadowsOn; }

void TestShadowsHook() {
    using namespace ddmod;
    using ApplyFn = int(__cdecl*)(void*, void*, void*, int, int);
    ApplyFn volatile apply = reinterpret_cast<ApplyFn>(&FakeApplyConfig);
    std::uint8_t block[0x34] = {};
    const auto set = [&](std::uint32_t v) { std::memcpy(block + features::kShadowsField, &v, 4); };

    bool valid = false;
    CHECK(features::ParseShadows("1", valid) == std::optional<bool>(true) && valid);
    CHECK(features::ParseShadows("OFF", valid) == std::optional<bool>(false) && valid);
    CHECK(!features::ParseShadows("keep", valid).has_value() && valid);
    CHECK(features::ParseShadows("soft", valid) == std::optional<bool>(true) && !valid);

    // Shadows=1: the first call (the renderer start) turns them on, neighbors stay untouched.
    CHECK(hooks::Init());
    CHECK(features::InstallShadowsAt(reinterpret_cast<void*>(&FakeApplyConfig), true, &OnShadowsChange));
    block[features::kShadowsField - 1] = 0x55;
    block[features::kShadowsField + 4] = 0x66;
    set(0);
    CHECK(apply(block, nullptr, nullptr, 2, 3) == 5 && g_appliedShadows == 1 && g_shadowsReported == -1);
    CHECK(block[features::kShadowsField - 1] == 0x55 && block[features::kShadowsField + 4] == 0x66);
    // A later call with the same value (a movie, another page) reports nothing.
    CHECK(apply(block, nullptr, nullptr, 0, 0) == 0 && g_appliedShadows == 1 && g_shadowsReported == -1);
    // The performance page switches them off: applied as the game asks, the choice reported.
    set(0);
    CHECK(apply(block, nullptr, nullptr, 0, 0) == 0 && g_appliedShadows == 0 && g_shadowsReported == 0);
    hooks::Shutdown();

    // Shadows=0: the start turns them off even if the saved block has them on.
    g_shadowsReported = -1;
    CHECK(hooks::Init());
    CHECK(features::InstallShadowsAt(reinterpret_cast<void*>(&FakeApplyConfig), false, nullptr));
    set(1);
    CHECK(apply(block, nullptr, nullptr, 0, 0) == 0 && g_appliedShadows == 0);
    hooks::Shutdown();
    set(1);
    CHECK(apply(block, nullptr, nullptr, 0, 0) == 0 && g_appliedShadows == 1);
}

// Stand-in for the reader that stores a size, like config.div's width/height lines.
__declspec(noinline) int __fastcall FakeSizeReader(void* settings, void* /*edx*/, const char* file) {
    if (file && std::strcmp(file, "config.div") == 0) {
        const std::int32_t size[2] = {1024, 768};
        std::memcpy(static_cast<std::uint8_t*>(settings) + ddmod::features::kWidthField, size, 8);
    }
    return 1;
}
ddmod::features::Size g_sizeWritten;
__declspec(noinline) int __fastcall FakeSizeWriter(void* settings, void* /*edx*/) {
    std::memcpy(&g_sizeWritten, static_cast<std::uint8_t*>(settings) + ddmod::features::kWidthField, 8);
    return 3;
}

void TestResolution() {
    using namespace ddmod::features;
    bool valid = false;
    CHECK(ParseResolution("auto", valid).mode == ResolutionMode::Auto && valid);
    CHECK(ParseResolution(" Config ", valid).mode == ResolutionMode::Config && valid);
    const ResolutionSetting fixed = ParseResolution("1920 X 1080", valid);
    CHECK(fixed.mode == ResolutionMode::Fixed && fixed.fixed == (Size{1920, 1080}) && valid);
    for (const char* bad : {"", "1920", "x1080", "1920x", "19a0x1080", "320x200", "1920x1080x2", "1234567x1"}) {
        CHECK(ParseResolution(bad, valid).mode == ResolutionMode::Auto && !valid);
    }

    // The 2560x1440 monitor of the dev PC (mode list as dgVoodoo2 reports it, measured).
    const Size pc[] = {{640, 480},   {800, 600},   {1024, 768},  {1280, 720},  {1280, 800},  {1366, 768},
                       {1600, 900},  {1680, 1050}, {1920, 1080}, {1920, 1200}, {1920, 1440}, {2560, 1440}};
    CHECK(ChooseAutoResolution({2560, 1440}, pc, 1080) == (Size{1920, 1080}));
    CHECK(ChooseAutoResolution({2560, 1440}, pc, 0) == (Size{2560, 1440}));
    CHECK(ChooseAutoResolution({2560, 1440}, pc, 900) == (Size{1600, 900}));
    // Steam Deck: below the limit, the panel size itself.
    const Size deck[] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1280, 800}};
    CHECK(ChooseAutoResolution({1280, 800}, deck, 1080) == (Size{1280, 800}));
    // 16:10 at 2560x1600: no 16:10 mode up to 1080 lines in the list -> the largest one that fits.
    const Size wide[] = {{1280, 800}, {1680, 1050}, {1920, 1080}, {2560, 1600}};
    CHECK(ChooseAutoResolution({2560, 1600}, wide, 1080) == (Size{1680, 1050}));
    const Size noAspect[] = {{1024, 768}, {1920, 1080}};
    CHECK(ChooseAutoResolution({2560, 1600}, noAspect, 1080) == (Size{1920, 1080}));
    // Nothing fits (all too narrow or too big).
    const Size none[] = {{320, 240}, {3840, 2160}};
    CHECK(!ChooseAutoResolution({1920, 1080}, none, 0).has_value());

    // Hooks: the size after every read, the file's size while config.div is written.
    using namespace ddmod;
    using ConfigReaderFn = int(__thiscall*)(void*, const char*);
    using ConfigWriterFn = int(__thiscall*)(void*);
    ConfigReaderFn volatile reader = reinterpret_cast<ConfigReaderFn>(&FakeSizeReader);
    ConfigWriterFn volatile writer = reinterpret_cast<ConfigWriterFn>(&FakeSizeWriter);
    std::uint8_t settings[0x174] = {};
    const auto stored = [&] {
        Size s;
        std::memcpy(&s, settings + kWidthField, 8);
        return s;
    };
    game::ClearConfigObservers();
    CHECK(hooks::Init());
    CHECK(InstallResolutionAt(reinterpret_cast<void*>(&FakeSizeReader), reinterpret_cast<void*>(&FakeSizeWriter),
                              {1920, 1080}));
    settings[kWidthField - 1] = 0x55;
    settings[kHeightField + 4] = 0x66;
    CHECK(reader(settings, "config.lcl") == 1 && stored() == (Size{1920, 1080}));
    CHECK(reader(settings, "config.div") == 1 && stored() == (Size{1920, 1080}));
    CHECK(settings[kWidthField - 1] == 0x55 && settings[kHeightField + 4] == 0x66);
    CHECK(writer(settings) == 3 && g_sizeWritten == (Size{1024, 768}) && stored() == (Size{1920, 1080}));
    hooks::Shutdown();
    game::ClearConfigObservers();
    CHECK(reader(settings, "config.div") == 1 && stored() == (Size{1024, 768}));

}

// Stand-ins for the config file reader, which stores what the "file" says about the logo (-1 = nothing), and the writer.
int g_logoInFile = -1, g_logoWritten = -1;
__declspec(noinline) int __fastcall FakeLogoReader(void* settings, void* /*edx*/, const char* /*file*/) {
    if (g_logoInFile >= 0) std::memcpy(static_cast<std::uint8_t*>(settings) + ddmod::features::kStartupLogoField, &g_logoInFile, 4);
    return 1;
}
__declspec(noinline) int __fastcall FakeLogoWriter(void* settings, void* /*edx*/) {
    std::memcpy(&g_logoWritten, static_cast<std::uint8_t*>(settings) + ddmod::features::kStartupLogoField, 4);
    return 3;
}

void TestStartupLogo() {
    using namespace ddmod;
    bool valid = false;
    CHECK(features::ParseStartupLogo("1", valid) == std::optional<bool>(true) && valid);
    CHECK(!features::ParseStartupLogo("0", valid).has_value() && valid);
    CHECK(features::ParseStartupLogo("Never", valid) == std::optional<bool>(false) && valid);
    CHECK(features::ParseStartupLogo("maybe", valid) == std::optional<bool>(true) && !valid);

    using ConfigReaderFn = int(__thiscall*)(void*, const char*);
    using ConfigWriterFn = int(__thiscall*)(void*);
    ConfigReaderFn volatile reader = reinterpret_cast<ConfigReaderFn>(&FakeLogoReader);
    ConfigWriterFn volatile writer = reinterpret_cast<ConfigWriterFn>(&FakeLogoWriter);
    // What config.lcl and config.div say (-1 = no line), and what both together mean; the default is 1.
    struct Files {
        int lcl, div, together;
    };
    for (const bool play : {true, false}) {
        for (const Files files : {Files{-1, -1, 1}, Files{0, -1, 0}, Files{0, 1, 1}, Files{-1, 0, 0}, Files{1, 0, 0}}) {
            std::uint8_t settings[0x174] = {};
            const auto stored = [&] {
                int v = -1;
                std::memcpy(&v, settings + features::kStartupLogoField, 4);
                return v;
            };
            settings[features::kStartupLogoField] = 1;
            settings[features::kStartupLogoField - 1] = 0x55;
            settings[features::kStartupLogoField + 4] = 0x66;
            game::ClearConfigObservers();
            CHECK(hooks::Init());
            CHECK(features::InstallStartupLogoAt(reinterpret_cast<void*>(&FakeLogoReader), reinterpret_cast<void*>(&FakeLogoWriter), play));
            g_logoInFile = files.lcl;
            CHECK(reader(settings, "config.lcl") == 1);
            g_logoInFile = files.div;
            CHECK(reader(settings, "config.div") == 1 && stored() == (play ? 1 : 0));
            CHECK(settings[features::kStartupLogoField - 1] == 0x55 && settings[features::kStartupLogoField + 4] == 0x66);
            // config.div is written with what the files said; the game goes on with the mod's choice.
            CHECK(writer(settings) == 3 && g_logoWritten == files.together && stored() == (play ? 1 : 0));
            hooks::Shutdown();
        }
    }
    game::ClearConfigObservers();
}

int g_firstStart = 0, g_introPlays = 0;
__declspec(noinline) int __cdecl FakeFirstStart() { return g_firstStart; }
__declspec(noinline) int __cdecl FakeIntroPlayer(const char*, int maySwitch, int, int) {
    CHECK(maySwitch == 7);  // FullScreenMovies=0: the game's own arguments
    ++g_introPlays;
    return 9;
}

void TestMissedIntro() {
    using namespace ddmod;
    namespace fs = std::filesystem;
    // Once for everybody: the game's own first start, or an edition that left it out and no marker yet.
    for (const bool own : {false, true}) {
        for (const bool shown : {false, true}) CHECK(features::IntroDue(true, own, shown));
    }
    CHECK(features::IntroDue(false, false, false));
    CHECK(!features::IntroDue(false, false, true) && !features::IntroDue(false, true, false) && !features::IntroDue(false, true, true));

    const fs::path dir = fs::temp_directory_path() / std::format("ddmod_intro_{}", GetCurrentProcessId());
    const fs::path marker = dir / "RivellonRenewed" / features::kIntroMarker;
    using ConfigReaderFn = int(__thiscall*)(void*, const char*);
    ConfigReaderFn volatile reader = reinterpret_cast<ConfigReaderFn>(&FakeLogoReader);
    int (__cdecl *volatile firstStart)() = &FakeFirstStart;
    int (__cdecl *volatile player)(const char*, int, int, int) = &FakeIntroPlayer;
    // One start: what the files say, whether init.cfg is missing. Returns how often the intro played.
    const auto start = [&](int files, int first) {
        std::uint8_t settings[0x174] = {};
        game::ClearConfigObservers();
        CHECK(hooks::Init());
        CHECK(features::InstallStartupLogoAt(reinterpret_cast<void*>(&FakeLogoReader), reinterpret_cast<void*>(&FakeLogoWriter), true));
        CHECK(features::InstallMoviePlayerAt(reinterpret_cast<void*>(&FakeIntroPlayer), nullptr));
        CHECK(features::WatchMovies(&features::IntroBegins));
        CHECK(features::InstallMissedIntroAt(reinterpret_cast<void*>(&FakeFirstStart), marker));
        g_logoInFile = files;
        g_firstStart = first;
        reader(settings, "config.div");
        g_introPlays = 0;
        const int follows = firstStart();
        CHECK(player("static\\larian.bik", 7, 0, 0) == 9 && g_introPlays == 1);
        g_introPlays = 0;
        if (follows) player("static\\kz.bik", 7, 0, 0);
        const int plays = g_introPlays;
        // "Play intro" in the menu works whatever happened at the start.
        CHECK(player("static\\kz.bik", 7, 0, 0) == 9 && g_introPlays == plays + 1);
        hooks::Shutdown();
        return plays;
    };
    // The edition left it out: once, then no more.
    CHECK(start(0, 0) == 1 && fs::exists(marker));
    CHECK(start(0, 0) == 0);
    // Own setting on: no repeat, and no marker for nothing.
    fs::remove_all(dir);
    CHECK(start(1, 0) == 0 && !fs::exists(marker));
    // A true first start: once, and the next start does not repeat it.
    CHECK(start(0, 1) == 1 && fs::exists(marker));
    CHECK(start(0, 0) == 0);
    // No marker possible (a file where the folder should be): no intro by the mod, the game's own one plays.
    fs::remove_all(dir);
    std::ofstream(dir).put('x');
    CHECK(start(0, 0) == 0);
    CHECK(start(0, 1) == 1);
    fs::remove(dir);
    CHECK(features::WatchMovies(nullptr));
    game::ClearConfigObservers();
}

void TestShortLabels() {
    using namespace ddmod::features;
    // A text table like the game's: two sections, entries with text, resolved text and length.
    struct FakeEntry {
        char* text;
        std::uint32_t pad1;
        char* resolved;
        std::uint32_t pad2, id, length, pad3;
    };
    static_assert(offsetof(FakeEntry, text) == kEntryText && offsetof(FakeEntry, resolved) == kEntryResolved &&
                  offsetof(FakeEntry, length) == kEntryLength);
    char long1[] = "HINTERGRUNDGER\xC4USCHE", long2[] = "HINTERGRUNDGER\xC4USCHE", other[] = "EFFEKTE";
    char similar[] = "HINTERGRUNDGER\xC4USCHE X";
    FakeEntry e1{long1, 0, nullptr, 0, 335, 20, 0}, e2{long2, 0, nullptr, 0, 374, 20, 0}, e3{other, 0, nullptr, 0, 336, 7, 0};
    FakeEntry e4{similar, 0, nullptr, 0, 1, 22, 0};
    FakeEntry* entries1[] = {&e1, &e3, nullptr};
    FakeEntry* entries2[] = {&e2, &e4};
    struct FakeSection {
        std::uint32_t type;
        FakeEntry** entries;
        int count;
    } s1{10000, entries1, 3}, s2{10001, entries2, 2};
    static_assert(offsetof(FakeSection, entries) == kSectionEntries && offsetof(FakeSection, count) == kSectionEntryCount);
    FakeSection* sections[] = {&s1, &s2};
    struct FakeTable {
        FakeSection** sections;
        int count;
    } table{sections, 2};
    CHECK(ShortenLabels(&table, kShortLabels) == 2);
    CHECK(std::string(long1) == "HINTERGRUND" && e1.length == 11 && std::string(long2) == "HINTERGRUND" && e2.length == 11);
    CHECK(std::string(other) == "EFFEKTE" && e3.length == 7 && std::string(similar) == "HINTERGRUNDGER\xC4USCHE X");
    CHECK(ShortenLabels(&table, kShortLabels) == 0);  // already short
    FakeTable empty{nullptr, 0};
    CHECK(ShortenLabels(&empty, kShortLabels) == 0 && ShortenLabels(nullptr, kShortLabels) == 0);
}

void TestArrowMask() {
    using namespace ddmod::text;
    // Triangle pointing right: full at the back's middle, empty at the corners beside the tip.
    const Image right = ArrowMask(ArrowShape::Triangle, true, 12, 16);
    CHECK(right.width == 12 && right.height == 16);
    CHECK(right.A(0, 8) > 0.9f && right.A(11, 0) == 0.0f && right.A(11, 15) == 0.0f);
    CHECK(right.A(11, 7) > 0.0f || right.A(11, 8) > 0.0f);  // the tip reaches the right edge
    // Left is the mirror image.
    const Image left = ArrowMask(ArrowShape::Triangle, false, 12, 16);
    bool mirrored = true;
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 12; ++x) mirrored &= std::fabs(left.A(x, y) - right.A(11 - x, y)) < 1e-6f;
    }
    CHECK(mirrored);
    // The notch leaves the back's middle empty; bowed sides cover more or less than straight ones.
    CHECK(ArrowMask(ArrowShape::Notched, true, 12, 16).A(0, 8) == 0.0f);
    const auto sum = [](const Image& m) {
        float s = 0;
        for (const float a : m.alpha) s += a;
        return s;
    };
    CHECK(std::fabs(sum(right) - 12 * 16 / 2.0f) < 2.0f);
    CHECK(sum(ArrowMask(ArrowShape::Convex, true, 12, 16)) > sum(right) + 5.0f);
    CHECK(sum(ArrowMask(ArrowShape::Concave, true, 12, 16)) < sum(right) - 5.0f);
    CHECK(ArrowMask(ArrowShape::Triangle, true, 0, 5).alpha.empty());
}

void TestTextLanguage() {
    using namespace ddmod;
    using game::DetectTextLanguage;
    using game::TextLanguage;
    // Own sentences, in the code page the game uses for the language.
    const std::string german = "Der Held und die Heldin sehen das Tor, und ihr folgt der Stra\xDF" "e.";
    const std::string english = "The hero and the heroine see the gate, and you follow your road to it.";
    const std::string french = "Vous voyez les murs de la cit\xE9, et votre chemin est dans une for\xEAt.";
    const std::string russian =
        "SKILL 1 \xC3\xE5\xF0\xEE\xE9 \xE2\xE8\xE4\xE8\xF2 \xE2\xEE\xF0\xEE\xF2\xE0 \xE8 \xE8\xE4\xB8\xF2.";
    const std::string korean = "SKILL 1 \xBF\xEB\xBB\xE7\xB0\xA1 \xB9\xAE\xC0\xBB \xBA\xBB\xB4\xD9.";
    CHECK(DetectTextLanguage(german) == TextLanguage::German);
    CHECK(DetectTextLanguage(english) == TextLanguage::English);
    CHECK(DetectTextLanguage(french) == TextLanguage::French);
    CHECK(DetectTextLanguage(russian) == TextLanguage::Russian);
    CHECK(DetectTextLanguage(korean) == TextLanguage::Korean);
    // Chinese (code page 936): lead bytes beyond the Korean syllables.
    CHECK(DetectTextLanguage("\xD3\xA2\xD0\xDB\xBF\xB4\xB5\xBD\xB4\xF3\xC3\xC5\xA3\xAC\xD7\xDF\xC2\xB7") == TextLanguage::OtherScript);
    // Another Latin language is none of the three; nothing to go by.
    CHECK(DetectTextLanguage("L'eroe vede il cancello e segue la strada verso il castello.") == TextLanguage::Unknown);
    CHECK(DetectTextLanguage("") == TextLanguage::Unknown);

    CHECK(game::LanguageFolder("width 800\r\nlanguage 2\r\nstartup logo 0\r\n") == "german");
    CHECK(game::LanguageFolder("language 1") == "english");
    CHECK(game::LanguageFolder("  language\t3\n") == "french");
    CHECK(game::LanguageFolder("language 1\nlanguage 2\n") == "german");  // the later line wins
    CHECK(game::LanguageFolder("// language 2\nlanguages 1\nlanguage\n").empty());
    CHECK(game::LanguageFolder("language 9\n").empty() && game::LanguageFolder("").empty());

    // The Russian and Korean texts lie in the folders of other languages: only the file tells.
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / std::format("ddmod_language_{}", GetCurrentProcessId());
    const auto put = [&](const char* folder, const std::string& text) {
        fs::create_directories(dir / "localizations" / folder);
        const fs::path file = dir / "localizations" / folder / "skills.txt";
        std::ofstream(file, std::ios::binary) << text;
        return file.string();
    };
    const auto config = [&](const char* text) { std::ofstream(dir / "config.lcl", std::ios::binary) << text; };
    using features::SkillTextLanguage;
    CHECK(features::LanguageOfFile(put("german", russian).c_str()) == SkillTextLanguage::Unknown);
    CHECK(features::LanguageOfFile(put("english", korean).c_str()) == SkillTextLanguage::Unknown);
    config("language 2\r\n");
    CHECK(game::IdentifyTextLanguage(dir) == TextLanguage::Russian && game::Texts() == TextLanguage::Russian);
    config("language 1\r\n");
    CHECK(game::IdentifyTextLanguage(dir) == TextLanguage::Korean);
    CHECK(features::LanguageOfFile(put("german", german).c_str()) == SkillTextLanguage::German);
    CHECK(features::LanguageOfFile(put("english", english).c_str()) == SkillTextLanguage::English);
    CHECK(features::LanguageOfFile(put("french", french).c_str()) == SkillTextLanguage::French);
    config("language 3\r\n");
    CHECK(game::IdentifyTextLanguage(dir) == TextLanguage::French);
    fs::remove_all(dir);
    // Without the file: by the folder name, and the startup check finds nothing.
    CHECK(features::LanguageOfFile(R"(localizations\german\skills.txt)") == SkillTextLanguage::German);
    CHECK(game::IdentifyTextLanguage(dir) == TextLanguage::Unknown && game::Texts() == TextLanguage::Unknown);
}

void TestEditionAndCharset() {
    using namespace ddmod;
    using game::Edition;
    using game::TextLanguage;
    CHECK(game::EditionOfHash("CD9F7A07C7A605C21052B3517346C7A63083063FB491276A3E4C9836C9B42A67") == Edition::Main);
    CHECK(game::EditionOfHash("90599AC1C2F9CC48BF83AEDB9850BA5B487B487E286D3B26C6E7967F0D928E68") ==
          Edition::Russian);
    // GOG, English and Russian edition: the same code as Steam's 1.0062A.
    CHECK(game::EditionOfHash("404C957666DB7D63C8B9181F8B62B445478C607777641CC225D23474D8E9CBF5") == Edition::Main);
    CHECK(game::EditionOfHash("") == Edition::Unknown);
    CHECK(game::EditionOfHash("cd9f7a07c7a605c21052b3517346c7a63083063fb491276a3e4c9836c9b42a67") == Edition::Unknown);

    // auto: Cyrillic only for the Russian edition, otherwise the game's charset stays.
    CHECK(fonts::CharsetFor("auto", Edition::Russian, TextLanguage::Unknown) == RUSSIAN_CHARSET);
    CHECK(fonts::CharsetFor("auto", Edition::Main, TextLanguage::Unknown) == fonts::kKeepCharset);
    CHECK(fonts::CharsetFor("auto", Edition::Unknown, TextLanguage::Unknown) == fonts::kKeepCharset);
    CHECK(fonts::CharsetFor("", Edition::Russian, TextLanguage::Unknown) == RUSSIAN_CHARSET);
    // Explicit values win over the edition.
    CHECK(fonts::CharsetFor("1251", Edition::Main, TextLanguage::Unknown) == RUSSIAN_CHARSET);
    CHECK(fonts::CharsetFor("1252", Edition::Russian, TextLanguage::Unknown) == ANSI_CHARSET);
    CHECK(fonts::CharsetFor("1250", Edition::Main, TextLanguage::Unknown) == fonts::kCharsetInvalid);
    CHECK(fonts::CharsetFor("Auto", Edition::Russian, TextLanguage::Unknown) == fonts::kCharsetInvalid);

    // Russian texts in the international program.
    CHECK(fonts::CharsetFor("auto", Edition::Main, TextLanguage::Russian) == RUSSIAN_CHARSET);
    CHECK(fonts::CharsetFor("auto", Edition::Main, TextLanguage::Korean) == fonts::kKeepCharset);
    CHECK(fonts::CharsetFor("1252", Edition::Main, TextLanguage::Russian) == ANSI_CHARSET);
    CHECK(!fonts::FontsCover(TextLanguage::Russian, false) && fonts::FontsCover(TextLanguage::Russian, true));
    CHECK(!fonts::FontsCover(TextLanguage::Korean, false) && !fonts::FontsCover(TextLanguage::Korean, true));
    CHECK(!fonts::FontsCover(TextLanguage::OtherScript, false));
    for (const auto latin : {TextLanguage::German, TextLanguage::English, TextLanguage::French, TextLanguage::Unknown})
        CHECK(fonts::FontsCover(latin, false) && fonts::FontsCover(latin, true));

    // Control characters get no glyph (Backspace in text fields); the game sign-extends bytes.
    CHECK(fonts::IsControlCharacter(0x08));
    CHECK(fonts::IsControlCharacter(0x0D));
    CHECK(fonts::IsControlCharacter(0x1F));
    CHECK(!fonts::IsControlCharacter(0x20));
    CHECK(!fonts::IsControlCharacter('.'));
    CHECK(!fonts::IsControlCharacter(0xFFFFFFFCu));  // 0xFC (ü) sign-extended
    CHECK(!fonts::IsControlCharacter(0x7F));
}

// RVA of a raw file offset, from the section headers of a PE file read into memory (0 = none).
std::uint32_t FileOffsetToRva(const std::vector<std::uint8_t>& file, std::size_t offset) {
    std::uint32_t peOffset = 0;
    std::memcpy(&peOffset, file.data() + 0x3C, 4);
    IMAGE_NT_HEADERS32 nt{};
    std::memcpy(&nt, file.data() + peOffset, sizeof(nt));
    const std::size_t first = peOffset + offsetof(IMAGE_NT_HEADERS32, OptionalHeader) + nt.FileHeader.SizeOfOptionalHeader;
    for (int i = 0; i < nt.FileHeader.NumberOfSections; ++i) {
        IMAGE_SECTION_HEADER section{};
        std::memcpy(&section, file.data() + first + i * sizeof(section), sizeof(section));
        if (offset >= section.PointerToRawData && offset < section.PointerToRawData + section.SizeOfRawData) {
            return static_cast<std::uint32_t>(offset - section.PointerToRawData + section.VirtualAddress);
        }
    }
    return 0;
}

void TestFontModeSignature() {
    using namespace ddmod;
    const auto parsed = pattern::Parse(fonts::kFontInitPattern);
    CHECK(parsed.has_value());
    if (!parsed) return;
    // The settings pointer operand follows "A1"; the pattern ends with the read of the field.
    const auto operand = static_cast<std::size_t>(fonts::kSettingsGlobalOperand);
    CHECK(parsed->bytes[operand - 1] == 0xA1 && !parsed->wildcard[operand - 1] && parsed->wildcard[operand]);
    CHECK(parsed->bytes[parsed->size() - 5] == (fonts::kUse8BitFontField & 0xFF) &&
          parsed->bytes[parsed->size() - 4] == (fonts::kUse8BitFontField >> 8));

    // The real div.exe (never in the repo): DDMOD_DIV_EXE or the German working copy.
    char envPath[MAX_PATH] = {};
    const DWORD envLength = GetEnvironmentVariableA("DDMOD_DIV_EXE", envPath, MAX_PATH);
    const std::filesystem::path exe = envLength > 0 && envLength < MAX_PATH ? envPath : "C:\\dev\\rivellon-renewed\\dd-test\\div.exe";
    std::ifstream in(exe, std::ios::binary);
    if (!in) {
        std::printf("note: %s not found - font mode signature not checked against div.exe\n", exe.string().c_str());
        return;
    }
    const std::vector<std::uint8_t> file((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (sha256::ToHex(sha256::Of(file)) != "CD9F7A07C7A605C21052B3517346C7A63083063FB491276A3E4C9836C9B42A67") {
        std::printf("note: %s is not 1.0062A - font mode signature not checked\n", exe.string().c_str());
        return;
    }
    const auto matches = pattern::FindAll(file, *parsed);
    CHECK(matches.size() == 1);
    if (matches.size() != 1) return;
    CHECK(FileOffsetToRva(file, matches[0]) == fonts::kFontInitRva);
    std::uint32_t settingsGlobal = 0;
    std::memcpy(&settingsGlobal, file.data() + matches[0] + operand, 4);
    CHECK(settingsGlobal == 0x0065B3D0u);  // global settings pointer (docs/re/config-files.md)

    // Pair spacing function (fonts/spacing.h): unique and at the documented RVA.
    const auto spacing = pattern::Parse(fonts::kPairSpacingPattern);
    CHECK(spacing.has_value());
    if (!spacing) return;
    const auto spacingMatches = pattern::FindAll(file, *spacing);
    CHECK(spacingMatches.size() == 1);
    if (spacingMatches.size() == 1) CHECK(FileOffsetToRva(file, spacingMatches[0]) == fonts::kPairSpacingRva);

    // Font descriptor function (fonts/fontcolors.h): unique and at the documented RVA.
    const auto descriptor = pattern::Parse(fonts::kAddFontDescriptorPattern);
    CHECK(descriptor.has_value());
    if (!descriptor) return;
    const auto descriptorMatches = pattern::FindAll(file, *descriptor);
    CHECK(descriptorMatches.size() == 1);
    if (descriptorMatches.size() == 1) {
        CHECK(FileOffsetToRva(file, descriptorMatches[0]) == fonts::kAddFontDescriptorRva);
    }

    // Font file loader (fonts/glyphtable.h): unique and at the documented RVA.
    const auto loader = pattern::Parse(fonts::kLoadFontFilePattern);
    CHECK(loader.has_value());
    if (!loader) return;
    const auto loaderMatches = pattern::FindAll(file, *loader);
    CHECK(loaderMatches.size() == 1);
    if (loaderMatches.size() == 1) CHECK(FileOffsetToRva(file, loaderMatches[0]) == fonts::kLoadFontFileRva);

    // Config file reader (features/fog.h): unique and at the documented RVA.
    const auto reader = pattern::Parse(game::kConfigReaderPattern);
    CHECK(reader.has_value());
    if (!reader) return;
    const auto readerMatches = pattern::FindAll(file, *reader);
    CHECK(readerMatches.size() == 1);
    if (readerMatches.size() == 1) CHECK(FileOffsetToRva(file, readerMatches[0]) == game::kConfigReaderRva);
    const auto writer = pattern::Parse(game::kConfigWriterPattern);
    CHECK(writer.has_value());
    if (!writer) return;
    const auto writerMatches = pattern::FindAll(file, *writer);
    CHECK(writerMatches.size() == 1);
    if (writerMatches.size() == 1) CHECK(FileOffsetToRva(file, writerMatches[0]) == game::kConfigWriterRva);

    // Video player (features/moviescreen.h): unique and at the documented RVA.
    const auto player = pattern::Parse(features::kMoviePlayerPattern);
    CHECK(player.has_value());
    if (!player) return;
    const auto playerMatches = pattern::FindAll(file, *player);
    CHECK(playerMatches.size() == 1);
    if (playerMatches.size() == 1) CHECK(FileOffsetToRva(file, playerMatches[0]) == features::kMoviePlayerRva);

    // Text file loader (features/shortlabels.h): unique and at the documented RVA.
    const auto textLoader = pattern::Parse(features::kTextLoaderPattern);
    CHECK(textLoader.has_value());
    if (!textLoader) return;
    const auto textMatches = pattern::FindAll(file, *textLoader);
    CHECK(textMatches.size() == 1);
    if (textMatches.size() == 1) CHECK(FileOffsetToRva(file, textMatches[0]) == features::kTextLoaderRva);

    // Walk circle check and always-run getter (features/movement.h): unique, at the documented
    // RVAs, with the radius computation where the patch expects it.
    const auto circle = pattern::Parse(features::kWalkCirclePattern);
    CHECK(circle.has_value());
    if (!circle) return;
    const auto circleMatches = pattern::FindAll(file, *circle);
    CHECK(circleMatches.size() == 1);
    if (circleMatches.size() == 1) {
        CHECK(FileOffsetToRva(file, circleMatches[0]) == features::kWalkCircleRva);
        CHECK(std::memcmp(file.data() + circleMatches[0] + features::kRadiusCodeOffset,
                          features::kOriginalRadiusCode.data(), features::kOriginalRadiusCode.size()) == 0);
    }
    const auto getter = pattern::Parse(features::kAlwaysRunGetterPattern);
    CHECK(getter.has_value());
    if (!getter) return;
    const auto getterMatches = pattern::FindAll(file, *getter);
    CHECK(getterMatches.size() == 1);
    if (getterMatches.size() == 1) CHECK(FileOffsetToRva(file, getterMatches[0]) == features::kAlwaysRunGetterRva);
    const auto setter = pattern::Parse(features::kHeldRunSetterPattern);
    CHECK(setter.has_value());
    if (!setter) return;
    const auto setterMatches = pattern::FindAll(file, *setter);
    CHECK(setterMatches.size() == 1);
    if (setterMatches.size() == 1) CHECK(FileOffsetToRva(file, setterMatches[0]) == features::kHeldRunSetterRva);

    // Hero -> agent sight test, agent click handler and screen width load (features/sight.h):
    // unique and at the documented RVAs.
    for (const auto& [text, rva] : {std::pair{features::kHeroSeesAgentPattern, features::kHeroSeesAgentRva},
                                    std::pair{features::kAgentClickPattern, features::kAgentClickRva},
                                    std::pair{features::kScreenWidthPattern, features::kScreenWidthRva}}) {
        const auto sight = pattern::Parse(text);
        CHECK(sight.has_value());
        if (!sight) return;
        const auto sightMatches = pattern::FindAll(file, *sight);
        CHECK(sightMatches.size() == 1);
        if (sightMatches.size() == 1) CHECK(FileOffsetToRva(file, sightMatches[0]) == rva);
    }

    // [Sight] Combat code (features/sight.h): unique and at the documented RVAs; the shot's
    // operand is the agent table global.
    std::vector<std::pair<std::string_view, std::uint32_t>> combat = {
        {features::kSeesEnemyPattern, features::kSeesEnemyRva},
        {features::kPerceptionScanPattern, features::kPerceptionScanRva},
        {features::kDistancePattern, features::kDistanceRva},
        {features::kShotPattern, features::kShotRva},
        {features::kArrowPathPattern, features::kArrowPathRva}};
    for (std::size_t i = 0; i < std::size(features::kFightRvas); ++i) {
        combat.emplace_back(features::kFightPatterns[i], features::kFightRvas[i]);
    }
    for (const auto& [text, rva] : combat) {
        const auto code = pattern::Parse(text);
        CHECK(code.has_value());
        if (!code) return;
        const auto combatMatches = pattern::FindAll(file, *code);
        CHECK(combatMatches.size() == 1);
        if (combatMatches.size() == 1) CHECK(FileOffsetToRva(file, combatMatches[0]) == rva);
        if (combatMatches.size() == 1 && rva == features::kShotRva) {
            std::uint32_t table = 0;
            std::memcpy(&table, file.data() + combatMatches[0] + features::kShotAgentTableOperandOffset, sizeof(table));
            CHECK(table == 0x658D50);
        }
    }

    // Wizard's swap start (features/sight.h): unique, at the documented RVA; its operands are the
    // agent table and the text table, its calls the text lookup and the speech bubble.
    const auto swap = pattern::Parse(features::kSwapStartPattern);
    CHECK(swap.has_value());
    if (!swap) return;
    const auto swapMatches = pattern::FindAll(file, *swap);
    CHECK(swapMatches.size() == 1);
    if (swapMatches.size() == 1) {
        const std::uint32_t rva = FileOffsetToRva(file, swapMatches[0]);
        CHECK(rva == features::kSwapStartRva);
        std::uint32_t table = 0, texts = 0;
        std::int32_t textRel = 0, sayRel = 0;
        const std::uint8_t* at = file.data() + swapMatches[0];
        std::memcpy(&table, at + features::kSwapAgentTableOperandOffset, sizeof(table));
        std::memcpy(&texts, at + features::kSwapTextsOperandOffset, sizeof(texts));
        CHECK(at[features::kSwapTextCallOffset] == 0xE8 && at[features::kSwapSayCallOffset] == 0xE8);
        std::memcpy(&textRel, at + features::kSwapTextCallOffset + 1, sizeof(textRel));
        std::memcpy(&sayRel, at + features::kSwapSayCallOffset + 1, sizeof(sayRel));
        CHECK(table == 0x658D50 && texts == 0x744784);
        CHECK(0x400000 + rva + features::kSwapTextCallOffset + 5 + textRel == 0x504CF0);
        CHECK(0x400000 + rva + features::kSwapSayCallOffset + 5 + sayRel == 0x4499E0);
    }

    // Hero light call (features/light.h): unique, at the documented RVA, and its operand is the
    // screen height global.
    const auto light = pattern::Parse(features::kHeroLightPattern);
    CHECK(light.has_value());
    if (!light) return;
    const auto lightMatches = pattern::FindAll(file, *light);
    CHECK(lightMatches.size() == 1);
    if (lightMatches.size() != 1) return;
    CHECK(FileOffsetToRva(file, lightMatches[0]) == features::kHeroLightRva);
    std::uint32_t height = 0;
    std::memcpy(&height, file.data() + lightMatches[0] + features::kHeroLightHeightOperandOffset, sizeof(height));
    CHECK(height == 0x64D9BC);

    // Talk distance code (features/talk.h), item skill fix (features/itemskills.h), death animation
    // fix (features/deathanimation.h), exploit fixes (features/exploits.h), load file fix
    // (features/loadfileleak.h) and patrol fix (features/patrol.h): unique, at the documented RVAs; the click move's operands
    // are the agent table and map globals.
    for (const auto& [text, rva] : {std::pair{features::kTalkRequestPattern, features::kTalkRequestRva},
                                    std::pair{features::kReequipPattern, features::kReequipRva},
                                    std::pair{features::kFillSlotsPattern, features::kFillSlotsRva},
                                    std::pair{features::kAnimationStartPattern, features::kAnimationStartRva},
                                    std::pair{features::kWeaponEffectPattern, features::kWeaponEffectRva},
                                    std::pair{features::kFrostEndPattern, features::kFrostEndRva},
                                    std::pair{features::kSpellEndPattern, features::kSpellEndRva},
                                    std::pair{features::kWorldClockPattern, features::kWorldClockRva},
                                    std::pair{features::kReadRegionsPattern, features::kReadRegionsRva},
                                    std::pair{features::kSplitOkPattern, features::kSplitOkRva},
                                    std::pair{features::kSplitCancelPattern, features::kSplitCancelRva},
                                    std::pair{features::kGiveBackPattern, features::kGiveBackRva},
                                    std::pair{features::kPutPattern, features::kPutRva},
                                    std::pair{features::kPutSlotPattern, features::kPutSlotRva},
                                    std::pair{features::kResurrectPattern, features::kResurrectRva},
                                    std::pair{features::kWindowProcPattern, features::kWindowProcRva},
                                    std::pair{features::kActivateEndsMoviePattern, features::kActivateEndsMovieRva},
                                    std::pair{features::kActivateResetPattern, features::kActivateResetRva},
                                    std::pair{features::kKeyReaderPattern, features::kKeyReaderRva},
                                    std::pair{features::kKeyReaderEndPattern, features::kKeyReaderEndRva},
                                    std::pair{features::kPatrolRepairPattern, features::kPatrolRepairRva},
                                    std::pair{features::kClickMovePattern, features::kClickMoveRva},
                                    std::pair{features::kFreeSpotPattern, features::kFreeSpotRva},
                                    std::pair{features::kPlayerFramePattern, features::kPlayerFrameRva}}) {
        const auto talk = pattern::Parse(text);
        CHECK(talk.has_value());
        if (!talk) return;
        const auto talkMatches = pattern::FindAll(file, *talk);
        CHECK(talkMatches.size() == 1);
        if (talkMatches.size() != 1) continue;
        CHECK(FileOffsetToRva(file, talkMatches[0]) == rva);
        if (rva == features::kClickMoveRva) {
            std::uint32_t table = 0, map = 0;
            std::memcpy(&table, file.data() + talkMatches[0] + features::kClickMoveAgentTableOperandOffset, sizeof(table));
            std::memcpy(&map, file.data() + talkMatches[0] + features::kClickMoveMapOperandOffset, sizeof(map));
            CHECK(table == 0x658D50 && map == 0x74ECA0);
        }
        const auto codeValue = [&](std::size_t offset) {
            std::uint32_t value = 0;
            std::memcpy(&value, file.data() + talkMatches[0] + offset, sizeof(value));
            return value;
        };
        // Calls and globals the exploit fixes read out of the code.
        if (rva == features::kSplitOkRva) {
            CHECK(rva + features::kSplitSetPropertyCall + 5 + codeValue(features::kSplitSetPropertyCall + 1) == 0x1919E0);
            CHECK(rva + features::kSplitPutItemCall + 5 + codeValue(features::kSplitPutItemCall + 1) == 0x109670);
            CHECK(codeValue(features::kSplitMessagesLoad + 2) == 0x658BF0);
        }
        // Pointer variables the frost of weapons uses: effect manager, agent manager, world clock.
        if (rva == features::kWeaponEffectRva) CHECK(codeValue(features::kWeaponEffectManagerOperand) == 0x658C38);
        if (rva == features::kFrostEndRva) CHECK(codeValue(features::kFrostEndAgentsOperand) == 0x658D50);
        if (rva == features::kWorldClockRva) CHECK(codeValue(features::kWorldClockOperand) == 0x658C1C);
        if (rva == features::kResurrectRva) CHECK(codeValue(features::kResurrectAgentTableLoad + 1) == 0x658D50);
        if (rva == features::kActivateEndsMovieRva) CHECK(codeValue(features::kMoviePlayingOperandOffset) == 0x658CE0);
        if (rva == features::kActivateResetRva) CHECK(codeValue(features::kActivateSettingsOperandOffset) == 0x65B3D0);
    }

    // Saves of patched games (features/patchedsaves.h): both places unique, at the documented RVAs. In a
    // copy of the file only the two calls change, and their jumps lead behind the loop bodies.
    std::vector<std::uint8_t> patched(file.begin(), file.end());
    std::size_t places[2]{};
    for (std::size_t i = 0; i < 2; ++i) {
        const auto place = pattern::Parse(i == 0 ? features::kCountOwnBonusPattern : features::kWriteOwnBonusPattern);
        CHECK(place.has_value());
        if (!place) return;
        const auto found = pattern::FindAll(file, *place);
        CHECK(found.size() == 1);
        if (found.size() != 1) return;
        places[i] = found[0];
        CHECK(FileOffsetToRva(file, found[0]) == (i == 0 ? features::kCountOwnBonusRva : features::kWriteOwnBonusRva));
    }
    CHECK(features::InstallPatchedSavesFixAt(reinterpret_cast<std::uintptr_t>(patched.data() + places[0]),
                                             reinterpret_cast<std::uintptr_t>(patched.data() + places[1])));
    for (std::size_t i = 0; i < 2; ++i) {
        const std::size_t call = places[i] + features::kNoFirstNameCallOffset;
        std::int32_t relative = 0;
        std::memcpy(&relative, patched.data() + call + 1, sizeof(relative));
        CHECK(patched[call] == 0xE9);
        CHECK(FileOffsetToRva(file, call + 5 + relative) == (i == 0 ? 0xB542Du : 0xB5614u));
        std::memcpy(patched.data() + call, file.data() + call, 5);
    }
    CHECK(std::equal(patched.begin(), patched.end(), file.begin(), file.end()));

    // Minimap marker pass (features/minimap.h): unique, at the documented RVA; its operands are the
    // player global and the party getter.
    const auto minimap = pattern::Parse(features::kMinimapAgentsPattern);
    CHECK(minimap.has_value());
    if (!minimap) return;
    const auto minimapMatches = pattern::FindAll(file, *minimap);
    CHECK(minimapMatches.size() == 1);
    if (minimapMatches.size() != 1) return;
    const std::uint32_t minimapRva = FileOffsetToRva(file, minimapMatches[0]);
    CHECK(minimapRva == features::kMinimapAgentsRva);
    std::uint32_t playerGlobal = 0;
    std::int32_t getterRel = 0;
    std::memcpy(&playerGlobal, file.data() + minimapMatches[0] + features::kMinimapPlayerOperandOffset, sizeof(playerGlobal));
    std::memcpy(&getterRel, file.data() + minimapMatches[0] + features::kMinimapPartyGetterCallOffset, sizeof(getterRel));
    CHECK(playerGlobal == 0x658C04);
    CHECK(minimapRva + features::kMinimapPartyGetterCallOffset + 4 + getterRel == 0x1177D0);

    // Shroud reveal call (features/shroud.h): unique, at the documented RVA, with the method load
    // the mod replaces.
    const auto reveal = pattern::Parse(features::kRevealCallPattern);
    CHECK(reveal.has_value());
    if (!reveal) return;
    const auto revealMatches = pattern::FindAll(file, *reveal);
    CHECK(revealMatches.size() == 1);
    if (revealMatches.size() != 1) return;
    CHECK(FileOffsetToRva(file, revealMatches[0]) == features::kRevealCallRva);
    CHECK(std::memcmp(file.data() + revealMatches[0] + features::kRevealMethodLoadOffset,
                      features::kOriginalRevealLoad.data(), features::kOriginalRevealLoad.size()) == 0);
    const auto heightCode = pattern::Parse(features::kScreenWidthPattern);
    CHECK(heightCode.has_value());
    if (!heightCode) return;
    const auto heightMatches = pattern::FindAll(file, *heightCode);
    CHECK(heightMatches.size() == 1);
    if (heightMatches.size() != 1) return;
    std::uint32_t screenHeight = 0;
    std::memcpy(&screenHeight, file.data() + heightMatches[0] + features::kScreenHeightOperandOffset, sizeof(screenHeight));
    CHECK(screenHeight == 0x64D9BC);
}

__declspec(noinline) int __fastcall FakeAlwaysRunGetter(void* player, void* /*edx*/) {
    int value = 0;
    std::memcpy(&value, static_cast<std::uint8_t*>(player) + 0x480, sizeof(value));
    return value;
}

// Stand-ins of the game's sight test (returns the hero's current sight, so the test sees what the
// detour made of it) and of the click handler (asks the test about agent 7).
__declspec(noinline) int __fastcall FakeHeroSeesAgent(void* viewer, void* /*edx*/, int agentId) {
    auto* hero = *reinterpret_cast<std::uint8_t**>(static_cast<std::uint8_t*>(viewer) + ddmod::features::kViewerHeroField);
    if (!hero) return -1;
    auto* stats = *reinterpret_cast<std::uint8_t**>(hero + ddmod::features::kAgentStatsField);
    int sight = 0;
    std::memcpy(&sight, stats + ddmod::features::kStatsSightField, sizeof(sight));
    return agentId == 7 ? sight : -1;
}

using HeroSeesAgentFn = int(__thiscall*)(void*, int);
HeroSeesAgentFn volatile g_fakeTest = nullptr;

__declspec(noinline) int __fastcall FakeAgentClick(void* viewer, void* /*edx*/) { return g_fakeTest(viewer, 7); }

// Stand-ins of "sees as an enemy" (returns the observer's sight) and of the fight controller methods
// (return the attacker's sight times 1000 plus what "sees as an enemy" answers for its target, so a
// second adjustment inside the controller would show).
int SightOf(void* agent) {
    auto* stats = *reinterpret_cast<std::uint8_t**>(static_cast<std::uint8_t*>(agent) + ddmod::features::kAgentStatsField);
    int sight = 0;
    std::memcpy(&sight, stats + ddmod::features::kStatsSightField, sizeof(sight));
    return sight;
}

bool g_fakeFriendly = false;  // FakeSeesEnemy: the observer is not hostile

__declspec(noinline) int __fastcall FakeSeesEnemy(void* viewer, void* /*edx*/, int /*agentId*/) {
    if (g_fakeFriendly) return 0;
    return SightOf(*reinterpret_cast<void**>(static_cast<std::uint8_t*>(viewer) + ddmod::features::kViewerHeroField));
}

// Stand-ins of the distance (Manhattan, enough here) and of the perception scan (returns through
// g_scanResult the distance it gets for the point (g_scanX, g_scanY)).
__declspec(noinline) int __cdecl FakeDistance(int x1, int y1, int x2, int y2) {
    return (x1 > x2 ? x1 - x2 : x2 - x1) + (y1 > y2 ? y1 - y2 : y2 - y1);
}
using DistanceFn = int(__cdecl*)(int, int, int, int);
DistanceFn volatile g_fakeDistance = nullptr;
int g_scanX = 0, g_scanY = 0, g_scanResult = 0;
__declspec(noinline) void __fastcall FakeScan(void* /*viewer*/, void* /*edx*/) {
    g_scanResult = g_fakeDistance(0, 0, g_scanX, g_scanY);
}

HeroSeesAgentFn volatile g_fakeSeesEnemy = nullptr;
std::uint8_t* g_fightViewer = nullptr;

template <int N>
__declspec(noinline) int __fastcall FakeFight(void* controller, void* /*edx*/) {
    auto* c = static_cast<std::uint8_t*>(controller);
    void* attacker = *reinterpret_cast<void**>(c + ddmod::features::kFightAttackerField);
    auto* record = *reinterpret_cast<std::uint8_t**>(c + ddmod::features::kFightTargetRecordField);
    auto* target = *reinterpret_cast<std::uint8_t**>(record + ddmod::features::kTargetRecordAgentField);
    std::uint16_t id = 0;
    std::memcpy(&id, target + ddmod::features::kAgentIdField, sizeof(id));
    std::memcpy(g_fightViewer + ddmod::features::kViewerHeroField, &attacker, sizeof(attacker));
    static volatile int tag = N;  // keeps the four instances distinct (no identical-code folding)
    return SightOf(attacker) * 1000 + g_fakeSeesEnemy(g_fightViewer, id) + tag - N;
}

void TestSight() {
    using namespace ddmod;
    using features::SightClicks;
    using features::SightRange;
    bool valid = false;
    CHECK(features::ParseSightRange("Screen", valid) == SightRange::Screen && valid);
    CHECK(features::ParseSightRange("original", valid) == SightRange::Original && valid);
    CHECK(features::ParseSightRange("1", valid) == SightRange::Screen && !valid);
    CHECK(features::ParseSightClicks("FOLLOW", valid) == SightClicks::Follow && valid);
    CHECK(features::ParseSightClicks("original", valid) == SightClicks::Original && valid);
    CHECK(features::ParseSightClicks("", valid) == SightClicks::Follow && !valid);
    CHECK(features::ExtraSightTiles(800) == 0 && features::ExtraSightTiles(640) == 0);
    CHECK(features::ExtraSightTiles(1024) == 6);   // 112 px -> 4 tiles + margin
    CHECK(features::ExtraSightTiles(1280) == 10);  // 240 px -> 7.5 tiles
    CHECK(features::ExtraSightTiles(1920) == 20);  // 560 px -> 17.5 tiles
    CHECK(features::ExtraSightTiles(2560) == 30);  // 880 px -> 27.5 tiles

    // The detour raises the sight only during the call and puts the hero's value back; with
    // Clicks=original the click handler's calls see the original sight.
    std::uint8_t stats[0x40] = {};
    std::uint8_t hero[0x40] = {};
    std::uint8_t viewer[0x100] = {};
    void* statsPtr = stats;
    void* heroPtr = hero;
    std::memcpy(hero + features::kAgentStatsField, &statsPtr, sizeof(statsPtr));
    std::memcpy(viewer + features::kViewerHeroField, &heroPtr, sizeof(heroPtr));
    const int sight = 14;
    std::memcpy(stats + features::kStatsSightField, &sight, sizeof(sight));
    int width = 2560;
    const auto current = [&] {
        int value = 0;
        std::memcpy(&value, stats + features::kStatsSightField, sizeof(value));
        return value;
    };
    using ClickFn = int(__thiscall*)(void*);
    ClickFn volatile click = reinterpret_cast<ClickFn>(&FakeAgentClick);
    g_fakeTest = reinterpret_cast<HeroSeesAgentFn>(&FakeHeroSeesAgent);
    CHECK(hooks::Init());
    CHECK(features::InstallSightAt(reinterpret_cast<void*>(&FakeHeroSeesAgent), reinterpret_cast<void*>(&FakeAgentClick),
                                   &width, SightClicks::Original));
    CHECK(g_fakeTest(viewer, 7) == 44 && current() == 14);
    CHECK(click(viewer) == 14 && current() == 14);
    width = 800;
    CHECK(g_fakeTest(viewer, 7) == 14);
    width = 1920;
    CHECK(g_fakeTest(viewer, 7) == 34);
    hooks::Shutdown();
    CHECK(hooks::Init());
    CHECK(features::InstallSightAt(reinterpret_cast<void*>(&FakeHeroSeesAgent), nullptr, &width, SightClicks::Follow));
    CHECK(click(viewer) == 34 && current() == 14);
    // No hero: the game's test runs unchanged.
    std::uint8_t empty[0x100] = {};
    CHECK(g_fakeTest(empty, 3) == -1);
    hooks::Shutdown();
}

// Stand-ins for the Wizard's swap: the hero sees only agent 7 with the original sight; the swap
// start, the text lookup and the speech bubble record their calls.
__declspec(noinline) int __fastcall FakeSeesNear(void* /*viewer*/, void* /*edx*/, int agentId) {
    return agentId == 7 ? 1 : 0;
}
int g_swapTarget = -2, g_swapCalls = 0, g_sayCalls = 0;
const char* g_said = nullptr;
const char g_refusal[] = "refused";
__declspec(noinline) void __fastcall FakeSwapStart(void* /*move*/, void* /*edx*/, int targetId) {
    g_swapTarget = targetId;
    ++g_swapCalls;
}
__declspec(noinline) const char* __fastcall FakeTextById(void* /*texts*/, void* /*edx*/, int group, int id) {
    return group == 10000 && id == 0x5A ? g_refusal : nullptr;
}
__declspec(noinline) void __cdecl FakeSay(void* /*speech*/, const char* text) {
    g_said = text;
    ++g_sayCalls;
}

void TestSwapReach() {
    using namespace ddmod;
    std::uint8_t hero[0x400] = {}, other[0x400] = {}, stats[0x40] = {}, viewer[0x100] = {}, table[0x20] = {};
    std::uint8_t move[0x20] = {}, speech[0x10] = {}, texts[0x10] = {};
    void* statsPtr = stats;
    void* heroPtr = hero;
    void* viewerPtr = viewer;
    void* speechPtr = speech;
    std::memcpy(hero + features::kAgentStatsField, &statsPtr, sizeof(statsPtr));
    std::memcpy(other + features::kAgentStatsField, &statsPtr, sizeof(statsPtr));
    std::memcpy(hero + features::kAgentViewerField, &viewerPtr, sizeof(viewerPtr));
    std::memcpy(other + features::kAgentViewerField, &viewerPtr, sizeof(viewerPtr));
    std::memcpy(hero + features::kAgentSpeechField, &speechPtr, sizeof(speechPtr));
    std::memcpy(viewer + features::kViewerHeroField, &heroPtr, sizeof(heroPtr));
    void* agents[] = {hero, other};
    void* agentsPtr = agents;
    const int count = 2;
    std::memcpy(table + features::kAgentListField, &agentsPtr, sizeof(agentsPtr));
    std::memcpy(table + features::kAgentCountField, &count, sizeof(count));
    void* tableGlobal = table;
    int width = 1920;
    using SwapFn = void(__thiscall*)(void*, int);
    SwapFn volatile swap = reinterpret_cast<SwapFn>(&FakeSwapStart);
    HeroSeesAgentFn volatile sees = reinterpret_cast<HeroSeesAgentFn>(&FakeSeesNear);
    CHECK(hooks::Init());
    CHECK(features::InstallSightAt(reinterpret_cast<void*>(&FakeSeesNear), nullptr, &width,
                                   features::SightClicks::Follow));
    CHECK(features::InstallSwapReachAt(reinterpret_cast<void*>(&FakeSwapStart), &tableGlobal, texts,
                                       reinterpret_cast<void*>(&FakeTextById), reinterpret_cast<void*>(&FakeSay)));
    CHECK(sees(viewer, 7) == 1);  // learns the hero
    const auto run = [&](int agentIndex, int running, int target) {
        std::memcpy(move + features::kSwapMoveAgentField, &agentIndex, sizeof(agentIndex));
        std::memcpy(move + features::kSwapMoveRunningField, &running, sizeof(running));
        g_swapTarget = -2;
        swap(move, target);
    };
    run(0, 0, 7);  // within the original sight: the game swaps
    CHECK(g_swapCalls == 1 && g_swapTarget == 7 && g_sayCalls == 0);
    run(0, 0, 9);  // beyond it: refused with the game's line
    CHECK(g_swapCalls == 1 && g_sayCalls == 1 && g_said == g_refusal);
    run(0, 1, 9);  // move already running: the game decides (it ignores the click)
    CHECK(g_swapCalls == 2 && g_swapTarget == 9);
    run(1, 0, 9);  // not the hero's move
    CHECK(g_swapCalls == 3 && g_swapTarget == 9);
    run(0, 0, -1);  // no target
    CHECK(g_swapCalls == 4 && g_swapTarget == -1 && g_sayCalls == 1);
    std::memset(hero + features::kAgentSpeechField, 0, sizeof(void*));
    run(0, 0, 9);  // no speech bubble: refused silently
    CHECK(g_swapCalls == 4 && g_sayCalls == 1);
    hooks::Shutdown();
}

void TestCombatSight() {
    using namespace ddmod;
    using features::SightCombat;
    bool valid = false;
    CHECK(features::ParseSightCombat("SCREEN", valid) == SightCombat::Screen && valid);
    CHECK(features::ParseSightCombat("original", valid) == SightCombat::Original && valid);
    CHECK(features::ParseSightCombat("x", valid) == SightCombat::Screen && !valid);
    // Hero: + extra tiles (Elven Sight keeps its tiles); watching the hero: scaled by (12 + extra) / 12.
    CHECK(features::CombatSight(12, true, false, 30) == 42 && features::CombatSight(48, true, true, 30) == 78);
    CHECK(features::CombatSight(8, false, true, 30) == 28 && features::CombatSight(14, false, true, 30) == 49);
    CHECK(features::CombatSight(8, false, true, 20) == 21 && features::CombatSight(14, false, true, 50) == 72);
    CHECK(features::CombatSight(8, false, false, 30) == 8);   // NPC vs NPC stays
    // A sneaking hero (flag 0x20) is seen with the enemies' own sight.
    CHECK(features::ScalesAgainstHero(0x0) && features::ScalesAgainstHero(0x40000000));
    CHECK(!features::ScalesAgainstHero(0x20) && !features::ScalesAgainstHero(0x40000020));
    CHECK(features::CombatSight(8, false, true, 0) == 8 && features::CombatSight(12, true, false, 0) == 12);

    // Agents: the hero (id 0, sight 12) and a monster (id 5, sight 8); 2560 px wide -> 30 extra tiles.
    struct Agent {
        std::uint8_t bytes[0x300] = {};
        std::uint8_t stats[0x40] = {};
        Agent(std::uint16_t id, int sight) {
            void* statsPtr = stats;
            std::memcpy(bytes + features::kAgentStatsField, &statsPtr, sizeof(statsPtr));
            std::memcpy(bytes + features::kAgentIdField, &id, sizeof(id));
            std::memcpy(stats + features::kStatsSightField, &sight, sizeof(sight));
        }
    } hero(0, 12), monster(5, 8);
    std::uint8_t viewer[0x100] = {};
    std::uint8_t fightViewer[0x100] = {};
    g_fightViewer = fightViewer;
    void* heroPtr = hero.bytes;
    void* monsterPtr = monster.bytes;
    std::memcpy(viewer + features::kViewerHeroField, &heroPtr, sizeof(heroPtr));
    int width = 2560;
    g_fakeTest = reinterpret_cast<HeroSeesAgentFn>(&FakeHeroSeesAgent);
    g_fakeSeesEnemy = reinterpret_cast<HeroSeesAgentFn>(&FakeSeesEnemy);
    using FightFn = int(__thiscall*)(void*);
    FightFn volatile fight[] = {reinterpret_cast<FightFn>(&FakeFight<0>), reinterpret_cast<FightFn>(&FakeFight<1>),
                                reinterpret_cast<FightFn>(&FakeFight<2>), reinterpret_cast<FightFn>(&FakeFight<3>)};
    void* fightTargets[] = {reinterpret_cast<void*>(&FakeFight<0>), reinterpret_cast<void*>(&FakeFight<1>),
                            reinterpret_cast<void*>(&FakeFight<2>), reinterpret_cast<void*>(&FakeFight<3>)};
    CHECK(hooks::Init());
    CHECK(features::InstallSightAt(reinterpret_cast<void*>(&FakeHeroSeesAgent), nullptr, &width, features::SightClicks::Follow));
    CHECK(features::InstallCombatSightAt(reinterpret_cast<void*>(&FakeSeesEnemy), fightTargets, 4,
                                         reinterpret_cast<void*>(&FakeScan), reinterpret_cast<void*>(&FakeDistance)));
    g_fakeDistance = reinterpret_cast<DistanceFn>(&FakeDistance);
    // Before the hero -> agent test has run the hero is unknown: nothing changes.
    std::uint8_t monsterViewer[0x100] = {};
    std::memcpy(monsterViewer + features::kViewerHeroField, &monsterPtr, sizeof(monsterPtr));
    CHECK(g_fakeSeesEnemy(monsterViewer, 0) == 8);
    CHECK(g_fakeTest(viewer, 7) == 42);                    // learns the hero
    CHECK(g_fakeSeesEnemy(monsterViewer, 0) == 28);        // monster watching the hero
    CHECK(g_fakeSeesEnemy(monsterViewer, 9) == 8);         // monster watching someone else
    CHECK(g_fakeSeesEnemy(viewer, 5) == 42);               // hero watching the monster
    CHECK(SightOf(hero.bytes) == 12 && SightOf(monster.bytes) == 8);
    // Fight controllers: the attacker's sight is set once; "sees as an enemy" inside does not add again.
    std::uint8_t record[0x20] = {};
    std::uint8_t controller[0x20] = {};
    for (int i = 0; i < 4; ++i) {
        std::memcpy(record + features::kTargetRecordAgentField, &monsterPtr, sizeof(monsterPtr));
        std::memcpy(controller + features::kFightAttackerField, &heroPtr, sizeof(heroPtr));
        void* recordPtr = record;
        std::memcpy(controller + features::kFightTargetRecordField, &recordPtr, sizeof(recordPtr));
        CHECK(fight[i](controller) == 42 * 1000 + 42);
        std::memcpy(record + features::kTargetRecordAgentField, &heroPtr, sizeof(heroPtr));
        std::memcpy(controller + features::kFightAttackerField, &monsterPtr, sizeof(monsterPtr));
        CHECK(fight[i](controller) == 28 * 1000 + 28);
    }
    CHECK(SightOf(hero.bytes) == 12 && SightOf(monster.bytes) == 8);

    // Perception scan of the monster (sight 8 -> 28 toward the hero): the hero at 20 tiles counts as
    // 20 * 8 / 28 tiles away; someone else at the same place, a friendly observer, the hero beyond 28
    // tiles and calls outside a scan keep their distance.
    using ScanFn = void(__thiscall*)(void*);
    ScanFn volatile scan = reinterpret_cast<ScanFn>(&FakeScan);
    const int heroX = 20 * 32, heroY = 0;
    std::memcpy(hero.bytes + features::kAgentX, &heroX, sizeof(heroX));
    std::memcpy(hero.bytes + features::kAgentY, &heroY, sizeof(heroY));
    g_scanX = heroX;
    g_scanY = heroY;
    scan(monsterViewer);
    CHECK(g_scanResult == 640 * 8 / 28);
    CHECK(g_fakeDistance(0, 0, heroX, heroY) == 640);
    g_fakeFriendly = true;
    scan(monsterViewer);
    CHECK(g_scanResult == 640);
    g_fakeFriendly = false;
    g_scanX = heroX + 1;
    scan(monsterViewer);
    CHECK(g_scanResult == 641);
    const int farX = 29 * 32;
    std::memcpy(hero.bytes + features::kAgentX, &farX, sizeof(farX));
    g_scanX = farX;
    scan(monsterViewer);
    CHECK(g_scanResult == farX);
    scan(viewer);  // the hero's own scan
    CHECK(g_scanResult == farX);
    CHECK(SightOf(hero.bytes) == 12 && SightOf(monster.bytes) == 8);
    hooks::Shutdown();
}

// Stand-ins of the arrow path setup (records the end point, sets the game's lifetime 1024 / speed)
// and of the shot (aims from the attacker at the target from the agent table, in path space).
int g_pathA1 = 0, g_pathC1 = 0, g_pathLife = 0;
__declspec(noinline) void __cdecl FakeArrowPath(int, int, int, int a1, int, int c1, void*, int* life, float speed) {
    g_pathA1 = a1;
    g_pathC1 = c1;
    *life = static_cast<int>(1024.0f / speed);
}
using ArrowPathFn = void(__cdecl*)(int, int, int, int, int, int, void*, int*, float);
ArrowPathFn volatile g_fakeArrowPath = nullptr;
void* g_fakeAgentTable = nullptr;

void PathPoint(std::uint8_t* agent, int& a, int& c) {
    int x = 0, y = 0;
    std::memcpy(&x, agent + ddmod::features::kAgentX, sizeof(x));
    std::memcpy(&y, agent + ddmod::features::kAgentY, sizeof(y));
    a = x + y;
    c = -2 * y;
}

__declspec(noinline) void __cdecl FakeShot(void* attacker, void* record) {
    using namespace ddmod::features;
    int index = 0;
    std::memcpy(&index, static_cast<std::uint8_t*>(record) + kShotTargetField, sizeof(index));
    auto* list = *reinterpret_cast<std::uint8_t***>(static_cast<std::uint8_t*>(g_fakeAgentTable) + kAgentListField);
    int a0 = 0, c0 = 0, a1 = 0, c1 = 0;
    PathPoint(static_cast<std::uint8_t*>(attacker), a0, c0);
    PathPoint(list[index], a1, c1);
    g_fakeArrowPath(a0, 0, c0, a1, 0, c1, nullptr, &g_pathLife, 32.0f);
}

// Stand-in of the skill lookup: the manager is a pointer to the one skill object it knows.
__declspec(noinline) void* __fastcall FakeSkillByName(void* manager, void* /*edx*/, const char* name) {
    return std::strcmp(name, ddmod::features::kElvenSightSkill) == 0 ? *static_cast<void**>(manager) : nullptr;
}

// Stand-in of the hero light call: hands on the radii the game would compute from the fade
// percentage (inside: 180/220 px).
int g_lightMin = 0, g_lightMax = 0;
__declspec(noinline) void __fastcall FakeHeroLight(void* sprite, void* /*edx*/, int, int, int) {
    int percent = 0;
    std::memcpy(&percent, static_cast<std::uint8_t*>(sprite) + ddmod::features::kHeroLightPercentField, sizeof(percent));
    g_lightMin = 180 * percent / 100;
    g_lightMax = 220 * percent / 100;
}

// Stand-in of the skill lookup: returns the test's skill object for Ranger sight only.
void* g_fakeRangerSkill = nullptr;
__declspec(noinline) void* __fastcall FakeRangerSkillByName(void* /*manager*/, void* /*edx*/, const char* name) {
    return std::strcmp(name, ddmod::features::kRangerSightSkill) == 0 ? g_fakeRangerSkill : nullptr;
}

void TestLightCircle() {
    using namespace ddmod;
    using features::LightCircle;
    bool valid = false;
    CHECK(features::ParseLightCircle("Screen", valid) == LightCircle::Screen && valid);
    CHECK(features::ParseLightCircle("ORIGINAL", valid) == LightCircle::Original && valid);
    CHECK(features::ParseLightCircle("big", valid) == LightCircle::Screen && !valid);
    CHECK(features::LightCirclePercent(1440) == 240 && features::LightCirclePercent(1080) == 180);
    CHECK(features::LightCirclePercent(720) == 120 && features::LightCirclePercent(768) == 128);
    CHECK(features::LightCirclePercent(600) == 100 && features::LightCirclePercent(480) == 100);

    using LightFn = void(__thiscall*)(void*, int, int, int);
    LightFn volatile light = reinterpret_cast<LightFn>(&FakeHeroLight);
    std::uint8_t sprite[0x300] = {};
    const auto setFade = [&](int fade) { std::memcpy(sprite + features::kHeroLightPercentField, &fade, sizeof(fade)); };
    const auto fade = [&] {
        int value = 0;
        std::memcpy(&value, sprite + features::kHeroLightPercentField, sizeof(value));
        return value;
    };
    int height = 1440;
    CHECK(hooks::Init());
    CHECK(features::InstallLightCircleAt(reinterpret_cast<void*>(&FakeHeroLight), &height));
    // Full light: both radii x2.4; the fade percentage is back afterwards.
    setFade(100);
    light(sprite, 0, 0, 1);
    CHECK(g_lightMin == 432 && g_lightMax == 528 && fade() == 100);
    // Fading in: the scaled circle fades the same way.
    setFade(50);
    light(sprite, 0, 0, 1);
    CHECK(g_lightMin == 216 && g_lightMax == 264 && fade() == 50);
    // The height is read on every call (a resolution change); 600 lines and less: as in the game.
    height = 600;
    setFade(100);
    light(sprite, 0, 0, 1);
    CHECK(g_lightMin == 180 && g_lightMax == 220 && fade() == 100);
    hooks::Shutdown();

    // Ranger sight widens the circle by 1/14 per step.
    using features::RangerSight;
    CHECK(features::ParseRangerSight("Skill", valid) == RangerSight::Skill && valid);
    CHECK(features::ParseRangerSight("original", valid) == RangerSight::Original && valid);
    CHECK(features::ParseRangerSight("on", valid) == RangerSight::Skill && !valid);
    CHECK(features::HeroLightPercent(100, 0) == 100 && features::HeroLightPercent(240, 0) == 240);
    CHECK(features::HeroLightPercent(100, 1) == 107 && features::HeroLightPercent(100, 5) == 136);
    CHECK(features::HeroLightPercent(240, 5) == 326 && features::HeroLightPercent(180, 5) == 244);
    CHECK(features::HeroLightPercent(100, 9) == 136 && features::HeroLightPercent(100, -1) == 100);  // clamped
    CHECK(features::RangerLightBonus(1) == 7 && features::RangerLightBonus(2) == 14);
    CHECK(features::RangerLightBonus(3) == 21 && features::RangerLightBonus(4) == 28);
    CHECK(features::RangerLightBonus(5) == 35);  // the text: 7 per step, the circle: 1/14

    // Through the hook: the step comes from the skill object the lookup returns.
    std::uint8_t skill[0x60] = {};
    const auto setSkill = [&](int learned, int value) {
        std::memcpy(skill + features::kSkillLearnedField, &learned, sizeof(learned));
        std::memcpy(skill + features::kSkillValueField, &value, sizeof(value));
    };
    g_fakeRangerSkill = skill;
    std::uint8_t manager[4] = {};
    void* managerPtr = manager;
    height = 1080;
    CHECK(hooks::Init());
    CHECK(features::InstallLightCircleAt(reinterpret_cast<void*>(&FakeHeroLight), &height,
                                         reinterpret_cast<void*>(&FakeRangerSkillByName), &managerPtr));
    setFade(100);
    setSkill(0, 0);  // not learned: x1.8
    light(sprite, 0, 0, 1);
    CHECK(g_lightMin == 324 && g_lightMax == 396 && fade() == 100);
    setSkill(1, 20);  // step 2: x1.8 x16/14 = 206 %
    light(sprite, 0, 0, 1);
    CHECK(g_lightMin == 370 && g_lightMax == 453 && fade() == 100);
    setSkill(1, 80);  // step 5: x1.8 x19/14 = 244 %
    light(sprite, 0, 0, 1);
    CHECK(g_lightMin == 439 && g_lightMax == 536 && fade() == 100);
    hooks::Shutdown();
    // LightCircle=original (no screen height): only the skill widens it.
    CHECK(hooks::Init());
    CHECK(features::InstallLightCircleAt(reinterpret_cast<void*>(&FakeHeroLight), nullptr,
                                         reinterpret_cast<void*>(&FakeRangerSkillByName), &managerPtr));
    light(sprite, 0, 0, 1);  // step 5: 136 %
    CHECK(g_lightMin == 244 && g_lightMax == 299 && fade() == 100);
    hooks::Shutdown();
    g_fakeRangerSkill = nullptr;
}

// Stand-in of the floor draw: reads the inside threshold the way the game's compare would.
std::uint8_t g_floorCode[8] = {0x81, 0xFA, 0x00, 0x80, 0x00, 0x00, 0x7C, 0x08};
int g_floorSeen = 0;
__declspec(noinline) void __fastcall FakeFloorDraw(void* /*view*/, void* /*edx*/, int, int) {
    std::memcpy(&g_floorSeen, g_floorCode + 2, sizeof(g_floorSeen));
}

void TestInsideFloor() {
    using namespace ddmod;
    using features::InsideFloor;
    bool valid = false;
    CHECK(features::ParseInsideFloor("Screen", valid) == InsideFloor::Screen && valid);
    CHECK(features::ParseInsideFloor("ORIGINAL", valid) == InsideFloor::Original && valid);
    CHECK(features::ParseInsideFloor("wall", valid) == InsideFloor::Screen && !valid);
    CHECK(features::InsideFloorThreshold(1440) == 0x8000 - 420 && features::InsideFloorThreshold(768) == 0x8000 - 84);
    CHECK(features::InsideFloorThreshold(600) == 0x8000 && features::InsideFloorThreshold(480) == 0x8000);

    using FloorFn = void(__thiscall*)(void*, int, int);
    FloorFn volatile draw = reinterpret_cast<FloorFn>(&FakeFloorDraw);
    int height = 1440;
    CHECK(hooks::Init());
    CHECK(features::InstallInsideFloorAt(reinterpret_cast<void*>(&FakeFloorDraw),
                                         reinterpret_cast<std::uintptr_t>(g_floorCode + 2), &height));
    // The compare sees the lowered threshold before the draw runs; the bytes around it stay.
    draw(nullptr, 0, 0);
    CHECK(g_floorSeen == 0x8000 - 420 && g_floorCode[1] == 0xFA && g_floorCode[6] == 0x7C);
    // The height is read on every call (a resolution change); 600 lines: as in the game.
    height = 600;
    draw(nullptr, 0, 0);
    CHECK(g_floorSeen == 0x8000);
    hooks::Shutdown();
}

// Stand-ins of the minimap's marker pass (hands back the hero's sight it would use) and the party
// getter (party member 0 is the hero).
std::uint8_t* g_fakeHero = nullptr;
int g_minimapSight = 0;
__declspec(noinline) void __fastcall FakeMinimapAgents(void* /*minimap*/, void* /*edx*/, void*, int, int, int*) {
    void* stats = nullptr;
    std::memcpy(&stats, g_fakeHero + ddmod::features::kAgentStatsField, sizeof(stats));
    std::memcpy(&g_minimapSight, static_cast<std::uint8_t*>(stats) + ddmod::features::kStatsSightField,
                sizeof(g_minimapSight));
}
__declspec(noinline) void* __fastcall FakePartyGetter(void* /*party*/, void* /*edx*/, int index) {
    return index == 0 ? g_fakeHero : nullptr;
}

void TestMinimap() {
    using namespace ddmod;
    using features::SightMinimap;
    bool valid = false;
    CHECK(features::ParseSightMinimap("Screen", valid) == SightMinimap::Screen && valid);
    CHECK(features::ParseSightMinimap("ORIGINAL", valid) == SightMinimap::Original && valid);
    CHECK(features::ParseSightMinimap("all", valid) == SightMinimap::Screen && !valid);

    std::uint8_t stats[0x40] = {};
    std::uint8_t hero[0x40] = {};
    std::uint8_t party[0x10] = {};
    std::uint8_t playerObject[0x500] = {};
    std::uint8_t minimap[0x40] = {};
    void* statsPtr = stats;
    void* partyPtr = party;
    void* player = playerObject;
    std::memcpy(hero + features::kAgentStatsField, &statsPtr, sizeof(statsPtr));
    std::memcpy(playerObject + features::kPlayerPartyField, &partyPtr, sizeof(partyPtr));
    g_fakeHero = hero;
    const int sight = 14;
    std::memcpy(stats + features::kStatsSightField, &sight, sizeof(sight));
    const auto current = [&] {
        int value = 0;
        std::memcpy(&value, stats + features::kStatsSightField, sizeof(value));
        return value;
    };
    int width = 2560;
    using PassFn = void(__thiscall*)(void*, void*, int, int, int*);
    PassFn volatile pass = reinterpret_cast<PassFn>(&FakeMinimapAgents);
    int depth = 0;
    CHECK(hooks::Init());
    CHECK(features::InstallMinimapAt(reinterpret_cast<void*>(&FakeMinimapAgents), &player,
                                     reinterpret_cast<void*>(&FakePartyGetter), &width));
    // The pass sees the hero's sight plus the screen's extra tiles; afterwards his own value is back.
    pass(minimap, nullptr, 0, 0, &depth);
    CHECK(g_minimapSight == 14 + features::ExtraSightTiles(2560) && current() == 14);
    // A marker image not loaded: the pass draws nothing, the detour does not touch the hero.
    const int missing = -1;
    std::memcpy(minimap + features::kMinimapMarkerFields[1], &missing, sizeof(missing));
    pass(minimap, nullptr, 0, 0, &depth);
    CHECK(g_minimapSight == 14 && current() == 14);
    std::memset(minimap, 0, sizeof(minimap));
    // No player yet (main menu), and 800 px: as in the game.
    player = nullptr;
    pass(minimap, nullptr, 0, 0, &depth);
    CHECK(g_minimapSight == 14);
    player = playerObject;
    width = 800;
    pass(minimap, nullptr, 0, 0, &depth);
    CHECK(g_minimapSight == 14 && current() == 14);
    hooks::Shutdown();
}

// Stand-in of the renderer's layer object: its method at slot +0xD4 records the reveal size.
int g_revealSize = 0, g_revealX = 0;
__declspec(noinline) void __fastcall FakeRevealMethod(void* /*layer*/, void* /*edx*/, int x, int, int, int, int size) {
    g_revealX = x;
    g_revealSize = size;
}

std::uint8_t* g_fakeGrid = nullptr;
__declspec(noinline) std::uint8_t* __fastcall FakeShroudGrid(void* /*layer*/, void* /*edx*/) { return g_fakeGrid; }

void TestReveal() {
    using namespace ddmod;
    using features::SightReveal;
    bool valid = false;
    CHECK(features::ParseSightReveal("screen", valid) == SightReveal::Screen && valid);
    CHECK(features::ParseSightReveal("Original", valid) == SightReveal::Original && valid);
    CHECK(features::ParseSightReveal("2", valid) == SightReveal::Screen && !valid);
    // Sight 14 at 1440 lines: 33.6 -> 34, an octagon of 17 - 5 = 12 cells (768 px = the light
    // circle's outer 320 px x 2.4); 600 lines and less: as in the game.
    CHECK(features::RevealSize(14, 1440) == 34 && features::RevealSize(12, 1080) == 22);
    CHECK(features::RevealSize(14, 600) == 14 && features::RevealSize(14, 480) == 14);
    const auto code = features::RevealLoadCode(0x12345678);
    CHECK(code[0] == 0xB8 && code[1] == 0x78 && code[4] == 0x12 && code[5] == 0x90);

    // The method load in a copy of the call site is replaced by mov eax,<detour>; the detour hands
    // the scaled size on to the layer's own method.
    static std::uint8_t site[0x60] = {};
    std::memcpy(site + features::kRevealMethodLoadOffset, features::kOriginalRevealLoad.data(),
                features::kOriginalRevealLoad.size());
    int width = 2560, height = 1440;
    CHECK(features::InstallRevealAt(reinterpret_cast<std::uintptr_t>(site), &width, &height, features::RevealHeight::Round));
    CHECK(site[features::kRevealMethodLoadOffset] == 0xB8 && site[features::kRevealMethodLoadOffset + 5] == 0x90);
    std::uint32_t detour = 0;
    std::memcpy(&detour, site + features::kRevealMethodLoadOffset + 1, sizeof(detour));
    void* methods[0x100 / sizeof(void*)] = {};
    methods[features::kRevealMethodSlot / sizeof(void*)] = reinterpret_cast<void*>(&FakeRevealMethod);
    void* layer[1] = {methods};
    using RevealFn = void(__thiscall*)(void*, int, int, int, int, int);
    const auto call = reinterpret_cast<RevealFn>(static_cast<std::uintptr_t>(detour));
    call(layer, 1000, 2000, 0, 0, 14);
    CHECK(g_revealSize == 34 && g_revealX == 1000);
    height = 600;
    call(layer, 1000, 2000, 0, 0, 14);
    CHECK(g_revealSize == 14);
    // Unexpected bytes (patched already, another build): no change.
    CHECK(!features::InstallRevealAt(reinterpret_cast<std::uintptr_t>(site), &width, &height, features::RevealHeight::Round));

    // RevealHeight=edge: the detour clears the octagon itself in the grid the layer hands out -
    // 12 cells across, 10 up and down at 2560x1440 (one cell inside the 720 px half height).
    using features::RevealHeight;
    CHECK(features::ParseRevealHeight("Aspect", valid) == RevealHeight::Aspect && valid);
    CHECK(features::ParseRevealHeight("edge", valid) == RevealHeight::Edge && valid);
    CHECK(features::ParseRevealHeight("ROUND", valid) == RevealHeight::Round && valid);
    CHECK(features::ParseRevealHeight("flat", valid) == RevealHeight::Aspect && !valid);
    const auto edge = features::RevealShapeFor(34, RevealHeight::Edge, 2560, 1440);
    CHECK(edge.across == 12 && edge.band == 5 && edge.rows == 10);
    const auto aspect = features::RevealShapeFor(34, RevealHeight::Aspect, 2560, 1440);
    CHECK(aspect.across == 12 && aspect.rows == 7);
    const auto round = features::RevealShapeFor(34, RevealHeight::Round, 2560, 1440);
    CHECK(round.rows == 12);
    // A portrait screen: aspect and edge never reach farther up and down than sideways.
    CHECK(features::RevealShapeFor(34, RevealHeight::Aspect, 1440, 2560).rows == 12);
    CHECK(features::RevealShapeFor(34, RevealHeight::Edge, 1440, 2560).rows == 12);
    // Up to 600 lines every setting keeps the game's octagon.
    CHECK(features::RevealShapeFor(14, RevealHeight::Edge, 800, 600).rows == 5);
    CHECK(features::RevealShapeFor(14, RevealHeight::Aspect, 800, 600).rows == 5);

    static std::uint8_t grid[features::kShroudColumns * features::kShroudRows];
    std::memset(grid, 0x0F, sizeof(grid));  // dark (runtime value), never cleared
    const auto at = [&](int column, int row) { return grid[row * features::kShroudColumns + column]; };
    // Round shape = the game's: full width within the band, one cell narrower per row beyond it,
    // the band's width at the top row.
    features::RevealCells(grid, 100, 200, round);
    CHECK(at(100, 200) == 0x0E && at(112, 200) == 0x0E && at(113, 200) == 0x0F && at(88, 200) == 0x0E);
    CHECK(at(112, 205) == 0x0E && at(112, 206) == 0x0F && at(111, 206) == 0x0E);
    CHECK(at(105, 188) == 0x0E && at(106, 188) == 0x0F && at(100, 187) == 0x0F && at(100, 212) == 0x0E);
    // A second call lowers the darkness again; cells kept dark (bit 4) and clear cells stay.
    grid[200 * features::kShroudColumns + 101] = 0x00;
    grid[200 * features::kShroudColumns + 102] = 0x1F;  // bit 4 set
    features::RevealCells(grid, 100, 200, round);
    CHECK(at(100, 200) == 0x0D && at(101, 200) == 0x00 && at(102, 200) == 0x1F);
    // Edge: 10 rows up and down, the full width still 12 across.
    std::memset(grid, 0x0F, sizeof(grid));
    features::RevealCells(grid, 100, 200, edge);
    CHECK(at(100, 190) == 0x0E && at(100, 189) == 0x0F && at(100, 210) == 0x0E && at(100, 211) == 0x0F);
    CHECK(at(112, 200) == 0x0E && at(113, 200) == 0x0F);
    // Near the grid's corner nothing is written outside it.
    features::RevealCells(grid, 0, 0, round);
    CHECK(at(0, 0) == 0x0E && at(12, 0) == 0x0E);

    // Through the patched call: the detour asks the layer for the grid and clears there.
    std::memcpy(site + features::kRevealMethodLoadOffset, features::kOriginalRevealLoad.data(),
                features::kOriginalRevealLoad.size());
    CHECK(features::InstallRevealAt(reinterpret_cast<std::uintptr_t>(site), &width, &height, RevealHeight::Edge));
    std::memcpy(&detour, site + features::kRevealMethodLoadOffset + 1, sizeof(detour));
    methods[features::kShroudGridSlot / sizeof(void*)] = reinterpret_cast<void*>(&FakeShroudGrid);
    std::memset(grid, 0x0F, sizeof(grid));
    g_fakeGrid = grid;
    g_revealSize = 0;
    height = 1440;
    const auto edgeCall = reinterpret_cast<RevealFn>(static_cast<std::uintptr_t>(detour));
    edgeCall(layer, 100 * 64 + 10, 200 * 64 + 10, 0, 0, 14);
    CHECK(g_revealSize == 0 && at(100, 190) == 0x0E && at(100, 189) == 0x0F && at(112, 200) == 0x0E);
    // 600 lines: the game's own method again.
    height = 600;
    edgeCall(layer, 100 * 64, 200 * 64, 0, 0, 14);
    CHECK(g_revealSize == 14);
}

// Stand-ins of the talk event call, the player's frame, the click move and the free spot search
// (which hands back the spot one tile left of the person).
int g_talkCalls = 0, g_talkPerson = -1, g_moveCalls = 0, g_moveX = 0, g_moveY = 0, g_frameValue = 0;
__declspec(noinline) void __cdecl FakeTalkRequest(int /*hero*/, int person) {
    ++g_talkCalls;
    g_talkPerson = person;
}
__declspec(noinline) void __fastcall FakePlayerFrame(void* /*player*/, void* /*edx*/, int value) { g_frameValue = value; }
__declspec(noinline) void __fastcall FakeClickMove(void* /*selection*/, void* /*edx*/, int x, int y) {
    ++g_moveCalls;
    g_moveX = x;
    g_moveY = y;
}
__declspec(noinline) int __fastcall FakeFreeSpot(void* /*map*/, void* /*edx*/, int* x, int* /*y*/, int, int, int, int) {
    *x -= 32;
    return 1;
}

void TestTalkDistance() {
    using namespace ddmod;
    bool valid = false;
    CHECK(features::ParseTalkDistance("3", valid) == 3 && valid);
    CHECK(features::ParseTalkDistance("Original", valid) == std::nullopt && valid);
    CHECK(features::ParseTalkDistance("99", valid) == features::kMaxTalkTiles && valid);
    CHECK(features::ParseTalkDistance("0", valid) == 1 && valid);
    CHECK(features::ParseTalkDistance("near", valid) == features::kDefaultTalkTiles && !valid);
    CHECK(features::TalkDistanceText(std::nullopt) == "original" && features::TalkDistanceText(4) == "4");
    CHECK(!features::NeedsApproach(96, 3) && features::NeedsApproach(97, 3));
    CHECK(!features::RunsToTalk(160, 3) && features::RunsToTalk(161, 3));

    // Agent table: hero 0 at the origin, person 1 at 640 px.
    std::uint8_t agents[2][0x300] = {};
    const auto place = [&](int id, int x, int y) {
        std::memcpy(agents[id] + features::kAgentX, &x, sizeof(x));
        std::memcpy(agents[id] + features::kAgentY, &y, sizeof(y));
    };
    const int busy = -1;
    std::memcpy(agents[1] + features::kAgentBusyField, &busy, sizeof(busy));
    void* list[2] = {agents[0], agents[1]};
    std::uint8_t table[0x20] = {};
    void** listPointer = list;
    const int count = 2;
    std::memcpy(table + features::kAgentListField, &listPointer, sizeof(listPointer));
    std::memcpy(table + features::kAgentCountField, &count, sizeof(count));
    void* tablePointer = table;
    std::uint8_t selection[8] = {}, mapObject[8] = {};
    void* map = mapObject;
    std::uint8_t player[0x500] = {};
    void* selectionPointer = selection;
    std::memcpy(player + features::kPlayerSelectionField, &selectionPointer, sizeof(selectionPointer));

    using RequestFn = void(__cdecl*)(int, int);
    using FrameFn = void(__thiscall*)(void*, int);
    RequestFn volatile request = &FakeTalkRequest;
    FrameFn volatile frame = reinterpret_cast<FrameFn>(&FakePlayerFrame);
    CHECK(hooks::Init());
    CHECK(features::InstallTalkDistanceAt(reinterpret_cast<void*>(&FakeTalkRequest), reinterpret_cast<void*>(&FakePlayerFrame),
                                          reinterpret_cast<void*>(&FakeClickMove), reinterpret_cast<void*>(&FakeFreeSpot),
                                          &tablePointer, &map, 3));
    place(1, 640, 0);
    // Before the first frame the player is unknown: the request goes through.
    request(0, 1);
    CHECK(g_talkCalls == 1);
    frame(player, 77);
    // Far: held back; the next frame sends the hero to the free spot next to the person.
    request(0, 1);
    CHECK(g_talkCalls == 1 && g_moveCalls == 0);
    frame(player, 77);
    CHECK(g_moveCalls == 1 && g_moveX == 608 && g_moveY == 0);
    // Still far and walking: no new move, no talk.
    const int steps = 5;
    std::memcpy(agents[0] + features::kAgentMoveSteps, &steps, sizeof(steps));
    place(0, 300, 0);
    frame(player, 77);
    CHECK(g_talkCalls == 1 && g_moveCalls == 1);
    // Arrived within 3 tiles: the request goes to the game.
    place(0, 560, 0);
    frame(player, 77);
    CHECK(g_talkCalls == 2 && g_talkPerson == 1);
    frame(player, 77);
    CHECK(g_talkCalls == 2);
    // Near: at once.
    request(0, 1);
    CHECK(g_talkCalls == 3);
    // A new click drops a held-back request.
    place(0, 0, 0);
    request(0, 1);
    features::OnTalkButtonDown(0, 0, 0);
    place(0, 600, 0);
    frame(player, 77);
    CHECK(g_talkCalls == 3 && g_moveCalls == 1);
    CHECK(g_frameValue == 77);  // the argument arrives
    hooks::Shutdown();
}

// A small model of the game's loading for the item skill fix: one skill worth +1 sight and +5 to
// every resistance, granted and taken away by the recompute like the game does it.
struct FakeItem {
    bool usable;     // durability and requirements with everything worn
    bool putOnAgain; // the re-equip accepts it
};
FakeItem* g_fakeWorn[ddmod::features::kItemSlots] = {};
int g_fakeSkill = 0;  // steps granted by items
std::uint8_t* g_fakeStats = nullptr;

void FakeGrant(int sign) {
    auto values = ddmod::features::ReadBaseStats(g_fakeStats);
    values[0] += sign;
    for (std::size_t i = 1; i < values.size(); ++i) values[i] += 5 * sign;
    ddmod::features::WriteBaseStats(g_fakeStats, values);
    g_fakeSkill += sign;
}
__declspec(noinline) void __fastcall FakeRecompute(void* stats, void* /*edx*/) {
    auto** items = reinterpret_cast<FakeItem**>(static_cast<std::uint8_t*>(stats) + ddmod::features::kSlotItemField);
    auto* notApplied = reinterpret_cast<int*>(static_cast<std::uint8_t*>(stats) + ddmod::features::kSlotNotAppliedField);
    for (std::size_t i = 0; i < ddmod::features::kItemSlots; ++i) {
        const bool usable = !items[i] || items[i]->usable;
        if (usable && notApplied[i]) {
            if (items[i]) FakeGrant(1);
            notApplied[i] = 0;
        } else if (!usable && !notApplied[i]) {
            FakeGrant(-1);
            notApplied[i] = 1;
        }
    }
}
__declspec(noinline) void __fastcall FakeReequip(void* /*agentTable*/, void* /*edx*/) {
    auto** items = reinterpret_cast<FakeItem**>(g_fakeStats + ddmod::features::kSlotItemField);
    auto* notApplied = reinterpret_cast<int*>(g_fakeStats + ddmod::features::kSlotNotAppliedField);
    for (std::size_t i = 0; i < ddmod::features::kItemSlots; ++i) {
        if (!g_fakeWorn[i] || !g_fakeWorn[i]->putOnAgain) continue;
        items[i] = g_fakeWorn[i];
        notApplied[i] = 1;
        FakeRecompute(g_fakeStats, nullptr);
    }
}
__declspec(noinline) void __fastcall FakeFillSlots(void* /*equipment*/, void* /*edx*/) {
    std::memcpy(g_fakeStats + ddmod::features::kSlotItemField, g_fakeWorn, sizeof(g_fakeWorn));
}

void TestItemSkillFix() {
    using namespace ddmod;
    using MethodFn = void(__thiscall*)(void*);
    std::uint8_t stats[0x120] = {}, hero[0x300] = {}, table[0x20] = {}, equipment[0x10] = {};
    g_fakeStats = stats;
    void* vtable[2] = {nullptr, reinterpret_cast<void*>(&FakeRecompute)};
    void* vtablePointer = vtable;
    std::memcpy(stats, &vtablePointer, sizeof(void*));
    void* pointer = stats;
    std::memcpy(hero + features::kAgentStatsField, &pointer, sizeof(pointer));
    pointer = equipment;
    std::memcpy(hero + features::kAgentEquipmentField, &pointer, sizeof(pointer));
    void* agents[1] = {hero};
    void** agentsPointer = agents;
    std::memcpy(table + features::kAgentListField, &agentsPointer, sizeof(agentsPointer));

    MethodFn volatile reequip = reinterpret_cast<MethodFn>(&FakeReequip);
    MethodFn volatile fill = reinterpret_cast<MethodFn>(&FakeFillSlots);
    MethodFn volatile recompute = reinterpret_cast<MethodFn>(&FakeRecompute);
    // One load: the stats loader clears slots and marks, the skills start without the items' share.
    const auto load = [&](const features::BaseStats& saved) {
        std::memset(stats + features::kSlotNotAppliedField, 0, 4 * features::kItemSlots);
        std::memset(stats + features::kSlotItemField, 0, sizeof(void*) * features::kItemSlots);
        g_fakeSkill = 0;
        features::WriteBaseStats(stats, saved);
        reequip(table);
        fill(equipment);
        recompute(stats);
        return features::ReadBaseStats(stats);
    };
    const features::BaseStats with{13, 5, 5, 5, 5}, without{12, 0, 0, 0, 0};
    const int* notApplied = reinterpret_cast<const int*>(stats + features::kSlotNotAppliedField);

    FakeItem bow{true, true};
    g_fakeWorn[3] = &bow;
    CHECK(load(with) != with);  // the bug, without the hooks
    CHECK(hooks::Init());
    CHECK(features::InstallItemSkillFixAt(reinterpret_cast<void*>(&FakeReequip), reinterpret_cast<void*>(&FakeFillSlots)));
    CHECK(load(with) == with && g_fakeSkill == 1 && notApplied[3] == 0);
    CHECK(load(load(with)) == with && g_fakeSkill == 1);
    // A broken item: no skill, its bonus not in the save, nothing taken away.
    FakeItem broken{false, false};
    g_fakeWorn[3] = &broken;
    CHECK(load(without) == without && g_fakeSkill == 0 && notApplied[3] == 1);
    // Repaired: granted once.
    broken.usable = true;
    recompute(stats);
    CHECK(features::ReadBaseStats(stats) == with && g_fakeSkill == 1);
    // Usable only with a later slot's item: refused at first, the skill must be there after the load.
    FakeItem late{true, false};
    g_fakeWorn[3] = &late;
    CHECK(load(with) == with && g_fakeSkill == 1 && notApplied[3] == 0);
    // Nothing worn; and filling the slots outside a load changes nothing.
    g_fakeWorn[3] = nullptr;
    CHECK(load(without) == without && g_fakeSkill == 0);
    g_fakeWorn[3] = &late;
    fill(equipment);
    CHECK(notApplied[3] == 0);
    g_fakeWorn[3] = nullptr;
    hooks::Shutdown();
}

std::vector<std::uint8_t> ReadBytes(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The game's methods that change a skill by an item's points, as they behave: up adds the entry of the new
// step; down adds it too and then takes one off for each of two steps (none below the first).
struct FakeSkill {
    std::uint8_t unused[ddmod::features::kSkillValueField] = {};
    int value = 0;
    int own = 0;  // points the hero has learned
    bool learned = false;
};
static_assert(offsetof(FakeSkill, value) == ddmod::features::kSkillValueField);
std::uint8_t* g_stepStats = nullptr;
const int* g_stepTable = nullptr;       // of the sight skill
const int* g_resistanceTable = nullptr;

void FakeAddBase(bool resistances, int amount) {
    auto values = ddmod::features::ReadBaseStats(g_stepStats);
    if (resistances) {
        for (std::size_t i = 1; i < values.size(); ++i) values[i] += amount;
    } else {
        values[0] += amount;
    }
    ddmod::features::WriteBaseStats(g_stepStats, values);
}
void FakeChangeStep(FakeSkill* skill, int points, bool resistances, const int* table) {
    const int old = skill->value;
    const auto changed = [&](int value) {
        skill->value = std::min(value, 99);
        FakeAddBase(resistances, table[skill->value / 20]);
    };
    if (points > 0) {
        changed(old + points);
    } else if (skill->own <= old + points + 20) {
        if (old + points < 0) {
            skill->learned = false;
            skill->value = 0;
        } else {
            changed(old + points);
        }
    }
    for (int at = old; points < 0 && at >= old + points && at >= 0; at -= 20) {
        FakeAddBase(resistances, -table[(resistances ? at : skill->value) / 20]);
    }
}
__declspec(noinline) void __fastcall FakeSightStep(FakeSkill* skill, void* /*edx*/, int points) {
    FakeChangeStep(skill, points, false, g_stepTable);
}
__declspec(noinline) void __fastcall FakeResistanceStep(FakeSkill* skill, void* /*edx*/, int points) {
    FakeChangeStep(skill, points, true, g_resistanceTable);
}

void TestSkillSteps() {
    using namespace ddmod;
    using StepFn = void(__thiscall*)(void*, int);
    const int elvenSight[] = {2, 4, 8, 10, 12}, antimagic[] = {5, 5, 5, 5, 5};
    g_stepTable = elvenSight;
    g_resistanceTable = antimagic;
    std::uint8_t stats[0x120] = {}, hero[0x300] = {}, view[0x500] = {}, table[0x20] = {};
    g_stepStats = stats;
    void* statsPointer = stats;
    std::memcpy(hero + features::kAgentStatsField, &statsPointer, sizeof(void*));
    void* agents[2] = {nullptr, hero};
    void** agentsPointer = agents;
    std::memcpy(table + features::kAgentListField, &agentsPointer, sizeof(void*));
    int heroNumber = 1;
    int* player = &heroNumber;
    int** playerPointer = &player;
    std::memcpy(view + features::kViewHeroField, &playerPointer, sizeof(void*));
    void* viewPointer = view;
    void* tablePointer = table;

    StepFn volatile sightStep = reinterpret_cast<StepFn>(&FakeSightStep);
    StepFn volatile resistanceStep = reinterpret_cast<StepFn>(&FakeResistanceStep);
    // The hero has learned `level` steps himself; an item is put on and taken off `times`.
    const auto cycle = [&](StepFn step, const int* boosts, bool resistances, int level, int times) {
        FakeSkill skill;
        features::BaseStats start{12, 10, 10, 10, 10};
        features::WriteBaseStats(stats, start);
        skill.own = level * 20;
        skill.learned = level > 0;
        skill.value = level > 0 ? skill.own - 20 : 0;
        for (int i = 0; i < level; ++i) FakeAddBase(resistances, boosts[i]);
        start = features::ReadBaseStats(stats);
        for (int i = 0; i < times; ++i) {
            if (skill.learned) {
                step(&skill, 20);
            } else {  // the game's own way for a skill the hero has not learned
                skill.learned = true;
                FakeAddBase(resistances, boosts[0]);
            }
            CHECK(features::ReadBaseStats(stats) != start);  // the item counts
            step(&skill, -20);
        }
        CHECK(skill.own == level * 20 && skill.learned == (level > 0));
        return features::ReadBaseStats(stats)[resistances ? 1 : 0] - start[resistances ? 1 : 0];
    };

    // The bug, without the hooks: 2 tiles more each time, and less with a skill at the top.
    CHECK(cycle(sightStep, elvenSight, false, 0, 1) == 0 && cycle(sightStep, elvenSight, false, 1, 1) == 2);
    CHECK(cycle(sightStep, elvenSight, false, 2, 1) == 4 && cycle(sightStep, elvenSight, false, 5, 1) == -12);
    CHECK(cycle(resistanceStep, antimagic, true, 3, 1) == 0 && cycle(resistanceStep, antimagic, true, 5, 1) == -5);

    CHECK(hooks::Init());
    const int* sightPointer = elvenSight;
    const int* resistancePointer = antimagic;
    const features::StepMethod methods[] = {
        {reinterpret_cast<void*>(&FakeSightStep), "test sight", false, &viewPointer, &tablePointer, &sightPointer},
        {reinterpret_cast<void*>(&FakeResistanceStep), "test resistance", true, &viewPointer, &tablePointer,
         &resistancePointer}};
    CHECK(features::InstallSkillStepFixAt(methods));
    for (int level = 0; level <= 5; ++level) {
        CHECK(cycle(sightStep, elvenSight, false, level, 3) == 0);
        CHECK(cycle(resistanceStep, antimagic, true, level, 3) == 0);
    }
    // No hero yet: the game's own way.
    agents[1] = nullptr;
    CHECK(cycle(sightStep, elvenSight, false, 1, 1) == 2);
    hooks::Shutdown();

    // In the real EXE each method is found once per table name (patterns only; the names need the loaded image).
    const auto exe = ReadBytes(L"C:\\dev\\rivellon-renewed\\dd-test\\div.exe");
    if (!exe.empty()) {
        CHECK(pattern::FindAll(exe, *pattern::Parse(features::kSightStepPattern)).size() == 2);
        CHECK(pattern::FindAll(exe, *pattern::Parse(features::kResistanceStepPattern)).size() == 1);
    }
}

// A dialog file with the lines the fixes look at, as in the installed game.
struct DialogLine {
    std::uint32_t dialog, node;
    std::vector<std::uint32_t> show, set;
    std::vector<ddmod::game::dialogs::Link> links;  // node numbers within the dialog
    bool enabled = true;
    std::vector<std::uint32_t> hide = {};
};
std::vector<std::uint8_t> BuildDialogs(const std::vector<DialogLine>& lines) {
    using namespace ddmod::game::story;
    Blob file;
    for (int i = 0; i < 3; ++i) Append(file, Number(0));
    Append(file, Number(14));
    for (const std::uint32_t dialog : {16u, 38u, 47u, 50u, 94u, 201u, 51u, 69u, 95u, 148u, 159u, 161u, 4025u, 8006u}) {
        std::uint32_t count = 0;
        Blob body;
        const auto list = [&](const std::vector<std::uint32_t>& ids) {
            Append(body, Number(static_cast<std::uint32_t>(ids.size())));
            for (const std::uint32_t id : ids) Append(body, Number(id));
        };
        for (const DialogLine& line : lines) {
            if (line.dialog != dialog) continue;
            ++count;
            Append(body, Number(dialog << 16 | line.node));
            Append(body, Number(7000 + line.node));
            Append(body, Number(0));
            Append(body, Number(3));  // voice file
            Append(body, {'a', 'b', 'c'});
            Append(body, Number(0));
            Append(body, Number(0));
            list(line.show);
            list(line.hide);
            list(line.set);
            list({});
            for (int i = 0; i < 4; ++i) Append(body, Number(0));
            Append(body, Number(line.enabled ? 1 : 0));
            Append(body, Number(static_cast<std::uint32_t>(line.links.size())));
            for (const auto& link : line.links) {
                Append(body, Number(link.type));
                Append(body, Number(dialog << 16 | link.node));
            }
        }
        Append(file, Number(dialog));
        Append(file, Number(count));
        Append(file, body);
    }
    return file;
}
std::vector<DialogLine> FaultyDialogs() {
    return {{95, 66, {503, 504}, {}, {{3, 67}}},
            {95, 67, {}, {}, {{2, 87}}},
            {95, 87, {}, {}, {{3, 88}}},
            {95, 88, {}, {518}, {{6, 66}}},
            {161, 1, {}, {}, {{3, 5}}},
            {161, 3, {4081}, {}, {{3, 17}, {1, 4}}, false},
            {161, 4, {4081}, {}, {{1, 3}}, false},
            {161, 11, {}, {4081}, {{2, 12}, {6, 1}}},
            {161, 12, {}, {}, {{3, 13}}},
            {161, 13, {}, {}, {{2, 14}, {2, 15}}},
            {161, 14, {}, {82}, {}},
            {161, 16, {}, {}, {{5, 3}, {5, 4}, {1, 3}, {1, 4}}},
            {161, 19, {}, {}, {{6, 1}, {3, 13}, {1, 10}}},
            {148, 19, {}, {104}, {{5, 27}, {1, 27}, {2, 40}}},
            {148, 20, {8441}, {}, {{3, 21}, {1, 27}, {1, 16}, {1, 12}, {1, 10}, {1, 25}, {1, 6}}, true, {357}},
            {148, 34, {}, {357}, {}},
            {148, 40, {8441}, {}, {{3, 32}, {6, 20}}, true, {357}},
            {8006, 2, {8004}, {8005}, {{3, 8}, {3, 4}}},
            {8006, 4, {}, {8329}, {{2, 5}, {1, 3}, {1, 1}, {6, 2}}, true, {8080, 8110}},
            {8006, 5, {}, {8110}, {{3, 6}}},
            {8006, 8, {8110}, {}, {}},
            {159, 3, {}, {6066}, {{2, 28}}},
            {159, 27, {}, {}, {{3, 3}}},
            {159, 37, {}, {}, {{2, 27}}},
            {4025, 10, {503, 504}, {}, {{3, 11}}},
            {4025, 11, {}, {}, {{2, 12}}},
            {4025, 12, {}, {}, {{3, 13}}},
            {4025, 13, {}, {518}, {{6, 10}}},
            {69, 1, {}, {}, {{3, 4}, {1, 12}}, true, {241, 16002}},
            {69, 4, {}, {}, {{2, 6}}},
            {69, 6, {}, {}, {{3, 7}}},
            {69, 7, {}, {241}, {{2, 8}, {2, 25}, {2, 10}, {5, 16}, {1, 16}}},
            {51, 2, {144}, {}, {{3, 6}}, true, {70}},
            {51, 32, {}, {144}, {{6, 31}, {2, 10}, {2, 11}, {1, 2}}},
            {51, 34, {}, {}, {{3, 9}, {3, 37}}},
            {51, 37, {32}, {}, {{6, 34}, {2, 10}, {2, 11}, {1, 2}}},
            {16, 9, {}, {}, {{3, 10}}, false, {238}},
            {16, 26, {}, {}, {{2, 34}}},
            {16, 33, {}, {237}, {{2, 27}, {2, 28}, {2, 29}, {6, 34}}},
            {16, 34, {}, {535}, {{3, 33}}},
            {94, 22, {292}, {}, {{3, 23}}, true, {8058, 8099}},
            {94, 23, {}, {}, {{2, 24}, {1, 2}, {1, 1}, {6, 22}}},
            {94, 24, {}, {}, {{3, 25}}},
            {94, 25, {}, {8058, 8099}, {{2, 26}}},
            {50, 10, {8272}, {}, {{3, 12}}},
            {50, 12, {}, {}, {{2, 13}, {6, 10}, {1, 9}}},
            {50, 13, {}, {}, {{3, 14}}},
            {50, 14, {}, {462, 8366}, {{1, 13}, {2, 16}}},
            {47, 18, {263, 496}, {}, {{3, 19}}},
            {47, 0, {263}, {}, {{3, 19}}, true, {496}},
            {47, 19, {}, {}, {{6, 18}, {2, 22}, {5, 28}, {1, 28}, {6, 0}, {5, 5}}},
            {47, 22, {}, {}, {{3, 23}}},
            {47, 23, {}, {}, {{2, 24}}},
            {47, 24, {}, {}, {{3, 25}}},
            {47, 25, {}, {531}, {}},
            {38, 26, {57}, {8450}, {{3, 27}}, true, {296}},
            {38, 27, {}, {}, {{2, 28}, {6, 26}}},
            {38, 28, {}, {}, {{3, 29}}},
            {38, 29, {}, {}, {{2, 30}, {6, 28}}},
            {38, 30, {}, {}, {{3, 31}}},
            {38, 31, {}, {}, {{2, 32}, {6, 30}}},
            {38, 32, {}, {}, {{3, 33}}},
            {38, 33, {}, {}, {{2, 34}, {5, 60}, {1, 60}, {6, 32}}},
            {38, 34, {}, {}, {{3, 35}}},
            {38, 35, {}, {296}, {{2, 36}, {6, 34}}},
            {201, 24, {57}, {8450}, {{3, 25}}, true, {296}},
            {201, 25, {}, {}, {{2, 26}, {6, 24}}},
            {201, 26, {}, {}, {{3, 27}}},
            {201, 27, {}, {}, {{2, 28}, {6, 26}}},
            {201, 28, {}, {}, {{3, 29}}},
            {201, 29, {}, {}, {{2, 30}, {6, 28}}},
            {201, 30, {}, {}, {{3, 31}}},
            {201, 31, {}, {}, {{2, 32}, {5, 53}, {1, 53}, {6, 30}}},
            {201, 32, {}, {}, {{3, 33}}},
            {201, 33, {}, {296}, {{2, 34}, {6, 32}}}};
}
// The state of a save: the questions 1, 3 and 4 of Zaknadrix, the report to Trevor, the gold for Malachias, and
// events that are set.
std::vector<std::uint8_t> BuildDialogState(bool ask, bool ready, bool notYet, const std::vector<std::uint32_t>& events,
                                           bool report = true, bool gold = true, bool alix = true, bool train = true) {
    using namespace ddmod::game::story;
    Blob file = Number(1);
    Append(file, Number(static_cast<std::uint32_t>(events.size() + 1)));
    Append(file, Number(82 + 1000));  // known, not set
    file.push_back(0);
    for (const std::uint32_t event : events) {
        Append(file, Number(event));
        file.push_back(1);
    }
    Append(file, Number(7));
    const auto line = [&](std::uint32_t node, bool enabled, std::uint32_t dialog = 161) {
        Append(file, Number(dialog << 16 | node));
        Append(file, {0, 1, static_cast<std::uint8_t>(enabled ? 1 : 0)});
    };
    line(1, ask);
    line(3, ready);
    line(4, notYet);
    line(20, report, 148);
    line(2, gold, 8006);
    line(34, alix, 51);
    line(34, train, 16);
    return file;
}
// The state of a save with only the lines that lead to the rewards; `closed` are not offered any more.
constexpr std::pair<std::uint32_t, std::uint32_t> kRewardLines[] = {
    {94, 22},  {38, 26},  {38, 28},  {38, 30},  {38, 32}, {38, 34}, {201, 24},
    {201, 26}, {201, 28}, {201, 30}, {201, 32}, {50, 10}, {47, 18}, {47, 0}};
std::vector<std::uint8_t> BuildRewardState(const std::vector<std::pair<std::uint32_t, std::uint32_t>>& closed,
                                           const std::vector<std::uint32_t>& events) {
    using namespace ddmod::game::story;
    Blob file = Number(1);
    Append(file, Number(static_cast<std::uint32_t>(events.size())));
    for (const std::uint32_t event : events) {
        Append(file, Number(event));
        file.push_back(1);
    }
    Append(file, Number(static_cast<std::uint32_t>(std::size(kRewardLines))));
    for (const auto& [dialog, node] : kRewardLines) {
        Append(file, Number(dialog << 16 | node));
        const bool offered = std::find(closed.begin(), closed.end(), std::pair{dialog, node}) == closed.end();
        Append(file, {0, 1, static_cast<std::uint8_t>(offered ? 1 : 0)});
    }
    return file;
}

void TestDialogEdits() {
    using namespace ddmod::features;
    using namespace ddmod::game::dialogs;
    const auto faulty = BuildDialogs(FaultyDialogs());
    const DialogResult all = FixDialogs(faulty, kAllDialogFixes);
    CHECK(all.readable && all.applied == kAllDialogFixes && all.present == 0 && all.unknown == 0);
    const DialogResult again = FixDialogs(all.data, kAllDialogFixes);
    CHECK(again.readable && again.present == kAllDialogFixes && again.applied == 0 && again.data.empty());
    const auto nodes = ParseDialogs(all.data);
    CHECK(nodes.has_value());
    if (!nodes) return;
    CHECK(nodes->size() == FaultyDialogs().size());
    CHECK(Find(*nodes, NodeId(95, 66))->show.entries == std::vector<std::uint32_t>{504});
    CHECK((Find(*nodes, NodeId(148, 20))->show.entries == std::vector<std::uint32_t>{8441, 104}));
    CHECK(Find(*nodes, NodeId(161, 13))->set.entries == std::vector<std::uint32_t>{4081});
    CHECK(Find(*nodes, NodeId(161, 13))->links.entries.size() == 7 && Find(*nodes, NodeId(161, 11))->set.entries.empty());
    for (const std::uint32_t node : {11u, 19u}) {  // the first question is closed at 13 only
        for (const Link& link : Find(*nodes, NodeId(161, node))->links.entries) CHECK(link.type != kDisable);
    }

    // Malachias: the tale closes the gold for this talk only. Joram: no troubles after the cure. The council.
    CHECK((Find(*nodes, NodeId(8006, 4))->links.entries.back() == Link{kTakeOff, NodeId(8006, 2)}));
    CHECK(Find(*nodes, NodeId(159, 27))->hide.entries == std::vector<std::uint32_t>{33});
    CHECK(Find(*nodes, NodeId(4025, 10))->show.entries == std::vector<std::uint32_t>{504} &&
          Find(*nodes, NodeId(4025, 10))->hide.entries == std::vector<std::uint32_t>{518});

    // Homer's question goes with his own quest only. Alix sets the mark. Mitox' line stays, for a hero without the barrel.
    CHECK((Find(*nodes, NodeId(69, 1))->hide.entries == std::vector<std::uint32_t>{368, 16002, 16003}));
    CHECK(Find(*nodes, NodeId(51, 37))->set.entries == std::vector<std::uint32_t>{144});
    CHECK(Find(*nodes, NodeId(16, 34))->hide.entries == std::vector<std::uint32_t>{237} &&
          (Find(*nodes, NodeId(16, 33))->links.entries.back() == Link{kTakeOff, NodeId(16, 34)}));

    // The rewards: on the way no line closes a question for good any more, only the one that gives does.
    using Closed = std::vector<std::uint32_t>;
    const auto closedBy = [&](std::uint32_t dialog, std::uint32_t node) {
        Closed lines;
        for (const Link& link : Find(*nodes, NodeId(dialog, node))->links.entries) {
            if (link.type == kDisable) lines.push_back(link.node & 0xFFFF);
        }
        return lines;
    };
    const auto takenOffBy = [&](std::uint32_t dialog, std::uint32_t node, std::uint32_t line) {
        const auto& links = Find(*nodes, NodeId(dialog, node))->links.entries;
        return std::find(links.begin(), links.end(), Link{kTakeOff, NodeId(dialog, line)}) != links.end();
    };
    CHECK(closedBy(94, 23).empty() && takenOffBy(94, 23, 22) && takenOffBy(94, 23, 2) && takenOffBy(94, 23, 1));
    for (const auto& [dialog, start] : {std::pair{38u, 26u}, {201u, 24u}}) {
        for (std::uint32_t question = start; question < start + 8; question += 2) {
            CHECK(closedBy(dialog, question + 1).empty() && takenOffBy(dialog, question + 1, question));
        }
        CHECK((closedBy(dialog, start + 9) == Closed{start + 8, start}));
    }
    CHECK(closedBy(50, 12).empty() && takenOffBy(50, 12, 10) && closedBy(50, 14) == Closed{10});
    CHECK(closedBy(47, 19).empty() && takenOffBy(47, 19, 18) && takenOffBy(47, 19, 0) && (closedBy(47, 25) == Closed{18, 0}));
    // Only half corrected.
    for (const auto& [dialog, node, fix] : {std::tuple{38u, 29u, kDialogEleanalessaPicture}, {201u, 27u, kDialogEleanPicture},
                                            {50u, 12u, kDialogGavanarielBow}, {47u, 19u, kDialogFinnGold}}) {
        auto lines = FaultyDialogs();
        for (DialogLine& line : lines) {
            if (line.dialog != dialog || line.node != node) continue;
            for (Link& link : line.links) {
                if (link.type == kDisable) link.type = kTakeOff;
            }
        }
        CHECK(FixDialogs(BuildDialogs(lines), kAllDialogFixes).unknown == fix);
    }

    // Each fix alone; none wanted.
    for (unsigned fix = 1; fix <= kAllDialogFixes; fix <<= 1) {
        const DialogResult one = FixDialogs(faulty, fix);
        CHECK(one.applied == fix && one.unknown == 0 && FixDialogs(one.data, kAllDialogFixes).data == all.data);
    }
    CHECK(FixDialogs(faulty, kDialogMardaneus).applied == kDialogMardaneus);
    CHECK(FixDialogs(FixDialogs(faulty, kDialogMardaneus).data, kAllDialogFixes).data == all.data);
    CHECK(FixDialogs(FixDialogs(faulty, kDialogZaknadrix).data, kAllDialogFixes).data == all.data);
    CHECK(FixDialogs(faulty, 0).data.empty());

    // Patch 1.34 has the first two right; for Trevor it changes only the start of a game, not the dialog.
    auto patch = FaultyDialogs();
    patch[0].show = {504};
    patch[7].set = {};
    patch[9].set = {4081};
    patch[9].links.push_back({6, 1});
    patch[12].links.erase(patch[12].links.begin());
    const DialogResult patched = FixDialogs(BuildDialogs(patch), kAllDialogFixes);
    constexpr unsigned kPatchDialogs = kDialogMardaneus | kDialogZaknadrix;
    CHECK(patched.present == kPatchDialogs && patched.applied == (kAllDialogFixes & ~kPatchDialogs));

    // Any line that says something else: that dialog stays as it is.
    for (std::size_t i = 0; i < FaultyDialogs().size(); ++i) {
        for (int variant = 0; variant < 3; ++variant) {
            auto lines = FaultyDialogs();
            if (variant == 0) lines[i].show.push_back(9999);
            if (variant == 1) lines[i].links.push_back({2, 99});
            if (variant == 2) lines[i].node = 200;
            const unsigned own = lines[i].dialog == 95     ? kDialogMardaneus
                                 : lines[i].dialog == 148  ? kDialogTrevor
                                 : lines[i].dialog == 159  ? kDialogJoram
                                 : lines[i].dialog == 4025 ? kDialogMardaneusCouncil
                                 : lines[i].dialog == 8006 ? kDialogMalachias
                                 : lines[i].dialog == 69   ? kDialogHomer
                                 : lines[i].dialog == 51   ? kDialogAlix
                                 : lines[i].dialog == 16   ? kDialogMitox
                                 : lines[i].dialog == 94   ? kDialogMarcusReward
                                 : lines[i].dialog == 38   ? kDialogEleanalessaPicture
                                 : lines[i].dialog == 201  ? kDialogEleanPicture
                                 : lines[i].dialog == 50   ? kDialogGavanarielBow
                                 : lines[i].dialog == 47   ? kDialogFinnGold
                                                           : kDialogZaknadrix;
            const DialogResult result = FixDialogs(BuildDialogs(lines), kAllDialogFixes);
            CHECK(result.unknown == own && result.applied == (kAllDialogFixes & ~own));
        }
    }
    // Damaged files.
    for (std::size_t length = 0; length < faulty.size(); ++length) {
        if (ParseDialogs(std::span(faulty).first(length))) CHECK(!"a cut off dialog file was accepted");
    }
    for (std::size_t at = 0; at < faulty.size(); ++at) {
        auto damaged = faulty;
        damaged[at] ^= 0xFF;
        const DialogResult result = FixDialogs(damaged, kAllDialogFixes);
        if (!result.data.empty() && !ParseDialogs(result.data)) CHECK(!"a broken result");
    }

    // A running game: stuck without the mark (two ways), stuck with it, and some that are not stuck.
    const auto enabled = [](const std::vector<std::uint8_t>& data) {
        const auto state = ParseState(data);
        std::string text;
        for (const std::uint32_t node : {1u, 3u, 4u}) text += state && state->Find(NodeId(161, node))->enabled ? '1' : '0';
        return text;
    };
    CHECK(enabled(FixDialogState(BuildDialogState(false, false, false, {}), kAllDialogFixes).data) == "100");
    CHECK(enabled(FixDialogState(BuildDialogState(false, true, true, {}), kAllDialogFixes).data) == "111");
    CHECK(enabled(FixDialogState(BuildDialogState(false, false, false, {4081}), kAllDialogFixes).data) == "011");
    CHECK(FixDialogState(BuildDialogState(true, false, false, {}), kAllDialogFixes).data.empty());
    CHECK(FixDialogState(BuildDialogState(false, true, true, {4081}), kAllDialogFixes).data.empty());
    CHECK(FixDialogState(BuildDialogState(false, false, false, {4081, 82}), kAllDialogFixes).data.empty());
    CHECK(FixDialogState(BuildDialogState(false, false, false, {}), kDialogMardaneus).data.empty());
    // Trevor: the report is closed and the reward not paid - opened; paid, open already or not wanted - left alone.
    const auto report = [](const std::vector<std::uint8_t>& data) {
        const auto state = ParseState(data);
        return state && state->Find(NodeId(148, 20))->enabled;
    };
    for (const std::vector<std::uint32_t>& events : {std::vector<std::uint32_t>{}, {8441}, {104}, {8441, 104}}) {
        const auto closed = BuildDialogState(true, false, false, events, false);
        const DialogResult result = FixDialogState(closed, kAllDialogFixes);
        CHECK(result.applied == kDialogTrevor && report(result.data) && enabled(result.data) == "100");
        CHECK(FixDialogState(result.data, kAllDialogFixes).data.empty());
        CHECK(FixDialogState(closed, kAllDialogFixes & ~kDialogTrevor).data.empty());
        CHECK(FixDialogState(BuildDialogState(true, false, false, events, true), kAllDialogFixes).data.empty());
    }
    CHECK(FixDialogState(BuildDialogState(true, false, false, {8441, 104, 357}, false), kAllDialogFixes).data.empty());
    const DialogResult both = FixDialogState(BuildDialogState(false, false, false, {}, false), kAllDialogFixes);
    CHECK(both.applied == (kDialogZaknadrix | kDialogTrevor) && report(both.data) && enabled(both.data) == "100");
    // Malachias: opened again only for a hero who has heard the tale.
    const auto told = BuildDialogState(true, false, false, {8329}, true, false);
    const DialogResult gold = FixDialogState(told, kAllDialogFixes);
    const auto opened = ParseState(gold.data);
    CHECK(gold.applied == kDialogMalachias && opened && opened->Find(NodeId(8006, 2))->enabled);
    CHECK(enabled(gold.data) == "100" && FixDialogState(gold.data, kAllDialogFixes).data.empty());
    CHECK(FixDialogState(told, kAllDialogFixes & ~kDialogMalachias).data.empty());
    CHECK(FixDialogState(BuildDialogState(true, false, false, {}, true, false), kAllDialogFixes).data.empty());
    CHECK(FixDialogState(BuildDialogState(true, false, false, {8329}), kAllDialogFixes).data.empty());
    // Alix: opened only if the healers have left, the mark is missing and the mission is not taken. Mitox: until the
    // supply train is destroyed.
    const auto closedLine = [&](const std::vector<std::uint32_t>& events, bool alix, bool train) {
        return FixDialogState(BuildDialogState(true, false, false, events, true, true, alix, train), kAllDialogFixes);
    };
    const auto isOpen = [](const DialogResult& result, std::uint32_t dialog) {
        const auto state = ParseState(result.data);
        return state && state->Find(NodeId(dialog, 34))->enabled;
    };
    CHECK(closedLine({32}, false, true).applied == kDialogAlix && isOpen(closedLine({32}, false, true), 51));
    for (const std::vector<std::uint32_t>& events : {std::vector<std::uint32_t>{}, {32, 144}, {32, 70}}) {
        CHECK(closedLine(events, false, true).data.empty());
    }
    CHECK(closedLine({32}, true, true).data.empty());
    CHECK(closedLine({535}, true, false).applied == kDialogMitox && isOpen(closedLine({535}, true, false), 16));
    CHECK(closedLine({535, 238}, true, false).data.empty());
    // The rewards: every closed question on the way is opened, unless the reward was given (or its fix is not wanted).
    using Lines = std::vector<std::pair<std::uint32_t, std::uint32_t>>;
    const struct {
        unsigned fix;
        Lines closed;
        std::vector<std::uint32_t> given;
    } missed[] = {{kDialogMarcusReward, {{94, 22}}, {8058, 8099}},
                  {kDialogEleanalessaPicture, {{38, 26}, {38, 28}, {38, 30}, {38, 32}, {38, 34}}, {296, 112, 111, 297, 295}},
                  {kDialogEleanPicture, {{201, 24}, {201, 26}, {201, 28}, {201, 30}, {201, 32}}, {296, 112, 111, 297, 295}},
                  {kDialogGavanarielBow, {{50, 10}}, {8366}},
                  {kDialogFinnGold, {{47, 18}, {47, 0}}, {531}}};
    CHECK(FixDialogState(BuildRewardState({}, {292, 57, 8272, 263}), kAllDialogFixes).data.empty());
    for (const auto& [fix, closed, given] : missed) {
        for (std::size_t count = 1; count <= closed.size(); ++count) {
            const Lines some(closed.begin(), closed.begin() + static_cast<std::ptrdiff_t>(count));
            const auto state = BuildRewardState(some, {292, 57, 8272, 263, 8450});
            const DialogResult result = FixDialogState(state, kAllDialogFixes);
            CHECK(result.applied == fix && result.data == BuildRewardState({}, {292, 57, 8272, 263, 8450}));
            CHECK(FixDialogState(state, kAllDialogFixes & ~fix).data.empty());
            for (const std::uint32_t event : given) {
                CHECK(FixDialogState(BuildRewardState(some, {event}), kAllDialogFixes).data.empty());
            }
        }
    }
    auto cut = BuildDialogState(false, false, false, {});
    cut.pop_back();
    CHECK(!FixDialogState(cut, kAllDialogFixes).readable);
}

// The game's two functions; they open their file through this program's import, as DivDialogSystem.dll does.
std::vector<std::uint8_t> g_fakeDialogData;
std::vector<std::string> g_fakeDialogPaths;
bool g_fakeDialogIgnoresFile = false, g_fakeDialogThrows = false;
std::vector<std::uint8_t> OpenLikeTheGame(const char* path) {
    std::vector<std::uint8_t> data;
    const HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return data;
    data.resize(GetFileSize(file, nullptr));
    DWORD read = 0;
    if (!ReadFile(file, data.data(), static_cast<DWORD>(data.size()), &read, nullptr)) data.clear();
    CloseHandle(file);
    return data;
}
__declspec(noinline) void __fastcall FakeDialogRead(void* /*self*/, void* /*edx*/, const char* folder, void* callback) {
    CHECK(callback == &g_fakeDialogData);
    if (g_fakeDialogIgnoresFile) return;
    g_fakeDialogData = OpenLikeTheGame((std::string(folder) + "\\dialogs.div").c_str());
    CHECK(OpenLikeTheGame((std::string(folder) + "\\dialogtxt.dat").c_str()).size() == 1);  // other files are not touched
    if (g_fakeDialogThrows) throw 1;
}
__declspec(noinline) bool __fastcall FakeDialogState(void* /*self*/, void* /*edx*/, const char* path) {
    g_fakeDialogPaths.emplace_back(path);
    g_fakeDialogData = ReadBytes(path);
    return !g_fakeDialogData.empty();
}

void TestDialogLoad() {
    using namespace ddmod;
    namespace fs = std::filesystem;
    using ReadFn = void(__thiscall*)(void*, const char*, void*);
    using StateFn = bool(__thiscall*)(void*, const char*);
    ReadFn volatile read = reinterpret_cast<ReadFn>(&FakeDialogRead);
    StateFn volatile load = reinterpret_cast<StateFn>(&FakeDialogState);
    const fs::path dir = fs::temp_directory_path() / std::format("ddmod_dialogs_{}", GetCurrentProcessId());
    fs::create_directories(dir);
    const auto write = [&](const char* name, const std::vector<std::uint8_t>& data) {
        std::ofstream(dir / name, std::ios::binary)
            .write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
        return (dir / name).string();
    };
    const auto faulty = BuildDialogs(FaultyDialogs());
    const std::string file = write("dialogs.div", faulty);
    write("dialogtxt.dat", {1});
    const std::string stuck = write("stuck.000", BuildDialogState(false, false, false, {}));
    const std::string free = write("free.000", BuildDialogState(true, false, false, {}));

    CHECK(hooks::Init());
    CHECK(features::InstallDialogFixesAt(GetModuleHandleW(nullptr), reinterpret_cast<void*>(&FakeDialogRead),
                                         reinterpret_cast<void*>(&FakeDialogState), features::kAllDialogFixes));
    int self = 0;
    read(&self, dir.string().c_str(), &g_fakeDialogData);
    CHECK(features::FixDialogs(g_fakeDialogData, features::kAllDialogFixes).present == features::kAllDialogFixes);
    CHECK(ReadBytes(file) == faulty && OpenLikeTheGame(file.c_str()) == faulty);  // only while the game reads them
    g_fakeDialogPaths.clear();
    CHECK(load(&self, stuck.c_str()) && g_fakeDialogPaths.size() == 1 && g_fakeDialogPaths[0] != stuck);
    CHECK(!fs::exists(g_fakeDialogPaths[0]) && g_fakeDialogData != ReadBytes(stuck));
    g_fakeDialogPaths.clear();
    CHECK(load(&self, free.c_str()) && g_fakeDialogPaths.size() == 1 && g_fakeDialogPaths[0] == free);
    CHECK(!load(&self, (dir / "missing.000").string().c_str()));

    // Lines of a save are opened only for fixes the dialogs in memory have.
    const auto opens = [&] {
        g_fakeDialogPaths.clear();
        CHECK(load(&self, stuck.c_str()) && g_fakeDialogPaths.size() == 1);
        return g_fakeDialogPaths[0] != stuck;
    };
    CHECK(opens());
    write("dialogs.div", {1, 2, 3});  // not readable for the mod
    read(&self, dir.string().c_str(), &g_fakeDialogData);
    CHECK(!opens());
    write("dialogs.div", features::FixDialogs(faulty, features::kAllDialogFixes).data);  // right already
    read(&self, dir.string().c_str(), &g_fakeDialogData);
    CHECK(opens());
    write("dialogs.div", faulty);
    g_fakeDialogIgnoresFile = true;  // the corrected copy is not opened
    read(&self, dir.string().c_str(), &g_fakeDialogData);
    CHECK(!opens());
    // The game's reading ends with an exception: the copy is no longer offered, and no fix counts.
    g_fakeDialogIgnoresFile = false;
    g_fakeDialogThrows = true;
    bool thrown = false;
    try {
        read(&self, dir.string().c_str(), &g_fakeDialogData);
    } catch (int) {
        thrown = true;
    }
    g_fakeDialogThrows = false;
    CHECK(thrown && OpenLikeTheGame(file.c_str()) == faulty && !opens());
    hooks::Shutdown();
    fs::remove_all(dir);

    // The game's own files, where working copies are present (never in the repo).
    int checked = 0;
    for (const auto& entry : {std::pair{L"dd-test\\localizations\\german\\male", false},
                              std::pair{L"dd-test\\localizations\\german\\female", false},
                              std::pair{L"dd-test-en\\localizations\\english", false},
                              std::pair{L"dd-test-fr\\localizations\\French\\Male", false},
                              std::pair{L"dd-test-134\\localizations\\german\\dlg.v2\\Male", true}}) {
        const auto data = ReadBytes(fs::path(L"C:\\dev\\rivellon-renewed") / entry.first / L"dialogs.div");
        if (data.empty()) continue;
        ++checked;
        const features::DialogResult result = features::FixDialogs(data, features::kAllDialogFixes);
        const unsigned right = entry.second ? features::kDialogMardaneus | features::kDialogZaknadrix : 0u;
        CHECK(result.unknown == 0 && result.present == right && result.applied == (features::kAllDialogFixes & ~right));
    }
    if (!checked) std::printf("note: no working copy - dialog fixes not checked against dialogs.div\n");
}

// A small model of the game's animation for the death animation fix: the start leaves the clock of
// the last step unset, a step of a stunned agent adds the time since then to the time standing still.
struct FakeAnimation {
    std::uint32_t unused[4];
    std::uint32_t lastStep;  // +0x10
    std::uint32_t standing;  // +0x14
    void* agent;             // +0x18
    std::uint32_t agentId;   // +0x1C
    const std::uint32_t* clock;  // +0x20
    std::uint32_t startedAt;     // the game keeps it in the animation's parts
};
static_assert(offsetof(FakeAnimation, lastStep) == ddmod::features::kAnimationLastStepField);

__declspec(noinline) std::uintptr_t __fastcall FakeAnimationStart(FakeAnimation* animation, void* /*edx*/, void* agent,
                                                                  const std::uint32_t* clock) {
    animation->standing = 0;
    animation->agent = agent;
    animation->clock = clock;
    animation->startedAt = *clock;
    return 0x1234;
}
// The animation's own time after the step.
std::uint32_t FakeAnimationStep(FakeAnimation& animation, bool stunned) {
    if (stunned) animation.standing += *animation.clock - animation.lastStep;
    animation.lastStep = *animation.clock;
    return *animation.clock - animation.standing - animation.startedAt;
}

int g_fakeBadArguments = 0;
void __cdecl FakeBadArgument() { ++g_fakeBadArguments; }

void TestPatchedSavesFix() {
    using namespace ddmod;
    // Two functions built like the two places in the game: the game's own jump (not taken here, as for
    // a bonus that is not marked), then the call for a missing first name. They return 1 if the code
    // behind the call runs and 2 at the next bonus.
    auto* code = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    CHECK(code != nullptr);
    if (!code) return;
    std::memset(code, 0x90, 4096);
    std::uint8_t* starts[2] = {code + 16, code + 1024};
    const std::int32_t ownJumps[2] = {0xA4, 0x121};
    for (int i = 0; i < 2; ++i) {
        std::uint8_t* at = starts[i];
        const std::uint8_t notZero[] = {0x33, 0xC0, 0x40};  // xor eax,eax; inc eax
        std::memcpy(at - sizeof(notZero), notZero, sizeof(notZero));
        at[0] = 0x0F;
        at[1] = 0x84;
        std::memcpy(at + 2, &ownJumps[i], 4);
        std::uint8_t* call = at + features::kNoFirstNameCallOffset;
        const std::uintptr_t relative =
            reinterpret_cast<std::uintptr_t>(&FakeBadArgument) - reinterpret_cast<std::uintptr_t>(call + 5);
        call[0] = 0xE8;
        std::memcpy(call + 1, &relative, 4);
        const std::uint8_t one[] = {0xB8, 1, 0, 0, 0, 0xC3}, two[] = {0xB8, 2, 0, 0, 0, 0xC3};  // mov eax,n; ret
        std::memcpy(call + 5, one, sizeof(one));
        std::memset(call + 11, 0xC3, at + 6 + ownJumps[i] - (call + 11));  // ret: a jump that ends short returns 1
        std::memcpy(at + 6 + ownJumps[i], two, sizeof(two));
    }
    FlushInstructionCache(GetCurrentProcess(), code, 4096);
    using Fn = int(__cdecl*)();
    Fn volatile run[2] = {reinterpret_cast<Fn>(starts[0] - 3), reinterpret_cast<Fn>(starts[1] - 3)};
    // The bug, without the fix.
    CHECK(run[0]() == 1 && run[1]() == 1 && g_fakeBadArguments == 2);
    const auto count = reinterpret_cast<std::uintptr_t>(starts[0]), write = reinterpret_cast<std::uintptr_t>(starts[1]);
    // Other code at one of the places: nothing changes at either.
    const std::vector<std::uint8_t> before(code, code + 4096);
    CHECK(!features::InstallPatchedSavesFixAt(count, write + 1));
    CHECK(!features::InstallPatchedSavesFixAt(count + 1, write));
    CHECK(!features::InstallPatchedSavesFixAt(count, 0));
    CHECK(std::memcmp(before.data(), code, before.size()) == 0);
    // With it: on to the next bonus.
    CHECK(features::InstallPatchedSavesFixAt(count, write));
    CHECK(run[0]() == 2 && run[1]() == 2 && g_fakeBadArguments == 2);
    CHECK(!features::InstallPatchedSavesFixAt(count, write));  // no call left
    VirtualFree(code, 0, MEM_RELEASE);
}

void TestDeathAnimationFix() {
    using namespace ddmod;
    using StartFn = std::uintptr_t(__thiscall*)(FakeAnimation*, void*, const std::uint32_t*);
    StartFn volatile start = reinterpret_cast<StartFn>(&FakeAnimationStart);
    std::uint32_t clock = 0;
    int agent = 0;
    // Ticks from the start until the animation reaches `due`; 0 if it does not within 1000 ticks.
    const auto ticksUntil = [&](std::uint32_t leftover, std::uint32_t stunTicks, std::uint32_t due) -> std::uint32_t {
        FakeAnimation animation{};
        animation.lastStep = leftover;
        clock = 5800;
        CHECK(start(&animation, &agent, &clock) == 0x1234);
        CHECK(animation.agent == &agent && animation.clock == &clock);
        for (std::uint32_t tick = 0; tick < 1000; ++tick, ++clock) {
            const bool stunned = tick < stunTicks;
            if (FakeAnimationStep(animation, stunned) == due && !stunned) return tick;
        }
        return 0;
    };
    // The bug, without the hook: leftover memory of any kind delays or misses the tick.
    CHECK(ticksUntil(0, 20, 14) == 0);
    CHECK(ticksUntil(0xCDCDCDCD, 20, 14) == 0);
    CHECK(ticksUntil(5600, 20, 14) > 200);
    CHECK(hooks::Init());
    CHECK(features::InstallDeathAnimationFixAt(reinterpret_cast<void*>(&FakeAnimationStart)));
    // With it: the stun's time later (its last step is at tick 19), whatever the memory held.
    for (const std::uint32_t leftover : {0u, 5600u, 5800u, 9000u, 0xCDCDCDCDu}) {
        CHECK(ticksUntil(leftover, 20, 14) == 19 + 14);
        CHECK(ticksUntil(leftover, 20, 1) == 19 + 1);
        CHECK(ticksUntil(leftover, 0, 14) == 14);
    }
    hooks::Shutdown();
}

// The game's side of the skill damage: skills by id, tables by name, a "random" number, a weapon's kind.
struct FakeDamageSkill {
    int id = 0;
    std::uint8_t bytes[0x24]{};
};
FakeDamageSkill g_damageSkills[4];
int g_damageRandom = 0;
int g_accuracy[5] = {4, 8, 12, 16, 20}, g_accuracyRandom[5] = {6, 12, 18, 24, 30};
int g_boltDamage[5] = {10, 15, 20, 25, 30}, g_boltRandom[5] = {30, 35, 40, 45, 50};
int g_bashFixed[5] = {5, 10, 15, 20, 25}, g_bashRandom[5] = {10, 15, 20, 25, 30};
void* __fastcall FakeFindSkill(void*, void*, int id) {
    for (FakeDamageSkill& skill : g_damageSkills) {
        if (skill.id == id) return skill.bytes;
    }
    return nullptr;
}
int* __fastcall FakeFindTable(void*, void*, const char* name, int*) {
    const std::string_view table(name);
    if (table == "AccuracyDamageBoost") return g_accuracy;
    if (table == "AccuracyRandomDamageBoost") return g_accuracyRandom;
    if (table == "CrossbowExtraDamage") return g_boltDamage;
    if (table == "CrossbowExtraRandomDamage") return g_boltRandom;
    if (table == "ShieldBashRandomDamage") return g_bashRandom;
    return nullptr;
}
int __cdecl FakeDamageRandom() { return g_damageRandom; }
int __fastcall FakeWeaponKind(void*, void*, const int* item) { return *item; }
// The game's shot: 50 from the bow, and the first step of True Shot if the shooter has it.
int g_shotBonus = 0;
__declspec(noinline) void __fastcall FakeShotDamage(void*, void*, int* damage) { *damage = 50 + g_shotBonus; }

void TestSkillDamage() {
    using namespace ddmod;
    CHECK(features::StepEntry(g_accuracy, 0) == 4 && features::StepEntry(g_accuracy, 19) == 4);
    CHECK(features::StepEntry(g_accuracy, 20) == 8 && features::StepEntry(g_accuracy, 99) == 20);
    CHECK(features::StepEntry(g_accuracy, 120) == 20);

    // The party: the hero (agent 7), a summoned creature (9), a member without skills (11).
    std::uint8_t entries[3 * features::kPartyEntrySize]{};
    const int agents[] = {7, 9, 11};
    for (int i = 0; i < 3; ++i) std::memcpy(entries + i * features::kPartyEntrySize, &agents[i], sizeof(int));
    entries[2 * features::kPartyEntrySize + 4] = 0x08;
    struct { const void* entries; int count; } party{entries, 3};
    std::vector<std::uint8_t> view(features::kViewPartyField + sizeof(void*));
    const void* partyPointer = &party;
    std::memcpy(view.data() + features::kViewPartyField, &partyPointer, sizeof(partyPointer));
    CHECK(features::PartyPlace(view.data(), 7) == 0 && features::PartyPlace(view.data(), 9) == 1);
    CHECK(features::PartyPlace(view.data(), 11) == -1 && features::PartyPlace(view.data(), 12) == -1);

    const auto learn = [](int slot, int id, int points) {
        g_damageSkills[slot].id = id;
        std::memcpy(g_damageSkills[slot].bytes + features::kSkillPointsField, &points, sizeof(points));
    };
    int manager = 0;
    void* managerPointer = &manager;
    void* viewPointer = view.data();
    const int summonShares[5] = {20, 40, 60, 80, 100};
    const int* sharesPointer = summonShares;
    features::SkillGame game{&managerPointer, &viewPointer, &manager, &sharesPointer,
                             reinterpret_cast<void*>(&FakeFindSkill), reinterpret_cast<void*>(&FakeFindTable),
                             reinterpret_cast<void*>(&FakeDamageRandom), reinterpret_cast<void*>(&FakeWeaponKind)};
    int bow = 0x4D, crossbow = features::kCrossbowKind;
    std::vector<std::uint8_t> stats(0x100);
    using ShotFn = void(__fastcall*)(void*, void*, int*);
    ShotFn volatile shoot = &FakeShotDamage;
    const auto shot = [&](int agent, const int* weapon) {
        std::memcpy(stats.data() + features::kStatsAgentField, &agent, sizeof(agent));
        std::memcpy(stats.data() + features::kStatsWeaponField, &weapon, sizeof(weapon));
        int damage = 0;
        shoot(stats.data(), nullptr, &damage);
        return damage;
    };
    CHECK(hooks::Init());
    CHECK(features::InstallShotSkillsAt(reinterpret_cast<void*>(&FakeShotDamage), game, true, true));
    g_damageRandom = 1005;
    CHECK(shot(7, &bow) == 50);  // nothing learned
    learn(0, features::kTrueShotSkill, 60);  // step 4: 16 + 1005 % 24
    g_shotBonus = 4;
    CHECK(shot(7, &bow) == 50 + 16 + 21);
    CHECK(shot(7, &crossbow) == 50 + 16 + 21);  // crossbow not learned
    CHECK(shot(12, &bow) == 54);                // a stranger
    CHECK(shot(11, &bow) == 54);                // a member without skills
    learn(1, features::kCrossbowSkill, 20);  // step 2: 15 + 1005 % 35
    CHECK(shot(7, &bow) == 50 + 16 + 21);
    CHECK(shot(7, &crossbow) == 50 + 16 + 21 + 15 + 25);
    CHECK(shot(7, nullptr) == 50 + 16 + 21);
    learn(2, features::kSummonSkill, 40);  // a summoned creature has 60 % of the hero's skill
    g_shotBonus = 4 * 60 / 100;
    CHECK(shot(9, &crossbow) == 50 + (16 + 21) * 60 / 100);
    hooks::Shutdown();
    g_shotBonus = 4;
    CHECK(hooks::Init());
    CHECK(features::InstallShotSkillsAt(reinterpret_cast<void*>(&FakeShotDamage), game, false, true));
    CHECK(shot(7, &crossbow) == 54 + 15 + 25);  // TrueShot=0
    hooks::Shutdown();
    CHECK(hooks::Init());
    CHECK(features::InstallShotSkillsAt(reinterpret_cast<void*>(&FakeShotDamage), game, true, false));
    CHECK(shot(7, &crossbow) == 50 + 16 + 21);  // CrossbowExpertise=0
    hooks::Shutdown();
    for (FakeDamageSkill& skill : g_damageSkills) skill.id = 0;

    auto* code = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    CHECK(code != nullptr);
    if (!code) return;
    // Lightning: only the fifth argument changes, and only where the expected code stands.
    const std::uint8_t hit[] = {0x8B, 0x4E, 0x70, 0x8B, 0x57, 0x70, 0x55, 0x55, 0x50, 0x6A, 0x1A};
    std::memcpy(code, hit, sizeof(hit));
    CHECK(features::InstallLightningAt(reinterpret_cast<std::uintptr_t>(code)));
    CHECK(code[6] == 0x55 && code[7] == 0x57 && code[8] == 0x50);
    CHECK(!features::InstallLightningAt(reinterpret_cast<std::uintptr_t>(code)));

    // Shield bash: a function with the game's stack slot for the damage: int f(int step * 4) returns 100 + bash.
    std::memset(code, 0x90, 4096);
    const std::uint8_t head[] = {0x56, 0x8B, 0x74, 0x24, 0x08, 0x83, 0xEC, 0x50,  // push esi; mov esi,[esp+8]; sub esp,50
                                 0xC7, 0x44, 0x24, 0x4C, 100, 0, 0, 0};           // mov [esp+4C],100
    std::memcpy(code, head, sizeof(head));
    std::uint8_t* add = code + sizeof(head) + 32;
    std::uint8_t* bash = add - features::kShieldBashAddOffset;
    const int* fixedPointer = g_bashFixed;
    const void* fixedOperand = &fixedPointer;
    const std::uint8_t load[] = {0x8B, 0x0D, 0, 0, 0, 0, 0x8B, 0x14, 0x0E, 0x01, 0x54, 0x24, 0x4C};
    std::memcpy(add, load, sizeof(load));
    std::memcpy(bash + features::kShieldBashTableOperand, &fixedOperand, sizeof(fixedOperand));
    const std::uint8_t tail[] = {0x8B, 0x44, 0x24, 0x4C, 0x83, 0xC4, 0x50, 0x5E, 0xC3};
    std::memcpy(add + sizeof(load), tail, sizeof(tail));
    FlushInstructionCache(GetCurrentProcess(), code, 4096);
    using BashFn = int(__cdecl*)(int);
    BashFn volatile strike = reinterpret_cast<BashFn>(code);
    CHECK(strike(8) == 100 + 15);  // the game: only the fixed part
    CHECK(features::InstallShieldBashAt(reinterpret_cast<std::uintptr_t>(bash), game));
    g_damageRandom = 7;
    CHECK(strike(8) == 100 + 15 + 7 && strike(0) == 100 + 5 + 7);
    g_damageRandom = 29;
    CHECK(strike(16) == 100 + 25 + 29 && strike(0) == 100 + 5 + 9);

    // Thrown spear: the second condition's jump goes, the first stays.
    const std::uint8_t spear[] = {0xB8, 0x64, 0, 0, 0, 0x89, 0x44, 0x24, 0x2C, 0xF6, 0x83, 0x20, 0x02, 0, 0, 0x40,
                                  0x74, 0x17, 0x83, 0x7B, 0x28, 0, 0x74, 0x11, 0x8B};
    std::memcpy(code, spear, sizeof(spear));
    CHECK(features::InstallSpearDamageAt(reinterpret_cast<std::uintptr_t>(code)));
    CHECK(code[16] == 0x74 && code[21] == 0 && code[22] == 0x90 && code[23] == 0x90 && code[24] == 0x8B);
    VirtualFree(code, 0, MEM_RELEASE);
}

// The game's side of the spells with step tables: a tick that acts when its delay runs out, and agents.
int g_banishFixed[5] = {20, 24, 30, 34, 40}, g_banishRandom[5] = {40, 50, 60, 80, 90};
int g_deathFixed[5] = {100, 110, 120, 130, 140}, g_deathRandom[5] = {110, 120, 130, 140, 150};
int g_shadowsRate[5] = {5, 4, 3, 2, 1};
int g_scorpionTable[5] = {100, 200, 300, 400, 500};
const int* g_banishPointer = g_banishFixed;
int g_banishDone = 0, g_deathTicks = 0;
int g_enemyPair[2] = {-1, -1};  // alignments that are enemies, in both directions
__declspec(noinline) int* __fastcall FakeSpellTable(void*, void*, const char* name, int*) {
    const std::string_view table(name);
    if (table == "BanishRandomDamage") return g_banishRandom;
    if (table == "DivineDeathDamage") return g_deathFixed;
    if (table == "DivineDeathRandomDamage") return g_deathRandom;
    if (table == "HideInShadowsRate") return g_shadowsRate;
    if (_stricmp(name, "ScorpionHitpoints") == 0) return g_scorpionTable;
    return nullptr;
}
struct FakeSpellAgent {
    std::uint8_t bytes[0x660]{};
    int damage = 0, attacker = -1, kind = 0;
    template <typename T>
    void Set(std::size_t at, T value) { std::memcpy(bytes + at, &value, sizeof(value)); }
    template <typename T>
    T Get(std::size_t at) const { T value{}; std::memcpy(&value, bytes + at, sizeof(value)); return value; }
};
static_assert(offsetof(FakeSpellAgent, bytes) == 0);
FakeSpellAgent g_spellAgents[6];
void* g_spellAgentList[8]{};
struct { int before[3]; void** agents; int count, firstNameless; } g_spellTable{{}, g_spellAgentList, 7, 3};
void* g_spellTablePointer = &g_spellTable;
struct FakeSpell { void* caster; int targets; void* target; void* data; } g_spell{};
bool SpellActs() {
    auto* data = static_cast<int*>(g_spell.data);
    return data[0x40 / 4] != 0 && --data[0x40 / 4] == 0;
}
__declspec(noinline) int __cdecl FakeBanishTick(void*) {
    if (SpellActs()) g_banishDone = g_banishPointer[static_cast<int*>(g_spell.data)[0x14 / 4] / 20];
    return 0;
}
__declspec(noinline) int __cdecl FakeDeathTick(void*) {
    ++g_deathTicks;
    if (SpellActs()) g_spellAgents[4].Set<std::uint32_t>(0x220, 0x80);  // number 4 does not resist
    return 0;
}
void __fastcall FakeAgentDamage(FakeSpellAgent* agent, void*, FakeSpellAgent* attacker, int damage, int kind, int, int) {
    agent->damage += damage;
    agent->attacker = static_cast<int>(attacker - g_spellAgents);
    agent->kind = kind;
}
int __fastcall FakeEnemyTest(void*, void*, const int* one, const int* other) {
    return *one == g_enemyPair[0] && *other == g_enemyPair[1];
}
int g_staminaCost = 5;
__declspec(noinline) void __fastcall FakeStamina(FakeSpellAgent* agent, void*) {
    const int left = agent->Get<int>(0x354);
    if (left < g_staminaCost) {
        agent->Set<int>(0x354, 0);
        agent->Set<std::uint32_t>(0x224, 0);
    } else {
        agent->Set<int>(0x354, left - g_staminaCost);
    }
}
int g_sideHero = 0, g_sideEvil = 1, g_sideFrog = 2, g_sideGood = 3, g_sideOrc = 4;
// The game's test: evil and orcs against the hero's side, the good and each other.
__declspec(noinline) int __fastcall FakeSideTest(void*, void*, const int* one, const int* other) {
    if (!one || !other || one == other) return 0;
    const auto kind = [](const int* side) { return *side == 1 ? 1 : *side == 4 ? 2 : *side == 2 ? -1 : 0; };
    return kind(one) != kind(other) && kind(one) >= 0 && kind(other) >= 0;
}

void TestSkillTables() {
    using namespace ddmod;
    void* slots[0x40 / sizeof(void*)]{};
    slots[features::kAgentDamageSlot] = reinterpret_cast<void*>(&FakeAgentDamage);
    void** vtable = slots;
    for (int i = 0; i < 6; ++i) {
        g_spellAgentList[i] = &g_spellAgents[i];
        g_spellAgents[i] = {};
        g_spellAgents[i].Set(0, vtable);
        g_spellAgents[i].Set<int>(0x1B0, -1);
        g_spellAgents[i].Set<std::uint16_t>(0x214, static_cast<std::uint16_t>(i));
        g_spellAgents[i].Set(0x30, &g_sideFrog);
    }
    g_spellAgents[0].Set(0x30, &g_sideHero);
    g_spellAgents[0].Set<std::uint32_t>(0x220, 0x40);
    int manager = 0;
    void* managerPointer = &manager;
    features::SkillGame game{};
    game.skills = &managerPointer;
    game.props = &manager;
    game.findSkill = reinterpret_cast<void*>(&FakeFindSkill);
    game.findTable = reinterpret_cast<void*>(&FakeSpellTable);
    game.random = reinterpret_cast<void*>(&FakeDamageRandom);
    std::uint8_t caster[0x58]{}, targets[6 * features::kReferenceSize]{};
    int data[0x60 / 4]{};
    caster[0x3C] = 4;
    for (int i = 0; i < 6; ++i) std::memcpy(targets + i * features::kReferenceSize + 0x20, &i, sizeof(i));
    g_spell = {caster, 6, targets, data};
    const auto arm = [&](int points, int delay) { data[0x14 / 4] = points; data[0x3C / 4] = 9; data[0x40 / 4] = delay; };
    using TickFn = int(__cdecl*)(void*);
    TickFn volatile banish = &FakeBanishTick;
    TickFn volatile death = &FakeDeathTick;
    CHECK(hooks::Init());

    // Banish: the fault, then the roll on top, for this one tick only.
    g_damageRandom = 1007;
    arm(40, 1);
    banish(&g_spell);
    CHECK(g_banishDone == 30);
    CHECK(features::InstallBanishAt(reinterpret_cast<void*>(&FakeBanishTick), &g_banishPointer, &g_spellTablePointer, game));
    g_banishDone = 0;
    arm(40, 2);
    banish(&g_spell);
    CHECK(g_banishDone == 0);
    banish(&g_spell);
    CHECK(g_banishDone == 30 + 1007 % 60);
    CHECK(g_banishPointer == g_banishFixed && g_banishFixed[2] == 30);
    const int zombie = 3;  // a monster casts: as in the original
    std::memcpy(caster + 0x20, &zombie, sizeof(zombie));
    arm(40, 1);
    banish(&g_spell);
    CHECK(g_banishDone == 30);
    std::memset(caster + 0x20, 0, sizeof(int));

    // Divine Death: number 4 dies, 5 resists, 1 and 2 have names (2 is an enemy), 3 is dead already, 0 casts.
    g_spellAgents[3].Set<std::uint32_t>(0x220, 0x100);
    g_spellAgents[2].Set(0x30, &g_sideEvil);
    g_enemyPair[0] = 0;
    g_enemyPair[1] = 1;
    const features::EnemyTest enemies{&manager, reinterpret_cast<void*>(&FakeEnemyTest)};
    CHECK(features::InstallDivineDeathAt(reinterpret_cast<void*>(&FakeDeathTick), &g_spellTablePointer, enemies, game));
    arm(99, 2);
    death(&g_spell);
    for (const FakeSpellAgent& agent : g_spellAgents) CHECK(agent.damage == 0);
    death(&g_spell);
    const int due = 140 + 1007 % 150;
    CHECK(g_deathTicks == 2);
    CHECK(g_spellAgents[5].damage == due && g_spellAgents[5].attacker == 0 && g_spellAgents[5].kind == 8);
    CHECK(g_spellAgents[2].damage == due);
    CHECK(g_spellAgents[0].damage == 0 && g_spellAgents[1].damage == 0);
    CHECK(g_spellAgents[3].damage == 0 && g_spellAgents[4].damage == 0);
    death(&g_spell);
    CHECK(g_spellAgents[5].damage == due);  // once per cast
    arm(0, 1);
    caster[0x3C] = 2;  // cast by nobody
    death(&g_spell);
    CHECK(g_spellAgents[5].damage == due);

    // A black zombie casts it, the hero is a target: nobody gets damage, as in the original.
    g_spellAgents[3].Set<std::uint32_t>(0x220, 0);
    g_spellAgents[3].Set(0x30, &g_sideEvil);
    std::swap(g_enemyPair[0], g_enemyPair[1]);
    for (FakeSpellAgent& agent : g_spellAgents) agent.damage = 0;
    caster[0x3C] = 4;
    std::memcpy(caster + 0x20, &zombie, sizeof(zombie));
    arm(80, 1);
    const int ticks = g_deathTicks;
    death(&g_spell);
    CHECK(g_deathTicks == ticks + 1);
    for (const FakeSpellAgent& agent : g_spellAgents) CHECK(agent.damage == 0);

    // Embrace Shadows.
    FakeSpellAgent& hero = g_spellAgents[0];
    using StaminaFn = void(__fastcall*)(FakeSpellAgent*, void*);
    StaminaFn volatile stamina = &FakeStamina;
    const auto left = [&](int points, int before, int cost) {
        g_damageSkills[0].id = features::kShadowsSkill;
        std::memcpy(g_damageSkills[0].bytes + features::kSkillPointsField, &points, sizeof(points));
        hero.Set<int>(0x354, before);
        hero.Set<std::uint32_t>(0x224, 0x10000000);
        g_staminaCost = cost;
        stamina(&hero, nullptr);
        return hero.Get<int>(0x354);
    };
    CHECK(left(80, 100, 5) == 95);  // the fault
    CHECK(features::InstallShadowsCostAt(reinterpret_cast<void*>(&FakeStamina), game));
    CHECK(left(0, 100, 5) == 95 && left(20, 100, 5) == 96 && left(80, 100, 5) == 99 && left(99, 100, 5) == 99);
    CHECK(left(80, 1, 5) == 0 && hero.Get<std::uint32_t>(0x224) != 0);
    CHECK(left(80, 0, 5) == 0 && hero.Get<std::uint32_t>(0x224) == 0);  // nothing left: the skill ends
    CHECK(left(80, 100, 10) == 90 && left(80, 7, 10) == 0);             // too heavy a load
    hero.Set<int>(0x354, 100);
    hero.Set<std::uint32_t>(0x224, 0);
    g_staminaCost = 5;
    stamina(&hero, nullptr);
    CHECK(hero.Get<int>(0x354) == 95);  // not in the shadows
    g_damageSkills[0].id = 0;

    // Scorpion Trap: only the game's own numbers change, and only once.
    using TableFn = int*(__fastcall*)(void*, void*, const char*, int*);
    TableFn volatile find = &FakeSpellTable;
    CHECK(find(&manager, nullptr, "ScorpionHitpoints", nullptr)[4] == 500);
    CHECK(features::InstallScorpionAt(reinterpret_cast<void*>(&FakeSpellTable)));
    for (int i = 0; i < 2; ++i) {
        const int* table = find(&manager, nullptr, i ? "scorpionhitpoints" : "ScorpionHitpoints", nullptr);
        CHECK(table == g_scorpionTable && table[0] == 14 && table[1] == 32 && table[2] == 49 && table[3] == 65 && table[4] == 80);
    }
    g_scorpionTable[0] = 7;
    CHECK(find(&manager, nullptr, "ScorpionHitpoints", nullptr)[0] == 7);
    CHECK(find(&manager, nullptr, "BanishRandomDamage", nullptr)[0] == 40);
    CHECK(find(&manager, nullptr, "None", nullptr) == nullptr);
    hooks::Shutdown();
}

void TestDisguise() {
    using namespace ddmod;
    for (int i = 0; i < 6; ++i) {
        g_spellAgents[i] = {};
        g_spellAgents[i].Set(0x30, &g_sideHero);  // number 1: his creature, or a monster he has charmed
        g_spellAgentList[i] = &g_spellAgents[i];
    }
    FakeSpellAgent& hero = g_spellAgents[0];
    hero.Set<std::uint32_t>(0x220, 0x40);
    g_spellAgents[2].Set(0x30, &g_sideGood);
    g_spellAgents[3].Set(0x30, &g_sideEvil);
    g_spellAgents[4].Set(0x30, &g_sideOrc);
    g_spellAgents[5].Set<const int*>(0x30, nullptr);
    const auto shape = [&](const int* side) {  // as the game does it; nullptr = back
        if (side) hero.Set(0x42C, hero.Get<const int*>(0x30));
        hero.Set(0x30, side ? side : hero.Get<const int*>(0x42C));
        hero.Set<int>(0x610, side ? 1 : 0);
    };
    int relations = 0;
    using EnemyFn = int(__fastcall*)(void*, void*, const int*, const int*);
    EnemyFn volatile test = &FakeSideTest;
    const auto side = [](int i) { return g_spellAgents[i].Get<const int*>(0x30); };
    const auto fight = [&](int one, int other) {
        const int there = test(&relations, nullptr, side(one), side(other));
        CHECK(there == test(&relations, nullptr, side(other), side(one)));
        return there != 0;
    };
    // The attack's own call of the test, with a known place to return to.
    auto* code = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    CHECK(code != nullptr);
    if (!code) return;
    const std::uint8_t stub[] = {0xFF, 0x74, 0x24, 0x08, 0xFF, 0x74, 0x24, 0x08, 0xE8, 0, 0, 0, 0, 0xC2, 0x08, 0x00};
    std::memcpy(code, stub, sizeof(stub));
    const auto relative = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&FakeSideTest) -
                                                     reinterpret_cast<std::uintptr_t>(code + 13));
    std::memcpy(code + 9, &relative, sizeof(relative));
    FlushInstructionCache(GetCurrentProcess(), code, sizeof(stub));
    EnemyFn volatile attack = reinterpret_cast<EnemyFn>(code);

    shape(&g_sideEvil);
    CHECK(fight(0, 1));  // the fault: his creature is his enemy
    shape(nullptr);
    CHECK(hooks::Init());
    CHECK(features::InstallDisguiseAt(reinterpret_cast<void*>(&FakeSideTest), &g_spellTablePointer,
                                      reinterpret_cast<std::uintptr_t>(code + 13)));
    CHECK(!fight(0, 1) && !fight(1, 2) && fight(1, 3) && fight(0, 3) && fight(1, 4) && fight(3, 4));

    shape(&g_sideEvil);  // a ghost
    CHECK(!fight(0, 1));                                  // he and his creature
    CHECK(!fight(1, 3) && !fight(0, 3));                  // his creature and those whose side he has taken
    CHECK(!fight(1, 2));                                  // his creature and guards or citizens
    CHECK(fight(0, 2) && fight(1, 4) && fight(3, 4) && fight(2, 3));  // all others as before
    CHECK(!fight(1, 5));                                  // nobody's side
    CHECK(side(1) == &g_sideHero && side(3) == &g_sideEvil);  // nobody changes sides
    CHECK(attack(&relations, nullptr, side(0), side(1)) == 1);  // the attack gets the game's own answer
    CHECK(attack(&relations, nullptr, side(1), side(2)) == 0);
    shape(nullptr);
    CHECK(!fight(0, 1) && fight(1, 3) && fight(0, 3) && !fight(1, 2));
    hero.Set(0x42C, &g_sideEvil);  // left over while he has his own shape: does not count
    CHECK(fight(1, 3) && fight(0, 3));

    shape(&g_sideOrc);  // in the body of an orc
    CHECK(!fight(0, 1) && !fight(1, 4) && fight(1, 3));
    shape(nullptr);
    shape(&g_sideFrog);
    CHECK(!fight(0, 1) && fight(1, 3) && fight(1, 4));
    shape(nullptr);

    shape(&g_sideEvil);
    hero.Set<const int*>(0x42C, nullptr);  // not known after loading
    CHECK(fight(1, 3));
    hero.Set(0x42C, &g_sideHero);
    hero.Set<std::uint32_t>(0x220, 0);     // not the hero
    CHECK(fight(1, 3));
    g_spellAgentList[0] = nullptr;
    CHECK(fight(1, 3));
    g_spellTablePointer = nullptr;         // no game loaded
    CHECK(fight(1, 3));
    g_spellTablePointer = &g_spellTable;
    hooks::Shutdown();
    VirtualFree(code, 0, MEM_RELEASE);
}

// The code around the damage of shots, as the signatures want it. In a section of its own, so that the scan finds it.
#pragma section(".shot", read, execute)
constexpr std::size_t kFakeShotSize = 0x240;
constexpr std::array<std::uint8_t, kFakeShotSize> MakeFakeShot() {
    std::array<std::uint8_t, kFakeShotSize> code{};
    const auto put = [&code](std::size_t at, std::string_view pattern) {
        const auto digit = [](char c) { return c <= '9' ? c - '0' : c - 'A' + 10; };
        for (std::size_t i = 0; i < pattern.size(); i += 3, ++at) {
            code[at] = pattern[i] == '?' ? 0x11 : static_cast<std::uint8_t>(digit(pattern[i]) * 16 + digit(pattern[i + 1]));
        }
    };
    put(0, ddmod::features::kShotDamagePattern);
    put(ddmod::features::kShotSkillPart, ddmod::features::kShotSkillPattern);
    return code;
}
__declspec(allocate(".shot")) extern constexpr std::array<std::uint8_t, kFakeShotSize> g_fakeShot = MakeFakeShot();

// Two features look for the same functions, and the first one hooks the one whose signature leads to them.
void TestSkillGameOrder() {
    using namespace ddmod;
    features::SkillGame first, second;
    const std::uintptr_t shot = features::ResolveSkillGame(first);
    CHECK(shot == reinterpret_cast<std::uintptr_t>(g_fakeShot.data()));
    if (!shot) return;
    CHECK(hooks::Init());
    CHECK(features::InstallShotSkillsAt(reinterpret_cast<void*>(shot), first, true, false));
    CHECK(scanner::FindUnique("hooked", GetModuleHandleW(nullptr), features::kShotDamagePattern) == 0);
    CHECK(features::ResolveSkillGame(second) == shot);
    CHECK(second.props == first.props && second.skills == first.skills && second.findSkill == first.findSkill &&
          second.findTable == first.findTable && second.random == first.random && second.view == first.view);
    hooks::Shutdown();
}

// The game's side of the frost of weapons: a few places for running effects, two agents and the world clock. As in
// the game, no second frost starts on a target while one runs, the target is frozen from the first step of
// the effect to its end, and the end takes the mark away, whoever set it.
struct FakeFrostRequest { int size, effect, source, target; unsigned flags; int strength; int rest[9]; int left; int more; };
struct FakeFrostTarget { int before[8]; int agent; int gap[6]; unsigned flags; int rest[6]; };
struct FakeFrostEffect {
    void* source; int count; FakeFrostTarget* targets; FakeFrostRequest* request; int call; int parts[4]; int delay;
    int inUse; int more[8]; int length; int last;
};
struct FakeFrostAgent { int before[11]; const void* stats; int gap[124]; std::uint32_t flags, flags2; };
struct FakeFrostGame {
    FakeFrostRequest requests[3];
    FakeFrostTarget targets[3];
    FakeFrostEffect effects[3];
    int parts[4];
    int starts, ends;
    FakeFrostAgent agents[2];
    int clock;
} g_frost;
struct FakeFrostManager { int before[95]; int places; FakeFrostEffect* effects; } g_frostManager;

FakeFrostEffect* FakeFrostStart(int effect, int source, int target, int strength, const int (&parts)[4]) {
    for (const auto& e : g_frost.effects) {
        if (e.inUse && e.request->effect == effect && (e.targets->flags & 4) && e.targets->agent == target) return nullptr;
    }
    for (int i = 0; i < 3; ++i) {
        FakeFrostEffect& e = g_frost.effects[i];
        if (e.inUse) continue;
        const int length = parts[0] + parts[1] + parts[2] + parts[3];
        g_frost.requests[i] = {0x44, effect, source, target, 10, strength, {}, length, 0};
        g_frost.targets[i] = {{}, target, {}, 4, {}};
        e = {nullptr, 1, &g_frost.targets[i], &g_frost.requests[i], 0, {parts[0], parts[1], parts[2], parts[3]}, 0, 1, {}, length, 0};
        ++g_frost.starts;
        return &e;
    }
    return nullptr;
}
__declspec(noinline) int __fastcall FakeWeaponEffect(void* self, void* /*edx*/, int source, int target, int effect, int strength,
                                                     int more, int rest) {
    if (effect != 30) return effect + strength + more + rest + *static_cast<int*>(self);
    FakeFrostStart(30, source, target, strength, g_frost.parts);
    return 1;
}
__declspec(noinline) void __cdecl FakeFrostEnd(FakeFrostEffect* effect) {
    g_frost.agents[effect->targets->agent].flags2 &= ~0x200u;
    effect->request->left = 0;
    ++g_frost.ends;
}
// Freeze spells have an end of their own, which does the same.
int g_spellEnds = 0;
__declspec(noinline) void __cdecl FakeSpellEnd(FakeFrostEffect* effect) {
    g_frost.agents[effect->targets->agent].flags2 &= ~0x200u;
    effect->request->left = 0;
    ++g_spellEnds;
}
void(__cdecl* volatile g_frostEndCall)(FakeFrostEffect*) = &FakeFrostEnd;
void(__cdecl* volatile g_spellEndCall)(FakeFrostEffect*) = &FakeSpellEnd;
constexpr int kResistedSpell = 1;  // strength of a spell the target resists: it ends where it would begin to hold
// One world step: every effect freezes at its beginning, counts down and ends; then the clock.
void FakeFrostStep() {
    for (auto& e : g_frost.effects) {
        if (!e.inUse) continue;
        FakeFrostRequest& request = *e.request;
        FakeFrostAgent& agent = g_frost.agents[e.targets->agent];
        const int held = e.parts[2] + e.parts[3];
        const bool resisted = request.effect == 5 && request.strength == kResistedSpell && request.left == held;
        if (resisted) request.left = 0;
        if (!resisted && request.left == (request.effect == 30 ? e.length : held)) agent.flags2 |= 0x200;
        if (request.left > 0 && !(agent.flags & 0x180) && --request.left > 0) continue;
        (request.effect == 30 ? g_frostEndCall : g_spellEndCall)(&e);
        e.inUse = 0;
    }
    ++g_frost.clock;
}

void TestFrostWeapons() {
    using namespace ddmod;
    static_assert(offsetof(FakeFrostRequest, left) == features::kRequestStepsLeft && sizeof(FakeFrostRequest) == 0x44);
    static_assert(sizeof(FakeFrostTarget) == features::kTargetSize && offsetof(FakeFrostTarget, agent) == features::kTargetAgent &&
                  offsetof(FakeFrostTarget, flags) == features::kTargetFlags);
    static_assert(sizeof(FakeFrostEffect) == features::kEffectSize && offsetof(FakeFrostEffect, targets) == features::kEffectTargets &&
                  offsetof(FakeFrostEffect, request) == features::kEffectRequest && offsetof(FakeFrostEffect, parts) == features::kEffectParts &&
                  offsetof(FakeFrostEffect, inUse) == features::kEffectInUse && offsetof(FakeFrostEffect, length) == features::kEffectLength);
    static_assert(offsetof(FakeFrostAgent, stats) == features::kAgentStats && offsetof(FakeFrostAgent, flags) == features::kAgentFlags &&
                  offsetof(FakeFrostAgent, flags2) == features::kAgentFlags2);
    static_assert(offsetof(FakeFrostManager, places) == features::kEffectPlaces && offsetof(FakeFrostManager, effects) == features::kEffectTable);

    // The table: chance in percent and steps, without resistance, with 50 and with 100 %.
    struct Row { int strength, resistance; double percent; int steps; };
    for (const Row& row : {Row{20, 0, 20, 45}, {40, 0, 30, 65}, {60, 0, 40, 90}, {80, 0, 50, 110}, {99, 0, 50, 110},
                           {20, 50, 15, 34}, {80, 50, 37.5, 83}, {20, 100, 10, 23}, {80, 100, 25, 55}, {80, 300, 25, 55},
                           {80, -66, 50, 110}, {80, 1, 49.75, 109}, {39, 0, 20, 45}, {79, 0, 40, 90}, {1, 0, 20, 45}, {-5, 0, 20, 45}}) {
        const auto odds = features::FrostOfBlow(row.strength, row.resistance);
        CHECK(odds.chance * 100.0 / features::kSureFrost == row.percent && odds.steps == row.steps);
    }
    // Every grade is better than the one before, whatever the resistance, and none lasts longer than the original.
    for (int resistance = -10; resistance <= 110; ++resistance) {
        for (int strength = 40; strength <= 80; strength += 20) {
            const auto weak = features::FrostOfBlow(strength - 20, resistance), strong = features::FrostOfBlow(strength, resistance);
            CHECK(strong.chance > weak.chance && strong.steps > weak.steps && strong.steps <= 111);
        }
    }

    struct Stats { int before[13]; int spirit; } stats{};
    static_assert(offsetof(Stats, spirit) == features::kStatsSpiritResistance);
    FakeFrostAgent* agents[] = {&g_frost.agents[0], &g_frost.agents[1], nullptr};
    struct Manager { int before[3]; FakeFrostAgent* const* agents; int count, firstNameless; } manager{{}, agents, 2, 2};
    static_assert(offsetof(Manager, agents) == features::kAgentTable &&
                  offsetof(Manager, firstNameless) == features::kTableFirstNameless);
    void* agentsPointer = nullptr;  // all three are filled only while the game starts
    const void* effectsPointer = nullptr;
    const int* clockPointer = nullptr;
    int self = 1000;
    using BlowFn = int(__thiscall*)(void*, int, int, int, int, int, int);
    BlowFn volatile weapon = reinterpret_cast<BlowFn>(&FakeWeaponEffect);
    const auto charm = [&](int strength, int target = 0) { return weapon(&self, 7, target, 30, strength, 0, 0); };
    const auto reset = [&](int spirit) {
        const int clock = g_frost.clock + 100000;  // far from anything the rule remembers
        g_frost = {};
        g_frost.clock = clock;
        const int record[4] = {1, 0, 128, 8};
        std::copy(std::begin(record), std::end(record), g_frost.parts);
        for (auto& agent : g_frost.agents) agent.stats = &stats;
        g_frostManager = {{}, 3, g_frost.effects};
        stats.spirit = spirit;
        manager.firstNameless = 2;  // both agents have names of their own
    };
    const auto isFrozen = [&](int agent = 0) { return (g_frost.agents[agent].flags2 & 0x200) != 0; };
    const auto run = [&](int steps) { for (int i = 0; i < steps; ++i) FakeFrostStep(); };
    // Steps frozen from now on, at most `limit`.
    const auto held = [&](int limit = 1000) {
        int steps = 0;
        for (FakeFrostStep(); isFrozen() && steps < limit; FakeFrostStep()) ++steps;
        return steps + 1;  // the last step thaws at its end
    };
    // Seeds whose first roll lies in [from, to) percent.
    const auto seedFor = [&](double from, double to) {
        for (std::uint32_t seed = 1;; ++seed) {
            std::mt19937 dice(seed);
            const double roll = std::uniform_int_distribution<int>(0, features::kSureFrost - 1)(dice) * 100.0 / features::kSureFrost;
            if (roll >= from && roll < to) return seed;
        }
    };
    const std::uint32_t lucky = seedFor(0, 5), middle = seedFor(32, 38), unlucky = seedFor(60, 100);

    // The original: every blow freezes, for the time of the record, and again right after the thaw.
    reset(100);
    CHECK(charm(20) == 1 && held() == 137 && charm(20) == 1 && held() == 137);

    CHECK(hooks::Init());
    const features::FrostGame game{reinterpret_cast<void*>(&FakeWeaponEffect), reinterpret_cast<void*>(&FakeFrostEnd),
                                   reinterpret_cast<void*>(&FakeSpellEnd),
                                   &effectsPointer, &agentsPointer, &clockPointer};
    features::FrostGame half = game;
    half.weaponEffect = nullptr;
    CHECK(!features::InstallFrostWeaponsAt(half) && !hooks::IsEnabled("FrostEnd") && !hooks::IsEnabled("FreezeSpellEnd"));
    half = game;
    half.spellEnd = nullptr;
    CHECK(!features::InstallFrostWeaponsAt(half) && !hooks::IsEnabled("FrostEnd") && !hooks::IsEnabled("WeaponEffect"));
    CHECK(features::InstallFrostWeaponsAt(game));
    reset(100);
    CHECK(charm(20) == 1 && g_frost.starts == 1 && held() == 137);  // nothing filled yet: as in the original
    agentsPointer = &manager;
    effectsPointer = &g_frostManager;
    clockPointer = &g_frost.clock;

    // Another effect goes through with all its arguments; frost on nobody is left to the game.
    CHECK(weapon(&self, 7, 0, 25, 40, 3, 5) == 1000 + 25 + 40 + 3 + 5);

    for (const int frozen : {23, 34, 45, 65, 83, 90, 110}) {
        CHECK(features::SafeSteps(frozen, true) == 2 * frozen && features::SafeSteps(frozen, false) == frozen);
    }
    // A blow that freezes: length and safe time by strength and resistance, whatever lengths the game's record has.
    for (const auto& [strength, spirit] : {std::pair{20, 0}, {40, 0}, {60, 0}, {80, 0}, {99, 0}, {20, 100}, {80, 100}, {60, 28}}) {
        for (const auto& [record, named] : {std::pair{std::array{1, 0, 128, 8}, true}, {std::array{1, 0, 128, 8}, false},
                                            {std::array{16, 16, 64, 16}, true}, {std::array{1, 0, 5, 1}, false}}) {
            reset(spirit);
            manager.firstNameless = named ? 1 : 0;  // agent 0 is the last with a name of its own, or the first without
            std::copy(record.begin(), record.end(), g_frost.parts);
            features::SeedFrost(lucky);
            const int steps = features::FrostOfBlow(strength, spirit).steps;
            CHECK(charm(strength) == 1 && g_frost.starts == 1);
            CHECK(g_frost.effects[0].parts[3] == 8 && g_frost.effects[0].length == steps);
            CHECK(held() == steps && !isFrozen() && g_frost.ends == 1);
            // Safe for twice the time with a name, else once, to the step; then a lucky blow freezes again.
            for (int i = 0; i < (named ? 2 : 1) * steps; ++i) {
                features::SeedFrost(lucky);
                CHECK(charm(strength) == 1 && g_frost.starts == 1);
                FakeFrostStep();
            }
            features::SeedFrost(lucky);
            CHECK(charm(strength) == 1 && g_frost.starts == 2 && held() == steps);
        }
    }
    // An unlucky blow does nothing and leaves no safe time.
    reset(0);
    features::SeedFrost(unlucky);
    CHECK(charm(80) == 1 && g_frost.starts == 0);
    FakeFrostStep();
    features::SeedFrost(lucky);
    CHECK(charm(80) == 1 && g_frost.starts == 1);
    // Blows on a frozen target neither lengthen nor shorten the frost and need no roll.
    reset(0);
    features::SeedFrost(lucky);
    charm(20);
    int steps = 0;
    do {
        FakeFrostStep();
        ++steps;
        if (isFrozen()) charm(80);
    } while (isFrozen());
    CHECK(steps == 45 && g_frost.starts == 1);

    // Luck: 20000 single blows on fresh targets come close to the table.
    features::SeedFrost(12345);
    for (const auto& [strength, spirit, percent] : {std::tuple{20, 0, 20.0}, {40, 0, 30.0}, {60, 0, 40.0}, {80, 0, 50.0}, {80, 100, 25.0}}) {
        int hits = 0;
        for (int i = 0; i < 20000; ++i) {
            reset(spirit);
            charm(strength);
            hits += g_frost.starts;
        }
        CHECK(std::abs(hits / 200.0 - percent) < 1.5);
    }
    // A long fight, a blow every 18 steps (1.7 a second): with a name never more than about a third of the time
    // frozen, without one never more than half.
    for (const auto& [strength, spirit, named, low, high] :
         {std::tuple{20, 0, true, 18, 24}, {80, 0, true, 29, 34}, {80, 100, true, 22, 28}, {20, 100, true, 7, 13},
          {20, 0, false, 23, 29}, {80, 0, false, 42, 48}, {80, 100, false, 29, 35}}) {
        reset(spirit);
        manager.firstNameless = named ? 2 : 0;
        features::SeedFrost(99);
        int count = 0;
        for (int i = 0; i < 200000; ++i) {
            if (i % 18 == 0) charm(strength);
            FakeFrostStep();
            count += isFrozen();
        }
        CHECK(count >= 2000 * low && count <= 2000 * high);
    }

    // Several frost charms in one blow: one roll, the strongest decides, in any order. 35 %: enough for 60 and
    // 80, not for 20 and 40.
    for (const auto& charms : {std::vector{20, 80}, {80, 20}, {40, 60, 80}, {80, 60, 40}, {80, 80}}) {
        reset(0);
        features::SeedFrost(middle);
        for (const int strength : charms) charm(strength);
        CHECK(g_frost.starts == 1 && held() == 110);
    }
    reset(0);
    features::SeedFrost(middle);
    for (const int strength : {40, 20, 40, 20}) charm(strength);
    CHECK(g_frost.starts == 0);
    // Safe for twice the time of the stronger one.
    reset(0);
    features::SeedFrost(lucky);
    charm(20);
    charm(80);
    run(329);
    features::SeedFrost(lucky);
    charm(80);
    CHECK(g_frost.starts == 1);
    FakeFrostStep();
    features::SeedFrost(lucky);
    charm(80);
    CHECK(g_frost.starts == 2);
    // One with and one without a name side by side: 45 steps frozen, then safe until step 135 and step 90.
    reset(0);
    manager.firstNameless = 1;
    const int start = g_frost.clock;
    for (const int target : {0, 1}) {
        features::SeedFrost(lucky);
        charm(20, target);
    }
    for (const auto& [until, starts] : {std::pair{89, 2}, {90, 3}, {134, 3}, {135, 4}}) {
        run(start + until - g_frost.clock);
        for (const int target : {0, 1}) {
            features::SeedFrost(lucky);
            charm(20, target);
        }
        CHECK(g_frost.starts == starts);
    }
    // Two targets in the same step have rolls and safe times of their own.
    reset(0);
    features::SeedFrost(lucky);
    charm(80, 0);
    features::SeedFrost(lucky);
    charm(20, 1);
    FakeFrostStep();
    CHECK(isFrozen(0) && isFrozen(1) && g_frost.starts == 2);
    run(45);
    CHECK(isFrozen(0) && !isFrozen(1));

    // Safe times stand side by side: freezing another target does not end the first one's.
    reset(0);
    features::SeedFrost(lucky);
    charm(80, 0);
    run(100);
    features::SeedFrost(lucky);
    charm(20, 1);
    run(110);
    CHECK(!isFrozen(0) && !isFrozen(1) && g_frost.starts == 2);
    features::SeedFrost(lucky);
    charm(80, 0);
    CHECK(g_frost.starts == 2);
    run(120);
    features::SeedFrost(lucky);
    charm(80, 0);
    CHECK(g_frost.starts == 3);
    // Two attackers in the same step roll each for themselves.
    reset(0);
    features::SeedFrost(unlucky);
    charm(80);
    features::SeedFrost(lucky);
    weapon(&self, 8, 0, 30, 80, 0, 0);
    CHECK(g_frost.starts == 1);
    // A frost that has just started and has not marked its target yet keeps its length; so does a trap's.
    reset(0);
    FakeFrostStart(30, -1, 0, 20, g_frost.parts);
    features::SeedFrost(lucky);
    charm(80);
    CHECK(g_frost.starts == 1 && held() == 137);
    // An effect on a place with the target's number is not on the target.
    reset(0);
    FakeFrostStart(30, -1, 0, 20, g_frost.parts);
    g_frost.targets[0].flags = 0;
    features::SeedFrost(lucky);
    charm(80);
    CHECK(g_frost.starts == 2 && g_frost.effects[0].length == 137 && g_frost.effects[1].length == 110);

    // The Freeze spell (8 + 8 steps before it holds, then 240 + 8). A blow on a target it holds does nothing.
    const int spell[4] = {8, 8, 240, 8};
    reset(0);
    FakeFrostStart(5, 7, 0, 20, spell);
    run(20);
    CHECK(isFrozen());
    features::SeedFrost(lucky);
    charm(80);
    CHECK(g_frost.starts == 1 && held() == 244 && !isFrozen());
    // Cast on a target that a weapon has frozen: outlasts the frost and has its full length.
    reset(0);
    features::SeedFrost(lucky);
    charm(80);
    run(50);
    FakeFrostStart(5, 7, 0, 20, spell);
    CHECK(held() == 16 + 248 && g_frost.ends == 1);
    // Cast right before the thaw, so that it does not hold yet: free in between, then its full length.
    reset(0);
    features::SeedFrost(lucky);
    charm(20);
    run(40);
    FakeFrostStart(5, 7, 0, 20, spell);
    CHECK(held() == 5);
    run(11);
    CHECK(!isFrozen());
    CHECK(held() == 248);  // in the safe time of the frost
    // A resisted spell ends early and leaves the frost of a weapon alone: full length, then the safe time.
    for (const int before : {0, 1, 28, 29, 40}) {
        reset(0);
        features::SeedFrost(lucky);
        g_spellEnds = 0;
        charm(20);
        run(before);
        FakeFrostStart(5, 7, 0, kResistedSpell, spell);
        CHECK(held() == 45 - before && g_frost.ends == 1);
        run(17);
        CHECK(!isFrozen() && g_spellEnds == 1);
    }
    // The same with the frost of a trap, and with a spell that was there first.
    reset(0);
    FakeFrostStart(5, 7, 0, kResistedSpell, spell);
    FakeFrostStart(30, -1, 0, 20, g_frost.parts);
    CHECK(held() == 137);
    // The spell alone, resisted or run out, leaves nobody frozen; nor does the end of all effects, in either order.
    reset(0);
    FakeFrostStart(5, 7, 0, kResistedSpell, spell);
    run(20);
    CHECK(!isFrozen());
    for (const bool spellFirst : {false, true}) {
        reset(0);
        features::SeedFrost(lucky);
        charm(80);
        FakeFrostStart(5, 7, 0, 20, spell);
        run(30);
        CHECK(isFrozen());
        if (spellFirst) g_spellEndCall(&g_frost.effects[1]);
        CHECK(isFrozen());
        g_frostEndCall(&g_frost.effects[0]);
        CHECK(isFrozen() == !spellFirst);
        if (!spellFirst) g_spellEndCall(&g_frost.effects[1]);
        CHECK(!isFrozen());
    }
    // Who dies loses the mark at the end of the spell, although the frost is still there.
    reset(0);
    features::SeedFrost(lucky);
    charm(80);
    FakeFrostStart(5, 7, 0, 20, spell);
    run(30);
    g_frost.agents[0].flags = 0x80;
    g_spellEndCall(&g_frost.effects[1]);
    CHECK(!isFrozen());

    // A resisted spell, over but not cleared away yet, holds nobody when the frost ends.
    reset(0);
    features::SeedFrost(lucky);
    charm(20);
    FakeFrostStart(5, 7, 0, 20, spell);
    run(30);
    CHECK(isFrozen());
    g_frost.requests[1].left = 0;
    g_frostEndCall(&g_frost.effects[0]);
    CHECK(!isFrozen());

    // The trap starts its frost without this function: its full length, also in the safe time of a weapon.
    reset(100);
    features::SeedFrost(lucky);
    charm(20);
    run(30);
    CHECK(!isFrozen() && FakeFrostStart(30, -1, 0, 20, g_frost.parts) && held() == 137);

    // A dying target is not frozen any more; one that dies while frozen loses the mark, also under a spell.
    reset(0);
    g_frost.agents[0].flags = 0x80;
    features::SeedFrost(lucky);
    CHECK(charm(80) == 1 && g_frost.starts == 0);
    reset(0);
    features::SeedFrost(lucky);
    charm(80);
    FakeFrostStart(5, 7, 0, 20, spell);
    run(30);
    g_frost.agents[0].flags = 0x100;
    g_frostEndCall(&g_frost.effects[0]);  // the spell is still there
    CHECK(!isFrozen());

    // Loading: the clock goes back, or the same number is another agent. No safe time is left over.
    reset(0);
    features::SeedFrost(lucky);
    charm(80);
    run(120);
    g_frost.clock -= 200;
    features::SeedFrost(lucky);
    charm(80);
    CHECK(g_frost.starts == 2);
    reset(0);
    features::SeedFrost(lucky);
    charm(80);
    run(120);
    std::swap(agents[0], agents[1]);
    features::SeedFrost(lucky);
    charm(80);
    CHECK(g_frost.starts == 2);
    std::swap(agents[0], agents[1]);

    // Saved while frozen and loaded without the mod or with the rule off: the frost ends by itself, and from
    // then on every blow freezes as in the original.
    reset(0);
    features::SeedFrost(lucky);
    charm(80);
    run(10);
    hooks::Shutdown();
    CHECK(isFrozen() && held() == 100 && charm(20) == 1 && held() == 137);
}

// Stand-ins for the game functions of the exploit fixes; they count or record what reaches them.
int g_fakeSplitOk = 0, g_fakeGiveBack = 0, g_fakePut = 0, g_fakePutSlot = 0;
int g_fakeMoviePlaying = 0;
struct FakePutItem {
    int calls = 0, inventory = 0, object = 0, x = 0, y = 0, kind = 0, count = 0;
    std::uint32_t key = 0;
} g_fakePutItem;

__declspec(noinline) void __cdecl FakeSplitOk(void* window) {
    g_fakeSplitOk += 1;
    static_cast<int*>(window)[ddmod::features::kSplitClosedField / 4] = 1;
}
__declspec(noinline) void __cdecl FakeSplitCancel(void* window) {
    static_cast<int*>(window)[ddmod::features::kSplitClosedField / 4] = 1;
    g_fakeSplitOk += 0x100;
}
__declspec(noinline) void __cdecl FakeSetProperty(void* bytes, void* /*key*/, int property, int high, int low) {
    CHECK(property == 3);
    static_cast<std::uint8_t*>(bytes)[0] = static_cast<std::uint8_t>(high);
    static_cast<std::uint8_t*>(bytes)[1] = static_cast<std::uint8_t>(low);
}
__declspec(noinline) void __fastcall FakePutBack(void* /*messages*/, void* /*edx*/, int inventory, int object, std::uint32_t key,
                                                 void* bytes, int x, int y, int a, int b, int kind, int c, int d) {
    CHECK(a == -1 && b == -1 && c == 0 && d == 0);
    const auto* value = static_cast<const std::uint8_t*>(bytes);
    g_fakePutItem = {g_fakePutItem.calls + 1, inventory, object, x, y, kind, value[0] * 256 + value[1], key};
}
__declspec(noinline) void __fastcall FakeGiveBack(void* player, void* /*edx*/) {
    CHECK(player != nullptr);
    g_fakeGiveBack += 1;
}
__declspec(noinline) void __fastcall FakePut(void* messages, void* /*edx*/, void*, int, std::uint32_t, void*, int, int, int,
                                             int agent) {
    void* player = *reinterpret_cast<void**>(static_cast<std::uint8_t*>(messages) + ddmod::features::kMessagesPlayerField);
    *reinterpret_cast<int*>(static_cast<std::uint8_t*>(player) + ddmod::features::kPlayerDropPendingField) = 1;
    g_fakePut += agent;
}
__declspec(noinline) void __fastcall FakePutSlot(void* messages, void* /*edx*/, void*, int, std::uint32_t, void*, int, int, int,
                                                 int, int, int agent) {
    void* player = *reinterpret_cast<void**>(static_cast<std::uint8_t*>(messages) + ddmod::features::kMessagesPlayerField);
    *reinterpret_cast<int*>(static_cast<std::uint8_t*>(player) + ddmod::features::kPlayerDropPendingField) = 1;
    g_fakePutSlot += agent;
}
__declspec(noinline) void __cdecl FakeResurrect(void* effect) {
    CHECK(effect != nullptr);
    g_fakeSplitOk += 0x10000;
}
int g_fakeResets = 0;
bool g_fakeIntact = true;
std::uint8_t g_fakeActivateSettings[0x40] = {};

__declspec(noinline) LRESULT CALLBACK FakeWindowProc(HWND, UINT message, WPARAM wParam, LPARAM) {
    if (message == WM_ACTIVATE && wParam != 0 && g_fakeActivateSettings[ddmod::features::kSettingsWindowedField] == 0) ++g_fakeResets;
    if ((message == WM_ACTIVATE && wParam != 0) || (message == WM_KEYUP && wParam == VK_ESCAPE)) g_fakeMoviePlaying = 0;
    return 7;
}

void TestSplitFixes() {
    using namespace ddmod;
    alignas(8) std::uint8_t window[0x100] = {}, field[0x100] = {}, item[20] = {};
    const auto set = [](std::uint8_t* object, std::size_t offset, auto value) { std::memcpy(object + offset, &value, sizeof(value)); };
    set(window, features::kSplitNumberField, static_cast<void*>(field));
    set(field, features::kNumberMaximumField, 5);
    const auto type = [&](const char* text) {
        std::memset(field + features::kNumberTextField, 0, 16);
        if (std::strlen(text) < 16) {
            std::memcpy(field + features::kNumberTextField, text, std::strlen(text));
            set(field, features::kNumberCapacityField, 15u);
        } else {
            set(field, features::kNumberTextField, text);
            set(field, features::kNumberCapacityField, 31u);
        }
    };
    using SplitFn = void(__cdecl*)(void*);
    SplitFn volatile ok = &FakeSplitOk;
    SplitFn volatile cancel = &FakeSplitCancel;
    const auto accepted = [&](const char* text) {
        type(text);
        g_fakeSplitOk = 0;
        ok(window);
        return g_fakeSplitOk == 1;
    };
    CHECK(accepted("-5"));  // the bug, without the hook
    static int messageManager = 0;
    static void* messages = &messageManager;
    CHECK(hooks::Init());
    CHECK(features::InstallSplitNumberFixAt(reinterpret_cast<void*>(&FakeSplitOk)));
    for (const char* text : {"1", "3", "5", "00000000000000000002"}) CHECK(accepted(text));
    for (const char* text : {"-5", "-1", "0", "", "6", "-300", "-", "99999999999999999999", "-0000000000000000002"}) CHECK(!accepted(text));

    CHECK(!features::InstallSplitCancelFixAt({}));
    CHECK(features::InstallSplitCancelFixAt({reinterpret_cast<void*>(&FakeSplitCancel), reinterpret_cast<void*>(&FakeSetProperty),
                                             reinterpret_cast<void*>(&FakePutBack), &messages}));
    set(item, 0, 0x1234u);
    set(window, features::kSplitItemField, static_cast<void*>(item));
    set(window, features::kSplitSourceField, 11);
    set(window, features::kSplitSourceKindField, 12);
    set(window, features::kSplitObjectField, 13);
    set(window, features::kSplitSourceXField, 14);
    set(window, features::kSplitSourceYField, 15);
    const auto cancelled = [&](int windowType, int slot, int count, int closed) {
        set(window, features::kSplitTypeField, windowType);
        set(window, features::kSplitSlotField, slot);
        set(window, features::kSplitCountField, count);
        set(window, features::kSplitClosedField, closed);
        g_fakePutItem = {};
        cancel(window);
        return g_fakePutItem.calls;
    };
    CHECK(cancelled(2, -1, 300, 0) == 1);
    CHECK(g_fakePutItem.inventory == 11 && g_fakePutItem.kind == 12 && g_fakePutItem.object == 13 && g_fakePutItem.x == 14 &&
          g_fakePutItem.y == 15 && g_fakePutItem.count == 300 && g_fakePutItem.key == 0x1234u);
    CHECK(cancelled(2, -1, 300, 1) == 0);  // already closed: not a second time
    CHECK(cancelled(2, 4, 300, 0) == 0);   // still in its inventory
    CHECK(cancelled(1, -1, 300, 0) == 0 && cancelled(0, -1, 300, 0) == 0 && cancelled(2, -1, 0, 0) == 0);
    hooks::Shutdown();
}

void TestPauseDuplicationFix() {
    using namespace ddmod;
    alignas(8) std::uint8_t player[0x500] = {}, drag[0x100] = {}, messages[0x40] = {};
    const auto set = [](std::uint8_t* object, std::size_t offset, auto value) { std::memcpy(object + offset, &value, sizeof(value)); };
    set(player, 0, static_cast<void*>(drag));
    set(messages, features::kMessagesPlayerField, static_cast<void*>(player));
    using GiveBackFn = void(__fastcall*)(void*, void*);
    using PutFn = void(__thiscall*)(void*, void*, int, std::uint32_t, void*, int, int, int, int);
    using PutSlotFn = void(__thiscall*)(void*, void*, int, std::uint32_t, void*, int, int, int, int, int, int);
    GiveBackFn volatile giveBack = &FakeGiveBack;
    PutFn volatile put = reinterpret_cast<PutFn>(&FakePut);
    PutSlotFn volatile putSlot = reinterpret_cast<PutSlotFn>(&FakePutSlot);
    // A drop in a pause, then a menu and more clicks. Returns how many messages move the item.
    // The diary and the map clear the drag state before they put the item back.
    const auto play = [&](bool slotFirst, bool diary = false) {
        g_fakeGiveBack = g_fakePut = g_fakePutSlot = 0;
        set(drag, features::kDragStateField, 1);
        set(drag, features::kDragSourceField, 4);
        set(player, features::kPlayerDropPendingField, 0);
        if (slotFirst) putSlot(messages, nullptr, 0, 0, nullptr, 0, 0, 0, 0, 0, 1);
        else put(messages, nullptr, 0, 0, nullptr, 0, 0, 0, 1);
        if (diary) set(drag, features::kDragStateField, 0);
        giveBack(player, nullptr);
        put(messages, nullptr, 0, 0, nullptr, 0, 0, 0, 1);
        putSlot(messages, nullptr, 0, 0, nullptr, 0, 0, 0, 0, 0, 1);
        return g_fakeGiveBack + g_fakePut + g_fakePutSlot;
    };
    CHECK(play(false) == 4);  // the bug, without the hooks
    CHECK(hooks::Init());
    CHECK(features::InstallPauseDuplicationFixAt(reinterpret_cast<void*>(&FakeGiveBack), reinterpret_cast<void*>(&FakePut),
                                                 reinterpret_cast<void*>(&FakePutSlot)));
    CHECK(play(false) == 1 && g_fakePut == 1);
    CHECK(play(true) == 1 && g_fakePutSlot == 1);
    CHECK(play(false, true) == 1 && g_fakePut == 1);
    int state = 0;
    std::memcpy(&state, drag + features::kDragStateField, sizeof(state));
    CHECK(state == 1);  // if the put is refused, the item is still on the cursor
    // Nothing on its way: put back as ever. Refused (the item stays on the cursor): can be dropped again.
    g_fakeGiveBack = g_fakePut = 0;
    set(player, features::kPlayerDropPendingField, 0);
    giveBack(player, nullptr);
    put(messages, nullptr, 0, 0, nullptr, 0, 0, 0, 1);
    CHECK(g_fakeGiveBack == 1 && g_fakePut == 1);
    // A message on its way but nothing on the cursor (an item being picked up): not touched.
    set(drag, features::kDragStateField, 0);
    set(drag, features::kDragSourceField, -1);
    giveBack(player, nullptr);
    CHECK(g_fakeGiveBack == 2);
    hooks::Shutdown();
}

void TestResurrectFix() {
    using namespace ddmod;
    constexpr int kAgents = 5;
    alignas(8) static std::uint8_t agent[kAgents][0x300], stats[kAgents][0x100];
    std::memset(agent, 0, sizeof(agent));
    std::memset(stats, 0, sizeof(stats));
    alignas(8) std::uint8_t table[0x20] = {}, effect[0x20] = {}, targets[4 * features::kEffectTargetSize] = {};
    void* list[kAgents];
    const auto set = [](std::uint8_t* object, std::size_t offset, auto value) { std::memcpy(object + offset, &value, sizeof(value)); };
    const auto get = [](const std::uint8_t* object, std::size_t offset) {
        int value;
        std::memcpy(&value, object + offset, sizeof(value));
        return value;
    };
    for (int i = 0; i < kAgents; ++i) {
        list[i] = agent[i];
        set(agent[i], features::kAgentStatsField, static_cast<void*>(stats[i]));
        set(agent[i], features::kAgentEggField, 70 + i);
        set(stats[i], features::kStatsExperienceField, 500);
    }
    set(agent[2], features::kAgentMasterField, 3);  // another caster's
    set(agent[3], features::kAgentStateField, features::kAgentStateParty);
    set(agent[4], features::kAgentStateField, 0x100u);  // still a corpse
    set(table, features::kAgentListField, static_cast<void*>(list));
    for (int i = 0; i < 4; ++i) set(targets + i * features::kEffectTargetSize, features::kEffectTargetAgentField, i + 1);
    set(effect, features::kEffectTargetCountField, 4);
    set(effect, features::kEffectTargetsField, static_cast<void*>(targets));
    static void* tablePointer = nullptr;
    tablePointer = table;
    using ResurrectFn = void(__cdecl*)(void*);
    ResurrectFn volatile resurrect = &FakeResurrect;
    CHECK(hooks::Init());
    CHECK(features::InstallResurrectFixAt(reinterpret_cast<void*>(&FakeResurrect), &tablePointer));
    g_fakeSplitOk = 0;
    resurrect(effect);
    CHECK(g_fakeSplitOk == 0x10000);
    CHECK(get(agent[1], features::kAgentEggField) == -1 && get(stats[1], features::kStatsExperienceField) == 0);
    for (const int other : {0, 2, 3, 4}) {
        CHECK(get(agent[other], features::kAgentEggField) == 70 + other && get(stats[other], features::kStatsExperienceField) == 500);
    }
    hooks::Shutdown();
}

void TestMovieFix() {
    using namespace ddmod;
    WNDPROC volatile proc = &FakeWindowProc;
    g_fakeMoviePlaying = 1;
    CHECK(proc(nullptr, WM_ACTIVATE, WA_ACTIVE, 0) == 7 && g_fakeMoviePlaying == 0);  // the bug, without the hook
    CHECK(hooks::Init());
    CHECK(features::InstallMovieFixAt(reinterpret_cast<void*>(&FakeWindowProc), &g_fakeMoviePlaying));
    g_fakeMoviePlaying = 1;
    for (const WPARAM state : {WA_INACTIVE, WA_ACTIVE, WA_CLICKACTIVE}) {
        CHECK(proc(nullptr, WM_ACTIVATE, state, 0) == 7 && g_fakeMoviePlaying == 1);
    }
    // Minimizing: inactive, but the upper half is set, and the game takes it for a return.
    CHECK(proc(nullptr, WM_ACTIVATE, MAKEWPARAM(WA_INACTIVE, 1), 0) == 7 && g_fakeMoviePlaying == 1);
    CHECK(proc(nullptr, WM_KEYUP, VK_ESCAPE, 0) == 7 && g_fakeMoviePlaying == 0);
    CHECK(proc(nullptr, WM_ACTIVATE, WA_ACTIVE, 0) == 7 && g_fakeMoviePlaying == 0);  // no movie: none starts

    // Coming back from being minimized counts once; a plain Alt+Tab does not.
    bool minimized = false;
    CHECK(!features::ReturnsFromMinimized(WA_INACTIVE, minimized) && !features::ReturnsFromMinimized(WA_ACTIVE, minimized));
    CHECK(!features::ReturnsFromMinimized(MAKEWPARAM(WA_INACTIVE, 0x20), minimized));
    CHECK(!features::ReturnsFromMinimized(MAKEWPARAM(WA_ACTIVE, 0x20), minimized));  // still minimized
    CHECK(!features::ReturnsFromMinimized(WA_INACTIVE, minimized));
    CHECK(features::ReturnsFromMinimized(WA_CLICKACTIVE, minimized) && !features::ReturnsFromMinimized(WA_ACTIVE, minimized));

    // The game's mode switch on the way back is left out only while the renderer has lost nothing.
    void* settings = g_fakeActivateSettings;
    std::uint8_t& mark = g_fakeActivateSettings[features::kSettingsWindowedField];
    CHECK(features::InstallAltTabFlashFixAt(reinterpret_cast<void*>(&FakeWindowProc), &settings, [] { return g_fakeIntact; }));
    g_fakeResets = 0;
    CHECK(proc(nullptr, WM_ACTIVATE, WA_ACTIVE, 0) == 7 && g_fakeResets == 0 && mark == 0);
    CHECK(proc(nullptr, WM_ACTIVATE, MAKEWPARAM(WA_INACTIVE, 1), 0) == 7 && g_fakeResets == 0 && mark == 0);
    g_fakeIntact = false;
    CHECK(proc(nullptr, WM_ACTIVATE, WA_ACTIVE, 0) == 7 && g_fakeResets == 1 && mark == 0);
    g_fakeIntact = true;
    mark = 1;  // set by the game itself: stays
    CHECK(proc(nullptr, WM_ACTIVATE, WA_ACTIVE, 0) == 7 && g_fakeResets == 1 && mark == 1);
    mark = 0;
    settings = nullptr;  // before the game has read its settings
    CHECK(proc(nullptr, WM_ACTIVATE, WA_ACTIVE, 0) == 7 && g_fakeResets == 2);
    hooks::Shutdown();
}

// --- Loading: messages are looked for while the game reads files

// A module with nothing but an import table of four functions, as imports::Find reads it.
struct FakeImports {
    static constexpr int kCount = 4;
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS32 nt{};
    IMAGE_IMPORT_DESCRIPTOR dll[2]{};
    IMAGE_THUNK_DATA32 names[kCount + 1]{};
    IMAGE_THUNK_DATA32 places[kCount + 1]{};
    struct { WORD hint; char name[14]; } text[kCount]{};

    DWORD At(const void* p) const { return static_cast<DWORD>(reinterpret_cast<const std::uint8_t*>(p) - reinterpret_cast<const std::uint8_t*>(this)); }
    FakeImports(std::initializer_list<std::pair<const char*, void*>> functions) {
        dos.e_magic = IMAGE_DOS_SIGNATURE;
        dos.e_lfanew = static_cast<LONG>(At(&nt));
        nt.Signature = IMAGE_NT_SIGNATURE;
        nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress = At(dll);
        dll[0].Name = At(text);
        dll[0].OriginalFirstThunk = At(names);
        dll[0].FirstThunk = At(places);
        int i = 0;
        for (const auto& [name, function] : functions) {
            strcpy_s(text[i].name, name);
            names[i].u1.AddressOfData = At(&text[i]);
            places[i++].u1.Function = reinterpret_cast<DWORD>(function);
        }
    }
};

std::vector<std::pair<UINT, WPARAM>> g_loadingSeen;   // what reached the game's window procedure
std::vector<WPARAM> g_loadingSent;                    // what the next look lets in
int g_loadingLooks = 0;

__declspec(noinline) LRESULT CALLBACK FakeLoadingProc(HWND, UINT message, WPARAM wParam, LPARAM) {
    g_loadingSeen.emplace_back(message, wParam);
    return 7;
}
BOOL WINAPI FakePeek(MSG*, HWND, UINT, UINT, UINT remove) {
    if (remove == PM_NOREMOVE) ++g_loadingLooks;
    WNDPROC volatile proc = &FakeLoadingProc;
    for (const WPARAM state : std::exchange(g_loadingSent, {})) proc(nullptr, WM_ACTIVATE, state, 0);
    return FALSE;
}
BOOL WINAPI FakeGet(MSG*, HWND, UINT, UINT) { return TRUE; }
std::FILE* __cdecl FakeFileOpen(const char*, const char*) { return nullptr; }
std::size_t __cdecl FakeRead(void*, std::size_t, std::size_t count, std::FILE*) { return count; }

// --- The main menu: on screen, and the first load

int g_menuLoads = 0;
bool __fastcall FakeMenuLoad(void*, void*, const char* path) {
    ++g_menuLoads;
    return path != nullptr;
}

void TestMainMenuWatch() {
    using namespace ddmod::game;
    static FakeImports game{{"Load", reinterpret_cast<void*>(&FakeMenuLoad)}};
    static std::uint8_t object[0x40]{};
    static const std::uint8_t* pointer = nullptr;
    CHECK(!InstallMainMenuWatchAt(&pointer, &game, "NoSuch") && !MainMenuKnown() && !MainMenuOpen());
    CHECK(!InstallMainMenuWatchAt(nullptr, &game, "Load") && !MainMenuKnown());
    CHECK(InstallMainMenuWatchAt(&pointer, &game, "Load") && MainMenuKnown());
    CHECK(!MainMenuOpen());  // the object is not there yet
    pointer = object;
    CHECK(!MainMenuOpen());
    object[kMainMenuOpenOffset] = 1;
    CHECK(MainMenuOpen() && !GameBegun());
    const auto load = reinterpret_cast<decltype(&FakeMenuLoad)>(game.places[0].u1.Function);
    CHECK(load(nullptr, nullptr, "x") && g_menuLoads == 1 && GameBegun());
    CHECK(!load(nullptr, nullptr, nullptr) && GameBegun());
    InstallMainMenuWatchAt(nullptr, nullptr, nullptr);
}

void TestLoadingMessages() {
    using namespace ddmod;
    static FakeImports game{{"PeekMessageA", reinterpret_cast<void*>(&FakePeek)}, {"GetMessageA", reinterpret_cast<void*>(&FakeGet)},
                            {"fopen", reinterpret_cast<void*>(&FakeFileOpen)}, {"fread", reinterpret_cast<void*>(&FakeRead)}};
    CHECK(hooks::Init());
    CHECK(!features::InstallLoadingMessagesAt(reinterpret_cast<HMODULE>(&game), nullptr));
    CHECK(features::InstallLoadingMessagesAt(reinterpret_cast<HMODULE>(&game), reinterpret_cast<void*>(&FakeLoadingProc)));
    const auto peek = [] { MSG m; reinterpret_cast<decltype(&FakePeek)>(game.places[0].u1.Function)(&m, nullptr, 0, 0, PM_REMOVE); };
    const auto read = [] { return reinterpret_cast<decltype(&FakeRead)>(game.places[3].u1.Function)(nullptr, 1, 5, nullptr); };
    WNDPROC volatile proc = &FakeLoadingProc;
    using Seen = std::vector<std::pair<UINT, WPARAM>>;

    // In play: reading looks for nothing, the change of window reaches the game at once.
    peek();
    CHECK(read() == 5 && g_loadingLooks == 0);
    g_loadingSent = {WA_INACTIVE};
    peek();
    CHECK((g_loadingSeen == Seen{{WM_ACTIVATE, WA_INACTIVE}}));
    g_loadingSeen.clear();

    // Loading: reading looks, but not with every call; WM_ACTIVATE waits, other messages do not.
    Sleep(1100);
    g_loadingSent = {WA_INACTIVE, WA_ACTIVE};
    CHECK(read() == 5 && g_loadingLooks == 2 && g_loadingSeen.empty());
    CHECK(read() == 5 && g_loadingLooks == 2);
    CHECK(proc(nullptr, WM_ACTIVATE, WA_CLICKACTIVE, 0) == 0);  // from elsewhere: behind the others
    CHECK(proc(nullptr, WM_SIZE, 0, 0) == 7);
    CHECK((g_loadingSeen == Seen{{WM_SIZE, 0}}));
    g_loadingSeen.clear();
    std::thread([&] { read(); peek(); }).join();  // another thread: neither looks nor hands over
    CHECK(g_loadingLooks == 2 && g_loadingSeen.empty());
    peek();  // loading is over
    CHECK((g_loadingSeen == Seen{{WM_ACTIVATE, WA_INACTIVE}, {WM_ACTIVATE, WA_ACTIVE}, {WM_ACTIVATE, WA_CLICKACTIVE}}));
    g_loadingSeen.clear();
    peek();
    CHECK(g_loadingSeen.empty() && proc(nullptr, WM_ACTIVATE, WA_ACTIVE, 0) == 7);  // nothing waits any more
    hooks::Shutdown();
}

// --- Pause log: the game's two functions still do their work

struct FakeClock {
    std::uint8_t before[ddmod::features::kClockPauseField] = {};
    int pause = 0;
    __declspec(noinline) void Set() { pause = 1; }
    __declspec(noinline) void Clear() {
        if (counter <= 0) pause = 0;
    }
    static inline int counter = 0;
};

void TestPauseLog() {
    using namespace ddmod;
    void (FakeClock::*volatile set)() = &FakeClock::Set;
    void (FakeClock::*volatile clear)() = &FakeClock::Clear;
    const auto address = [](auto member) {
        void* target = nullptr;
        static_assert(sizeof(member) == sizeof(target));
        std::memcpy(&target, &member, sizeof(target));
        return target;
    };
    static FakeClock clock;
    static void* clockPointer = &clock;
    static int movie = 0;
    static std::uint8_t wasPaused = 0;
    features::PauseLogTargets targets{address(&FakeClock::Set), address(&FakeClock::Clear), &clockPointer, &FakeClock::counter, &movie, &wasPaused};
    CHECK(hooks::Init());
    CHECK(!features::InstallPauseLogAt({}));
    CHECK(features::InstallPauseLogAt(targets));
    (clock.*set)();
    CHECK(clock.pause == 1);
    FakeClock::counter = 1;
    (clock.*clear)();
    CHECK(clock.pause == 1);
    FakeClock::counter = 0;
    (clock.*clear)();
    CHECK(clock.pause == 0);
    hooks::Shutdown();
}

// --- The garden's key: the graveyard's gate does not take it

struct FakeInventory {
    __declspec(noinline) int Find(int number) { return number == 14 ? 3 : -1; }
};
struct FakeObjectMap {
    static inline FakeInventory inventory;
    static inline int (FakeInventory::*volatile find)(int) = &FakeInventory::Find;
    static inline int place = -2;
    __declspec(noinline) void* Use(int, int, void* object, void*, int, int) {
        place = (inventory.*find)(14);
        return object;
    }
};

void TestGardenKey() {
    using namespace ddmod;
    const auto address = [](auto member) {
        void* target = nullptr;
        static_assert(sizeof(member) == sizeof(target));
        std::memcpy(&target, &member, sizeof(target));
        return target;
    };
    // Placed objects: flags at 0x30, then the values of the properties they have.
    const auto placed = [](std::uint32_t flags, std::initializer_list<std::uint8_t> values) {
        std::vector<std::uint8_t> object(108);
        std::memcpy(object.data() + 0x30, &flags, sizeof(flags));
        std::copy(values.begin(), values.end(), object.begin() + 0x34);
        return object;
    };
    auto gate = placed(0x82212120, {0, 14, 3, 0xDB}), garden = placed(0x82212120, {0, 14, 3, 0xBB});
    auto nameless = placed(0x82212020, {0, 14, 3, 0xDB});
    const auto everything = placed(0x1FF, {1, 1, 2, 3, 4, 4, 5, 5, 6, 6, 7, 7, 3, 0xDB});
    CHECK(features::ObjectName(gate.data()) == 987 && features::ObjectName(garden.data()) == 955);
    CHECK(!features::ObjectName(nameless.data()) && features::ObjectName(everything.data()) == 987);

    // The table of names: header, number of names, each masked text, end, one byte, four numbers.
    const auto table = [](std::initializer_list<std::pair<std::string_view, std::uint32_t>> names) {
        std::vector<std::uint8_t> file(1 + 1 + 4 + 128 + 4);
        const auto number = [&](std::uint32_t v) { for (int i = 0; i < 4; ++i) file.push_back(static_cast<std::uint8_t>(v >> 8 * i)); };
        number(static_cast<std::uint32_t>(names.size()));
        for (const auto& [name, id] : names) {
            for (const char c : name) file.push_back(static_cast<std::uint8_t>(c ^ 0xAD));
            file.push_back(0xAD);
            file.push_back(0);
            for (const std::uint32_t v : {5u, id, 0u, 0u}) number(v);
        }
        return file;
    };
    auto file = table({{"OBJECT_a", 7}, {"OBJECT_gate", 987}});
    CHECK(features::StoryObjectNumber(file, "OBJECT_gate") == 987 && !features::StoryObjectNumber(file, "OBJECT_b"));
    file.resize(file.size() - 1);  // damaged
    CHECK(!features::StoryObjectNumber(file, "OBJECT_gate") && !features::StoryObjectNumber({}, "OBJECT_gate"));
    CHECK(!features::StoryObjectNumber(table({{"OBJECT_gate", 1}, {"OBJECT_gate", 2}}), "OBJECT_gate"));
    const auto installed = ReadBytes(L"C:\\dev\\rivellon-renewed\\dd-test\\main\\startup\\story.000");
    if (!installed.empty()) CHECK(features::StoryObjectNumber(installed, "OBJECT_rich_graveyard_gate2") == 987);

    static FakeObjectMap map;
    void* (FakeObjectMap::*volatile use)(int, int, void*, void*, int, int) = &FakeObjectMap::Use;
    const auto click = [&](void* object) {
        CHECK((map.*use)(0, 0, object, nullptr, 0, 0) == object);  // what the game returns arrives
        return FakeObjectMap::place;
    };
    CHECK(hooks::Init());
    CHECK(click(gate.data()) == 3);  // the original: the key fits
    CHECK(!features::InstallObjectUseFixesAt(address(&FakeObjectMap::Use), address(&FakeInventory::Find), {}));
    CHECK(features::InstallObjectUseFixesAt(address(&FakeObjectMap::Use), address(&FakeInventory::Find), {987, 0, 0}));
    CHECK(click(gate.data()) == -1);
    CHECK(click(garden.data()) == 3 && click(nameless.data()) == 3 && click(nullptr) == 3);
    hooks::Shutdown();
}

// --- Rob's bottle and Anthrabert's wine stay when they are used, also from a bag

void TestKeptItems() {
    using namespace ddmod;
    using features::ObjectUseNames;
    const auto address = [](auto member) {
        void* target = nullptr;
        static_assert(sizeof(member) == sizeof(target));
        std::memcpy(&target, &member, sizeof(target));
        return target;
    };
    using Object = std::vector<std::uint8_t>;
    const auto make = [](std::uint32_t flags, std::initializer_list<std::uint8_t> values) {
        Object object(108, 0xEE);
        std::memcpy(object.data() + 0x30, &flags, sizeof(flags));
        std::copy(values.begin(), values.end(), object.begin() + 0x34);
        return object;
    };
    const auto flags = [](const Object& object) {
        std::uint32_t value = 0;
        std::memcpy(&value, object.data() + 0x30, sizeof(value));
        return value;
    };
    // As they lie in saves: the bottle (name 1086), the wine (1144), both with property 9 (0x200).
    const Object bottle = make(0x1052380, {0x04, 0x3E, 0, 0});
    const Object wine = make(0x72381, {0, 17, 0x04, 0x78, 0, 40, 6});
    const Object placedWine = make(0x20072381, {0, 17, 0x04, 0x78, 0, 40, 6});  // at its place in a new game
    const Object potion = make(0x72281, {0, 17, 0, 40, 6});                     // no name
    const Object other = make(0x1052380, {0x04, 0x3F, 0, 0});                   // name 1087
    const Object stranger = make(0x1012380, {0x04, 0x3E, 0, 0});                // the bottle's name, no property 18
    const Object gate = make(0x82212320, {0, 14, 3, 0xDB});                     // 987, with property 9
    constexpr ObjectUseNames kBoth{0, 1086, 1144}, kBottleOnly{0, 1086, 0}, kWineOnly{0, 0, 1144};

    const auto kept = [&](const Object& before, const ObjectUseNames& names) {
        Object object = before;
        const bool changed = features::KeepWhenUsed(object.data(), names);
        Object expected = before;
        if (changed) expected[0x31] &= static_cast<std::uint8_t>(~0x02);  // this one bit and nothing else
        CHECK(object == expected);
        CHECK(!features::KeepWhenUsed(object.data(), names));  // corrected already: nothing left to do
        return changed;
    };
    CHECK(kept(bottle, kBoth) && kept(wine, kBoth) && kept(placedWine, kBoth));
    CHECK(kept(bottle, kBottleOnly) && !kept(wine, kBottleOnly));  // each with its own key only
    CHECK(!kept(bottle, kWineOnly) && kept(wine, kWineOnly));
    CHECK(!kept(bottle, {987, 0, 0}) && !kept(wine, {987, 0, 0}) && !kept(bottle, {}));
    CHECK(!kept(potion, kBoth) && !kept(potion, {}) && !kept(other, kBoth) && !kept(stranger, kBoth));
    CHECK(!kept(gate, {987, 1086, 1144}));

    // The keys and the names in the story.
    const auto installed = ReadBytes(L"C:\\dev\\rivellon-renewed\\dd-test\\main\\startup\\story.000");
    if (!installed.empty()) {
        for (int keys = 0; keys < 8; ++keys) {
            const auto names = features::ReadObjectUseNames(installed, keys & 1, keys & 2, keys & 4);
            CHECK(names.gate == (keys & 1 ? 987 : 0) && names.bottle == (keys & 2 ? 1086 : 0) &&
                  names.wine == (keys & 4 ? 1144 : 0));
        }
    }
    const auto unnamed = features::ReadObjectUseNames({}, true, true, true);
    CHECK(!unnamed.gate && !unnamed.bottle && !unnamed.wine);

    // The hook: once, whichever of the fixes are on.
    static FakeObjectMap map;
    void* (FakeObjectMap::*volatile use)(int, int, void*, void*, int, int) = &FakeObjectMap::Use;
    void* const useObject = address(&FakeObjectMap::Use);
    void* const findKey = address(&FakeInventory::Find);
    const auto click = [&](Object object) {
        CHECK((map.*use)(0, 0, object.data(), nullptr, 0, 0) == object.data());
        return !(flags(object) & 0x200);
    };
    struct Case {
        ObjectUseNames names;
        bool find, installs, keyKept;
    };
    for (const Case& c : {Case{{987, 1086, 1144}, true, true, true}, Case{kBoth, true, true, false},
                          Case{kBottleOnly, false, true, false}, Case{kWineOnly, false, true, false},
                          Case{{987, 0, 0}, true, true, true}, Case{{987, 1086, 1144}, false, true, false},
                          Case{{987, 0, 0}, false, false, false}, Case{{}, true, false, false}}) {
        CHECK(hooks::Init());
        CHECK(features::InstallObjectUseFixesAt(useObject, c.find ? findKey : nullptr, c.names) == c.installs);
        CHECK(hooks::IsEnabled("UseObject") == c.installs && hooks::IsEnabled("FindKey") == c.keyKept);
        CHECK(click(bottle) == (c.names.bottle != 0) && FakeObjectMap::place == 3);
        CHECK(click(wine) == (c.names.wine != 0) && !click(potion) && !click(other) && !click(stranger));
        CHECK(!click(gate) && FakeObjectMap::place == (c.keyKept ? -1 : 3));
        CHECK((map.*use)(0, 0, nullptr, nullptr, 0, 0) == nullptr);
        hooks::Shutdown();
    }
    CHECK(!features::InstallObjectUseFixesAt(nullptr, findKey, kBoth));
}

// --- The hero's gold after a payment by the story

struct FakePurse {
    int inventory, pool, gold;
    static inline int stack[3] = {};  // what really lies in the inventories
    static inline int counts = 0;
    __declspec(noinline) int Count() {
        ++counts;
        return gold = stack[inventory];
    }
};
struct FakeItemMessages {
    __declspec(noinline) void Remove(ddmod::features::RemoveRequest* request, int) {
        FakePurse::stack[request->inventory] -= request->amount == -1 ? 0 : request->amount;
        request->inventory = -7;  // the caller's memory may change
        request->amount = -1;
    }
};

void TestGoldCount() {
    using namespace ddmod;
    const auto address = [](auto member) {
        void* target = nullptr;
        static_assert(sizeof(member) == sizeof(target));
        std::memcpy(&target, &member, sizeof(target));
        return target;
    };
    static FakePurse purse[2] = {{0, 5, 0}, {1, 5, 0}};
    alignas(8) static std::uint8_t agent[3][0x300] = {}, table[0x20] = {};
    static void* list[4] = {agent[0], nullptr, agent[1], agent[2]};  // the last one without equipment object
    static void* tablePointer = table;
    const auto set = [](std::uint8_t* object, std::size_t offset, auto value) { std::memcpy(object + offset, &value, sizeof(value)); };
    set(table, features::kGoldAgentListField, static_cast<void**>(list));
    set(table, features::kGoldAgentCountField, 4);
    for (int i = 0; i < 3; ++i) {
        set(agent[i], features::kGoldEquipmentField, i < 2 ? static_cast<void*>(&purse[i]) : nullptr);
        set(agent[i], features::kGoldInventoryField, i);
        set(agent[i], features::kGoldPoolField, 5);
    }
    static FakeItemMessages messages;
    void (FakeItemMessages::*volatile remove)(features::RemoveRequest*, int) = &FakeItemMessages::Remove;
    const auto pay = [&](int inventory, int pool, int amount) {
        features::RemoveRequest request{inventory, 0, -1, pool, -1, amount};
        FakePurse::counts = 0;
        (messages.*remove)(&request, 0);
    };
    const auto reset = [&] {
        for (int i = 0; i < 3; ++i) FakePurse::stack[i] = 50000;
        purse[0].gold = purse[1].gold = 50000;
    };
    CHECK(hooks::Init());
    reset();
    pay(0, 5, 10000);
    CHECK(purse[0].gold == 50000);  // the bug, without the hook
    features::GoldCountTargets targets{address(&FakeItemMessages::Remove), address(&FakePurse::Count), nullptr};
    CHECK(!features::InstallGoldCountFixAt(targets) && !features::InstallGoldCountFixAt({}));
    targets.agentTable = &tablePointer;
    CHECK(features::InstallGoldCountFixAt(targets));
    reset();
    pay(0, 5, 10000);
    CHECK(purse[0].gold == 40000 && purse[1].gold == 50000 && FakePurse::counts == 1);
    pay(1, 5, 1);
    CHECK(purse[1].gold == 49999 && FakePurse::counts == 1);
    pay(0, 5, -1);  // a whole item: the game's own concern
    CHECK(FakePurse::counts == 0);
    pay(0, 6, 1);  // the same number in another pool: a chest
    CHECK(FakePurse::counts == 0);
    pay(2, 5, 1);  // an agent without equipment
    CHECK(FakePurse::counts == 0);
    tablePointer = nullptr;
    pay(0, 5, 1);
    CHECK(FakePurse::counts == 0);
    tablePointer = table;
    hooks::Shutdown();
}

// --- The equipment window: the left button let go over an empty slot does not close it

struct FakeEquipmentWindow {
    std::uint8_t bytes[0x200];
    // As the game: the right button closes after a short click; 1 = the window has used the click.
    __declspec(noinline) int Click(int button, int held, int x, int y) {
        const bool emptySlot = ddmod::features::InEmptyEquipmentSlot(this, x, y);
        if (x == 999) return Close(1);  // the window's close button
        if (button == 1 || emptySlot) return Close(held ? 0 : 1);
        return x == 310 ? 1 : 0;  // the slot with something in it, else the click goes on
    }
    int Close(int closed) {
        std::memcpy(bytes + ddmod::features::kEquipmentClosedField, &closed, sizeof(closed));
        return closed;
    }
};

void TestEquipmentClick() {
    using namespace ddmod;
    static FakeEquipmentWindow window;
    const auto set = [&](std::size_t offset, int slot, int value) { std::memcpy(window.bytes + offset + 4 * slot, &value, 4); };
    for (int i = 0; i < features::kEquipmentSlots; ++i) {
        set(features::kEquipmentSlotXField, i, 100 * i);
        set(features::kEquipmentSlotYField, i, 50);
        set(features::kEquipmentSlotWidthField, i, 40);
        set(features::kEquipmentSlotHeightField, i, 60);
        set(features::kEquipmentSlotPictureField, i, i == 3 ? 77 : -1);
    }
    CHECK(features::InEmptyEquipmentSlot(&window, 0, 50) && features::InEmptyEquipmentSlot(&window, 1039, 109));
    CHECK(!features::InEmptyEquipmentSlot(&window, 40, 50) && !features::InEmptyEquipmentSlot(&window, 0, 110));
    CHECK(!features::InEmptyEquipmentSlot(&window, -1, 50) && !features::InEmptyEquipmentSlot(&window, 0, 49));
    CHECK(!features::InEmptyEquipmentSlot(&window, 310, 60));  // something in it

    int (FakeEquipmentWindow::*volatile click)(int, int, int, int) = &FakeEquipmentWindow::Click;
    const auto closes = [&](int button, int x, int y, int before = 0) {
        set(features::kEquipmentClosedField, 0, before);
        (window.*click)(button, 0, x, y);
        int closed = 0;
        std::memcpy(&closed, window.bytes + features::kEquipmentClosedField, 4);
        return closed != 0;
    };
    void* target = nullptr;
    int (FakeEquipmentWindow::*const member)(int, int, int, int) = &FakeEquipmentWindow::Click;
    std::memcpy(&target, &member, sizeof(target));
    CHECK(closes(0, 10, 60));  // the bug, without the hook
    CHECK(hooks::Init());
    CHECK(features::InstallEquipmentClickFixAt(target));
    CHECK(!closes(0, 10, 60) && !closes(0, 310, 60) && !closes(0, 70, 60));
    CHECK(closes(1, 10, 60) && closes(1, 70, 60));  // the right button closes as ever
    CHECK(closes(0, 999, 0));                       // so does the close button
    CHECK(closes(0, 10, 60, 1));                    // closing already: not stopped
    // The game sends a click on into the world if the window has not used it, so the answer must arrive as it is.
    for (const log::Level level : {log::Level::Info, log::Level::Debug}) {
        log::SetLevel(level);
        const auto used = [&](int button, int held, int x) {
            set(features::kEquipmentClosedField, 0, 0);
            return (window.*click)(button, held, x, 60);
        };
        CHECK(used(0, 0, 10) == 1);  // the corrected click
        CHECK(used(0, 1, 10) == 0 && used(0, 0, 70) == 0 && used(0, 0, 310) == 1);
        CHECK(used(1, 0, 10) == 1 && used(1, 1, 10) == 0 && used(0, 0, 999) == 1);
    }
    log::SetLevel(log::Level::Info);
    hooks::Shutdown();
}

// --- A removed creature is no longer the one under the cursor

int g_highlighted = -1;
int g_highlightAtFree = 0;

// The game's agent table, as far as the function that frees an agent matters here.
struct FakeAgentTable {
    int agents[4] = {11, 12, 13, 14};
    __declspec(noinline) void Free(int number) {
        g_highlightAtFree = g_highlighted;
        agents[number] = 0;
    }
};

void TestHighlightCrash() {
    using namespace ddmod;
    // The place that reads the highlight without a check: its address stands there twice.
    const auto pattern = pattern::Parse(features::kHighlightUsePattern);
    CHECK(pattern.has_value());
    if (!pattern) return;
    std::vector<std::uint8_t> code = pattern->bytes;
    CHECK(code[features::kHighlightReadOperand - 1] == 0xA1);  // read into eax
    CHECK(code[features::kHighlightClearOperand - 2] == 0x89 && code[features::kHighlightClearOperand - 1] == 0x3D);
    for (std::size_t i = 0; i < 4; ++i) {
        CHECK(pattern->wildcard[features::kHighlightReadOperand + i] && pattern->wildcard[features::kHighlightClearOperand + i]);
    }
    const auto operand = [&](std::size_t offset, const int* address) { std::memcpy(code.data() + offset, &address, 4); };
    operand(features::kHighlightReadOperand, &g_highlighted);
    operand(features::kHighlightClearOperand, &g_highlighted);
    CHECK(features::HighlightOf(code.data()) == &g_highlighted);
    operand(features::kHighlightClearOperand, &g_highlightAtFree);
    CHECK(features::HighlightOf(code.data()) == nullptr);

    static FakeAgentTable table;
    void (FakeAgentTable::*volatile release)(int) = &FakeAgentTable::Free;
    void* target = nullptr;
    void (FakeAgentTable::*const member)(int) = &FakeAgentTable::Free;
    std::memcpy(&target, &member, sizeof(target));
    g_highlighted = 0;
    (table.*release)(0);
    CHECK(g_highlighted == 0 && table.agents[0] == 0);  // the bug, without the hook

    CHECK(hooks::Init());
    CHECK(!features::InstallHighlightCrashFixAt(target, nullptr));
    CHECK(features::InstallHighlightCrashFixAt(target, &g_highlighted));
    g_highlighted = 2;
    (table.*release)(1);
    CHECK(g_highlighted == 2 && table.agents[1] == 0 && table.agents[2] == 13);  // another creature: the highlight stays
    (table.*release)(2);
    CHECK(g_highlighted == -1 && g_highlightAtFree == -1 && table.agents[2] == 0);  // forgotten before it is freed
    (table.*release)(3);
    CHECK(g_highlighted == -1 && table.agents[3] == 0);  // nothing highlighted
    hooks::Shutdown();
}

// --- Temporary copies of a game that still runs are kept

void TestTempCopyOwner() {
    using namespace ddmod;
    namespace fs = std::filesystem;
    const std::wstring prefix = L"ddmod_test_copy-" + std::to_wstring(GetCurrentProcessId()) + L"-";
    wchar_t self[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION other{};
    CHECK(CreateProcessW(self, nullptr, nullptr, nullptr, FALSE, CREATE_SUSPENDED | CREATE_NO_WINDOW, nullptr, nullptr,
                         &startup, &other));
    if (!other.hProcess) return;
    const auto file = [&](const std::wstring& end) { return fs::temp_directory_path() / (prefix + end + L".tmp"); };
    const fs::path running = file(std::to_wstring(other.dwProcessId)), own = file(std::to_wstring(GetCurrentProcessId())),
                   odd = file(L"x");
    for (const fs::path& path : {running, own, odd}) std::ofstream(path) << "copy";
    tempcopy::RemoveOld(prefix);
    CHECK(fs::exists(running) && !fs::exists(own) && !fs::exists(odd));
    TerminateProcess(other.hProcess, 0);
    WaitForSingleObject(other.hProcess, 5000);
    CloseHandle(other.hThread);
    CloseHandle(other.hProcess);
    tempcopy::RemoveOld(prefix);
    CHECK(!fs::exists(running));
}

// --- Load window: closing it leaves the pause as it was before

struct FakeLoadWindow {
    int mode = 0;
    static inline FakeClock* clock = nullptr;
    __declspec(noinline) FakeLoadWindow* Create(int newMode) {
        ++FakeClock::counter;
        mode = newMode;
        return this;
    }
    __declspec(noinline) void Destroy() {
        --FakeClock::counter;
        mode = 0;
        clock->pause = 1;
    }
};

void TestLoadWindowPause() {
    using namespace ddmod;
    FakeLoadWindow* (FakeLoadWindow::*volatile create)(int) = &FakeLoadWindow::Create;
    void (FakeLoadWindow::*volatile destroy)() = &FakeLoadWindow::Destroy;
    const auto address = [](auto member) {
        void* target = nullptr;
        static_assert(sizeof(member) == sizeof(target));
        std::memcpy(&target, &member, sizeof(target));
        return target;
    };
    static FakeClock clock;
    static void* clockPointer = nullptr;
    FakeLoadWindow window;
    FakeLoadWindow::clock = &clock;
    clockPointer = &clock;
    FakeClock::counter = 0;
    const auto openAndClose = [&](int pauseBefore) {
        clock.pause = pauseBefore;
        CHECK((window.*create)(1) == &window && window.mode == 1);
        (window.*destroy)();
        CHECK(FakeClock::counter == 0);
        return clock.pause;
    };
    CHECK(openAndClose(0) == 1);  // the bug, without the hook
    CHECK(hooks::Init());
    static int mark = 0;
    features::LoadWindowPauseTargets targets{address(&FakeLoadWindow::Create), address(&FakeLoadWindow::Destroy),
                                             address(&FakeClock::Clear), &clockPointer, nullptr};
    CHECK(!features::InstallLoadWindowPauseFixAt({}, true, true));
    CHECK(!features::InstallLoadWindowPauseFixAt(targets, true, true));  // no mark, no save window fix
    CHECK(features::InstallLoadWindowPauseFixAt(targets, true, false));
    CHECK(openAndClose(0) == 0);  // menu: no pause left
    CHECK(openAndClose(1) == 1);  // paused before, paused after
    CHECK(openAndClose(0) == 0);
    hooks::Shutdown();

    targets.ownPause = &mark;
    CHECK(hooks::Init());
    CHECK(features::InstallLoadWindowPauseFixAt(targets, false, true));
    mark = 1;
    CHECK(openAndClose(1) == 0);  // the game's own pause ends
    CHECK(mark == 0);             // no mark left over from a cancelled window
    CHECK(openAndClose(1) == 1);  // the player's pause stays
    CHECK(openAndClose(0) == 1);  // LoadWindowPause=0: as in the original
    hooks::Shutdown();
}

// --- Movies: the volume from the game's settings

std::vector<std::uint8_t> SoundConfig(float effects, float voices, float music, float surroundings) {
    std::vector<std::uint8_t> data(32, 0);
    const float values[] = {effects, voices, music, 0.0f, surroundings};
    std::memcpy(data.data() + 12, values, sizeof(values));
    data[24] = 1;
    return data;
}

struct FakeBink {
    std::string path;
    std::uint32_t flags = 0;
    int volume = -1;
} g_fakeBink;
bool g_fakeBinkFails = false;
void* __stdcall FakeBinkOpen(const char* path, std::uint32_t flags) {
    g_fakeBink = {path, flags, -1};
    return g_fakeBinkFails ? nullptr : &g_fakeBink;
}
void __stdcall FakeBinkSetVolume(void* bink, std::uint32_t track, std::int32_t volume) {
    CHECK(bink == &g_fakeBink && track == 0);
    g_fakeBink.volume = volume;
}

void TestMovieVolume() {
    using namespace ddmod;
    namespace fs = std::filesystem;
    CHECK(features::MovieVolume(SoundConfig(1.0f, 0.5f, 0.4f, 0.65f)) == 32768);
    CHECK(features::MovieVolume(SoundConfig(0.0f, 0.5f, 0.0f, 0.0f)) == 16384);
    CHECK(features::MovieVolume(SoundConfig(0.0f, 0.0f, 0.25f, 0.0f)) == 8192);
    CHECK(features::MovieVolume(SoundConfig(0.0f, 0.0f, 0.0f, 0.75f)) == 24576);
    CHECK(features::MovieVolume(SoundConfig(0.0f, 0.0f, 0.0f, 0.0f)) == 0);
    CHECK(!features::MovieVolume(SoundConfig(1.5f, 0.0f, 0.0f, 0.0f)));
    CHECK(!features::MovieVolume(SoundConfig(0.0f, -0.1f, 0.0f, 0.0f)));
    CHECK(!features::MovieVolume(SoundConfig(0.0f, 0.0f, std::nanf(""), 0.0f)));
    const std::vector<std::uint8_t> whole = SoundConfig(1, 1, 1, 1);
    CHECK(!features::MovieVolume(std::span(whole).first(31)) && !features::MovieVolume({}));

    // Any import of this program stands in for the game's import of BinkOpen.
    const char* import = "GetCurrentProcessId";
    const fs::path file = fs::temp_directory_path() / std::format("ddmod_sound_{}.cfg", GetCurrentProcessId());
    const auto write = [&](const std::vector<std::uint8_t>& data) {
        std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    };
    const HMODULE self = GetModuleHandleW(nullptr);
    void** place = imports::Find(self, import);
    CHECK(place != nullptr);
    CHECK(imports::Find(self, "NoSuchFunction") == nullptr);
    if (!place) return;
    void* const real = *place;
    void* before = nullptr;
    CHECK(imports::Redirect(self, import, reinterpret_cast<void*>(&FakeBinkOpen), &before) && before == real);
    CHECK(!features::InstallMovieVolumeAt(self, import, nullptr, file));
    CHECK(!features::InstallMovieVolumeAt(self, "NoSuchFunction", &FakeBinkSetVolume, file));
    CHECK(features::InstallMovieVolumeAt(self, import, &FakeBinkSetVolume, file));
    const auto open = [&](const char* path) {
        return reinterpret_cast<features::BinkOpenFn>(*static_cast<void* volatile*>(place))(path, 7);
    };
    // Without the file the movie stays as it is; the settings are read anew for each movie.
    CHECK(open("static\\a.bik") == &g_fakeBink && g_fakeBink.path == "static\\a.bik" && g_fakeBink.flags == 7);
    CHECK(g_fakeBink.volume == -1);
    write(SoundConfig(0.25f, 0.5f, 0.0f, 0.0f));
    CHECK(open("b.bik") == &g_fakeBink && g_fakeBink.volume == 16384);
    write(SoundConfig(0.0f, 0.0f, 0.0f, 0.0f));
    CHECK(open("b.bik") == &g_fakeBink && g_fakeBink.volume == 0);
    g_fakeBinkFails = true;  // no movie: nothing to set
    CHECK(open("c.bik") == nullptr && g_fakeBink.volume == -1);
    g_fakeBinkFails = false;
    CHECK(imports::Redirect(self, import, real, &before));
    fs::remove(file);
}

// A frame with a guard behind every row and behind the last one.
struct FakeFrame {
    std::vector<std::uint8_t> bytes;
    ddmod::overlay::SurfaceView view;
    FakeFrame(int width, int height, ddmod::overlay::PixelFormat format) {
        const int size = format == ddmod::overlay::PixelFormat::Xrgb8888 ? 4 : 2;
        view = {nullptr, width * size + 6, width, height, format};
        bytes.assign(static_cast<std::size_t>(view.pitch) * height, 0xEE);
        view.pixels = bytes.data();
    }
    ddmod::overlay::Rgb At(int x, int y) const {
        std::uint32_t pixel = 0;
        const int size = view.format == ddmod::overlay::PixelFormat::Xrgb8888 ? 4 : 2;
        std::memcpy(&pixel, view.pixels + y * view.pitch + x * size, size);
        return ddmod::overlay::Unpack(view.format, pixel);
    }
    bool GuardsWhole() const {
        for (int y = 0; y < view.height; ++y) {
            for (int i = 1; i <= 6; ++i) {
                if (view.pixels[(y + 1) * view.pitch - i] != 0xEE) return false;
            }
        }
        return true;
    }
};

void TestMovieScaler() {
    using namespace ddmod::features;
    using ddmod::overlay::PixelFormat;
    using ddmod::overlay::Rgb;
    CHECK(FitMovie(640, 480, 1280, 800) == (MovieRect{106, 0, 1067, 800}));
    CHECK(FitMovie(640, 480, 1920, 1080) == (MovieRect{240, 0, 1440, 1080}));
    CHECK(FitMovie(640, 480, 640, 480) == (MovieRect{0, 0, 640, 480}));
    CHECK(FitMovie(640, 480, 1280, 1024) == (MovieRect{0, 32, 1280, 960}));
    CHECK(FitMovie(1920, 1080, 640, 480) == (MovieRect{0, 60, 640, 360}));

    const auto same = [](Rgb a, Rgb b) { return a.r == b.r && a.g == b.g && a.b == b.b; };
    std::vector<std::uint8_t> source(40 * 30 * 4);
    const auto fill = [&](auto color) {
        for (int y = 0; y < 30; ++y) {
            for (int x = 0; x < 40; ++x) {
                const Rgb c = color(x, y);
                const std::uint8_t p[4] = {c.b, c.g, c.r, 0};
                std::memcpy(&source[(y * 40 + x) * 4], p, 4);
            }
        }
    };
    MovieScaler scaler;
    // One color stays that color, the borders are black, nothing is written beside the rows.
    for (const PixelFormat format : {PixelFormat::Xrgb8888, PixelFormat::Rgb565, PixelFormat::Rgb555}) {
        for (const auto& size : {std::pair{161, 97}, std::pair{41, 90}, std::pair{40, 30}, std::pair{17, 11}, std::pair{1, 1}}) {
            for (const Rgb color : {Rgb{255, 255, 255}, Rgb{0, 0, 0}, Rgb{255, 0, 0}, Rgb{0, 255, 0}, Rgb{0, 0, 255}}) {
                fill([&](int, int) { return color; });
                FakeFrame frame(size.first, size.second, format);
                scaler.Draw(source.data(), 160, 40, 30, frame.view);
                const MovieRect r = FitMovie(40, 30, size.first, size.second);
                int wrong = 0;
                for (int y = 0; y < size.second; ++y) {
                    for (int x = 0; x < size.first; ++x) {
                        const bool inside = x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
                        wrong += !same(frame.At(x, y), inside ? color : Rgb{});
                    }
                }
                CHECK(wrong == 0 && frame.GuardsWhole());
            }
        }
    }
    // The same size: the same picture.
    const auto noise = [](int x, int y) {
        const unsigned n = static_cast<unsigned>(x * 7919 + y * 104729) * 2654435761u;
        return Rgb{static_cast<std::uint8_t>(n >> 24), static_cast<std::uint8_t>(n >> 16), static_cast<std::uint8_t>(n >> 8)};
    };
    fill(noise);
    FakeFrame equal(40, 30, PixelFormat::Xrgb8888);
    scaler.Draw(source.data(), 160, 40, 30, equal.view);
    int wrong = 0;
    for (int y = 0; y < 30; ++y) {
        for (int x = 0; x < 40; ++x) wrong += !same(equal.At(x, y), noise(x, y));
    }
    CHECK(wrong == 0);
    // A slope stays a slope when it gets larger or smaller, and lies where it should.
    fill([](int x, int y) { return Rgb{static_cast<std::uint8_t>(x * 6), static_cast<std::uint8_t>(y * 8), 100}; });
    for (const auto& size : {std::pair{200, 150}, std::pair{20, 15}}) {
        FakeFrame frame(size.first, size.second, PixelFormat::Xrgb8888);
        scaler.Draw(source.data(), 160, 40, 30, frame.view);
        double worst = 0;
        const double step = 40.0 / size.first;
        for (int y = size.second / 5; y < size.second * 4 / 5; ++y) {
            for (int x = size.first / 5; x < size.first * 4 / 5; ++x) {
                const Rgb c = frame.At(x, y);
                worst = std::max({worst, std::abs(c.r - ((x + 0.5) * step - 0.5) * 6), std::abs(c.g - ((y + 0.5) * step - 0.5) * 8), std::abs(c.b - 100.0)});
            }
        }
        CHECK(worst <= 0.6);
    }
    // 16 bits: a shade between two steps is mixed from both, right on average.
    fill([](int, int) { return Rgb{101, 101, 101}; });
    FakeFrame mixed(160, 120, PixelFormat::Rgb565);
    scaler.Draw(source.data(), 160, 40, 30, mixed.view);
    double sum[3] = {};
    for (int y = 0; y < 120; ++y) {
        for (int x = 0; x < 160; ++x) {
            const Rgb c = mixed.At(x, y);
            sum[0] += c.r, sum[1] += c.g, sum[2] += c.b;
        }
    }
    for (const double channel : sum) CHECK(std::abs(channel / (160 * 120) - 101) < 0.6);
}

FakeFrame* g_movieFrame = nullptr;
int g_movieLocks = 0;
std::int32_t g_binkSkips = 0;
void* g_binkDest = nullptr;
std::int32_t __stdcall FakeBinkCopy(void* bink, void* dest, std::int32_t pitch, std::uint32_t destHeight, std::uint32_t x,
                                    std::uint32_t y, std::uint32_t flags) {
    const auto* size = static_cast<const std::uint32_t*>(bink);
    g_binkDest = dest;
    if (g_movieFrame && !g_binkSkips) {
        CHECK(pitch == static_cast<std::int32_t>(size[0]) * 4 && destHeight == size[1] && x == 0 && y == 0 && flags == 0x80000003);
        for (std::uint32_t i = 0; i < size[0] * size[1]; ++i) static_cast<std::uint32_t*>(dest)[i] = 0x00FF0000;
    } else if (!g_movieFrame) {
        CHECK(pitch == 77 && destHeight == 480 && x == 5 && y == 6 && flags == 0x8000000A);
    }
    return g_binkSkips;
}

std::array<int, 3> g_playerArguments{};
__declspec(noinline) int __cdecl FakeMoviePlayer(const char* file, int maySwitch, int switchBack, int cannotSkip) {
    CHECK(std::strcmp(file, "a.bik") == 0);
    g_playerArguments = {maySwitch, switchBack, cannotSkip};
    return 9;
}

void TestMovieScreen() {
    using namespace ddmod;
    const char* import = "GetCurrentProcessId";  // stands in for the game's import, as in TestMovieVolume
    const HMODULE self = GetModuleHandleW(nullptr);
    void** place = imports::Find(self, import);
    CHECK(place != nullptr);
    if (!place) return;
    void* const real = *place;
    void* before = nullptr;
    CHECK(imports::Redirect(self, import, reinterpret_cast<void*>(&FakeBinkCopy), &before));
    const auto lock = [](overlay::SurfaceView& view) {
        if (!g_movieFrame) return false;
        view = g_movieFrame->view;
        ++g_movieLocks;
        return true;
    };
    CHECK(!features::InstallMovieScreenAt(self, "NoSuchFunction", lock, [] { --g_movieLocks; }));
    CHECK(features::InstallMovieScreenAt(self, import, lock, [] { --g_movieLocks; }));
    const auto copy = [&](void* bink, void* dest) {
        return reinterpret_cast<features::BinkCopyToBufferFn>(*static_cast<void* volatile*>(place))(bink, dest, 77, 480, 5, 6, 0x8000000A);
    };
    std::uint32_t movie[2] = {64, 48};
    int dest = 0;
    // No frame: Bink draws where the game wants it; the game has none either: Bink is not called.
    CHECK(copy(movie, &dest) == 0 && g_binkDest == &dest);
    CHECK(copy(movie, nullptr) == 1 && g_binkDest == &dest);
    FakeFrame frame(200, 100, overlay::PixelFormat::Rgb565);
    g_movieFrame = &frame;
    CHECK(copy(movie, &dest) == 0 && g_binkDest != &dest && g_movieLocks == 0);
    CHECK(frame.At(100, 50).r == 255 && frame.At(100, 50).g == 0 && frame.At(34, 0).r == 255 && frame.At(32, 0).r == 0);
    // A frame Bink left out is not drawn and is reported as such.
    std::fill(frame.bytes.begin(), frame.bytes.end(), std::uint8_t{0x11});
    g_binkSkips = 1;
    CHECK(copy(movie, &dest) == 1 && g_movieLocks == 0 && frame.bytes[1000] == 0x11);
    g_binkSkips = 0;
    g_movieFrame = nullptr;
    CHECK(imports::Redirect(self, import, real, &before));

    // The player may switch the screen only while the mod cannot draw.
    static bool canDraw = true;
    int (__cdecl *volatile player)(const char*, int, int, int) = &FakeMoviePlayer;
    CHECK(hooks::Init());
    CHECK(features::InstallMoviePlayerAt(reinterpret_cast<void*>(&FakeMoviePlayer), [] { return canDraw; }));
    CHECK(player("a.bik", 1, 1, 0) == 9 && g_playerArguments == (std::array{0, 0, 0}));
    CHECK(player("a.bik", 1, 0, 1) == 9 && g_playerArguments == (std::array{0, 0, 1}));
    canDraw = false;
    CHECK(player("a.bik", 1, 1, 0) == 9 && g_playerArguments == (std::array{1, 1, 0}));
    CHECK(player("a.bik", 1, 0, 1) == 9 && g_playerArguments == (std::array{1, 0, 1}));
    hooks::Shutdown();
}

// The Russian edition 1.0061 has places of its own for the video player and the movie flag.
void TestMovieSignatures() {
    using namespace ddmod;
    struct Place {
        const char* text;
        std::uint32_t rva;
        std::uint32_t flag;  // 0: no flag in it
        bool shared = false;  // the other edition has the same code
    };
    const Place main[] = {{features::kMoviePlayerPattern.data(), features::kMoviePlayerRva, 0},
                          {features::kActivateEndsMoviePattern.data(), features::kActivateEndsMovieRva, 0x658CE0},
                          {features::kFirstStartPattern.data(), features::kFirstStartRva, 0, true}};
    const Place russian[] = {{features::kMoviePlayerPattern1061.data(), features::kMoviePlayerRva1061, 0},
                             {features::kMovieBeginsPattern1061.data(), features::kMovieBeginsRva1061, 0x749010}};
    const auto check = [](const wchar_t* path, const char* hash, std::span<const Place> own, std::span<const Place> other) {
        const auto exe = ReadBytes(path);
        if (exe.empty() || sha256::ToHex(sha256::Of(exe)) != hash) {
            std::printf("note: %ls missing or another build - movie signatures not checked\n", path);
            return;
        }
        for (const Place& place : own) {
            const auto found = pattern::FindAll(exe, *pattern::Parse(place.text));
            CHECK(found.size() == 1);
            if (found.size() != 1) continue;
            CHECK(FileOffsetToRva(exe, found[0]) == place.rva);
            std::uint32_t flag = 0;
            std::memcpy(&flag, exe.data() + found[0] + features::kMoviePlayingOperandOffset, sizeof(flag));
            CHECK(place.flag == 0 || flag == place.flag);
        }
        for (const Place& place : other) CHECK(place.shared || pattern::FindAll(exe, *pattern::Parse(place.text)).empty());
    };
    check(L"C:\\dev\\rivellon-renewed\\dd-test\\div.exe", "CD9F7A07C7A605C21052B3517346C7A63083063FB491276A3E4C9836C9B42A67", main, russian);
    check(L"C:\\dev\\rivellon-renewed\\dd-gog-clean\\app\\div.exe", "404C957666DB7D63C8B9181F8B62B445478C607777641CC225D23474D8E9CBF5", main, russian);
    check(L"C:\\dev\\rivellon-renewed\\dd-test-ru\\div.exe", "90599AC1C2F9CC48BF83AEDB9850BA5B487B487E286D3B26C6E7967F0D928E68", russian, main);
}

// --- Story fixes: a small story with the faulty rules, in the game's file format

struct StoryCondition {
    std::uint8_t kind;  // of the node: fact or event
    bool negated;
    const char* name;
    std::vector<ddmod::game::story::Blob> values;  // empty = any
};
struct StoryRule {
    std::vector<StoryCondition> conditions;
    std::vector<ddmod::game::story::Blob> actions;
};
struct StoryGoal {
    const char* name;
    std::vector<StoryRule> rules;
    std::vector<ddmod::game::story::Blob> init = {};
    std::vector<ddmod::game::story::Blob> exit = {};
};

// Puts goals together the way the game's story compiler lays them out (docs/re/story-fixes.md).
std::vector<std::uint8_t> BuildStory(const std::vector<StoryGoal>& goals) {
    using namespace ddmod::game::story;
    struct Source {
        std::string name;
        std::size_t arity;
        std::uint8_t kind;
        std::uint32_t calls = 0;
        std::vector<Connection> wires;
    };
    // Functions that only actions use have no node (kind 0).
    std::vector<Source> sources{{"PreStartDialog", 2, kEvent},           {"Triggered", 1, kFact},
                                {"StopStoryWeather", 2, 0},              {"ShiftToNpc", 1, 0},
                                {"CheckMoneySetsDialogEvent", 1, 0},     {"StartScene", 1, 0},
                                {"EndScene", 1, 0},                      {"SetStoryNpc", 2, 0},
                                {"PutObjectInInventory", 2, 0},          {"SetObjectVisibility", 2, 0},
                                {"StoryStarts", 2, kEvent},              {"SetObjectBitProperty", 3, 0},
                                {"TradeStats", 8, kFact},                {"RegenerateTradeItems", 3, kFact},
                                {"SetTradeStats", 8, 0},                 {"SetImmortal", 2, 0},
                                {"LaunchTimer", 3, 0},                   {"SceneStarted", 1, kFact},
                                {"DialogEnds", 3, kEvent},               {"NpcKilled", 1, kEvent},
                                {"Dead", 1, kFact},                      {"ObjectState", 2, kFact},
                                {"IsStoryNpc", 1, kFact},                {"NoReputationEffects", 1, kFact},
                                {"Sees", 2, kFact},                      {"ObjectDropped", 1, kEvent},
                                {"NpcHasObject", 2, kFact},              {"NoDefaultBehavior", 1, kFact},
                                {"EnableDefaultBehavior", 2, 0},         {"SetAndRememberDialogEvent", 2, 0},
                                {"InterfaceDisabled", 2, 0},             {"Unlock", 1, 0},
                                {"IsHostile", 1, kFact},                 {"KillMonstersInRegion", 1, 0},
                                {"SetQuestFailed", 1, 0},                {"StartScriptFrame", 2, 0},
                                {"SetAndStartDialog", 2, 0, 10},         {"SetAndStartDialog", 3, 0},
                                {"TransferBetweenInventories", 3, 0},    {"DialogEnds", 1, kEvent}};
    const auto sourceOf = [&](const StoryCondition& condition) {
        for (std::size_t i = 0; i < sources.size(); ++i) {
            if (sources[i].name == condition.name && sources[i].arity == condition.values.size()) return i;
        }
        sources.push_back({condition.name, condition.values.size(), condition.kind});
        return sources.size() - 1;
    };
    for (const StoryGoal& goal : goals) {
        for (const StoryRule& rule : goal.rules) {
            for (const StoryCondition& condition : rule.conditions) sourceOf(condition);
        }
    }

    // Node number = source index + 1 (a node without wires for those that have none), then the rules'.
    const auto sourceCount = static_cast<std::uint32_t>(sources.size());
    std::uint32_t nodes = sourceCount, adaptors = 0;
    Blob nodeBytes, adaptorBytes;
    const auto adaptorFor = [&](const StoryCondition* condition) {
        Append(adaptorBytes, Number(++adaptors));
        Blob fixed;
        std::uint8_t count = 0;
        for (std::size_t i = 0; condition && i < condition->values.size(); ++i) {
            if (condition->values[i].empty()) continue;
            fixed.push_back(static_cast<std::uint8_t>(i));
            Append(fixed, condition->values[i]);
            ++count;
        }
        adaptorBytes.push_back(count);
        Append(adaptorBytes, fixed);
        const std::size_t columns = condition ? condition->values.size() : 0;
        adaptorBytes.push_back(static_cast<std::uint8_t>(columns));
        adaptorBytes.insert(adaptorBytes.end(), columns, 0xFF);
        adaptorBytes.push_back(0);
        return adaptors;
    };
    const auto begin = [&](std::uint8_t kind, std::uint32_t number) {
        nodeBytes.push_back(kind);
        Append(nodeBytes, Number(number));
        Append(nodeBytes, Number(0));
        Append(nodeBytes, Name(""));
    };
    std::uint32_t goalId = 0;
    for (const StoryGoal& goal : goals) {
        ++goalId;
        for (const StoryRule& rule : goal.rules) {
            const auto& conditions = rule.conditions;
            const auto joins = static_cast<std::uint32_t>(conditions.size() - 1);
            const std::uint32_t ruleNode = nodes + joins + 1;
            std::uint32_t left = static_cast<std::uint32_t>(sourceOf(conditions[0])) + 1;
            std::uint32_t leftAdaptor = adaptorFor(&conditions[0]);
            Connection feeds{0, 0, 0};
            const std::uint32_t source = conditions[0].kind == kFact ? 1u : 0u;  // none if it starts with an event
            sources[left - 1].wires.push_back(joins ? Connection{nodes + 1, 1, goalId} : Connection{ruleNode, 0, goalId});
            for (std::uint32_t j = 1; j <= joins; ++j) {
                const std::uint32_t join = ++nodes;
                const auto right = static_cast<std::uint32_t>(sourceOf(conditions[j])) + 1;
                const std::uint32_t rightAdaptor = adaptorFor(&conditions[j]);
                sources[right - 1].wires.push_back({join, 2, goalId});
                begin(conditions[j].negated ? kAndNot : kAnd, join);
                Append(nodeBytes, Wire(j == joins ? Connection{ruleNode, 0, goalId} : Connection{join + 1, 1, goalId}));
                for (const std::uint32_t value : {left, right, leftAdaptor, rightAdaptor, source}) Append(nodeBytes, Number(value));
                Append(nodeBytes, Wire(feeds));
                nodeBytes.push_back(2);
                Append(nodeBytes, Number(right));
                Append(nodeBytes, Wire({join, 2, goalId}));
                if (source) feeds = {join, 2, goalId};
                nodeBytes.push_back(1);
                left = join;
                leftAdaptor = adaptorFor(nullptr);
            }
            begin(kRule, ++nodes);
            Append(nodeBytes, Wire({}));
            for (const std::uint32_t value : {left, leftAdaptor, source}) Append(nodeBytes, Number(value));
            Append(nodeBytes, Wire(feeds));
            nodeBytes.push_back(2);
            Append(nodeBytes, Number(static_cast<std::uint32_t>(rule.actions.size())));
            for (const Blob& action : rule.actions) Append(nodeBytes, action);
            nodeBytes.push_back(0);
            Append(nodeBytes, Number(1000 + nodes));
        }
    }

    Blob file{0};
    for (const char c : std::string_view("Osiris save file dd. Version 1.4.")) file.push_back(static_cast<std::uint8_t>(c));
    Append(file, {0, 1, 4, 0, 0});
    file.insert(file.end(), 128 + 4, 0);
    Append(file, Number(0));  // names
    Append(file, Number(sourceCount));
    for (std::uint32_t i = 0; i < sourceCount; ++i) {
        Append(file, Number(0));
        Append(file, Number(static_cast<std::uint32_t>(sources[i].wires.size())));
        Append(file, Number(sources[i].calls));
        Append(file, Number(i + 1));
        file.insert(file.end(), 17, 0);
        Append(file, Name(sources[i].name));
        Append(file, Number(1));
        file.push_back(0);
        file.push_back(static_cast<std::uint8_t>(sources[i].arity));
        for (std::size_t value = 0; value < sources[i].arity; ++value) Append(file, Number(kNpc));
    }
    Append(file, Number(nodes));
    for (std::uint32_t i = 0; i < sourceCount; ++i) {
        file.push_back(sources[i].kind ? sources[i].kind : kEvent);
        Append(file, Number(i + 1));
        Append(file, Number(0));
        Append(file, Name(sources[i].name));
        file.push_back(static_cast<std::uint8_t>(sources[i].arity));
        Append(file, Number(static_cast<std::uint32_t>(sources[i].wires.size())));
        for (const Connection& wire : sources[i].wires) Append(file, Wire(wire));
    }
    Append(file, nodeBytes);
    Append(file, Number(adaptors));
    Append(file, adaptorBytes);
    Append(file, Number(1));  // one table of facts: one column, one row
    Append(file, {1, 0, 0, 0, 1, 4, 0, 0, 0, 1, 0, 0, 0, 1});
    Append(file, Object(kNpc, "NPC_Hero"));
    Append(file, Number(static_cast<std::uint32_t>(goals.size())));
    for (std::uint32_t i = 0; i < goals.size(); ++i) {
        Append(file, Number(i + 1));
        Append(file, Name(goals[i].name));
        file.insert(file.end(), 1 + 4 + 4 + 1, 0);
        Append(file, Number(static_cast<std::uint32_t>(goals[i].init.size())));
        for (const Blob& action : goals[i].init) Append(file, action);
        Append(file, Number(static_cast<std::uint32_t>(goals[i].exit.size())));
        for (const Blob& action : goals[i].exit) Append(file, action);
    }
    Append(file, Number(0));
    return file;
}

// The crypt of the holy weapons: four tombs, and the statue that asks whether one was ever opened.
StoryGoal FaultyCrypt() {
    using namespace ddmod::game::story;
    const Blob hero = Object(kNpc, "NPC_Hero"), ready = String("Holy Weapon ready");
    StoryGoal goal{"Ancient_Crypt", {}};
    StoryRule accepts{{{kEvent, false, "NpcEntersRegion", {hero, Object(kRegion, "REGION_Holy_Weapon_Statue")}},
                       {kFact, true, "Triggered", {ready}}},
                      {Action("Triggered", {ready})}};
    for (int i = 1; i <= 4; ++i) {
        const Blob mummy = Object(kNpc, i < 4 ? "NPC_Mummy" + std::to_string(i) : "NPC_Greater_Mummy");
        const Blob mark = String("Mummy in Crypt" + std::to_string(i));
        const Blob tomb = Object(kObject, "OBJECT_Z_Tome" + std::to_string(i));
        goal.rules.push_back({{{kFact, false, "Dead", {mummy}}}, {Not(Action("MummyAlive", {mummy}))}});
        goal.rules.push_back({{{kEvent, false, "ObjectUsed", {tomb, hero}},
                               {kFact, true, "Triggered", {mark}},
                               {kFact, true, "Dead", {mummy}}},
                              {Action("Triggered", {mark}), Action("MummyAlive", {mummy})}});
        accepts.conditions.push_back({kFact, true, "Triggered", {mark}});
    }
    goal.rules.push_back(accepts);
    return goal;
}

// The end of the scene with Cybu waits for the walks of Ralph and of both guards.
StoryGoal FaultyArrest() {
    using namespace ddmod::game::story;
    StoryGoal goal{"Cybu Meeting with Ralph II", {}};
    StoryRule ends{{}, {Action("EndScene", {Integer(69)})}};
    for (const auto& [name, walk] : {std::pair{"NPC_Guard_Arrest_Cybu_1", "Guard Arrest Cybu 1 leave Cybu Meeting"},
                                     {"NPC_Guard_Arrest_Cybu_2", "Guard Arrest Cybu 2 leave Cybu Meeting"},
                                     {"NPC_Cmdr_Ralph", "Ralph move to Watch"}}) {
        const Blob person = Object(kNpc, name);
        goal.rules.push_back({{{kEvent, false, "NpcScriptFrameFinished", {person, String(walk)}}},
                              {Action("LeftAbandonedHouse", {person})}});
        ends.conditions.insert(ends.conditions.begin() + (name == std::string("NPC_Cmdr_Ralph") ? 0 : ends.conditions.size()),
                               {kFact, false, "LeftAbandonedHouse", {person}});
    }
    goal.rules.push_back(ends);
    goal.rules.push_back({{{kEvent, false, "MonologueEvent",
                            {Object(kEngine, "ENGINE_GAME"), String("MONO_ralph leaves Cybu Meeting Ends")}}},
                          {Action("StartScene", {Integer(1)})}});
    return goal;
}

// The riddles of the statue: breaking off forgets that the hero is a story person.
StoryGoal FaultyRiddles() {
    using namespace ddmod::game::story;
    const Blob brokenOff = Object(kDialogEvent, "DIALOG_EVENT_Mad_Philo_Statue_Abort");
    return {"Mad_Philo_Statue",
            {{{{kEvent, false, "DialogEnds", {Object(kDialog, "DIALOG_Mad_Philo_Statue")}},
               {kFact, false, "DialogConditionTrue", {brokenOff}}},
              {Not(Action("Triggered", {String("Mad Philo Riddles")})),
               Action("InterfaceDisabled", {Object(kEngine, "ENGINE_GAME"), Integer(0)}), Action("EndScene", {Integer(260)})}}}};
}

// The branch and the herb at the talking tree, only while it is alive.
void AddTreeGifts(StoryGoal& tree) {
    using namespace ddmod::game::story;
    const auto flag = [](const char* name) { return Object(kDialogEvent, name); };
    for (const auto& [quest, mark, object] :
         {std::tuple{"DIALOG_EVENT_summoner_hero_accepts_quest", "Talking Tree Stick becomes visible", "OBJECT_Z_Summoner_Stick_True2"},
          {"DIALOG_EVENT_alchemy_hero_learns", "Talking Tree Plant becomes visible", "OBJECT_Z_Alchemy_Plant7"}}) {
        tree.rules.push_back({{{kEvent, false, "NpcEntersRegion", {Object(kNpc, "NPC_Hero"), Object(kRegion, "REGION_Talking_Tree")}},
                               {kFact, false, "DialogConditionTrue", {flag(quest)}},
                               {kFact, true, "DialogConditionTrue", {flag("DIALOG_EVENT_talking_tree_dies")}},
                               {kFact, true, "Triggered", {String(mark)}}},
                              {Action("Triggered", {String(mark)}),
                               Action("SetObjectVisibility", {Object(kObject, object), Integer(1)})}});
    }
}

// The bees' garden: the scene at the exit after a kill (two rules), the friend who comes after the hero's kill (two), and
// the key that Lysandra's last line gives, and the start of that talk. The key's rule stays the last one.
StoryGoal FaultyGarden() {
    using namespace ddmod::game::story;
    const Blob hero = Object(kNpc, "NPC_Hero"), engine = Object(kEngine, "ENGINE_GAME"), scene = Action("StartScene", {Integer(262)});
    const auto flag = [](const char* name) { return Object(kDialogEvent, name); };
    StoryGoal goal{"Arakand", {}};
    for (const char* insects : {"DIALOG_EVENT_Pocket_universe_killed_bees", "DIALOG_EVENT_Pocket_universe_killed_wasps"}) {
        goal.rules.push_back({{{kEvent, false, "NpcEntersRegion", {hero, Object(kRegion, "REGION_PU_Exit")}},
                               {kFact, false, "DialogConditionTrue", {flag(insects)}},
                               {kFact, true, "Triggered", {String("Pocket Universe killed")}}},
                              {Action("Triggered", {String("Pocket Universe killed")}), scene}});
    }
    for (const auto& [victim, friendly, event, fight, mark] :
         {std::tuple{"NPC_Ragon", "NPC_Lysandra", "DIALOG_EVENT_Pocket_universe_pro_Lysandra", "Ragon talk2 ends_3", "Ragon is dead_3"},
          {"NPC_Lysandra", "NPC_Ragon", "DIALOG_EVENT_Pocket_universe_pro_Ragon", "Lysandra talk3 ends_1", "Lysandra is dead_1"}}) {
        goal.rules.push_back({{{kEvent, false, "NpcKilledBy", {Object(kNpc, victim), hero}},
                               {kFact, false, "DialogConditionTrue", {flag(event)}},
                               {kFact, true, "Triggered", {String(mark)}},
                               {kFact, false, "Triggered", {String(fight)}}},
                              {Action("InterfaceDisabled", {engine, Integer(1)}), Action("SetStoryNpc", {hero, Integer(1)}),
                               Action("SetStoryNpc", {Object(kNpc, friendly), Integer(1)}), scene}});
    }
    const Blob lysandra = Object(kNpc, "NPC_Lysandra"), talk = Object(kDialog, "DIALOG_Lysandra1");
    goal.rules.push_back({{{kEvent, false, "NpcScriptFrameFinished", {lysandra, String("Lysandra move")}},
                           {kFact, false, "DialogConditionTrue", {flag("DIALOG_EVENT_Pocket_universe_pro_Lysandra")}},
                           {kFact, false, "Triggered", {String("Ragon is dead_3")}},
                           {kFact, true, "Triggered", {String("Lysandra talks2_3")}}},
                          {Action("Triggered", {String("Lysandra talks2_3")}), Action("SetAndStartDialog", {lysandra, talk})}});
    const Blob given = String("Lysandra gives key");
    goal.rules.push_back({{{kEvent, false, "DialogEnds", {Object(kDialog, "DIALOG_Lysandra1")}},
                           {kFact, false, "DialogConditionTrue", {flag("DIALOG_EVENT_lysandra_gives_key")}},
                           {kFact, true, "Triggered", {given}}},
                          {Action("Triggered", {given}),
                           Action("TransferBetweenInventories",
                                  {Object(kNpc, "NPC_Lysandra"), Object(kObject, "OBJECT_Z_Pocket_Universe_Key178"), hero})}});
    return goal;
}

// Anthrabert has the wine; his arrest puts it into his room.
StoryGoal FaultyMerchant() {
    using namespace ddmod::game::story;
    return {"Anthrabert",
            {{{{kEvent, false, "NpcGetsObject", {Object(kNpc, "NPC_Hero"), Object(kObject, "OBJECT_Z_Summoner_Wine")}}},
              {Action("SetAndRememberDialogEvent", {Object(kDialogEvent, "DIALOG_EVENT_pierce_wine_quest_solved"), Integer(1)})}},
             {{{kEvent, false, "NpcScriptFrameFinished",
                {Object(kNpc, "NPC_Anthrabert"), String("Move back to starting Location")}}},
              {Action("Lock_Direct", {Object(kObject, "OBJECT_Anthrabert_Room_Door")})}}}};
}
StoryGoal FaultyMerchantArrest() {
    using namespace ddmod::game::story;
    const Blob merchant = Object(kNpc, "NPC_Anthrabert"), wine = Object(kObject, "OBJECT_Z_Summoner_Wine");
    const Blob arrested = Action("Triggered", {String("Anthrabert arrested")});
    return {"Verdistis Exploding Cart",
            {{{{kEvent, false, "DialogEnds", {Object(kDialog, "DIALOG_Captain_Perrewis")}},
               {kFact, false, "DialogConditionTrue", {Object(kDialogEvent, "DIALOG_EVENT_anthrabert_arrested")}},
               {kFact, true, "Triggered", {String("Anthrabert arrested")}}},
              {arrested, Action("GiveExperienceReward", {Object(kNpc, "NPC_Hero"), Integer(-8)}), Action("Drop", {merchant, wine}),
               Action("MoveObjectToLocation", {wine, Object(kLocation, "LOCATION_Anthrabert_Wine_Pos")}),
               Action("DoRemoveNpc", {merchant, Integer(0)})}}}};
}

// The end of the hero's first visit in Ralph's private room.
StoryRule RalphsRoom() {
    using namespace ddmod::game::story;
    return {{{kEvent, false, "NpcScriptFrameFinished", {Object(kNpc, "NPC_Hero"), String("Hero out of ralph private room")}},
             {kFact, true, "Triggered", {String("Hero entered Ralph's private room again")}}},
            {Action("Lock_Direct", {Object(kObject, "OBJECT_ralph_private_room_door")}),
             Action("Triggered", {String("Hero entered Ralph's private room")}), Action("EndScene", {Integer(134)})}};
}

// The poison for the orcs' well is given when the order is.
StoryGoal FaultyMitox() {
    using namespace ddmod::game::story;
    return {"Mitox",
            {{{{kFact, false, "DialogConditionTrue",
                {Object(kDialogEvent, "DIALOG_EVENT_mitox_instructs_to_poison_orc_water_supply")}}},
              {Action("PutObjectInInventory", {Object(kNpc, "NPC_Hero"), Object(kObject, "OBJECT_mitox_poison_orc_well")})}}}};
}

// Boratus' wolves: the scene after his death, and the one that asks whether the first wolf is there.
StoryGoal FaultyWolves() {
    using namespace ddmod::game::story;
    const Blob boratus = Object(kNpc, "NPC_Boratus"), wolf = Object(kNpc, "NPC_Wolf1");
    return {"Boratus Cellar",
            {{{{kEvent, false, "ObjectOpened", {Object(kObject, "OBJECT_Z_Boratus_Door2")}},
               {kFact, false, "Dead", {boratus}},
               {kFact, true, "Triggered", {String("Wolves gone1")}}},
              {Action("Triggered", {String("Wolves gone1")}), Action("StartScene", {Integer(264)})}},
             {{{kEvent, false, "NpcKilled", {boratus}},
               {kFact, true, "Dead", {wolf}},
               {kFact, true, "Triggered", {String("Wolf1 leave")}}},
              {Action("Triggered", {String("Wolf1 leave")}), Action("StartScene", {Integer(266)})}}}};
}

// Theus calls the hero to the merchants' meeting. The number of the goal is its place in the list.
StoryGoal FaultyTheus() {
    using namespace ddmod::game::story;
    return {"Merchant meeting 0",
            {{{{kEvent, false, "NpcLeavesRegion",
                {Object(kNpc, "NPC_Hero"), Object(kRegion, "REGION_stormfist_castle_lela_room")}}},
              {Action("StartScene", {Integer(9)})}},
             {{{kEvent, false, "DoStartScene", {Integer(9)}}},
              {Action("StartScriptFrame", {Object(kNpc, "NPC_Theus"), String("Theus to Hero")})}}},
            {},
            {Action("SetQuestAccepted", {Integer(40)})}};
}

// Two talks inside a scene that can be closed too early: Yarun gives himself up, Penumbra meets the hero. Her
// second talk (the last rule) is none of them.
StoryGoal FaultyYarun() {
    using namespace ddmod::game::story;
    const Blob hero = Object(kNpc, "NPC_Hero"), yarun = Object(kNpc, "NPC_Yarun");
    const Blob talk = Object(kDialog, "DIALOG_Yarun_Surrenders");
    return {"Yarun",
            {{{{kEvent, false, "NpcScriptFrameFinished", {hero, String("Hero to Yarun")}}}, {Action("SetAndStartDialog", {yarun, talk})}},
             {{{kEvent, false, "DialogEnds", {talk, hero, yarun}},
               {kFact, false, "DialogConditionTrue", {Object(kDialogEvent, "DIALOG_EVENT_yarun_arranges_meeting")}}},
              {Action("StartScriptFrame", {yarun, String("Yarun remove")})}},
             {{{kEvent, false, "NpcScriptFrameFinished", {yarun, String("Yarun remove")}}}, {Action("EndScene", {Integer(106)})}}}};
}
// Varlat gives the hero a ring in a talk that can be closed before.
StoryGoal FaultyVarlat() {
    using namespace ddmod::game::story;
    const Blob varlat = Object(kNpc, "NPC_Varlat"), talk = Object(kDialog, "DIALOG_Varlat_Verdistis");
    const Blob ring = Object(kDialogEvent, "DIALOG_EVENT_varlat_gives_ring"), spoken = String("Hero speaks to Varlat");
    const Blob leaves = Action("StartScriptFrame", {varlat, String("Varlat leaves")});
    return {"Varlat_Verdistis",
            {{{{kEvent, false, "NpcScriptFrameFinished", {varlat, String("Varlat moves")}},
               {kFact, false, "Triggered", {String("Hero sees Varlat in Verdistis")}},
               {kFact, true, "Triggered", {spoken}}},
              {Action("Triggered", {spoken}), Action("SetAndStartDialog", {varlat, talk})}},
             {{{kEvent, false, "DialogEnds", {talk}}, {kFact, false, "DialogConditionTrue", {ring}}},
              {Action("PutObjectInInventory", {Object(kNpc, "NPC_Hero"), Object(kObject, "OBJECT_Varlat_Reward")}), leaves}},
             {{{kEvent, false, "DialogEnds", {talk}}, {kFact, true, "DialogConditionTrue", {ring}}}, {leaves}}}};
}
// The guard above the castle's prison sends the hero out, even dead. The second rule is the one for a prisoner.
StoryGoal FaultyCellar() {
    using namespace ddmod::game::story;
    const Blob hero = Object(kNpc, "NPC_Hero"), guard = Object(kNpc, "NPC_Cellar_Guard_1"), engine = Object(kEngine, "ENGINE_GAME");
    const Blob room = Object(kRegion, "REGION_stormfist_castle_cellar_entrance"), talk = Object(kDialog, "DIALOG_Castle_Cellar_no_entry");
    const Blob walk = String("Hero leave castle cellar entrance");
    return {"Castle Cellar no entry",
            {{{{kEvent, false, "NpcEntersRegion", {hero, room}}, {kFact, true, "PlayerInPrison", {Integer(1)}}},
              {Action("SetAndStartDialog", {guard, talk})}},
             {{{kEvent, false, "NpcEntersRegion", {hero, room}}, {kFact, false, "PlayerInPrison", {Integer(1)}}},
              {Action("Lock", {Object(kObject, "OBJECT_castle_cellar_door")})}},
             {{{kEvent, false, "DialogEnds", {talk, hero, guard}}},
              {Action("InterfaceDisabled", {engine, Integer(1)}), Action("StartScriptFrame", {hero, walk})}},
             {{{kEvent, false, "NpcScriptFrameFinished", {hero, walk}}}, {Action("InterfaceDisabled", {engine, Integer(0)})}}}};
}
StoryGoal FaultyPenumbra() {
    using namespace ddmod::game::story;
    const Blob penumbra = Object(kNpc, "NPC_Penumbra"), dialog = Object(kDialog, "DIALOG_Penumbra");
    const Blob talk = Action("SetAndStartDialog", {penumbra, dialog});
    const Blob approaches = String("Hero approaches Penumbra"), fights = String("Hero fights Penumbra");
    const Blob escape = String("Hero help Penumbra escape"), room = String("Hero Penumbra enter treatment room");
    return {"Penumbra",
            {{{{kEvent, false, "DoStartScene", {Integer(257)}},
               {kFact, false, "Triggered", {approaches}},
               {kFact, true, "Triggered", {String("Hero Penumbra exchange")}},
               {kFact, true, "Triggered", {room}},
               {kFact, true, "Triggered", {fights}}},
              {Action("ShiftToNpc", {penumbra}), talk}},
             {{{kEvent, false, "DialogEnds", {dialog}},
               {kFact, false, "DialogConditionTrue", {Object(kDialogEvent, "DIALOG_EVENT_penumbra_freed")}},
               {kFact, true, "Triggered", {escape}}},
              {Action("Triggered", {escape}), Action("StartScriptFrame", {penumbra, String("Penumbra moves")})}},
             {{{kEvent, false, "DialogEnds", {dialog}},
               {kFact, false, "DialogConditionTrue", {Object(kDialogEvent, "DIALOG_EVENT_fight_penumbra")}},
               {kFact, true, "Triggered", {fights}}},
              {Action("Triggered", {fights}), Action("InterfaceDisabled", {Object(kEngine, "ENGINE_GAME"), Integer(0)}),
               Action("EndScene", {Integer(257)})}},
             {{{kEvent, false, "DoStartScene", {Integer(257)}},
               {kFact, false, "Triggered", {room}},
               {kFact, true, "Triggered", {fights}}},
              {Action("ShiftToNpc", {penumbra}), talk}}}};
}

// Elora's thanks after Zombie Jake's death (two rules), and Smiruk's test of the right axe (two).
void AddThanks(StoryGoal& cellar) {
    using namespace ddmod::game::story;
    const Blob fight = String("Zombie Jake poor graveyard");
    cellar.rules.push_back({{{kEvent, false, "NpcKilled", {Object(kNpc, "NPC_Zombie_Jake")}}, {kFact, false, "Running", {fight}}},
                            {Not(Action("Running", {fight})), Action("StartScene", {Integer(107)})}});
    cellar.rules.push_back({{{kEvent, false, "DoStartScene", {Integer(107)}}},
                            {Action("KillMonstersInRegion", {Object(kRegion, "REGION_poor_graveyard")}),
                             Action("KillMonstersInRegion", {Object(kRegion, "REGION_poor_graveyard_cellar")}),
                             Action("StartScriptFrame", {Object(kNpc, "NPC_Elora"), String("Elora to Hero")})}});
}
void AddAxeTest(StoryGoal& slasher) {
    using namespace ddmod::game::story;
    const Blob smiruk = Object(kNpc, "NPC_Smiruk");
    slasher.rules.push_back({{{kEvent, false, "DoStartScene", {Integer(104)}}},
                             {Action("Triggered", {String("Player gives real axe to Smiruk")})}});
    slasher.rules.push_back({{{kEvent, false, "NpcKilledBy", {Object(kNpc, "NPC_Vradnir"), smiruk}}},
                             {Action("StartScriptFrame", {smiruk, String("Smiruk idle")}),
                              Action("InterfaceDisabled", {Object(kEngine, "ENGINE_GAME"), Integer(0)}),
                              Action("ShiftToNpc", {Object(kNpc, "NPC_Hero")}),
                              Action("SetAndStartDialog", {smiruk, Object(kDialog, "DIALOG_Smiruk_Happy")})}});
    slasher.rules.push_back({{{kEvent, false, "SmirukTeamAttack", {Integer(1)}}}, {Action("SetQuestFailed", {Integer(12)})}});
}

std::vector<StoryGoal> FaultyStory() {
    using namespace ddmod::game::story;
    const Blob any, hero = Object(kNpc, "NPC_Hero"), engine = Object(kEngine, "ENGINE_GAME");
    const Blob pedro = Object(kNpc, "NPC_Pedro");
    const Blob malcolm = Object(kDialog, "DIALOG_Malcolm");
    const auto flag = [](const char* name) { return Object(kDialogEvent, name); };
    const Blob garth = Object(kNpc, "NPC_Garth");
    const Blob picks = Object(kObject, "OBJECT_Z_Finnigan_Lockpicks");
    const Blob vampire = Object(kNpc, "NPC_Vampire"), wine = Object(kObject, "OBJECT_Z_Summoner_Wine");
    const Blob corinnasTalk = Object(kDialog, "DIALOG_Corinna_Al_Meara");
    const auto garthTerms = [&](int lowest) {
        return std::vector<Blob>{garth, Float(3), Float(2), Float(1.5f), Float(0.5f), Float(0.9f), Float(1), Integer(lowest)};
    };
    std::vector<StoryGoal> goals{
        {"Pedro_Sewers",
         {{{{kEvent, false, "NpcSees", {hero, pedro}},
            {kFact, true, "DialogConditionTrue", {flag("DIALOG_EVENT_caravan_quest_end")}},
            {kFact, false, "DialogConditionTrue", {flag("DIALOG_EVENT_caravan_player_knows_fate_of_caravan_members")}},
            {kFact, true, "Triggered", {String("Hero spoke to Pedro")}},
            {kFact, true, "Triggered", {String("Pedro talked once check")}}},
           {Action("SetAndStartDialog", {pedro, Object(kDialog, "DIALOG_Pedro")})}},
          {{{kEvent, false, "PreStartDialog", {pedro, Object(kDialog, "DIALOG_Pedro")}}},
           {Action("PutObjectInInventory", {pedro, Object(kObject, "OBJECT_Z_Broken_Wheel_Scroll124")}),
            Action("PutObjectInInventory", {pedro, Object(kObject, "OBJECT_Z_The_Singing_Blade")})}}}},
        {"Talking Tree",
         {{{{kEvent, false, "NpcLeavesRegion", {hero, any}}}, {Action("StopStoryWeather", {engine, Integer(1)})}}}},
        {"Dwarven_Towncrier",
         {{{{kEvent, false, "CameraEvent", {engine, String("Dwarf Towncrier: End")}}},
           {Action("EndScene", {Integer(95)}), Action("ShiftToNpc", {hero})}}}},
        {"Ralph",
         {{{{kEvent, false, "NpcScriptFrameFinished", {any, any}}},
           {Action("EndScene", {Integer(135)}),
            Action("OverrideGuardDialog", {Object(kDialog, "DIALOG_Called_Guard_Disturb_peace")})}}}},
        {"Malcolm",
         {{{{kEvent, false, "PreStartDialog", {Object(kNpc, "NPC_Malcolm")}}},
           {Action("CheckMoneySetsDialogEvent", {malcolm})}}}},
        {"Merchants_Guild",
         {{{{kFact, false, "DialogConditionTrue", {flag("DIALOG_EVENT_merchants_guild_player_is_member_of")}},
            {kFact, false, "DialogRunning", {malcolm, any, any}},
            {kFact, true, "DialogConditionTrue", {flag("DIALOG_EVENT_maria_is_killed")}}},
           {Action("RemoveFromInventory", {hero, Object(kObjectClass, "OBJECT_CLASS_Pile_of_gold"), Integer(10000)})}}}},
        {"Zombie Jake Poor Graveyard Cellar",
         {{{{kEvent, false, "DoStartScene", {Integer(54)}}},
           {Action("StartMonologue", {engine, String("MONO_Zombie Jake captured poor gravedigger")})}},
          {{{kEvent, false, "MonologueEvent", {engine, String("MONO_Zombie Jake captured poor gravedigger Ends")}}},
           {Action("ShiftToNpc", {hero})}},
          {{{kEvent, false, "NpcEntersRegion", {hero, Object(kRegion, "REGION_poor_graveyard_cellar_abduction")}},
            {kFact, true, "Triggered", {String("Hero sees Zombie Jake")}}},
           {Action("Triggered", {String("Hero sees Zombie Jake")}),
            Action("MoveCameraToNpc", {Object(kNpc, "NPC_Zombie_Jake"),
                                       String("Cam to Zombie Jake poor graveyard cellar"), Integer(10)})}}}},
        {"Joram", {{{{kFact, false, "Dead", {Object(kNpc, "NPC_Joram")}}}, {GoalCompleted(8)}}}},
        {"Story Npcs", {{{{kEvent, false, "MakeAttackable", {any}}}, {Action("NOP", {Integer(1)})}}}},
        {"Tipsix",
         {{{{kFact, false, "DialogConditionTrue",
             {flag("DIALOG_EVENT_tipsix_player_finds_out_about_poisoned_harvest")}}},
           {Action("PutObjectInInventory",
                   {Object(kNpc, "NPC_Tipsix"), Object(kObject, "OBJECT_key_bbinn_cellar")})}}}},
        {"AAA_FirstGoal", {{{{kEvent, false, "NpcKilled", {any}}}, {Action("NOP", {Integer(1)})}}}},
        {"Elrath",
         {{{{kEvent, false, "NpcScriptFrameFinished",
             {Object(kNpc, "NPC_Dr_Elrath"), String("elrath kickout player")}}},
           {Action("SetStoryNpc", {hero, Integer(0)}), Action("InterfaceDisabled", {engine, Integer(0)}),
            Action("EndScene", {Integer(72)}), GoalCompleted(12)}}}},
        {"INIT Main Map", {}},
        {"Victor",
         {{{{kEvent, false, "TimerFinished", {engine, String("Victor leaves timer")}}},
           {Action("SetStoryNpc", {hero, Integer(0)}), Action("InterfaceDisabled", {engine, Integer(0)}),
            Action("SetStoryNpc", {Object(kNpc, "NPC_Antoinette"), Integer(0)}),
            Action("SetStoryNpc", {Object(kNpc, "NPC_Victor"), Integer(0)}), Action("EndScene", {Integer(215)}),
            Action("DoRemoveNpc", {Object(kNpc, "NPC_Victor"), Integer(0)}),
            Action("DoRemoveNpc", {Object(kNpc, "NPC_Antoinette"), Integer(0)}), GoalCompleted(14)}}}},
        {"Finnigan",
         {{{{kFact, false, "DialogConditionTrue", {flag("DIALOG_EVENT_finnigan_player_accepts_mission")}}},
           {Action("SetObjectVisibility", {picks, Integer(1)})}},
          {{{kEvent, false, "DialogEnds", {Object(kDialog, "DIALOG_Finnigan"), any, any}},
            {kFact, true, "Triggered", {String("Finnigan Reward")}}},
           {Action("Triggered", {String("Finnigan Reward")}), Action("Drop", {hero, picks}),
            Action("SetObjectVisibility", {picks, Integer(0)})}}},
         {Action("SetTradeStats", garthTerms(-25))}},
        {"Npc Traders", {}, {Action("RegenerateTradeItems", {garth, Integer(48), String("npc_trader")}),
                             Action("SetTradeStats", garthTerms(-99))}},
        {"INIT Verdistis",
         {{{{kEvent, false, "MapChanged", {engine, Integer(1)}}}, {Action("StartScene", {Integer(112)})}},
          {{{kEvent, false, "DoStartScene", {Integer(112)}}},
           {Action("SetObjectVisibility", {Object(kObject, "OBJECT_rob_test2_bottle"), Integer(0)}),
            Action("SetObjectVisibility", {picks, Integer(0)})}}}},
        {"Slasher",
         {{{{kEvent, false, "SmirukTeamAttack", {Integer(1)}}, {kFact, false, "SceneRunning", {Integer(50)}}},
           {Action("EndScene", {Integer(50)})}},
          {{{kEvent, false, "DialogEnds", {any, any, any}}}, {Action("ShiftToNpc", {hero}), Action("EndScene", {Integer(50)})}}}},
        {"Corinna",
         {{{{kEvent, false, "PreStartDialog", {any, corinnasTalk}},
            {kFact, false, "ObjectInInventory", {hero, wine, Integer(0)}}},
           {Action("SetAndRememberDialogEvent", {flag("DIALOG_EVENT_summoner_hero_has_true_wine"), Integer(0)})}},
          {{{kEvent, false, "DialogEnds", {corinnasTalk, any, any}},
            {kFact, true, "Triggered", {String("summoner gets true wine")}}},
           {Action("Triggered", {String("summoner gets true wine")}),
            Action("TransferBetweenInventories", {hero, wine, Object(kNpc, "NPC_Corinna_AlMeara")})}}}},
        {"Vampire_Cave",
         {{{{kEvent, false, "TimerFinished", {engine, String("Vampire timer 0")}}},
           {Action("EndFight", {vampire, hero}), Action("SetImmortal", {hero, Integer(0)}),
            Action("SetImmortal", {vampire, Integer(0)}), Action("StartScriptFrame", {vampire, String("Vampire special")})}},
          {{{kEvent, false, "MonologueEvent", {engine, String("MONO_Vampire_drained_Hero Ends")}}},
           {Action("InterfaceDisabled", {engine, Integer(0)}), Action("EndScene", {Integer(97)})}}}},
        {"Ambush_Paladin",
         {{{{kEvent, false, "TimerFinished", {engine, String("Paladin Heal timer 2")}},
            {kFact, false, "InRegion", {hero, Object(kRegion, "REGION_Paladin_Ambush")}}},
           {Action("SetAndStartDialog", {Object(kNpc, "NPC_Sir_Markham"), Object(kDialog, "DIALOG_Sir_Markham")})}},
          {{{kEvent, false, "TimerFinished", {engine, String("Paladin Heal timer 1")}}},
           {Action("LaunchTimer", {engine, String("Paladin Heal timer 2"), Integer(50)})}},
          {{{kEvent, false, "CameraEvent", {engine, String("Paladin versus Trolls: End")}}},
           {Action("EndScene", {Integer(94)})}}}},
        {"Bridge Guard",
         {{{{kEvent, false, "NpcEntersRegion", {hero, Object(kRegion, "REGION_bridge_troll_hatch")}},
            {kFact, true, "Triggered", {String("Bridge trolls are enemies")}}},
           {Action("Triggered", {String("Bridge trolls are enemies")}),
            Action("MakeAttackable", {Object(kNpc, "NPC_bridge_troll1")}),
            Action("MakeAttackable", {Object(kNpc, "NPC_bridge_troll2")})}}}},
        FaultyCrypt(),
        FaultyArrest(),
        FaultyRiddles(),
        FaultyGarden(),
        FaultyMerchant(),
        FaultyMerchantArrest(),
        FaultyMitox(),
        FaultyWolves(),
        FaultyTheus(),
        FaultyYarun(),
        FaultyPenumbra(),
        FaultyVarlat(),
        FaultyCellar(),
    };
    AddThanks(goals[6]);
    AddAxeTest(goals[17]);
    AddTreeGifts(goals[1]);
    goals[3].rules.push_back(RalphsRoom());
    return goals;
}

void TestStoryEdits() {
    using namespace ddmod::features;
    using namespace ddmod::game::story;
    const std::vector<std::uint8_t> faulty = BuildStory(FaultyStory());
    const auto before = Story::Parse(faulty);
    CHECK(before.has_value());
    if (!before) return;

    const StoryResult all = FixStory(faulty, kAllStoryFixes);
    CHECK(all.readable && all.applied == kAllStoryFixes && all.present == 0 && all.unknown == 0);
    // A corrected story is left alone.
    const StoryResult again = FixStory(all.data, kAllStoryFixes);
    CHECK(again.readable && again.present == kAllStoryFixes && again.applied == 0 && again.data.empty());

    const auto after = Story::Parse(all.data);
    CHECK(after.has_value());
    if (!after) return;
    const auto conditions = [](const Story& story, const char* goal, const Blob& action) {
        const std::uint32_t rule = story.RuleWith(*story.FindGoal(goal), action);
        return rule ? story.ConditionsOf(rule) : std::vector<Condition>{};
    };
    const Blob any, hero = Object(kNpc, "NPC_Hero"), engine = Object(kEngine, "ENGINE_GAME");
    const auto pedro = conditions(*after, "Pedro_Sewers",
                                  Action("SetAndStartDialog", {Object(kNpc, "NPC_Pedro"), Object(kDialog, "DIALOG_Pedro")}));
    CHECK(pedro.size() == 5 &&
          after->Matches(pedro[2], false, "DialogConditionTrue", {Object(kDialogEvent, "DIALOG_EVENT_caravan_has_clue2")}));
    CHECK(after->FindGoal("Talking Tree")->exit.entries.size() == 1);
    const std::uint32_t crier = after->RuleWith(*after->FindGoal("Dwarven_Towncrier"), Action("EndScene", {Integer(95)}));
    CHECK(crier && after->NodeAt(crier).actions.entries.size() == 3 &&
          after->Is(after->NodeAt(crier).actions.entries[2], GoalCompleted(after->FindGoal("Dwarven_Towncrier")->id)));
    const std::uint32_t ralph = after->RuleWith(*after->FindGoal("Ralph"), Action("EndScene", {Integer(135)}));
    CHECK(ralph && after->NodeAt(ralph).actions.entries.size() == 3 &&
          after->Is(after->NodeAt(ralph).actions.entries[1], Action("ShiftToNpc", {hero})));

    // The guild: the gold is checked on the event the game sends, and the fee has a mark of its own.
    const StoryResult guildOnly = FixStory(faulty, kStoryMerchantsGuild);
    CHECK(Story::Parse(guildOnly.data)->Nodes().size() == before->Nodes().size() + 2);
    CHECK(after->RulesOf(*after->FindGoal("Malcolm")).size() == 2);
    const Blob pay = Action("RemoveFromInventory",
                            {hero, Object(kObjectClass, "OBJECT_CLASS_Pile_of_gold"), Integer(10000)});
    const auto fee = conditions(*after, "Merchants_Guild", pay);
    CHECK(fee.size() == 4 && after->Matches(fee[3], true, "Triggered", {String("Player paid to enter thieves guild")}));
    // The cellar: two parts of the scene, each started and ended.
    const Blob seen = String("Hero sees Zombie Jake");
    const char* cellar = "Zombie Jake Poor Graveyard Cellar";
    const auto firstPart =
        conditions(*after, cellar, Action("StartMonologue", {engine, String("MONO_Zombie Jake captured poor gravedigger")}));
    CHECK(firstPart.size() == 2 && after->Matches(firstPart[0], false, "DoStartScene", {Integer(54)}) &&
          after->Matches(firstPart[1], true, "Triggered", {seen}));
    const auto secondPart = conditions(
        *after, cellar, Action("MoveCameraToNpc", {Object(kNpc, "NPC_Zombie_Jake"),
                                                   String("Cam to Zombie Jake poor graveyard cellar"), Integer(10)}));
    CHECK(secondPart.size() == 2 && after->Matches(secondPart[0], false, "DoStartScene", {Integer(54)}) &&
          after->Matches(secondPart[1], false, "Triggered", {seen}));
    CHECK(conditions(*after, cellar, Action("EndScene", {Integer(54)})).size() == 1);
    CHECK(conditions(*after, cellar, Action("StartScene", {Integer(54)})).size() == 2);

    // Joram and the key: rules that start with an event, so that they never run again on their own.
    const Blob joram = Object(kNpc, "NPC_Joram"), orc = Object(kNpc, "NPC_Tipsix");
    const Blob key = Object(kObject, "OBJECT_key_bbinn_cellar");
    const auto protect = conditions(*after, "Story Npcs", Action("SetStoryNpc", {joram, Integer(1)}));
    CHECK(protect.size() == 4 && after->Matches(protect[0], false, "StoryStarts", {engine, any}) &&
          after->Matches(protect[1], true, "IsStoryNpc", {joram}) && after->Matches(protect[2], true, "Dead", {joram}) &&
          after->Matches(protect[3], true, "NoReputationEffects", {joram}));
    int handsOut = 0;
    for (const std::uint32_t rule : after->RulesOf(*after->FindGoal("AAA_FirstGoal"))) {
        const List& actions = after->NodeAt(rule).actions;
        if (after->Find(actions, Action("PutObjectInInventory", {hero, key})) != 1 &&
            after->Find(actions, Action("PutObjectInInventory", {orc, key})) != 1) {
            continue;
        }
        ++handsOut;
        const auto when = after->ConditionsOf(rule);
        CHECK(after->NodeAt(when[0].node).kind == kEvent && after->Matches(when.back(), true, "ObjectState", {key, any}));
        CHECK(after->Find(actions, Action("ObjectState", {key, String("in npc backpack")})) == 0);
    }
    CHECK(handsOut == 3);
    // Dr. Elrath's key: shown after the scene, before the goal ends; hidden after a load unless it was taken.
    const Blob frontKey = Object(kObject, "OBJECT_Z_Elrath_Frontdoor_Key");
    const Blob showKey = Action("SetObjectVisibility", {frontKey, Integer(1)});
    const std::uint32_t scene = after->RuleWith(*after->FindGoal("Elrath"), Action("EndScene", {Integer(72)}));
    CHECK(scene && after->NodeAt(scene).actions.entries.size() == 5 &&
          after->Find(after->NodeAt(scene).actions, showKey) == 1);
    const auto hideWhen = conditions(*after, "Elrath", Action("SetObjectVisibility", {frontKey, Integer(0)}));
    CHECK(hideWhen.size() == 2 && after->Matches(hideWhen[0], false, "StoryStarts", {engine, any}) &&
          after->Matches(hideWhen[1], true, "ObjectState", {frontKey, any}));

    // Rob's bottle: after a load and on arrival in Verdistis.
    const Blob bottle = Object(kObject, "OBJECT_rob_test2_bottle");
    const Blob bottleStays = Action("SetObjectBitProperty", {bottle, Integer(9), Integer(0)});
    int bottleLoad = 0, bottleArrival = 0;
    for (const std::uint32_t rule : after->RulesOf(*after->FindGoal("AAA_FirstGoal"))) {
        if (after->Find(after->NodeAt(rule).actions, bottleStays) != 0) continue;
        const auto when = after->ConditionsOf(rule);
        CHECK(when.size() == 1);
        bottleLoad += after->Matches(when[0], false, "StoryStarts", {engine, any});
        bottleArrival += after->Matches(when[0], false, "MapChanged", {engine, Integer(1)});
    }
    CHECK(bottleLoad == 1 && bottleArrival == 1);

    // Victor and Antoinette: each is removed at the end of their own way, the timer only ends the scene.
    const Blob sceneOver = Action("Triggered", {String("Victor scene completed")});
    const std::uint32_t timer = after->RuleWith(*after->FindGoal("Victor"), Action("EndScene", {Integer(215)}));
    CHECK(timer && after->NodeAt(timer).actions.entries.size() == 4 &&
          after->Find(after->NodeAt(timer).actions, sceneOver) == 3);
    for (const std::string person : {"Victor", "Antoinette"}) {
        const Blob npc = Object(kNpc, "NPC_" + person);
        const auto when = conditions(*after, "Victor", Action("DoRemoveNpc", {npc, Integer(0)}));
        CHECK(when.size() == 1 && after->Matches(when[0], false, "NpcScriptFrameFinished", {npc, String(person + " leave")}));
    }
    const auto through = conditions(*after, "Victor", GoalCompleted(after->FindGoal("Victor")->id));
    CHECK(through.size() == 3 && after->Matches(through[0], false, "Triggered", {String("Victor removed")}) &&
          after->Matches(through[1], false, "Triggered", {String("Antoinette removed")}) &&
          after->Matches(through[2], false, "Triggered", {String("Victor scene completed")}));

    // Garth: only if both values are still the common ones; the goods are taken away, his own terms set.
    const Blob garth = Object(kNpc, "NPC_Garth");
    const auto garthTerms = [&](int lowest) {
        return std::vector<Blob>{garth, Float(3), Float(2), Float(1.5f), Float(0.5f), Float(0.9f), Float(1), Integer(lowest)};
    };
    const std::vector<Blob> commonGoods{garth, Integer(48), String("npc_trader")};
    int fromNew = 0, fromRunning = 0;
    for (const std::uint32_t rule : after->RulesOf(*after->FindGoal("AAA_FirstGoal"))) {
        const List& actions = after->NodeAt(rule).actions;
        if (after->Find(actions, Action("SetTradeStats", garthTerms(-25))) != 1) continue;
        const auto when = after->ConditionsOf(rule);
        CHECK(after->Find(actions, Not(Action("RegenerateTradeItems", commonGoods))) == 0);
        CHECK(when.size() == 3 && after->Matches(when[0], false, "StoryStarts", {engine, any}) &&
              after->Matches(when[2], false, "RegenerateTradeItems", commonGoods));
        fromNew += after->Matches(when[1], false, "TradeStats", garthTerms(-99));
        fromRunning += after->Matches(when[1], false, "TradeStats", garthTerms(-75));
    }
    CHECK(fromNew == 1 && fromRunning == 1);

    // Finnigan's lock picks: shown when they are dropped, after a load and on arrival, until the reward.
    const Blob picks = Object(kObject, "OBJECT_Z_Finnigan_Lockpicks");
    const Blob showPicks = Action("SetObjectVisibility", {picks, Integer(1)});
    const Blob acceptedJob = Object(kDialogEvent, "DIALOG_EVENT_finnigan_player_accepts_mission");
    int picksDropped = 0, picksLoaded = 0, picksArrived = 0;
    for (const std::uint32_t rule : after->RulesOf(*after->FindGoal("AAA_FirstGoal"))) {
        if (after->Find(after->NodeAt(rule).actions, showPicks) != 0) continue;
        const auto when = after->ConditionsOf(rule);
        CHECK(after->Matches(when.back(), true, "Triggered", {String("Finnigan Reward")}));
        picksDropped += when.size() == 2 && after->Matches(when[0], false, "ObjectDropped", {picks});
        const bool asks = when.size() == 3 && after->Matches(when[1], false, "DialogConditionTrue", {acceptedJob});
        picksLoaded += asks && after->Matches(when[0], false, "StoryStarts", {engine, any});
        picksArrived += asks && after->Matches(when[0], false, "MapChanged", {engine, any});
    }
    CHECK(picksDropped == 1 && picksLoaded == 1 && picksArrived == 1);

    // The holy weapons: the mark of a tomb goes with its mummy, and after a load if that is dead already.
    for (int i = 1; i <= 4; ++i) {
        const Blob mummy = Object(kNpc, i < 4 ? "NPC_Mummy" + std::to_string(i) : "NPC_Greater_Mummy");
        const Blob mark = String("Mummy in Crypt" + std::to_string(i));
        int onDeath = 0, onLoad = 0;
        for (const std::uint32_t rule : after->RulesOf(*after->FindGoal("Ancient_Crypt"))) {
            if (after->Find(after->NodeAt(rule).actions, Not(Action("Triggered", {mark}))) < 0) continue;
            const auto when = after->ConditionsOf(rule);
            onDeath += when.size() == 1 && after->Matches(when[0], false, "Dead", {mummy});
            onLoad += when.size() == 3 && after->Matches(when[0], false, "StoryStarts", {engine, any}) &&
                      after->Matches(when[1], false, "Dead", {mummy}) && after->Matches(when[2], false, "Triggered", {mark});
        }
        CHECK(onDeath == 1 && onLoad == 1);
    }

    // Cybu's arrest: a guard has left when he is dead, before they set out or on the way.
    for (const char* name : {"NPC_Guard_Arrest_Cybu_1", "NPC_Guard_Arrest_Cybu_2"}) {
        const Blob guard = Object(kNpc, name);
        int deadBefore = 0, onTheWay = 0;
        for (const std::uint32_t rule : after->RulesOf(*after->FindGoal("Cybu Meeting with Ralph II"))) {
            if (after->Find(after->NodeAt(rule).actions, Action("LeftAbandonedHouse", {guard})) < 0) continue;
            const auto when = after->ConditionsOf(rule);
            onTheWay += when.size() == 1 && after->Matches(when[0], false, "Dead", {guard});
            deadBefore += when.size() == 2 && after->Matches(when[1], false, "Dead", {guard}) &&
                          after->Matches(when[0], false, "MonologueEvent", {engine, String("MONO_ralph leaves Cybu Meeting Ends")});
        }
        CHECK(deadBefore == 1 && onTheWay == 1);
    }

    // The statue's riddles: breaking off sets the hero free before the scene ends, and so does a load.
    {
        const Blob frees = Action("SetStoryNpc", {hero, Integer(0)});
        int atEnd = 0, onLoad = 0;
        for (const std::uint32_t rule : after->RulesOf(*after->FindGoal("Mad_Philo_Statue"))) {
            const auto& actions = after->NodeAt(rule).actions;
            const int at = after->Find(actions, frees);
            if (at < 0) continue;
            const auto when = after->ConditionsOf(rule);
            atEnd += when.size() == 2 && at + 1 == after->Find(actions, Action("EndScene", {Integer(260)}));
            onLoad += when.size() == 3 && after->Matches(when[0], false, "StoryStarts", {engine, any}) &&
                      after->Matches(when[1], false, "IsStoryNpc", {hero});
        }
        CHECK(atEnd == 1 && onLoad == 1);
    }

    // Smiruk: the scene ends if any scene runs. Corinna: the mark stays once she has the wine.
    int endsScene = 0;
    for (const std::uint32_t rule : after->RulesOf(*after->FindGoal("Slasher"))) {
        const auto when = after->ConditionsOf(rule);
        endsScene += when.size() == 2 && after->Matches(when[1], false, "SceneRunning", {Integer(1)});
    }
    CHECK(endsScene == 1);
    const auto clears = conditions(*after, "Corinna",
                                   Action("SetAndRememberDialogEvent",
                                          {Object(kDialogEvent, "DIALOG_EVENT_summoner_hero_has_true_wine"), Integer(0)}));
    CHECK(clears.size() == 3 && after->Matches(clears[2], true, "Triggered", {String("summoner gets true wine")}));
    // The vampire's cave: nobody is mortal before the last monologue is over; both also when the goal ends.
    const Goal& cave = *after->FindGoal("Vampire_Cave");
    const Blob vampire = Object(kNpc, "NPC_Vampire");
    for (const Blob& who : {hero, vampire}) {
        const auto when = conditions(*after, "Vampire_Cave", Action("SetImmortal", {who, Integer(0)}));
        CHECK(when.size() == 1 &&
              after->Matches(when[0], false, "MonologueEvent", {engine, String("MONO_Vampire_drained_Hero Ends")}));
    }
    const std::uint32_t drains = after->RuleWith(cave, Action("EndFight", {vampire, hero}));
    CHECK(drains && after->NodeAt(drains).actions.entries.size() == 2);
    CHECK(cave.exit.entries.size() == 2 && after->Find(cave.exit, Action("SetImmortal", {hero, Integer(0)})) == 0 &&
          after->Find(cave.exit, Action("SetImmortal", {vampire, Integer(0)})) == 1);
    // Sir Markham: talks only without the scene, and looks again while it is open.
    const auto talks = conditions(*after, "Ambush_Paladin",
                                  Action("SetAndStartDialog", {Object(kNpc, "NPC_Sir_Markham"), Object(kDialog, "DIALOG_Sir_Markham")}));
    CHECK(talks.size() == 3 && after->Matches(talks[2], true, "SceneStarted", {Integer(94)}));
    int looksAgain = 0;
    for (const std::uint32_t rule : after->RulesOf(*after->FindGoal("Ambush_Paladin"))) {
        const auto when = after->ConditionsOf(rule);
        looksAgain += when.size() == 2 && after->Matches(when[1], false, "SceneStarted", {Integer(94)}) &&
                      after->Find(after->NodeAt(rule).actions,
                                  Action("LaunchTimer", {engine, String("Paladin Heal timer 2"), Integer(50)})) == 0;
    }
    CHECK(looksAgain == 1);
    // The trolls at the bridge: every rule that starts the fight asks for the sight of a troll in the region.
    const Blob bridge = Object(kRegion, "REGION_bridge_troll_hatch"), begun = String("Bridge trolls are enemies");
    const Blob trolls[] = {Object(kNpc, "NPC_bridge_troll1"), Object(kNpc, "NPC_bridge_troll2")};
    int onEntering = 0, onSight[] = {0, 0};
    const auto fightRules = after->RulesOf(*after->FindGoal("Bridge Guard"));
    for (const std::uint32_t rule : fightRules) {
        const auto when = after->ConditionsOf(rule);
        const List& actions = after->NodeAt(rule).actions;
        CHECK(when.size() == 3 && actions.entries.size() == 3 && after->Find(actions, Action("Triggered", {begun})) == 0 &&
              after->Find(actions, Action("MakeAttackable", {trolls[0]})) == 1 &&
              after->Find(actions, Action("MakeAttackable", {trolls[1]})) == 2);
        if (when.size() != 3) continue;
        onEntering += after->Matches(when[0], false, "NpcEntersRegion", {hero, bridge}) &&
                      after->Matches(when[1], true, "Triggered", {begun}) && after->Matches(when[2], false, "Sees", {hero, trolls[0]});
        for (int i = 0; i < 2; ++i) {
            onSight[i] += after->Matches(when[0], false, "Sees", {hero, trolls[i]}) &&
                          after->Matches(when[1], false, "InRegion", {hero, bridge}) && after->Matches(when[2], true, "Triggered", {begun});
        }
    }
    CHECK(fightRules.size() == 3 && onEntering == 1 && onSight[0] == 1 && onSight[1] == 1);

    // The bees' garden: the key comes with Lysandra's last line, after a load with her reward, and only once; the talk
    // cannot be closed before.
    const Blob beeQueen = Object(kNpc, "NPC_Lysandra"), hiveKey = Object(kObject, "OBJECT_Z_Pocket_Universe_Key178");
    const Blob beeTalk = Object(kDialog, "DIALOG_Lysandra1");
    int keyRules = 0, keyOnLoad = 0;
    for (const std::uint32_t rule : after->RulesOf(*after->FindGoal("Arakand"))) {
        const List& actions = after->NodeAt(rule).actions;
        if (after->Find(actions, Action("TransferBetweenInventories", {beeQueen, hiveKey, hero})) != 1) continue;
        ++keyRules;
        const Blob given = String("Lysandra gives key");
        CHECK(after->Find(actions, Action("Triggered", {given})) == 0);
        const auto when = after->ConditionsOf(rule);
        if (when.size() < 6) continue;
        const Blob reward = Object(kDialogEvent, "DIALOG_EVENT_Pocket_universe_Lysandra_reward");
        CHECK(actions.entries.size() == 3 && after->Find(actions, Action("SetAndRememberDialogEvent", {reward, Integer(1)})) == 2);
        keyOnLoad += when.size() == 6 && after->Matches(when[0], false, "StoryStarts", {engine, any}) &&
                     after->Matches(when[1], false, "DialogConditionTrue", {Object(kDialogEvent, "DIALOG_EVENT_Pocket_universe_pro_Lysandra")}) &&
                     after->Matches(when[2], false, "Triggered", {String("Lysandra talk2 ends_3")}) &&
                     after->Matches(when[3], true, "Triggered", {given}) &&
                     after->Matches(when[4], false, "NpcHasObject", {beeQueen, hiveKey}) &&
                     after->Matches(when[5], true, "Dead", {beeQueen});
    }
    CHECK(keyRules == 2 && keyOnLoad == 1);
    CHECK(conditions(*after, "Arakand", Action("SetAndStartDialog", {beeQueen, beeTalk, Integer(0)})).size() == 4);
    CHECK(!after->RuleWith(*after->FindGoal("Arakand"), Action("SetAndStartDialog", {beeQueen, beeTalk})));

    // Scenes with a dead person: the wolves' scene asks for the first wolf twice, Elora's and Theus' for them, and
    // Vradnir's death counts whoever caused it.
    const auto start = [&](const char* goal, int scene) { return conditions(*after, goal, Action("StartScene", {Integer(scene)})); };
    const Blob wolf = Object(kNpc, "NPC_Wolf1"), elora = Object(kNpc, "NPC_Elora"), theus = Object(kNpc, "NPC_Theus");
    const auto wolves = start("Boratus Cellar", 264);
    CHECK(wolves.size() == 5 && after->Matches(wolves[0], false, "ObjectOpened", {Object(kObject, "OBJECT_Z_Boratus_Door2")}) &&
          after->Matches(wolves[3], true, "Dead", {wolf}) && after->Matches(wolves[4], true, "Triggered", {String("Wolf1 leave")}));
    const auto thanks = start(cellar, 107), failed = conditions(*after, cellar, Action("SetQuestFailed", {Integer(190)}));
    CHECK(thanks.size() == 3 && after->Matches(thanks[2], true, "Dead", {elora}));
    CHECK(failed.size() == 3 && after->Matches(failed[2], false, "Dead", {elora}));
    const Goal& meeting = *after->FindGoal("Merchant meeting 0");
    const auto calls = start("Merchant meeting 0", 9);
    const Blob lelasRoom = Object(kRegion, "REGION_stormfist_castle_lela_room");
    CHECK(calls.size() == 2 && after->Matches(calls[0], false, "NpcLeavesRegion", {hero, lelasRoom}) &&
          after->Matches(calls[1], true, "Dead", {theus}));
    int happy = 0, marked = 0;
    for (const std::uint32_t rule : after->RulesOf(*after->FindGoal("Slasher"))) {
        const List& actions = after->NodeAt(rule).actions;
        const Blob talk = Action("SetAndStartDialog", {Object(kNpc, "NPC_Smiruk"), Object(kDialog, "DIALOG_Smiruk_Happy")});
        if (after->Find(actions, talk) < 0) continue;
        ++happy;
        marked += after->Find(actions, Action("Triggered", {String("Smiruk has tried the real axe")})) == 0;
    }
    CHECK(happy == 2 && marked == 2);
    // Without Theus the goal ends at once; his death on his way ends the scene too. The orcs' attack
    // ends Smiruk's scene, whatever else it does.
    int onTheWay = 0, atOnce = 0;
    for (const std::uint32_t rule : after->RulesOf(meeting)) {
        const auto when = after->ConditionsOf(rule);
        const List& actions = after->NodeAt(rule).actions;
        atOnce += when.size() == 2 && after->Matches(when[0], false, "NpcLeavesRegion", {hero, lelasRoom}) &&
                   after->Matches(when[1], false, "Dead", {theus}) && actions.entries.size() == 1 &&
                   after->Find(actions, GoalCompleted(meeting.id)) == 0;
        onTheWay += when.size() == 2 && after->Matches(when[0], false, "NpcKilled", {theus}) &&
                    after->Matches(when[1], false, "SceneStarted", {Integer(9)}) && actions.entries.size() == 3 &&
                    after->Find(actions, Action("ShiftToNpc", {hero})) == 0 && after->Find(actions, Action("EndScene", {Integer(9)})) == 1 &&
                    after->Find(actions, GoalCompleted(meeting.id)) == 2;
    }
    CHECK(onTheWay == 1 && atOnce == 1);
    const std::uint32_t attack = after->RuleWith(*after->FindGoal("Slasher"), Action("SetQuestFailed", {Integer(12)}));
    CHECK(attack && after->Find(after->NodeAt(attack).actions, Action("EndScene", {Integer(104)})) == 0 &&
          after->NodeAt(attack).actions.entries.size() == 2);

    // Talks inside a scene: both first talks are locked, Penumbra's second one is not, nothing else has changed.
    const auto talkOf = [&](const char* goal, std::size_t rule) {
        const List& actions = after->NodeAt(after->RulesOf(*after->FindGoal(goal)).at(rule)).actions;
        return std::pair{&actions, actions.entries.size()};
    };
    const Blob yarun = Object(kNpc, "NPC_Yarun"), penumbra = Object(kNpc, "NPC_Penumbra");
    const Blob surrenders = Object(kDialog, "DIALOG_Yarun_Surrenders"), meets = Object(kDialog, "DIALOG_Penumbra");
    const auto [caught, caughtSize] = talkOf("Yarun", 0);
    const auto [first, firstSize] = talkOf("Penumbra", 0);
    const auto [second, secondSize] = talkOf("Penumbra", 3);
    CHECK(caughtSize == 1 && after->Find(*caught, Action("SetAndStartDialog", {yarun, surrenders, Integer(0)})) == 0);
    CHECK(firstSize == 2 && after->Find(*first, Action("SetAndStartDialog", {penumbra, meets, Integer(0)})) == 1);
    CHECK(secondSize == 2 && after->Find(*second, Action("SetAndStartDialog", {penumbra, meets})) == 1);
    const Blob varlat = Object(kNpc, "NPC_Varlat"), varlatTalk = Object(kDialog, "DIALOG_Varlat_Verdistis");
    const auto [gift, giftSize] = talkOf("Varlat_Verdistis", 0);
    CHECK(giftSize == 2 && after->Find(*gift, Action("SetAndStartDialog", {varlat, varlatTalk, Integer(0)})) == 1);

    // The cellar guard: one more question at the start of the talk, the other three rules as they were.
    const Goal& guardRoom = *after->FindGoal("Castle Cellar no entry");
    const auto cellarRules = after->RulesOf(guardRoom);
    CHECK(cellarRules.size() == 4);
    const auto sentOut = after->ConditionsOf(cellarRules.at(0));
    const Blob room = Object(kRegion, "REGION_stormfist_castle_cellar_entrance");
    CHECK(sentOut.size() == 3 && after->Matches(sentOut[0], false, "NpcEntersRegion", {hero, room}) &&
          after->Matches(sentOut[1], true, "PlayerInPrison", {Integer(1)}) &&
          after->Matches(sentOut[2], true, "DialogConditionTrue", {Object(kDialogEvent, "DIALOG_EVENT_protector_player_ends_to_be")}));
    CHECK(after->ConditionsOf(cellarRules.at(1)).size() == 2 && after->ConditionsOf(cellarRules.at(2)).size() == 1 &&
          after->ConditionsOf(cellarRules.at(3)).size() == 1);

    // Every condition is wired both ways: the facts and events know the nodes that ask for them.
    for (std::uint32_t number = 1; number <= after->Nodes().size(); ++number) {
        const Node& node = after->NodeAt(number);
        const auto wired = [&](std::uint32_t to, std::uint32_t side) {
            for (const Connection& wire : after->NodeAt(to).wires) {
                if (wire.node == number && wire.side == side) return true;
            }
            return after->NodeAt(to).next.node == number && after->NodeAt(to).next.side == side;
        };
        if (node.kind == kAnd || node.kind == kAndNot) CHECK(wired(node.left, 1) && wired(node.right, 2));
        if (node.kind == kRule) CHECK(wired(node.left, 0));
    }
    // The counts of users in the function list follow.
    const auto count = [](const Story& story, std::uint32_t at) { return story.Data()[at] + story.Data()[at + 1] * 256; };
    for (const Function& function : after->Functions()) {
        if (function.node) CHECK(count(*after, function.wires) == static_cast<int>(after->NodeAt(function.node).wires.size()));
    }
    for (const auto& [name, more] : {std::pair{"ShiftToNpc", 3}, {"EndScene", 3}, {"Triggered", 19}, {"CheckMoneySetsDialogEvent", 1}, {"MakeAttackable", 4}}) {
        CHECK(count(*after, after->FindFunction(name, 1)->calls) == count(*before, before->FindFunction(name, 1)->calls) + more);
    }
    CHECK(count(*after, after->FindFunction("SetImmortal", 2)->calls) == 2);
    // Four talks move from one form to the other; Smiruk's second one is new.
    CHECK(count(*after, after->FindFunction("SetAndStartDialog", 3)->calls) == 4);
    CHECK(count(*after, after->FindFunction("SetAndStartDialog", 2)->calls) ==
          count(*before, before->FindFunction("SetAndStartDialog", 2)->calls) - 3);
    CHECK(count(*after, after->FindFunction("LaunchTimer", 3)->calls) == 1);

    // Each fix alone does its own part only.
    for (unsigned fix = 1; fix <= kAllStoryFixes; fix <<= 1) {
        const StoryResult one = FixStory(faulty, fix);
        CHECK(one.applied == fix && one.present == 0 && one.unknown == 0 && !one.data.empty());
        const StoryResult rest = FixStory(one.data, kAllStoryFixes);
        CHECK(rest.present == fix && rest.applied == (kAllStoryFixes & ~fix));
        CHECK(rest.data.size() == all.data.size());
    }
    CHECK(FixStory(faulty, 0).data.empty());

    // A rule that looks different stays as it is; the others are still corrected.
    const auto without = [&](std::size_t goal, unsigned fix) {
        for (int variant = 0; variant < 2; ++variant) {
            auto goals = FaultyStory();
            StoryRule& rule = goals[goal].rules[0];
            if (variant == 0) rule.conditions.push_back({kFact, false, "SomethingElse", {Integer(1)}});
            else goals[goal].name = "Another goal";
            const StoryResult result = FixStory(BuildStory(goals), kAllStoryFixes);
            // Some are recognised by their actions, whatever the conditions are; of others only the goal matters.
            if (variant == 0 && (fix == kStoryWeather || fix == kStoryRalphCamera || fix == kStoryJoram || goal <= 1 || goal == 3 || goal == 6 || goal == 10 ||
                                 goal == 17)) {
                continue;
            }
            CHECK(result.unknown == fix && result.applied == (kAllStoryFixes & ~fix));
        }
    };
    without(0, kStoryBrokenWheel | kStoryPedroNote);
    without(1, kStoryWeather | kStoryTalkingTree);
    without(2, kStoryTownCrier);
    without(3, kStoryRalphCamera | kStoryRalphRoom);
    without(4, kStoryMerchantsGuild);
    without(5, kStoryMerchantsGuild);
    without(6, kStoryZombieJake | kStorySceneDeaths);
    without(7, kStoryJoram);
    without(8, kStoryJoram);
    without(9, kStoryTipsixKey);
    without(10, kStoryTipsixKey | kStoryRobBottle | kStoryGarthTrade | kStoryFinnigan | kStoryTalkingTree | kStoryWineMerchant);
    without(11, kStoryElrathKey);
    without(13, kStoryVictor);
    without(17, kStorySlasher | kStorySceneDeaths);
    without(18, kStoryCorinnaWine);
    without(19, kStoryVampire);
    without(20, kStoryMarkham);
    without(21, kStoryBridgeTrolls);
    without(22, kStoryHolyWeapons);
    without(23, kStoryCybuGuards);
    without(24, kStoryNemrisStatue);
    without(25, kStoryBeesGarden);
    without(26, kStoryWineMerchant);
    without(27, kStoryWineMerchant);
    without(28, kStoryMitoxPoison);
    without(29, kStorySceneDeaths);
    without(30, kStorySceneDeaths);
    without(31, kStorySceneTalks);
    without(32, kStorySceneTalks);
    without(33, kStoryVarlatRing);
    without(34, kStoryCellarGuard);
    {
        const auto broken = [&](std::size_t goal, unsigned fix, const auto& change) {
            auto goals = FaultyStory();
            change(goals[goal].rules);
            const StoryResult result = FixStory(BuildStory(goals), kAllStoryFixes);
            return result.unknown == fix && result.applied == (kAllStoryFixes & ~fix);
        };
        const Blob guard = Object(kNpc, "NPC_Guard_Arrest_Cybu_1"), frees = Action("SetStoryNpc", {hero, Integer(0)});
        const StoryRule dies{{{kFact, false, "Dead", {guard}}}, {Action("LeftAbandonedHouse", {guard})}};
        CHECK(broken(23, kStoryCybuGuards, [&](auto& rules) { rules.push_back(dies); }));          // only half corrected
        CHECK(broken(23, kStoryCybuGuards, [](auto& rules) { rules[3].conditions.pop_back(); }));  // waits for two only
        CHECK(broken(24, kStoryNemrisStatue, [&](auto& rules) { rules[0].actions.push_back(frees); }));  // no repair
        CHECK(broken(24, kStoryNemrisStatue, [](auto& rules) { rules[0].actions.pop_back(); }));   // the scene goes on
        // The tree: a gift that asks for something else. The garden: a killer's rule that does something else, or twice.
        CHECK(broken(1, kStoryTalkingTree, [](auto& rules) { rules[1].conditions.pop_back(); }));
        CHECK(broken(25, kStoryBeesGarden, [](auto& rules) { rules[2].actions.erase(rules[2].actions.begin()); }));
        CHECK(broken(25, kStoryBeesGarden, [](auto& rules) { rules.push_back(rules[3]); }));
        CHECK(broken(25, kStoryBeesGarden, [](auto& rules) { rules[1].conditions.pop_back(); }));
        CHECK(broken(25, kStoryBeesGarden, [&](auto& rules) {  // half corrected
            rules[0].conditions.push_back({kFact, true, "Triggered", {String("Pocket Universe neutral")}});
        }));
        // The key: no rule for it, two, one without the mark, one with another condition, only half corrected.
        CHECK(broken(25, kStoryBeesGarden, [](auto& rules) { rules.pop_back(); }));
        CHECK(broken(25, kStoryBeesGarden, [](auto& rules) { rules.push_back(rules.back()); }));
        CHECK(broken(25, kStoryBeesGarden, [](auto& rules) { rules.back().actions.erase(rules.back().actions.begin()); }));
        CHECK(broken(25, kStoryBeesGarden, [](auto& rules) { rules.back().conditions.pop_back(); }));
        // The talk: started twice, not at all, only its lock is there, locked and closable at once, on another occasion.
        const Blob lockedBees = Action("SetAndStartDialog", {beeQueen, beeTalk, Integer(0)});
        CHECK(broken(25, kStoryBeesGarden, [](auto& rules) { rules.push_back(rules[4]); }));
        CHECK(broken(25, kStoryBeesGarden, [](auto& rules) { rules[4].actions.pop_back(); }));
        CHECK(broken(25, kStoryBeesGarden, [&](auto& rules) { rules[4].actions[1] = lockedBees; }));
        CHECK(broken(25, kStoryBeesGarden, [&](auto& rules) { rules[4].actions.push_back(lockedBees); }));
        CHECK(broken(25, kStoryBeesGarden, [](auto& rules) { rules[4].conditions.pop_back(); }));
        // A third rule that gives the key.
        CHECK(broken(25, kStoryBeesGarden, [](auto& rules) {
            rules.push_back(rules.back());
            rules.back().conditions.push_back({kFact, false, "SomethingElse", {Integer(1)}});
        }));
        // Everything before the key corrected; then the key at the end of the talk, after a load (1 = the key alone, 2 =
        // with the reward), and the lock.
        const auto garden = [&](bool atEnd, int onLoad, bool locked, const auto& change) {
            auto goals = FaultyStory();
            auto& rules = goals[25].rules;
            const std::vector<Blob> gives = rules.back().actions;
            if (locked) rules[4].actions[1] = lockedBees;
            const StoryRule onRagon = rules[2], onLysandra = rules[3];
            for (int i = 0; i < 2; ++i) rules[i].conditions.push_back({kFact, true, "Triggered", {String("Pocket Universe neutral")}});
            for (const auto& [rule, victim, friendly] : {std::tuple{&onRagon, "NPC_Ragon", "NPC_Lysandra"}, {&onLysandra, "NPC_Lysandra", "NPC_Ragon"}}) {
                StoryRule anybody = *rule, later = *rule;
                anybody.conditions[0] = {kEvent, false, "NpcKilled", {Object(kNpc, victim)}};
                later.conditions[0] = {kFact, false, "Dead", {Object(kNpc, victim)}};
                later.conditions.insert(later.conditions.begin(),
                                        {kEvent, false, "NpcEntersRegion", {hero, Object(kRegion, "REGION_PU_Exit")}});
                for (StoryRule* added : {&anybody, &later}) {
                    added->conditions.push_back({kFact, true, "Dead", {Object(kNpc, friendly)}});
                    rules.push_back(*added);
                }
            }
            const StoryCondition sided{kFact, false, "DialogConditionTrue", {Object(kDialogEvent, "DIALOG_EVENT_Pocket_universe_pro_Lysandra")}};
            const StoryCondition notYet{kFact, true, "Triggered", {String("Lysandra gives key")}}, hasIt{kFact, false, "NpcHasObject", {beeQueen, hiveKey}};
            if (atEnd) {
                rules.push_back({{{kEvent, false, "DialogEnds", {Object(kDialog, "DIALOG_Lysandra1")}}, sided,
                                  {kFact, false, "Triggered", {String("Lysandra talks2_3")}}, notYet, hasIt}, gives});
            }
            if (onLoad) {
                rules.push_back({{{kEvent, false, "StoryStarts", {engine, any}}, sided,
                                  {kFact, false, "Triggered", {String("Lysandra talk2 ends_3")}}, notYet, hasIt,
                                  {kFact, true, "Dead", {beeQueen}}}, gives});
                const Blob reward = Object(kDialogEvent, "DIALOG_EVENT_Pocket_universe_Lysandra_reward");
                if (onLoad == 2) rules.back().actions.push_back(Action("SetAndRememberDialogEvent", {reward, Integer(1)}));
            }
            change(rules);
            return FixStory(BuildStory(goals), kStoryBeesGarden);
        };
        const auto asItIs = [](auto&) {};
        CHECK(garden(false, 2, true, asItIs).present == kStoryBeesGarden);  // so nothing but the difference counts below
        CHECK(garden(true, 1, true, asItIs).present == kStoryBeesGarden);   // an older build's rules, with the lock added
        CHECK(garden(true, 1, false, asItIs).applied == kStoryBeesGarden);  // the same without it
        CHECK(garden(false, 0, false, asItIs).applied == kStoryBeesGarden); // a build that knew nothing of the key
        CHECK(garden(false, 0, true, asItIs).unknown == kStoryBeesGarden);
        CHECK(garden(false, 1, true, asItIs).unknown == kStoryBeesGarden);
        CHECK(garden(true, 0, true, asItIs).unknown == kStoryBeesGarden);
        CHECK(garden(true, 2, true, asItIs).unknown == kStoryBeesGarden);
        CHECK(garden(false, 2, false, asItIs).unknown == kStoryBeesGarden);
        CHECK(garden(true, 0, false, asItIs).unknown == kStoryBeesGarden);
        CHECK(garden(false, 1, false, asItIs).unknown == kStoryBeesGarden);
        // The repair after a load is there twice; it sets another mark first.
        CHECK(garden(false, 2, true, [](auto& rules) { rules.push_back(rules.back()); }).unknown == kStoryBeesGarden);
        CHECK(garden(false, 2, true, [](auto& rules) {
                  rules.back().actions[0] = Action("Triggered", {String("Lysandra gives something")});
              }).unknown == kStoryBeesGarden);
        // The merchant: the bottle is not handed over, and the mark does not come first.
        CHECK(broken(27, kStoryWineMerchant, [](auto& rules) { rules[0].actions.erase(rules[0].actions.begin() + 2); }));
        CHECK(broken(27, kStoryWineMerchant, [](auto& rules) { std::swap(rules[0].actions[0], rules[0].actions[1]); }));
        CHECK(broken(26, kStoryWineMerchant, [](auto& rules) { rules.pop_back(); }));
        // Ralph: somebody gives him his routine back already; the door is not locked.
        const Blob routine = Action("EnableDefaultBehavior", {Object(kNpc, "NPC_Cmdr_Ralph"), Integer(1)});
        CHECK(broken(3, kStoryRalphRoom, [&](auto& rules) { rules[1].actions.push_back(routine); }));
        CHECK(broken(3, kStoryRalphRoom, [](auto& rules) { rules[1].actions.erase(rules[1].actions.begin()); }));
        CHECK(broken(0, kStoryBrokenWheel, [](auto& rules) { rules[0].conditions.pop_back(); }));
        CHECK(broken(0, kStoryPedroNote, [](auto& rules) { rules[1].actions.pop_back(); }));
        CHECK(broken(28, kStoryMitoxPoison, [](auto& rules) { rules.push_back(rules[0]); }));
        const auto other = [](auto& rules) { rules[0].conditions.push_back({kFact, false, "SomethingElse", {Integer(1)}}); };
        CHECK(broken(6, kStoryZombieJake, other));
        CHECK(broken(17, kStorySlasher, other));
        // Scenes with a dead person: one of the two conditions there already, no second wolves' scene; Elora's rule or
        // scene does something else; a goal that ends without the quest is checked below; Smiruk's talk comes twice.
        const auto deaths = [&](std::size_t goal, const auto& change) { return broken(goal, kStorySceneDeaths, change); };
        CHECK(deaths(29, [&](auto& rules) { rules[0].conditions.push_back({kFact, true, "Dead", {wolf}}); }));
        CHECK(deaths(29, [](auto& rules) { rules.pop_back(); }));
        CHECK(deaths(6, [](auto& rules) { rules[3].actions.erase(rules[3].actions.begin()); }));
        CHECK(deaths(6, [](auto& rules) { rules[4].actions.erase(rules[4].actions.begin()); }));
        CHECK(deaths(6, [&](auto& rules) { rules[3].conditions.push_back({kFact, true, "Dead", {elora}}); }));
        CHECK(deaths(30, [](auto& rules) { rules.pop_back(); }));
        CHECK(deaths(30, [&](auto& rules) { rules[0].conditions.push_back({kFact, true, "Dead", {theus}}); }));
        CHECK(deaths(17, [](auto& rules) { rules[3].actions.erase(rules[3].actions.begin()); }));
        CHECK(deaths(17, [](auto& rules) { rules.push_back(rules[3]); }));
        CHECK(deaths(17, [](auto& rules) { rules[2].conditions[0].values = {Integer(50)}; }));
        // The orcs' attack: ends the scene already, asks for something else, is not there; Theus' death on his way does
        // something already.
        CHECK(deaths(17, [](auto& rules) { rules[4].actions.insert(rules[4].actions.begin(), Action("EndScene", {Integer(104)})); }));
        CHECK(deaths(17, [](auto& rules) { rules[4].conditions[0].values = {Integer(2)}; }));
        CHECK(deaths(17, [](auto& rules) { rules.pop_back(); }));
        CHECK(deaths(30, [&](auto& rules) {
            rules.push_back({{{kEvent, false, "NpcKilled", {theus}}, {kFact, false, "SceneStarted", {Integer(9)}}},
                             {Action("ShiftToNpc", {hero}), Action("EndScene", {Integer(9)}), GoalCompleted(31)}});
        }));
        // Talks inside a scene: started twice, not at all, only one of the two locked, locked and closable at once; an
        // end that asks for more, for another line, is missing, or does not end the scene.
        const auto inScene = [&](std::size_t goal, const auto& change) { return broken(goal, kStorySceneTalks, change); };
        const Blob lockedYarun = Action("SetAndStartDialog", {yarun, surrenders, Integer(0)});
        const Blob lockedPenumbra = Action("SetAndStartDialog", {penumbra, meets, Integer(0)});
        CHECK(inScene(31, [](auto& rules) { rules.push_back(rules[0]); }));
        CHECK(inScene(31, [](auto& rules) { rules[0].actions.clear(); }));
        CHECK(inScene(31, [&](auto& rules) { rules[0].actions = {lockedYarun}; }));
        CHECK(inScene(31, [&](auto& rules) { rules[0].actions.push_back(lockedYarun); }));
        CHECK(inScene(31, [](auto& rules) { rules[1].conditions.pop_back(); }));
        CHECK(inScene(31, [](auto& rules) { rules[1].conditions[1].negated = true; }));
        CHECK(inScene(31, [](auto& rules) { rules.pop_back(); }));
        CHECK(inScene(32, [&](auto& rules) { rules[0].actions[1] = lockedPenumbra; }));
        CHECK(inScene(32, [](auto& rules) { rules[0].conditions.pop_back(); }));
        CHECK(inScene(32, [](auto& rules) { rules[1].conditions.push_back({kFact, false, "SomethingElse", {Integer(1)}}); }));
        CHECK(inScene(32, [](auto& rules) { rules[1].actions.pop_back(); }));
        CHECK(inScene(32, [](auto& rules) { rules[2].actions.pop_back(); }));
        CHECK(inScene(32, [](auto& rules) { rules[2].actions.erase(rules[2].actions.begin() + 1); }));
        CHECK(inScene(32, [](auto& rules) { rules.erase(rules.begin() + 2); }));
        CHECK(inScene(31, [](auto& rules) { rules[2].conditions.push_back({kFact, false, "SomethingElse", {Integer(1)}}); }));
        // Varlat: started twice, not at all, locked and closable at once, with another condition; an end that asks for
        // something else, does not give the ring, is missing or there twice.
        const auto ring = [&](const auto& change) { return broken(33, kStoryVarlatRing, change); };
        const Blob lockedVarlat = Action("SetAndStartDialog", {varlat, varlatTalk, Integer(0)});
        CHECK(ring([](auto& rules) { rules.push_back(rules[0]); }));
        CHECK(ring([](auto& rules) { rules[0].actions.pop_back(); }));
        CHECK(ring([&](auto& rules) { rules[0].actions.push_back(lockedVarlat); }));
        CHECK(ring([](auto& rules) { rules[0].conditions.pop_back(); }));
        CHECK(ring([](auto& rules) { rules[1].conditions.pop_back(); }));
        CHECK(ring([](auto& rules) { rules[2].conditions[1].negated = false; }));
        CHECK(ring([](auto& rules) { rules[1].actions.erase(rules[1].actions.begin()); }));
        CHECK(ring([](auto& rules) { rules.pop_back(); }));
        CHECK(ring([](auto& rules) { rules.push_back(rules[1]); }));
        // The cellar guard: two starts or none, one that asks for something else, the way out gone or changed.
        const auto guarded = [&](const auto& change) { return broken(34, kStoryCellarGuard, change); };
        CHECK(guarded([](auto& rules) { rules.push_back(rules[0]); }));
        CHECK(guarded([](auto& rules) { rules[0].actions.clear(); }));
        CHECK(guarded([](auto& rules) { rules[0].conditions.pop_back(); }));
        CHECK(guarded([](auto& rules) { rules[0].conditions[1].negated = false; }));
        CHECK(guarded([](auto& rules) { rules[0].conditions.push_back(
            {kFact, true, "DialogConditionTrue", {Object(kDialogEvent, "DIALOG_EVENT_varlat_gives_ring")}}); }));
        CHECK(guarded([](auto& rules) { rules[2].actions.pop_back(); }));
        CHECK(guarded([](auto& rules) { rules[2].conditions.push_back({kFact, false, "SomethingElse", {Integer(1)}}); }));
        // One talk locked already, the start of the other one is gone.
        auto noYarun = FaultyStory(), noPenumbra = FaultyStory();
        noYarun[31].rules[0].actions.clear();
        noYarun[32].rules[0].actions[1] = lockedPenumbra;
        CHECK(FixStory(BuildStory(noYarun), kStorySceneTalks).unknown == kStorySceneTalks);
        noPenumbra[31].rules[0].actions = {lockedYarun};
        noPenumbra[32].rules[0].actions.pop_back();
        CHECK(FixStory(BuildStory(noPenumbra), kStorySceneTalks).unknown == kStorySceneTalks);
        auto goals = FaultyStory();
        goals[30].exit.clear();
        CHECK(FixStory(BuildStory(goals), kAllStoryFixes).unknown == kStorySceneDeaths);
    }
    {
        // rules[0] is the first mummy's death, rules[1] its tomb, the last one the statue.
        const auto crypt = [&](const auto& change) {
            auto goals = FaultyStory();
            change(goals[22].rules);
            const StoryResult result = FixStory(BuildStory(goals), kAllStoryFixes);
            return result.unknown == kStoryHolyWeapons && result.applied == (kAllStoryFixes & ~kStoryHolyWeapons);
        };
        const Blob forget = Not(Action("Triggered", {String("Mummy in Crypt1")}));
        CHECK(crypt([&](auto& rules) { rules[0].actions.push_back(forget); }));  // one of four corrected, and only half
        CHECK(crypt([](auto& rules) { rules[1].conditions.pop_back(); }));       // the dead mummy would rise again
        CHECK(crypt([](auto& rules) { rules.back().conditions.pop_back(); }));   // the statue asks for three marks only
        CHECK(crypt([](auto& rules) { rules.push_back(rules[0]); }));            // two rules for one death
        CHECK(crypt([&](auto& rules) {                                           // something else clears a mark
            rules.push_back({{{kFact, false, "SomethingElse", {Integer(1)}}}, {forget}});
        }));
    }
    {
        auto goals = FaultyStory();  // patch 1.34: Garth is set up once
        goals[15].init.clear();
        const StoryResult result = FixStory(BuildStory(goals), kAllStoryFixes);
        CHECK(result.present == kStoryGarthTrade && result.applied == (kAllStoryFixes & ~kStoryGarthTrade));
        goals = FaultyStory();
        goals[15].init.pop_back();
        CHECK(FixStory(BuildStory(goals), kAllStoryFixes).unknown == kStoryGarthTrade);
        goals = FaultyStory();
        goals[14].init.clear();
        CHECK(FixStory(BuildStory(goals), kAllStoryFixes).unknown == kStoryGarthTrade);
    }
    {
        auto goals = FaultyStory();  // patch 1.34: the scene that prepares Verdistis does it
        goals[16].rules[1].actions.push_back(bottleStays);
        const StoryResult result = FixStory(BuildStory(goals), kAllStoryFixes);
        CHECK(result.present == kStoryRobBottle && result.applied == (kAllStoryFixes & ~kStoryRobBottle));
        goals = FaultyStory();
        goals[16].name = "Another goal";
        CHECK(FixStory(BuildStory(goals), kAllStoryFixes).unknown == (kStoryRobBottle | kStoryFinnigan));
    }
    {
        auto goals = FaultyStory();  // patch 1.34: the picks go into the desk with the job and are never hidden
        goals[16].rules[1].actions.pop_back();
        CHECK(FixStory(BuildStory(goals), kAllStoryFixes).unknown == kStoryFinnigan);  // shown, but not hidden
        goals[14].rules[0].actions = {Action("PutObjectInInventory", {Object(kNpc, "NPC_Verdistis_Dummy"), picks})};
        const StoryResult result = FixStory(BuildStory(goals), kAllStoryFixes);
        CHECK(result.present == kStoryFinnigan && result.applied == (kAllStoryFixes & ~kStoryFinnigan));
        goals = FaultyStory();
        goals[14].rules[1].actions.erase(goals[14].rules[1].actions.begin() + 1);  // not handed over by Drop
        CHECK(FixStory(BuildStory(goals), kAllStoryFixes).unknown == kStoryFinnigan);
    }
    {
        auto goals = FaultyStory();  // patch 1.34: hidden at the start of a new game
        goals[12].rules = {{{{kEvent, false, "DoStartScene", {Integer(111)}}},
                            {Action("SetObjectVisibility", {frontKey, Integer(0)})}}};
        CHECK(FixStory(BuildStory(goals), kAllStoryFixes).unknown == kStoryElrathKey);  // never shown: not expected
        goals[11].rules[0].actions.insert(goals[11].rules[0].actions.begin(), showKey);
        const StoryResult result = FixStory(BuildStory(goals), kAllStoryFixes);
        CHECK(result.present == kStoryElrathKey && result.applied == (kAllStoryFixes & ~kStoryElrathKey));
    }
    {
        auto goals = FaultyStory();  // patch 1.34: Joram's goal does it itself
        goals[7].init = {Action("SetStoryNpc", {joram})};
        const StoryResult result = FixStory(BuildStory(goals), kAllStoryFixes);
        CHECK(result.present == kStoryJoram && result.applied == (kAllStoryFixes & ~kStoryJoram));
    }
    {
        auto goals = FaultyStory();  // two rules of the same kind: which one is meant?
        goals[0].rules.push_back(goals[0].rules[0]);
        CHECK(FixStory(BuildStory(goals), kAllStoryFixes).unknown == kStoryBrokenWheel);
    }

    // Damaged files: another length or another format (every cut and every changed byte: TestStoryDamage).
    auto longer = faulty;
    longer.push_back(0);
    CHECK(!FixStory(longer, kAllStoryFixes).readable);
    auto format = faulty;
    format[std::string_view("Osiris save file dd. Version 1.4.").size() + 3] = 3;
    CHECK(!FixStory(format, kAllStoryFixes).readable);
    const std::vector<std::uint8_t> text{'a', 'b', 'c', 'd'};
    CHECK(Apply(text, {{3, 1, {'x'}}, {1, 0, {'1'}}, {1, 0, {'2'}}}) == std::vector<std::uint8_t>({'a', '1', '2', 'b', 'c', 'x'}));
    CHECK(!Apply(text, {{0, 2, {}}, {1, 1, {}}}) && !Apply(text, {{4, 1, {}}}) && !Apply(text, {{5, 0, {}}}));
}

// Damaged stories, one test for every sixth byte because all together take long: never read as a story, whatever
// is cut off, and no crash with any byte changed.
constexpr std::size_t kDamageShares = 6;
template <std::size_t Share>
void TestStoryDamage() {
    using namespace ddmod::features;
    using namespace ddmod::game::story;
    const std::vector<std::uint8_t> faulty = BuildStory(FaultyStory());
    for (std::size_t length = Share; length < faulty.size(); length += kDamageShares) {
        if (Story::Parse(std::span(faulty).first(length))) {
            CHECK(!"a cut off story was accepted");
            break;
        }
    }
    // Any changed byte: no crash, and a result only if it is a whole story again.
    for (std::size_t at = Share; at < faulty.size(); at += kDamageShares) {
        auto damaged = faulty;
        damaged[at] ^= 0xFF;
        const StoryResult result = FixStory(damaged, kAllStoryFixes);
        if (!result.data.empty() && !Story::Parse(result.data)) CHECK(!"a broken result");
    }
}

// The game's load: remembers what it was given. `g_fakeLoadRefuse`: copies are not accepted.
std::vector<std::string> g_fakeLoadPaths;
std::vector<std::uint8_t> g_fakeLoadData;
std::string g_fakeLoadRefuse;
__declspec(noinline) bool __fastcall FakeStoryLoad(void* osiris, void* /*edx*/, const char* path) {
    CHECK(osiris == &g_fakeLoadPaths);
    g_fakeLoadPaths.emplace_back(path);
    g_fakeLoadData = ReadBytes(path);
    return !g_fakeLoadData.empty() && (g_fakeLoadRefuse.empty() || path == g_fakeLoadRefuse);
}

void TestStoryLoad() {
    using namespace ddmod;
    namespace fs = std::filesystem;
    using LoadFn = bool(__thiscall*)(void*, const char*);
    LoadFn volatile load = reinterpret_cast<LoadFn>(&FakeStoryLoad);
    const fs::path dir = fs::temp_directory_path() / std::format("ddmod_story_{}", GetCurrentProcessId());
    fs::create_directories(dir);
    const std::string path = (dir / "story.000").string(), broken = (dir / "broken.000").string();
    const std::vector<std::uint8_t> faulty = BuildStory(FaultyStory());
    const auto write = [](const std::string& to, std::span<const std::uint8_t> data) {
        std::ofstream(to, std::ios::binary).write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    };
    write(path, faulty);
    write(broken, std::span(faulty).first(faulty.size() / 2));
    const auto reset = [&] { g_fakeLoadPaths.clear(), g_fakeLoadData.clear(); };

    CHECK(hooks::Init());
    CHECK(features::InstallStoryFixesAt(reinterpret_cast<void*>(&FakeStoryLoad), features::kAllStoryFixes));
    // The game gets a corrected copy, which is gone afterwards; the file stays as it was.
    reset();
    CHECK(load(&g_fakeLoadPaths, path.c_str()));
    CHECK(g_fakeLoadPaths.size() == 1 && g_fakeLoadPaths[0] != path && !fs::exists(g_fakeLoadPaths[0]));
    CHECK(features::FixStory(g_fakeLoadData, features::kAllStoryFixes).present == features::kAllStoryFixes);
    CHECK(ReadBytes(path) == faulty);
    // The copy is refused: the game's own file.
    reset();
    g_fakeLoadRefuse = path;
    CHECK(load(&g_fakeLoadPaths, path.c_str()));
    CHECK(g_fakeLoadPaths.size() == 2 && g_fakeLoadPaths[1] == path && g_fakeLoadData == faulty);
    g_fakeLoadRefuse.clear();
    // Nothing to correct, not readable or not there: the game's own file at once, with its result.
    const auto fixed = features::FixStory(faulty, features::kAllStoryFixes).data;
    write(path, fixed);
    reset();
    CHECK(load(&g_fakeLoadPaths, path.c_str()));
    CHECK(g_fakeLoadPaths.size() == 1 && g_fakeLoadPaths[0] == path);
    reset();
    CHECK(load(&g_fakeLoadPaths, broken.c_str()));
    CHECK(g_fakeLoadPaths.size() == 1 && g_fakeLoadPaths[0] == broken);
    reset();
    const std::string missing = (dir / "missing.000").string();
    CHECK(!load(&g_fakeLoadPaths, missing.c_str()));
    CHECK(g_fakeLoadPaths.size() == 1 && g_fakeLoadPaths[0] == missing);
    hooks::Shutdown();
    fs::remove_all(dir);

    // The game's own files, where a working copy is present (never in the repo).
    const fs::path game = L"C:\\dev\\rivellon-renewed\\dd-test";
    const auto installed = ReadBytes(game / L"main\\startup\\story.000");
    if (installed.empty()) {
        std::printf("note: no working copy - story fixes not checked against story.000\n");
        return;
    }
    const features::StoryResult result = features::FixStory(installed, features::kAllStoryFixes);
    CHECK(result.applied == features::kAllStoryFixes && result.unknown == 0);
    // The results that were loaded in the game (docs/re/story-fixes.md): those up to
    // Finnigan's lock picks, the trolls at the bridge, Sir Markham, Garth's trade and the Merchants Guild.
    const auto firstTwelve = features::FixStory(installed, 2 * features::kStoryGarthTrade - 1);
    const auto firstEighteen = features::FixStory(installed, 2 * features::kStoryFinnigan - 1);
    CHECK(sha256::ToHex(sha256::Of(firstEighteen.data)) == "C6B79A4CC4E93D0830BF11E70044689F3B4B6773F5E0075486B5A48CF275603D");
    const auto firstSeventeen = features::FixStory(installed, 2 * features::kStoryBridgeTrolls - 1);
    CHECK(sha256::ToHex(sha256::Of(firstSeventeen.data)) == "D8007CDBD106FC17D18B8CA01719CBF2964FE73904FAF86837891171B3BDCBFF");
    const auto firstSixteen = features::FixStory(installed, 2 * features::kStoryMarkham - 1);
    CHECK(sha256::ToHex(sha256::Of(firstSixteen.data)) == "A6369617C1861E12AF88933ED75AF8869CD22244B08FF4E5CF4461E910A5F657");
    CHECK(sha256::ToHex(sha256::Of(firstTwelve.data)) == "C0234301709202CD958B110DAA065664581E49F4246498C385E64298D457AA5A");
    const auto firstFive = features::FixStory(installed, 2 * features::kStoryMerchantsGuild - 1);
    CHECK(sha256::ToHex(sha256::Of(firstFive.data)) == "AA80751A7CEDC7675E2C86B9A6AE3C55BF8488346CD620C57FFF8F4239BF94D9");
    const auto patched = ReadBytes(L"C:\\dev\\rivellon-renewed\\dd-test-134\\main\\startup.v2\\story.000");
    if (!patched.empty()) {  // patch 1.34 has all but the key, the five from Slasher to the trolls, and those of v0.04
        constexpr unsigned lacking = features::kStoryTipsixKey | features::kStorySlasher | features::kStoryCorinnaWine |
                                     features::kStoryVampire | features::kStoryMarkham | features::kStoryBridgeTrolls |
                                     features::kStoryHolyWeapons | features::kStoryCybuGuards |
                                     features::kStoryNemrisStatue |
                                     features::kStoryTalkingTree | features::kStoryBeesGarden |
                                     features::kStoryWineMerchant | features::kStoryRalphRoom |
                                     features::kStoryMitoxPoison | features::kStoryPedroNote |
                                     features::kStorySceneDeaths | features::kStorySceneTalks |
                                     features::kStoryVarlatRing | features::kStoryCellarGuard;
        const features::StoryResult newer = features::FixStory(patched, features::kAllStoryFixes);
        CHECK(newer.applied == lacking && newer.unknown == 0);
        CHECK(newer.present == (features::kAllStoryFixes & ~lacking));
    }
    if (const HMODULE osiris = LoadLibraryExW((game / L"OsirisDLL.dll").c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES)) {
        CHECK(GetProcAddress(osiris, features::kStoryLoadExport) != nullptr);
        FreeLibrary(osiris);
    }
}

// A file of regions as the game has it, places made up but for the two corners the fix looks for.
struct TestRegion {
    std::string name;
    std::vector<std::pair<double, double>> corners;
};
std::vector<std::uint8_t> BuildRegions(const std::vector<TestRegion>& regions, std::string_view kind = "StoryV1.0") {
    std::vector<std::uint8_t> file;
    const auto add = [&](const void* bytes, std::size_t size) {
        const auto* first = static_cast<const std::uint8_t*>(bytes);
        file.insert(file.end(), first, first + size);
    };
    const auto number = [&](std::uint32_t value) { add(&value, 4); };
    const auto text = [&](std::string_view value) {
        number(static_cast<std::uint32_t>(value.size() + 1));
        add(value.data(), value.size());
        file.push_back(0);
    };
    add("Divinity RegionsV1.0", 21);
    text(kind);
    number(static_cast<std::uint32_t>(regions.size()));
    for (const TestRegion& region : regions) {
        for (std::uint32_t i = 0; i < 4; ++i) number(i * 1000);
        text(region.name);
        file.push_back(0x6D);
        number(static_cast<std::uint32_t>(region.corners.size()));
        for (const auto& [x, y] : region.corners) {
            add(&x, 8);
            add(&y, 8);
            number(0x1460468);
            number(0);
        }
    }
    return file;
}

std::vector<TestRegion> FaultyRegions() {
    std::vector<std::pair<double, double>> house;
    for (int i = 0; i < 12; ++i) house.push_back({8000 - 10 * i, 30000 + 7 * i});
    house[0] = {8675, 30781};
    house[2] = {8599, 30311};
    return {{"Before", {{1, 2}, {3, 4}, {5, 6}}}, {"Thief_House_Main_Region", house}, {"Thief_House", {{8675, 30781}}}};
}

std::vector<std::string> g_fakeRegionPaths;
std::vector<std::uint8_t> g_fakeRegionData;
__declspec(noinline) void __fastcall FakeReadRegions(void* /*regions*/, void* /*edx*/, const char* path) {
    g_fakeRegionPaths.push_back(path);
    g_fakeRegionData = ReadBytes(path);
}

void TestRegionFix() {
    using namespace ddmod;
    using features::RegionState;
    namespace fs = std::filesystem;
    const auto faulty = BuildRegions(FaultyRegions());
    auto expected = FaultyRegions();
    auto& house = expected[1].corners;
    house.erase(house.begin() + 2);
    house.erase(house.begin());
    const auto result = features::FixRegions(faulty);
    CHECK(result.state == RegionState::Fixed && result.data == BuildRegions(expected));
    // Not as expected: right already, a corner missing, another number of corners, twice, not there.
    const auto state = [](const std::vector<TestRegion>& regions) {
        const auto r = features::FixRegions(BuildRegions(regions));
        CHECK(r.data.empty() == (r.state != RegionState::Fixed));
        return r.state;
    };
    CHECK(state(expected) == RegionState::Unknown);
    auto other = FaultyRegions();
    other[1].corners[2].first += 1;
    CHECK(state(other) == RegionState::Unknown);
    other = FaultyRegions();
    other[1].corners.push_back({1, 1});
    CHECK(state(other) == RegionState::Unknown);
    other = FaultyRegions();
    other.push_back(other[1]);
    CHECK(state(other) == RegionState::Unknown);
    other.erase(other.begin() + 1);
    CHECK(state(other) == RegionState::Fixed);
    other.pop_back();
    CHECK(state(other) == RegionState::Unknown);
    CHECK(features::FixRegions(BuildRegions(FaultyRegions(), "MusicV1.0")).state == RegionState::Unreadable);
    // Damaged: cut off anywhere, longer, or with a count that leads outside.
    for (std::size_t length = 0; length < faulty.size(); ++length) {
        CHECK(features::FixRegions(std::span(faulty).first(length)).state == RegionState::Unreadable);
    }
    for (std::size_t at = 0; at + 4 <= faulty.size(); ++at) {
        auto damaged = faulty;
        std::memset(damaged.data() + at, 0xFF, 4);
        const auto r = features::FixRegions(damaged);
        CHECK(r.data.size() == (r.state == RegionState::Fixed ? faulty.size() - 48 : 0));
    }

    // Hooked: the game gets a corrected copy of region.000, which is gone afterwards, and every other file itself.
    const fs::path dir = fs::temp_directory_path() / std::format("ddmod_regions_{}", GetCurrentProcessId());
    fs::create_directories(dir);
    const std::string story = (dir / "REGION.000").string(), music = (dir / "region.001").string();
    for (const std::string& path : {story, music}) {
        std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(faulty.data()), static_cast<std::streamsize>(faulty.size()));
    }
    using ReadFn = void(__thiscall*)(void*, const char*);
    ReadFn volatile read = reinterpret_cast<ReadFn>(&FakeReadRegions);
    int regions = 0;
    read(&regions, story.c_str());
    CHECK(g_fakeRegionData == faulty);  // the fault
    CHECK(hooks::Init());
    CHECK(features::InstallRegionFixAt(reinterpret_cast<void*>(&FakeReadRegions)));
    g_fakeRegionPaths.clear();
    read(&regions, story.c_str());
    CHECK(g_fakeRegionData == result.data && g_fakeRegionPaths[0] != story && !fs::exists(g_fakeRegionPaths[0]));
    CHECK(ReadBytes(story) == faulty);
    read(&regions, music.c_str());
    CHECK(g_fakeRegionPaths[1] == music && g_fakeRegionData == faulty);
    const std::string missing = (dir / "none" / "region.000").string();
    read(&regions, missing.c_str());
    CHECK(g_fakeRegionPaths[2] == missing);
    hooks::Shutdown();
    fs::remove_all(dir);

    // The game's own files, where working copies are present (never in the repo).
    const auto installed = ReadBytes(L"C:\\dev\\rivellon-renewed\\dd-test\\global\\region.000");
    if (installed.empty()) {
        std::printf("note: no working copy - region fix not checked against region.000\n");
    } else {
        const auto own = features::FixRegions(installed);
        CHECK(own.state == RegionState::Fixed && own.data.size() == installed.size() - 48);
        CHECK(features::FixRegions(own.data).state == RegionState::Unknown);
    }
    const auto patched = ReadBytes(L"C:\\dev\\rivellon-renewed\\dd-test-134\\global\\region.000");
    CHECK(patched.empty() || features::FixRegions(patched).state == RegionState::Unknown);
}

// Stand-ins for the game's C runtime: the streams opened and not closed again.
int g_fakeStreams[4];
int g_fakeOpened = 0, g_fakeOpen = 0, g_fakeBadCloses = 0;
bool g_fakeOpenFails = false;

void* __cdecl FakeOpen(const char* path, const char* mode) {
    if (g_fakeOpenFails || std::string_view(path) != "warf.key" || std::string_view(mode) != "rb") return nullptr;
    int* stream = &g_fakeStreams[g_fakeOpened++ % 4];
    *stream = 1;
    ++g_fakeOpen;
    return stream;
}

int __cdecl FakeClose(void* stream) {
    int* open = static_cast<int*>(stream);
    if (!open || *open != 1) {
        ++g_fakeBadCloses;
        return -1;
    }
    *open = 0;
    --g_fakeOpen;
    return 0;
}

// An agent with the fields the patrol fix uses, and a stand-in for the game's own correction.
struct FakeGuard {
    std::uint8_t bytes[0x2E0]{};
    FakeGuard(int number, const char* name, std::vector<std::int16_t>& script, int position, int restart) {
        const auto* words = script.data();
        std::memcpy(bytes + ddmod::features::kAgentName, &name, 4);
        std::memcpy(bytes + ddmod::features::kAgentScript, &words, 4);
        Set(ddmod::features::kAgentNumber, number);
        Set(ddmod::features::kAgentScriptCount, static_cast<int>(script.size()));
        Set(ddmod::features::kAgentScriptPosition, position);
        Set(ddmod::features::kAgentScriptRestart, restart);
    }
    void Set(std::size_t offset, int value) {
        const auto word = static_cast<std::int16_t>(value);
        std::memcpy(bytes + offset, &word, 2);
    }
    int Word(std::size_t offset) const {
        std::int16_t word = 0;
        std::memcpy(&word, bytes + offset, 2);
        return word;
    }
    int Position() const { return Word(ddmod::features::kAgentScriptPosition); }
    int Restart() const { return Word(ddmod::features::kAgentScriptRestart); }
};

int g_fakeRepairs = 0;
__declspec(noinline) void __fastcall FakePatrolRepair(void* agent, void* /*edx*/) {
    ++g_fakeRepairs;
    std::int16_t* script = nullptr;
    std::memcpy(&script, static_cast<std::uint8_t*>(agent) + ddmod::features::kAgentScript, 4);
    if (script[9] == 0x6D && script[10] == 6) script[10] = 9;
}

void TestPatrolFix() {
    using namespace ddmod;
    // The same commands as the guard's script, places made up. Starts: 0 2 3 4 5 7 9 11 13 16 18 20.
    const std::vector<std::int16_t> read{1, 50, 103, 12, 7, 78, 700, 79, 700, 109, 6, 78, 701, 4, 1, 1, 2, 50, 79, 701, 109, 9};
    std::vector<std::int16_t> script = read;
    script[10] = 9;
    const std::set<int> starts{0, 2, 3, 4, 5, 7, 9, 11, 13, 16, 18, 20};
    for (int position = 0; position < static_cast<int>(script.size()); ++position) {
        CHECK(features::PatrolPosition(script, position) == (starts.contains(position) ? position : 9));
    }
    CHECK(features::PatrolPosition(script, -19722) == 9 && features::PatrolPosition(script, 22) == 9);
    // Left alone: a script the game has not corrected, an unknown command, one cut off, a short one.
    CHECK(features::PatrolPosition(read, 6) == 6);
    auto other = script;
    other[13] = 5;
    CHECK(features::PatrolPosition(other, 6) == 6);
    CHECK(features::PatrolPosition(std::span(script).first(script.size() - 1), 6) == 6);
    CHECK(features::PatrolPosition(std::span(script).first(10), 6) == 6);
    CHECK(features::PatrolPosition({}, 6) == 6);

    // Only the two guards, by number and name.
    for (const auto& [number, name, changed] : {std::tuple{499, "Verdistis Patrol4", true}, std::tuple{496, "Verdistis Patrol1", true},
                                                std::tuple{499, "Verdistis Patrol1", false}, std::tuple{496, "Verdistis Patrol4", false},
                                                std::tuple{498, "Verdistis Patrol4", false}}) {
        FakeGuard guard(number, name, script, 6, 3);
        CHECK(features::RepairPatrol(guard.bytes) == changed);
        CHECK(guard.Position() == (changed ? 9 : 6) && guard.Restart() == 3);
        CHECK(!features::RepairPatrol(guard.bytes) || !changed);
    }
    FakeGuard restart(499, "Verdistis Patrol4", script, 4, 6);
    CHECK(features::RepairPatrol(restart.bytes) && restart.Position() == 4 && restart.Restart() == 9);
    FakeGuard empty(499, "Verdistis Patrol4", script, 6, 3);
    empty.Set(features::kAgentScriptCount, 0);
    CHECK(!features::RepairPatrol(empty.bytes) && empty.Position() == 6);
    FakeGuard unnamed(499, nullptr, script, 6, 3);
    CHECK(!features::RepairPatrol(unnamed.bytes));

    // Hooked: the game's correction runs first, then the mod's.
    using RepairFn = void(__thiscall*)(void*);
    RepairFn volatile repair = reinterpret_cast<RepairFn>(&FakePatrolRepair);
    std::vector<std::int16_t> first = read, second = read;
    FakeGuard before(499, "Verdistis Patrol4", first, 6, 3), after(499, "Verdistis Patrol4", second, 6, 3);
    repair(before.bytes);
    CHECK(first[10] == 9 && before.Position() == 6);  // the bug
    CHECK(hooks::Init());
    CHECK(features::InstallPatrolFixAt(reinterpret_cast<void*>(&FakePatrolRepair)));
    repair(after.bytes);
    CHECK(g_fakeRepairs == 2 && second[10] == 9 && after.Position() == 9);
    hooks::Shutdown();
}

void TestLoadFileLeakFix() {
    using namespace ddmod;
    // A reader with the game's calling convention and its fopen call at the same offset.
    auto* fn = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    CHECK(fn != nullptr);
    if (!fn) return;
    static const char mode[] = "rb";
    std::memset(fn, 0x90, features::kKeyReaderOpenCallOffset);
    std::uint8_t* at = fn + features::kKeyReaderOpenCallOffset;
    const auto modeAddress = reinterpret_cast<std::uintptr_t>(mode);
    at[-9] = 0x68;  // push mode
    std::memcpy(at - 8, &modeAddress, 4);
    const std::uint8_t pushPath[] = {0xFF, 0x74, 0x24, 0x08};  // push [esp+8]
    std::memcpy(at - 4, pushPath, sizeof(pushPath));
    const std::uintptr_t relative = reinterpret_cast<std::uintptr_t>(&FakeOpen) - reinterpret_cast<std::uintptr_t>(at + 5);
    at[0] = 0xE8;
    std::memcpy(at + 1, &relative, 4);
    const std::uint8_t tail[] = {0x83, 0xC4, 0x08, 0xC2, 0x04, 0x00};  // add esp,8; ret 4
    std::memcpy(at + 5, tail, sizeof(tail));
    FlushInstructionCache(GetCurrentProcess(), fn, 4096);
    using ReaderFn = void(__thiscall*)(void*, const char*);
    ReaderFn volatile read = reinterpret_cast<ReaderFn>(fn);
    int table = 0;

    // The bug, without the hook: every read leaves its stream open.
    read(&table, "warf.key");
    read(&table, "warf.key");
    CHECK(g_fakeOpened == 2 && g_fakeOpen == 2);
    g_fakeOpen = 0;
    CHECK(hooks::Init());
    CHECK(!features::InstallLoadFileLeakFixAt(fn, nullptr));
    CHECK(features::InstallLoadFileLeakFixAt(fn, &FakeClose));
    // With it: closed once each; nothing to close after a failed open, also right after a good one.
    for (int i = 0; i < 300; ++i) read(&table, "warf.key");
    CHECK(g_fakeOpened == 302 && g_fakeOpen == 0 && g_fakeBadCloses == 0);
    g_fakeOpenFails = true;
    read(&table, "warf.key");
    CHECK(g_fakeOpened == 302 && g_fakeOpen == 0 && g_fakeBadCloses == 0);
    // Other callers of the same fopen are left alone.
    g_fakeOpenFails = false;
    void* other = FakeOpen("warf.key", "rb");
    read(&table, "warf.key");
    CHECK(g_fakeOpen == 1 && FakeClose(other) == 0 && g_fakeBadCloses == 0);
    hooks::Shutdown();
    VirtualFree(fn, 0, MEM_RELEASE);

    // fclose comes from the module the import thunk leads to; this one has none, msvcrt has one.
    const HMODULE runtime = LoadLibraryW(L"msvcrt.dll");
    CHECK(runtime != nullptr);
    if (!runtime) return;
    void* import = reinterpret_cast<void*>(GetProcAddress(runtime, "fopen"));
    void** importAddress = &import;
    std::uint8_t thunk[6] = {0xFF, 0x25};
    std::memcpy(thunk + 2, &importAddress, 4);
    CHECK(reinterpret_cast<void*>(features::CloseOfSameRuntime(thunk)) ==
          reinterpret_cast<void*>(GetProcAddress(runtime, "fclose")));
    import = reinterpret_cast<void*>(&FakeOpen);
    CHECK(features::CloseOfSameRuntime(thunk) == nullptr);
    thunk[1] = 0x15;
    CHECK(features::CloseOfSameRuntime(thunk) == nullptr);
    FreeLibrary(runtime);
}

void TestArrows() {
    using namespace ddmod;
    using features::SightAimLead;
    bool valid = false;
    CHECK(features::ParseSightAimLead("Extra", valid) == SightAimLead::Extra && valid);
    CHECK(features::ParseSightAimLead("full", valid) == SightAimLead::Full && valid);
    CHECK(features::ParseSightAimLead("OFF", valid) == SightAimLead::Off && valid);
    CHECK(features::ParseSightAimLead("on", valid) == SightAimLead::Extra && !valid);
    CHECK(features::NextAimLead(SightAimLead::Extra) == SightAimLead::Full);
    CHECK(features::NextAimLead(SightAimLead::Skill) == SightAimLead::Extra);
    CHECK(features::ParseArrowSpeed("150", valid) == 150 && valid);
    CHECK(features::ParseArrowSpeed("200%", valid) == 200 && valid);
    CHECK(features::ParseArrowSpeed("500", valid) == 200 && valid);
    CHECK(features::ParseArrowSpeed("50", valid) == 100 && valid);
    CHECK(features::ParseArrowSpeed("fast", valid) == 100 && !valid);
    CHECK(features::ParseArrowSpeed("Skill", valid) == features::kArrowSpeedSkill && valid);
    CHECK(features::ParseSightAimLead("skill", valid) == SightAimLead::Skill && valid);
    CHECK(features::NextArrowSpeed(100) == 150 && features::NextArrowSpeed(200) == features::kArrowSpeedSkill);
    CHECK(features::NextArrowSpeed(features::kArrowSpeedSkill) == 100);
    CHECK(features::NextAimLead(SightAimLead::Off) == SightAimLead::Skill);
    CHECK(features::SkillStep(false, 40) == 0 && features::SkillStep(true, 0) == 1);
    CHECK(features::SkillStep(true, 80) == 5 && features::SkillStep(true, 99) == 5);
    CHECK(features::SkillArrowSpeed(0) == 100 && features::SkillArrowSpeed(1) == 120 &&
          features::SkillArrowSpeed(5) == 200);
    const auto about = [](float a, float b) { return std::fabs(a - b) < 0.01f; };
    CHECK(about(features::InterceptTicks(640, 0, 0, 0, 32), 20.0f));
    CHECK(about(features::InterceptTicks(1280, 0, 4, 0, 32), 1280.0f / 28.0f));    // walking away
    CHECK(about(features::InterceptTicks(1280, 0, -4, 0, 32), 1280.0f / 36.0f));   // walking closer
    CHECK(about(features::InterceptTicks(960, 0, 0, 24, 32), 45.355f));            // across
    CHECK(features::InterceptTicks(100, 0, 32, 0, 32) < 0.0f);                    // as fast as the arrow
    CHECK(about(features::LeadShare(SightAimLead::Extra, 1280, 384), 0.7f));
    CHECK(features::LeadShare(SightAimLead::Extra, 384, 384) == 0.0f);
    CHECK(features::LeadShare(SightAimLead::Full, 100, 384) == 1.0f);
    CHECK(features::LeadShare(SightAimLead::Off, 1280, 384) == 0.0f);
    CHECK(about(features::SkillLeadShare(0, 1280), 0.7f) && features::SkillLeadShare(0, 300) == 0.0f);
    CHECK(about(features::SkillLeadShare(1, 960), 0.68f) && about(features::SkillLeadShare(5, 300), 1.0f));

    // The hero (sight 12 = 384 units) at 0,0 shoots at a monster 40 tiles away that walks away
    // 4 units per tick: flight 45.7 ticks, extra leads by 70 % of it (32 ticks = 128 units).
    struct Agent {
        std::uint8_t bytes[0x300] = {};
        std::uint8_t stats[0x40] = {};
        Agent(int sight, int x) {
            void* statsPtr = stats;
            std::memcpy(bytes + features::kAgentStatsField, &statsPtr, sizeof(statsPtr));
            std::memcpy(stats + features::kStatsSightField, &sight, sizeof(sight));
            std::memcpy(bytes + features::kAgentX, &x, sizeof(x));
        }
        void Walk(int steps, float vx, float vy) {
            std::memcpy(bytes + features::kAgentMoveSteps, &steps, sizeof(steps));
            std::memcpy(bytes + features::kAgentVelocityX, &vx, sizeof(vx));
            std::memcpy(bytes + features::kAgentVelocityY, &vy, sizeof(vy));
        }
    } hero(12, 0), monster(8, 1280);
    std::uint8_t* agents[] = {hero.bytes, monster.bytes};
    std::uint8_t table[0x20] = {};
    std::uint8_t** list = agents;
    const int count = 2;
    std::memcpy(table + features::kAgentListField, &list, sizeof(list));
    std::memcpy(table + features::kAgentCountField, &count, sizeof(count));
    g_fakeAgentTable = table;
    std::uint8_t record[0x20] = {};
    const int monsterIndex = 1;
    std::memcpy(record + features::kShotTargetField, &monsterIndex, sizeof(monsterIndex));
    using ShotFn = void(__cdecl*)(void*, void*);
    ShotFn volatile shot = reinterpret_cast<ShotFn>(&FakeShot);
    g_fakeArrowPath = reinterpret_cast<ArrowPathFn>(&FakeArrowPath);
    int width = 2560;
    std::uint8_t skill[0x40] = {};
    void* skillPtr = skill;
    void* manager = &skillPtr;  // FakeSkillByName reads the skill from it
    void* const managerGlobal = manager;
    std::uint8_t viewer[0x100] = {};
    void* heroPtr = hero.bytes;
    std::memcpy(viewer + features::kViewerHeroField, &heroPtr, sizeof(heroPtr));
    const auto install = [&](SightAimLead mode, int speed = 100) {
        hooks::Shutdown();
        CHECK(hooks::Init());
        // Resets the sight state (no distance hook: the plain distance is measured).
        CHECK(features::InstallSightAt(reinterpret_cast<void*>(&FakeHeroSeesAgent), nullptr, &width,
                                       features::SightClicks::Follow));
        CHECK(features::InstallArrowsAt(reinterpret_cast<void*>(&FakeShot), reinterpret_cast<void*>(&FakeArrowPath),
                                        &g_fakeAgentTable, mode, speed, reinterpret_cast<void*>(&FakeSkillByName),
                                        &managerGlobal));
        g_fakeTest = reinterpret_cast<HeroSeesAgentFn>(&FakeHeroSeesAgent);
        g_fakeTest(viewer, 7);  // the mod learns the hero
    };
    install(SightAimLead::Extra);
    monster.Walk(5, 4.0f, 0.0f);
    shot(hero.bytes, record);
    CHECK(g_pathA1 == 1280 + 128 && g_pathC1 == 0 && g_pathLife == 44 + 2);
    // Walking down the screen (y): a and c both move, c twice as far.
    monster.Walk(5, 0.0f, 2.0f);
    shot(hero.bytes, record);
    CHECK(g_pathA1 > 1280 && g_pathC1 < 0 && std::abs(g_pathC1 + 2 * (g_pathA1 - 1280)) <= 1);
    // Standing (no steps left): no lead, but the arrow reaches its target.
    monster.Walk(0, 4.0f, 0.0f);
    shot(hero.bytes, record);
    CHECK(g_pathA1 == 1280 && g_pathLife == 40 + 2);
    // Within the original reach: as in the game.
    const int nearX = 320;
    std::memcpy(monster.bytes + features::kAgentX, &nearX, sizeof(nearX));
    monster.Walk(5, 4.0f, 0.0f);
    shot(hero.bytes, record);
    CHECK(g_pathA1 == 320 && g_pathLife == 32);
    // A path set up outside a shot (spells and others) is not touched.
    const int farX = 1280;
    std::memcpy(monster.bytes + features::kAgentX, &farX, sizeof(farX));
    g_fakeArrowPath(0, 0, 0, 1280, 0, 0, nullptr, &g_pathLife, 32.0f);
    CHECK(g_pathA1 == 1280 && g_pathLife == 32);
    install(SightAimLead::Full);
    shot(hero.bytes, record);
    CHECK(g_pathA1 == 1280 + 183 && g_pathLife == 46 + 2);
    install(SightAimLead::Off);
    shot(hero.bytes, record);
    CHECK(g_pathA1 == 1280 && g_pathLife == 40 + 2);
    // Twice the speed: half the flight, so half the lead (full: 1280 / (64 - 4) ticks * 4 units).
    install(SightAimLead::Full, 200);
    shot(hero.bytes, record);
    CHECK(g_pathA1 == 1280 + 85 && g_pathLife == 22 + 2);
    // skill: Elven Sight step 5 (value 80) = full lead at twice the speed; not learned = extra at 100 %.
    const int learned = 1, value = 80;
    std::memcpy(skill + features::kSkillLearnedField, &learned, sizeof(learned));
    std::memcpy(skill + features::kSkillValueField, &value, sizeof(value));
    install(SightAimLead::Skill, features::kArrowSpeedSkill);
    shot(hero.bytes, record);
    CHECK(g_pathA1 == 1280 + 85 && g_pathLife == 22 + 2);
    std::memset(skill, 0, sizeof(skill));
    shot(hero.bytes, record);
    CHECK(g_pathA1 == 1280 + 128 && g_pathLife == 44 + 2);
    // A monster's shot at the walking hero: no lead and the game's speed, whatever the settings.
    install(SightAimLead::Full, 200);
    std::uint8_t heroRecord[0x20] = {};
    hero.Walk(5, 4.0f, 0.0f);
    shot(monster.bytes, heroRecord);  // target index 0 = the hero
    CHECK(g_pathA1 == 0 && g_pathLife == 40 + 2);  // it still reaches the hero
    hooks::Shutdown();
}

// Stand-ins for the skill text: the reader fills the step texts the way the game does.
std::uint8_t g_fakeElvenSight[0x40] = {};
std::uint8_t g_fakeRangerSight[0x40] = {};
__declspec(noinline) void __fastcall FakeSkillRead(void* /*manager*/, void* /*edx*/, const char* /*path*/) {
    for (std::uint8_t* skill : {g_fakeElvenSight, g_fakeRangerSight}) {
        auto** texts = reinterpret_cast<char**>(skill + ddmod::features::kSkillStepTextField);
        for (int i = 0; i < 5; ++i) texts[i] = _strdup("\nGame text\n");
    }
}
__declspec(noinline) void* __fastcall FakeElvenSightByName(void* /*manager*/, void* /*edx*/, const char* name) {
    if (std::strcmp(name, ddmod::features::kRangerSightSkill) == 0) return g_fakeRangerSight;
    return std::strcmp(name, ddmod::features::kElvenSightSkill) == 0 ? g_fakeElvenSight : nullptr;
}
__declspec(noinline) char* __cdecl FakeGameStrdup(const char* text) { return _strdup(text); }
int g_fakeFrees = 0;
__declspec(noinline) void __cdecl FakeGameFree(void* memory) {
    ++g_fakeFrees;
    std::free(memory);
}
// A skill's save notes the first step text it would write; its load puts a save's texts in.
std::string g_fakeSaved;
__declspec(noinline) void __fastcall FakeSkillSave(void* skill, void* /*edx*/) {
    g_fakeSaved = *reinterpret_cast<char**>(static_cast<std::uint8_t*>(skill) + ddmod::features::kSkillStepTextField);
}
__declspec(noinline) void __fastcall FakeSkillLoad(void* skill, void* /*edx*/) {
    auto** texts = reinterpret_cast<char**>(static_cast<std::uint8_t*>(skill) + ddmod::features::kSkillStepTextField);
    for (int i = 0; i < 5; ++i) texts[i] = _strdup("\nSaved text\n");  // the old pointers are lost, as in the game
}

void TestSkillText() {
    using namespace ddmod;
    using features::SkillTextLanguage;
    CHECK(features::LanguageFromPath(R"(localizations\German\skills.txt)") == SkillTextLanguage::German);
    CHECK(features::LanguageFromPath("localizations/english/skills.txt") == SkillTextLanguage::English);
    CHECK(features::LanguageFromPath(R"(localizations\french\skills.txt)") == SkillTextLanguage::French);
    CHECK(features::LanguageFromPath(R"(localizations\russian\skills.txt)") == SkillTextLanguage::Unknown);
    CHECK(features::ElvenSightStepText(SkillTextLanguage::German, 2, true, true, "\n") ==
          "\nEure Sichtweite wird um 6 erh\xF6ht\nEure Pfeile fliegen 40 Prozent schneller\n"
          "Ihr trefft laufende Gegner 40 Prozent besser\n");
    CHECK(features::ElvenSightStepText(SkillTextLanguage::English, 5, false, false, R"(\n)") ==
          R"(\nYour sight range increases by 36\n)");
    CHECK(features::ElvenSightStepText(SkillTextLanguage::French, 1, true, false, "\n") ==
          "\nLa port\xE9" "e de votre vue augmente de 2\nVos fl\xE8" "ches volent 20 pour cent plus vite\n");
    CHECK(features::RangerSightStepText(SkillTextLanguage::English, 5, R"(\n)") ==
          R"(\nYour sight range increases by 5\nYour light circle grows by 35 percent\n)");
    CHECK(features::RangerSightStepText(SkillTextLanguage::German, 1, "\n") ==
          "\nEure Sichtweite wird um 1 erh\xF6ht\nEuer Lichtschein w\xE4" "chst um 7 Prozent\n");
    CHECK(features::RangerSightStepText(SkillTextLanguage::French, 4, "\n") ==
          "\nLa port\xE9" "e de votre vue augmente de 4\nVotre halo de lumi\xE8" "re grandit de 28 pour cent\n");
    CHECK(features::RangerSightStepText(SkillTextLanguage::Unknown, 1, "\n").empty());

    hooks::Shutdown();
    CHECK(hooks::Init());
    using ReadFn = void(__thiscall*)(void*, const char*);
    ReadFn volatile read = reinterpret_cast<ReadFn>(&FakeSkillRead);
    CHECK(features::InstallSkillTextAt(reinterpret_cast<void*>(&FakeSkillRead), reinterpret_cast<void*>(&FakeSkillSave),
                                       reinterpret_cast<void*>(&FakeSkillLoad),
                                       reinterpret_cast<void*>(&FakeElvenSightByName),
                                       reinterpret_cast<void*>(&FakeGameStrdup), reinterpret_cast<void*>(&FakeGameFree),
                                       true, false));
    const int elvenSightId = 73;
    std::memcpy(g_fakeElvenSight + features::kSkillIdField, &elvenSightId, sizeof(elvenSightId));
    int manager = 0;
    g_fakeFrees = 0;
    read(&manager, R"(localizations\english\skills.txt)");
    auto** texts = reinterpret_cast<char**>(g_fakeElvenSight + features::kSkillStepTextField);
    const std::string ours1 = "\nYour sight range increases by 2\nYour arrows fly 20 percent faster\n";
    CHECK(std::string(texts[0]) == ours1);
    CHECK(std::string(texts[4]) == "\nYour sight range increases by 36\nYour arrows fly 100 percent faster\n");
    CHECK(g_fakeFrees == 5);  // the game's texts went back through the game's free
    // A save gets the game's text, the skill keeps the mod's; after loading a save the mod's return.
    using SkillFn = void(__thiscall*)(void*);
    SkillFn volatile save = reinterpret_cast<SkillFn>(&FakeSkillSave);
    SkillFn volatile load = reinterpret_cast<SkillFn>(&FakeSkillLoad);
    save(g_fakeElvenSight);
    CHECK(g_fakeSaved == "\nGame text\n" && std::string(texts[0]) == ours1);
    load(g_fakeElvenSight);
    CHECK(std::string(texts[0]) == ours1);
    save(g_fakeElvenSight);
    CHECK(g_fakeSaved == "\nSaved text\n");
    read(&manager, R"(localizations\russian\skills.txt)");  // unknown language: the game's text stays
    CHECK(std::string(texts[0]) == "\nGame text\n");
    for (int i = 0; i < 5; ++i) std::free(texts[i]);
    // Ranger sight stays the game's unless asked for.
    auto** ranger = reinterpret_cast<char**>(g_fakeRangerSight + features::kSkillStepTextField);
    CHECK(std::string(ranger[0]) == "\nGame text\n");
    for (int i = 0; i < 5; ++i) std::free(ranger[i]);
    hooks::Shutdown();

    // Ranger sight only (Elven Sight's arrows off): its steps get the mod's lines, Elven Sight's not.
    CHECK(hooks::Init());
    CHECK(features::InstallSkillTextAt(reinterpret_cast<void*>(&FakeSkillRead), reinterpret_cast<void*>(&FakeSkillSave),
                                       reinterpret_cast<void*>(&FakeSkillLoad),
                                       reinterpret_cast<void*>(&FakeElvenSightByName),
                                       reinterpret_cast<void*>(&FakeGameStrdup), reinterpret_cast<void*>(&FakeGameFree),
                                       false, false, true));
    const int rangerId = 41;
    std::memcpy(g_fakeRangerSight + features::kSkillIdField, &rangerId, sizeof(rangerId));
    read(&manager, R"(localizations\german\skills.txt)");
    const std::string rangerOurs2 = "\nEure Sichtweite wird um 2 erh\xF6ht\nEuer Lichtschein w\xE4" "chst um 14 Prozent\n";
    CHECK(std::string(ranger[1]) == rangerOurs2 && std::string(texts[0]) == "\nGame text\n");
    save(g_fakeRangerSight);
    CHECK(g_fakeSaved == "\nGame text\n" && std::string(ranger[1]) == rangerOurs2);
    save(g_fakeElvenSight);  // not replaced: saved as it is
    CHECK(g_fakeSaved == "\nGame text\n");
    load(g_fakeRangerSight);
    CHECK(std::string(ranger[1]) == rangerOurs2);
    for (int i = 0; i < 5; ++i) {
        std::free(texts[i]);
        std::free(ranger[i]);
    }
    hooks::Shutdown();
}

void TestMovement() {
    using namespace ddmod;
    using features::ParseWalkRadius;
    bool valid = false;
    CHECK(ParseWalkRadius("225", valid) == std::optional<int>(225) && valid);
    CHECK(!ParseWalkRadius("Original", valid).has_value() && valid);
    CHECK(ParseWalkRadius("99999", valid) == std::optional<int>(features::kMaxWalkRadius) && valid);
    CHECK(ParseWalkRadius("-5", valid) == std::optional<int>(0) && valid);
    CHECK(ParseWalkRadius("12px", valid) == std::optional<int>(features::kDefaultWalkRadius) && !valid);
    CHECK(ParseWalkRadius("", valid) == std::optional<int>(features::kDefaultWalkRadius) && !valid);
    CHECK(features::WalkRadiusText(std::nullopt) == "original" && features::WalkRadiusText(175) == "175");
    CHECK(features::RadiusCode(std::nullopt) == features::kOriginalRadiusCode);

    // The radius code runs in a stand-in of the game's code: ebx = screen height, then the nine
    // bytes, then the game's sar eax,3 - eax is the radius.
    auto* fn = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    CHECK(fn != nullptr);
    if (!fn) return;
    std::memset(fn, 0xCC, 64);
    const std::uint8_t head[] = {0x53, 0xBB, 0, 0, 0, 0, 0xEB, 0x1F};  // push ebx; mov ebx,h; jmp +39
    std::memcpy(fn, head, sizeof(head));
    std::memcpy(fn + features::kRadiusCodeOffset, features::kOriginalRadiusCode.data(), features::kOriginalRadiusCode.size());
    const std::uint8_t tail[] = {0xC1, 0xF8, 0x03, 0x5B, 0xC3};  // sar eax,3; pop ebx; ret
    std::memcpy(fn + features::kRadiusCodeOffset + 9, tail, sizeof(tail));
    const auto run = [&](int height) {
        std::memcpy(fn + 2, &height, sizeof(height));
        FlushInstructionCache(GetCurrentProcess(), fn, 64);
        return reinterpret_cast<int(__cdecl*)()>(fn)();
    };
    CHECK(run(1080) == 405 && run(600) == 225 && run(1440) == 540);
    CHECK(features::InstallWalkRadiusAt(reinterpret_cast<std::uintptr_t>(fn), 175));
    CHECK(run(1080) == 175 && run(1440) == 175);
    CHECK(features::SetWalkRadius(0) && run(1080) == 0);
    CHECK(features::SetWalkRadius(features::kMaxWalkRadius) && run(600) == features::kMaxWalkRadius);
    CHECK(features::SetWalkRadius(std::nullopt) && run(1080) == 405);
    // Already patched code is not taken for the original.
    CHECK(features::SetWalkRadius(300));
    CHECK(!features::InstallWalkRadiusAt(reinterpret_cast<std::uintptr_t>(fn), 175));
    VirtualFree(fn, 0, MEM_RELEASE);

    // Double clicks: within the time and the box, a third press starts over.
    features::DoubleClickTracker clicks;
    clicks.Configure(500, 4, 4);
    CHECK(!clicks.Press(1000, 100, 100) && clicks.Press(1300, 101, 99) && clicks.LastWasDouble());
    CHECK(!clicks.Press(1400, 101, 99) && !clicks.LastWasDouble());
    CHECK(clicks.Press(1800, 102, 100));
    CHECK(!clicks.Press(2000, 100, 100) && !clicks.Press(2600, 100, 100));  // 600 ms apart
    CHECK(!clicks.Press(2700, 110, 100));                                   // too far
    CHECK(!clicks.Press(0xFFFFFF00u, 5, 5) && clicks.Press(0x00000050u, 5, 5));  // tick count wraps

    // The getter answers "run" for the move of a double click, the always-run field still counts.
    using GetterFn = int(__thiscall*)(void*);
    GetterFn volatile getter = reinterpret_cast<GetterFn>(&FakeAlwaysRunGetter);
    std::uint8_t player[0x500] = {};
    CHECK(hooks::Init());
    CHECK(features::InstallDoubleClickRunAt(reinterpret_cast<void*>(&FakeAlwaysRunGetter)));
    CHECK(getter(player) == 0);
    features::OnLeftButtonDown(5000, 50, 50);
    CHECK(getter(player) == 0);
    features::OnLeftButtonDown(5100, 50, 50);
    CHECK(getter(player) == 1);
    features::OnLeftButtonDown(9000, 50, 50);
    CHECK(getter(player) == 0);
    player[0x480] = 1;
    CHECK(getter(player) == 1);
    hooks::Shutdown();
}

void TestGlyphTable() {
    using namespace ddmod::fonts;
    // 3x2 glyph: row 0 = pixel, gap, pixel (two spans); row 1 empty.
    PixelGlyph glyph;
    glyph.width = 3;
    glyph.height = 2;
    glyph.originX = 1;
    glyph.originY = -4;
    glyph.advance = 5;
    glyph.character = 'A';
    glyph.pixels = {0x1111, 0, 0x2222, 0, 0, 0};
    const auto memory = BuildGameGlyph(glyph);
    const std::uint8_t* g = memory.get();
    const auto u16 = [](const std::uint8_t* at) { std::uint16_t v; std::memcpy(&v, at, 2); return v; };
    const auto u32 = [](const std::uint8_t* at) { std::uint32_t v; std::memcpy(&v, at, 4); return v; };
    CHECK(u32(g + 0x00) == 3 && u32(g + 0x04) == 2);
    CHECK(static_cast<std::int32_t>(u32(g + 0x08)) == 1 && static_cast<std::int32_t>(u32(g + 0x0C)) == -4);
    CHECK(u16(g + 0x10) == 5 && u16(g + 0x12) == 0 && u16(g + 0x14) == 'A');
    const std::uint8_t* sprite = g + kGlyphSprite;
    // Header: 12 + row 0 (2 + 4 + 2 spans * 4 + 2) + row 1 (2 + 4 + 2) = 36; 2 pixels.
    CHECK(u32(sprite + 4) == 36);
    CHECK(u32(sprite + 0) == 36 + 4);
    CHECK(u16(sprite + 8) == 3 && u16(sprite + 10) == 2);
    const std::uint8_t* row = sprite + 12;
    CHECK(u16(row) == 2);
    CHECK(u32(row + 2) == static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(sprite + 36)));
    CHECK(u16(row + 6) == 0 && u16(row + 8) == 1 && u16(row + 10) == 2 && u16(row + 12) == 1);
    CHECK(u16(row + 14) == 2);
    CHECK(u16(row + 16) == 0 && u16(row + 22) == 0);
    CHECK(u16(sprite + 36) == 0x1111 && u16(sprite + 38) == 0x2222);

    // Back from the game's layout (absolute row pointers, as after the game's loader).
    const ddmod::overlay::Glyph decoded = DecodeGameGlyph(g);
    CHECK(decoded.width == 3 && decoded.height == 2 && decoded.offsetX == 1 && decoded.offsetY == 4 && decoded.advance == 5);
    CHECK(decoded.coverage == std::vector<std::uint8_t>({255, 0, 255, 0, 0, 0}));
    CHECK(ddmod::overlay::Pack(ddmod::overlay::PixelFormat::Rgb565, decoded.colors[0]) == 0x1111 &&
          ddmod::overlay::Pack(ddmod::overlay::PixelFormat::Rgb565, decoded.colors[2]) == 0x2222);

    CHECK(ParseRenderer("glyphs") == Renderer::Glyphs && ParseRenderer("GDI") == Renderer::Gdi && !ParseRenderer("bitmap"));
    CHECK(FontStem("fonts\\FontN1.fnt") == "fontn1");
    CHECK(FontStem("dialog_white") == "dialog_white");
}

void TestFamilies() {
    using namespace ddmod::fonts;
    // Every game font belongs to its family; nothing else does.
    int counts[std::size(kFamilies)] = {};
    for (const FontColorEntry& entry : FontColorTable()) {
        const auto family = FamilyOf(entry.file);
        CHECK(family.has_value());
        if (family) ++counts[static_cast<int>(*family)];
    }
    CHECK(counts[static_cast<int>(Family::Interface)] == 40 && counts[static_cast<int>(Family::Books)] == 8 &&
          counts[static_cast<int>(Family::Menu)] == 6 && counts[static_cast<int>(Family::Dialog)] == 4 &&
          counts[static_cast<int>(Family::DiaryTitle)] == 3);
    CHECK(!FamilyOf("fontn6") && !FamilyOf("fontn") && !FamilyOf("arial") && !FamilyOf("fontbig48"));

    CHECK(ParseLineHeight("auto")->automatic && ParseLineHeight("AUTO")->automatic);
    CHECK(!ParseLineHeight("125")->automatic && ParseLineHeight("125")->percent == 125);
    CHECK(!ParseLineHeight("49") && !ParseLineHeight("301") && !ParseLineHeight("12x") && !ParseLineHeight(""));

    CHECK(DefaultSettings(Family::Books).lineHeight.automatic && DefaultSettings(Family::Books).weight == 400);
    CHECK(DefaultSettings(Family::Menu).style == GlyphStyle::Shine && DefaultSettings(Family::Menu).texture);
    // The menu fonts' '[' and ']' are arrows (right, left), drawn as own arrows; no other family
    // has symbol glyphs.
    CHECK(DefaultSettings(Family::Menu).arrows == "[]" && DefaultSettings(Family::Menu).keepOriginal.empty());
    CHECK(DefaultSettings(Family::Interface).keepOriginal.empty() && DefaultSettings(Family::Books).keepOriginal.empty());
    CHECK(DefaultSettings(Family::Interface).arrows.empty() && DefaultSettings(Family::DiaryTitle).arrows.empty());
    CHECK(DefaultSettings(Family::DiaryTitle).style == GlyphStyle::Measured);
    // Uncial Antiqua's and Almendra SC's H reach above their other capitals.
    CHECK(DefaultSettings(Family::Menu).capitals == ddmod::text::CapReference::Median &&
          DefaultSettings(Family::DiaryTitle).capitals == ddmod::text::CapReference::Median);
    CHECK(ParseTopFit("lower") == TopFit::Lower && ParseTopFit("Squeeze") == TopFit::Squeeze &&
          ParseTopFit("NONE") == TopFit::None && ParseTopFit("Fit") == TopFit::Fit && !ParseTopFit("shrink"));
    CHECK(DefaultSettings(Family::Menu).topFit == TopFit::Lower && DefaultSettings(Family::DiaryTitle).topFit == TopFit::Lower &&
          DefaultSettings(Family::Books).topFit == TopFit::None && DefaultSettings(Family::Interface).topFit == TopFit::None);
    CHECK(DefaultSettings(Family::Interface).capitals == ddmod::text::CapReference::H &&
          DefaultSettings(Family::Books).capitals == ddmod::text::CapReference::H);
    CHECK(DefaultSettings(Family::Interface).style == GlyphStyle::Ramp && !DefaultSettings(Family::Interface).lineHeight.automatic);

    // The bundled faces: what the defaults name is in assets/fonts, GDI selects exactly that face,
    // and it has every German and French character (no Cyrillic - the Russian edition keeps its
    // bitmap fonts).
    const std::filesystem::path assets = std::filesystem::path(DDMOD_SOURCE_DIR) / L"assets";
    for (const Family family : {Family::Interface, Family::Books, Family::Menu, Family::DiaryTitle}) {
        const auto chain = ParseChain(DefaultSettings(family).chain, assets);
        CHECK(chain.size() == 1 && std::filesystem::exists(assets / L"fonts" / chain[0].file.filename()));
        if (chain.size() != 1) continue;
        const std::filesystem::path file = assets / L"fonts" / chain[0].file.filename();
        CHECK(ddmod::text::HoldsFace(file, chain[0].face));  // what Resolve checks
        CHECK(AddFontResourceExW(file.c_str(), FR_PRIVATE, nullptr) > 0);
        const ddmod::text::GdiFace face(chain[0].face, 20, DefaultSettings(family).weight);
        CHECK(face.ActualFace() == chain[0].face);
        CHECK(face.Missing(L"ÄÖÜäöüß ÀÂÆÇÈÉÊËÎÏÔŒÙÛŸàâæçèéêëîïôœùûÿ«»").empty());
        CHECK(face.Missing(L"Ж") == L"Ж");
        RemoveFontResourceExW(file.c_str(), FR_PRIVATE, nullptr);
    }
    // Dialog: the bundled DejaVu Sans Condensed Bold through our own rasterizer, with Cyrillic.
    const auto dialog = ParseChain(DefaultSettings(Family::Dialog).chain, assets);
    CHECK(dialog.size() == 1 && dialog[0].face == L"DejaVu Sans Condensed" &&
          std::filesystem::exists(assets / L"fonts" / dialog[0].file.filename()));
    if (dialog.size() == 1) {
        const std::filesystem::path file = assets / L"fonts" / dialog[0].file.filename();
        CHECK(ddmod::text::CanRasterize(file) && ddmod::text::HoldsFace(file, dialog[0].face));
        const ddmod::text::TtFace face(file, 17, DefaultSettings(Family::Dialog).weight);
        CHECK(face.Valid() && !face.Emboldened());  // a real bold cut, no overstrike
        CHECK(face.Missing(L"ÄÖÜäöüß ÀÂÆÇÈÉÊËÎÏÔŒÙÛŸàâæçèéêëîïôœùûÿ«» Жжё").empty());
    }
}

void TestFontColors() {
    using namespace ddmod::fonts;
    CHECK(ParseColorMode("original") == ColorMode::Original);
    CHECK(ParseColorMode("game") == ColorMode::Game);
    CHECK(!ParseColorMode("Original").has_value());
    CHECK(!ParseColorMode("").has_value());

    const auto& table = FontColorTable();
    // The game's first font: fontn1, height 15, white on black.
    const FontColors white{{0xFF, 0xFF, 0xFF}, {0, 0, 0}};
    const auto first = OriginalColors(0, 15, white);
    CHECK(first && first->text == (Rgb8{0xE7, 0xE7, 0xE7}) && first->edge == (Rgb8{0, 0, 0}));
    CHECK(!OriginalColors(0, 14, white));                                  // other height
    CHECK(!OriginalColors(0, 15, {{0xFF, 0xFF, 0x00}, {0, 0, 0}}));        // other color
    CHECK(!OriginalColors(kGameFontCount, 15, white));                     // beyond the table
    // dialog_yellow (index 50): pure yellow in the game, the bitmap font's gold.
    CHECK(table[50].file == "dialog_yellow");
    const auto yellow = OriginalColors(50, 14, {{0xFF, 0xFF, 0x00}, {0, 0, 0}});
    CHECK(yellow && yellow->text == (Rgb8{0xDE, 0xBA, 0x18}));
    CHECK(table[60].file == "paper_red_high" && table[60].height == 15);

    // The game's 8-bit to 565 conversion (c * 31 / 255, green c * 63 / 255) of ToDescriptor's value
    // gives the 565 level of the visible color for every channel value.
    bool exact = true;
    for (int v = 0; v < 256; ++v) {
        const auto c = static_cast<std::uint8_t>(v);
        const Rgb8 d = ToDescriptor({c, c, c});
        exact = exact && d.r * 31 / 255 == v >> 3 && d.g * 63 / 255 == v >> 2 && d.b * 31 / 255 == v >> 3;
    }
    CHECK(exact);
    CHECK(ToDescriptor({0xDE, 0xBA, 0x18}) == (Rgb8{0xDF, 0xBB, 0x19}));  // gold: one step up
    CHECK(ToDescriptor({0xFF, 0xFF, 0xFF}) == (Rgb8{0xFF, 0xFF, 0xFF}));
    CHECK(ToDescriptor({0, 0, 0}) == (Rgb8{0, 0, 0}));

    // Against the bitmap fonts of the German working copy (never in the repo): the text color of
    // every flat font is the most frequent color inside its glyphs (pixels with four opaque neighbors).
    const std::filesystem::path fonts = L"C:\\dev\\rivellon-renewed\\dd-test\\fonts";
    if (!std::filesystem::exists(fonts / L"fontn1.fnt")) {
        std::printf("note: %s not found - font colors not checked against the bitmap fonts\n", fonts.string().c_str());
        return;
    }
    for (const FontColorEntry& entry : table) {
        if (entry.file.starts_with("fontbig") || entry.file.starts_with("diary")) continue;  // textured: mean
        auto source = ddmod::overlay::CreateFntGlyphSource(fonts / (std::string(entry.file) + ".fnt"));
        CHECK(source != nullptr);
        if (!source) continue;
        std::map<std::uint32_t, int> counts;
        for (int ch = 0x21; ch <= 0xFF; ++ch) {
            ddmod::overlay::Glyph g;
            if (!source->Rasterize(static_cast<wchar_t>(ch), g)) continue;
            const auto opaque = [&](int x, int y) {
                return x >= 0 && y >= 0 && x < g.width && y < g.height && g.coverage[y * g.width + x] != 0;
            };
            for (int y = 0; y < g.height; ++y) {
                for (int x = 0; x < g.width; ++x) {
                    if (!opaque(x, y) || !opaque(x - 1, y) || !opaque(x + 1, y) || !opaque(x, y - 1) || !opaque(x, y + 1)) {
                        continue;
                    }
                    const auto& c = g.colors[y * g.width + x];
                    ++counts[(std::uint32_t{c.r} << 16) | (std::uint32_t{c.g} << 8) | c.b];
                }
            }
        }
        std::uint32_t mode = 0;
        int best = 0;
        for (const auto& [color, count] : counts) {
            if (count > best) best = count, mode = color;
        }
        const auto& t = entry.original.text;
        const bool same = mode == ((std::uint32_t{t.r} << 16) | (std::uint32_t{t.g} << 8) | t.b);
        if (!same) std::printf("  %s: most frequent inner color #%06X\n", std::string(entry.file).c_str(), mode);
        CHECK(same);
    }
}

void TestSpacing() {
    using namespace ddmod::fonts;
    CHECK(ParseSpacingMode("game") == SpacingMode::Game);
    CHECK(ParseSpacingMode("gap") == SpacingMode::Gap);
    CHECK(ParseSpacingMode("font") == SpacingMode::Font);
    CHECK(!ParseSpacingMode("Gap").has_value());
    CHECK(!ParseSpacingMode("").has_value());

    // "1." in 12 px Tahoma Bold ('1': origin x 1, advance 6): the game slides the period to 4.
    CHECK(AdjustSpacing(SpacingMode::Game, 4, 1, 6) == 4);
    CHECK(AdjustSpacing(SpacingMode::Gap, 4, 1, 6) == 5);
    CHECK(AdjustSpacing(SpacingMode::Font, 4, 1, 6) == 6);  // the font's advance, origin x not added
    // Gap never goes beyond the game's no-touch distance, and leaves pairs it did not slide alone.
    CHECK(AdjustSpacing(SpacingMode::Gap, 6, 1, 6) == 7);
    CHECK(AdjustSpacing(SpacingMode::Gap, 7, 1, 6) == 7);
    CHECK(AdjustSpacing(SpacingMode::Gap, 8, 1, 6) == 8);
}

void TestKeyCombo() {
    using namespace ddmod::input;
    const auto parse = [](const char* text) { return ParseKeyCombo(text); };
    const auto is = [](std::optional<KeyCombo> c, std::uint8_t vk, std::uint8_t mods) {
        return c && c->vk == vk && c->mods == mods;
    };

    CHECK(is(parse("Ctrl+Shift+F10"), VK_F10, kCtrl | kShift));
    CHECK(is(parse("shift + ctrl + f10"), VK_F10, kCtrl | kShift));  // order and case do not matter
    CHECK(is(parse("Control+Alt+Delete"), VK_DELETE, kCtrl | kAlt));
    CHECK(is(parse("F1"), VK_F1, kNone));
    CHECK(is(parse("F24"), VK_F24, kNone));
    CHECK(is(parse("a"), 'A', kNone));
    CHECK(is(parse("Alt+7"), '7', kAlt));
    CHECK(is(parse("Num0"), VK_NUMPAD0, kNone));
    CHECK(is(parse("Ctrl+NumAdd"), VK_ADD, kCtrl));
    CHECK(is(parse("PgDn"), VK_NEXT, kNone));
    CHECK(is(parse("  Esc "), VK_ESCAPE, kNone));

    // Unbound.
    CHECK(is(parse(""), 0, kNone));
    CHECK(is(parse("   "), 0, kNone));
    CHECK(is(parse("none"), 0, kNone));
    CHECK(!parse("")->Bound());

    // Syntax errors.
    CHECK(!parse("Ctrl"));            // modifier without key
    CHECK(!parse("Ctrl+"));
    CHECK(!parse("+F1"));
    CHECK(!parse("Ctrl++F1"));
    CHECK(!parse("Ctrl+Ctrl+F1"));    // repeated modifier
    CHECK(!parse("F1+Ctrl"));         // key must come last
    CHECK(!parse("F1+F2"));
    CHECK(!parse("F0"));
    CHECK(!parse("F25"));
    CHECK(!parse("F01"));
    CHECK(!parse("Num10"));
    CHECK(!parse("Win+F1"));
    CHECK(!parse("PrintScreen"));
    CHECK(!parse("?"));
    CHECK(!parse("Ctrl+None"));

    // Canonical text, and round trip.
    CHECK(ToString(KeyCombo{}) == "None");
    CHECK(ToString(*parse("shift+alt+ctrl+f10")) == "Ctrl+Shift+Alt+F10");
    CHECK(ToString(*parse("ctrl+pgup")) == "Ctrl+PageUp");
    CHECK(ToString(*parse("num5")) == "Num5");
    CHECK(ToString(*parse("q")) == "Q");
    CHECK(ToString(KeyCombo{0xE2, kNone}) == "VK_E2");
    for (const char* text : {"Ctrl+Shift+F10", "Alt+Enter", "NumDecimal", "Shift+Z", "ScrollLock", "F24"}) {
        CHECK(ToString(*parse(text)) == text);
    }

    // Matching needs the exact modifier set.
    const KeyCombo hotkey = *parse("Ctrl+Shift+F10");
    CHECK(Matches(hotkey, VK_F10, kCtrl | kShift));
    CHECK(!Matches(hotkey, VK_F10, kCtrl));
    CHECK(!Matches(hotkey, VK_F10, kCtrl | kShift | kAlt));

    using ddmod::input::PlainMenuKeyMessage;
    CHECK(PlainMenuKeyMessage(WM_SYSKEYDOWN, VK_F10, false) == WM_KEYDOWN);
    CHECK(PlainMenuKeyMessage(WM_SYSKEYUP, VK_F10, false) == WM_KEYUP);
    CHECK(PlainMenuKeyMessage(WM_SYSKEYDOWN, VK_F10, true) == WM_SYSKEYDOWN);  // Alt+F10 stays
    CHECK(PlainMenuKeyMessage(WM_SYSKEYUP, VK_MENU, false) == WM_KEYUP);
    CHECK(PlainMenuKeyMessage(WM_SYSKEYDOWN, VK_MENU, true) == WM_SYSKEYDOWN);
    CHECK(PlainMenuKeyMessage(WM_SYSKEYDOWN, VK_TAB, true) == WM_SYSKEYDOWN);  // Alt+Tab
    CHECK(PlainMenuKeyMessage(WM_SYSKEYDOWN, VK_F4, true) == WM_SYSKEYDOWN);   // Alt+F4
    CHECK(PlainMenuKeyMessage(WM_KEYDOWN, VK_F10, false) == WM_KEYDOWN);
    CHECK(PlainMenuKeyMessage(WM_CHAR, VK_F10, false) == WM_CHAR);

    // [Features] KeyRepeat: the text-edit keys, the mod's own key-ups and the timing.
    using namespace ddmod::input;
    CHECK(IsTextEditKey(VK_BACK) && IsTextEditKey(VK_DELETE) && IsTextEditKey(VK_LEFT) && IsTextEditKey(VK_RIGHT));
    CHECK(!IsTextEditKey('A') && !IsTextEditKey(VK_UP) && !IsTextEditKey(VK_RETURN) && !IsTextEditKey(VK_HOME));
    // Backspace pressed: scan code 0x0E, count 1 -> key-up with count 0, previous down, transition up.
    CHECK(RepeatKeyUpParam(0x000E0001u) == 0xC00E0000u);
    CHECK(RepeatKeyUpParam(0x414B0001u) == 0xC14B0000u);  // extended Left arrow keeps its flag
    CHECK(IsRepeatKeyUp(RepeatKeyUpParam(0x000E0001u)));
    CHECK(!IsRepeatKeyUp(0xC00E0001u));                    // a real key-up counts 1
    CHECK(WindowsRepeatTiming(1, 31).delayMs == 500 && WindowsRepeatTiming(1, 31).intervalMs == 33);
    CHECK(WindowsRepeatTiming(0, 0).delayMs == 250 && WindowsRepeatTiming(0, 0).intervalMs == 400);
    CHECK(WindowsRepeatTiming(3, 99).delayMs == 1000);
    bool valid = true;
    CHECK(ParseRepeatDelay("300", 500, valid) == 300 && valid);
    CHECK(ParseRepeatDelay(" Windows ", 500, valid) == 500 && valid);
    CHECK(ParseRepeatDelay("50", 500, valid) == 100 && valid);    // clamped
    CHECK(ParseRepeatDelay("fast", 500, valid) == kDefaultRepeatDelayMs && !valid);
    CHECK(ParseRepeatInterval("15", 33, valid) == 67 && valid);
    CHECK(ParseRepeatInterval("windows", 33, valid) == 33 && valid);
    CHECK(ParseRepeatInterval("200", 33, valid) == 20 && valid);  // 50 per second at most
    CHECK(ParseRepeatInterval("", 33, valid) == 67 && !valid);
    CHECK(!Matches(hotkey, VK_F11, kCtrl | kShift));
    CHECK(!Matches(KeyCombo{}, 0, kNone));
}

std::string ReadText(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

void TestLogRotation() {
    namespace fs = std::filesystem;
    using namespace ddmod;
    const fs::path dir = fs::temp_directory_path() / std::format("ddmod_tests_{}", GetCurrentProcessId());
    fs::remove_all(dir);
    fs::create_directories(dir);
    const fs::path file = dir / "RivellonRenewed.log";
    const fs::path prev = dir / "RivellonRenewed.prev.log";
    CHECK(log::PreviousFile(file) == prev);

    log::Open(file, log::Level::Info);  // nothing to keep yet
    log::Info("first start");
    log::Close();
    CHECK(!fs::exists(prev));

    log::Open(file, log::Level::Info);
    log::Info("second start");
    log::Close();
    CHECK(ReadText(prev).find("first start") != std::string::npos);
    CHECK(ReadText(file).find("second start") != std::string::npos);
    CHECK(ReadText(file).find("first start") == std::string::npos);

    log::Open(file, log::Level::Info);  // only one older copy is kept
    log::Info("third start");
    log::Close();
    CHECK(ReadText(prev).find("second start") != std::string::npos);
    CHECK(ReadText(prev).find("first start") == std::string::npos);
    CHECK(ReadText(file).find("third start") != std::string::npos);
    CHECK(!fs::exists(log::ArchiveDir(file)));  // history 0: nothing archived

    fs::remove_all(dir);
}

void TestLogArchive() {
    namespace fs = std::filesystem;
    using namespace ddmod;
    CHECK(log::ArchiveName(L"RivellonRenewed",
                           "2026-10-20 17:11:06.504 [INFO ] [20900] Rivellon Renewed 0.01 loaded") ==
          L"RivellonRenewed-20261020-171106.log");
    CHECK(log::ArchiveName(L"RivellonRenewed", "2026-10-20 17:11:06") == L"RivellonRenewed-20261020-171106.log");
    CHECK(log::ArchiveName(L"RivellonRenewed", "2026-10-20 17:11").empty());
    CHECK(log::ArchiveName(L"RivellonRenewed", "2026-10-20T17:11:06").empty());
    CHECK(log::ArchiveName(L"RivellonRenewed", "garbage line without a time").empty());
    CHECK(log::ArchiveName(L"RivellonRenewed", "").empty());

    const fs::path dir = fs::temp_directory_path() / std::format("ddmod_tests_archive_{}", GetCurrentProcessId());
    fs::remove_all(dir);
    fs::create_directories(dir);
    const fs::path file = dir / "RivellonRenewed.log";
    const fs::path archive = log::ArchiveDir(file);
    CHECK(archive == dir / "RivellonRenewed" / "logs");

    // Older starts with known start times, written as the previous log before each Open.
    const char* starts[] = {"2026-10-20 17:00:01", "2026-10-20 17:00:02", "2026-10-20 17:00:03",
                            "2026-10-20 17:00:04"};
    for (const char* start : starts) {
        std::ofstream(log::PreviousFile(file), std::ios::binary) << start << ".000 [INFO ] old start\n";
        log::Open(file, log::Level::Info, 2);
        log::Info("current start");
        log::Close();
    }
    // Each Open archived the previous log; only the newest two remain.
    CHECK(!fs::exists(archive / "RivellonRenewed-20261020-170001.log"));
    CHECK(!fs::exists(archive / "RivellonRenewed-20261020-170002.log"));
    CHECK(fs::exists(archive / "RivellonRenewed-20261020-170003.log"));
    CHECK(ReadText(archive / "RivellonRenewed-20261020-170004.log").find("old start") != std::string::npos);
    CHECK(ReadText(log::PreviousFile(file)).find("current start") != std::string::npos);

    // Same start time again: kept under a second name instead of overwriting.
    std::ofstream(log::PreviousFile(file), std::ios::binary) << "2026-10-20 17:00:04.500 [INFO ] twin\n";
    log::Open(file, log::Level::Info, 5);
    log::Close();
    CHECK(ReadText(archive / "RivellonRenewed-20261020-170004-2.log").find("twin") != std::string::npos);
    CHECK(fs::exists(archive / "RivellonRenewed-20261020-170004.log"));

    fs::remove_all(dir);
}

// Saves in a folder of their own, for the save backup.
struct SaveBackupCase {
    std::filesystem::path game;
    std::filesystem::path saves;
    std::filesystem::path target;
    std::filesystem::path work;

    explicit SaveBackupCase(const std::filesystem::path& dir)
        : game(dir), saves(dir / L"savegames"), target(dir / L"savegames-backup-v9.9"),
          work(dir / L"savegames-backup-v9.9-incomplete") {
        std::filesystem::remove_all(dir);
        std::filesystem::create_directories(dir);
    }
    void Put(const std::filesystem::path& file, std::string_view text) const {
        std::filesystem::create_directories(file.parent_path());
        std::ofstream(file, std::ios::binary) << text;
    }
    // Three files in two saves, one of them empty, one save with letters outside the code page.
    void PutSaves() const {
        Put(saves / L"one" / L"data.000", std::string(100000, 'x'));
        Put(saves / L"one" / L"inv.b2", "");
        Put(saves / L"H\u00e4ndler \u0414\u0440\u0430\u043a\u043e\u043d" / L"info.000", "info");
    }
    ddmod::features::SaveBackupResult Run(const ddmod::features::SaveBackupProbes& probes = {}) const {
        return ddmod::features::BackUpSaves(game, L"9.9", 0, probes);
    }
    // A save of 1000 bytes in two files, last played `hours` ago.
    void PutSave(const std::string& name, int hours, std::size_t bytes = 1000) const {
        Put(saves / name / "data.000", std::string(bytes - 10, 'd'));
        Put(saves / name / "info.000", std::string(10, 'i'));
        std::filesystem::last_write_time(saves / name / "data.000", Hour(hours));
        std::filesystem::last_write_time(saves / name / "info.000", Hour(hours + 1));
    }
    static std::filesystem::file_time_type Hour(int hoursAgo) {
        static const auto now = std::filesystem::file_time_type::clock::now();
        return now - std::chrono::hours(hoursAgo);
    }
    // Names directly in the copy, sorted, with a blank between them.
    std::string Copied() const {
        std::vector<std::string> names;
        if (!std::filesystem::exists(target)) return "none";
        for (const auto& entry : std::filesystem::directory_iterator(target)) names.push_back(entry.path().filename().string());
        std::ranges::sort(names);
        std::string all;
        for (const std::string& name : names) all += (all.empty() ? "" : " ") + name;
        return all;
    }
};

// The upper limit of the copy: which saves are taken, and what the player is told.
void TestSaveBackupLimit() {
    namespace fs = std::filesystem;
    using namespace ddmod::features;
    using Outcome = SaveBackupResult::Outcome;
    using Reason = SaveBackupResult::Reason;
    const fs::path base = fs::temp_directory_path() / std::format("ddmod_tests_savelimit_{}", GetCurrentProcessId());

    // Names against the order of age, so that neither the order of the folder nor the names help.
    const auto four = [](const SaveBackupCase& c) {
        c.PutSave("b", 10);
        c.PutSave("d", 20);
        c.PutSave("a", 30);
        c.PutSave("c", 40);
    };
    struct {
        std::uint64_t limit;
        const char* copied;
        std::size_t leftOut;
    } const kLimits[] = {
        {0, "a b c d", 0},           {5000, "a b c d", 0},        {4000, "a b c d", 0},        {3999, "a b d not-copied.txt", 1},
        {3000, "a b d not-copied.txt", 1}, {2999, "b d not-copied.txt", 2}, {1000, "b not-copied.txt", 3},
        {999, "b not-copied.txt", 3},      {1, "b not-copied.txt", 3},
    };
    for (const auto& expected : kLimits) {
        const SaveBackupCase c(base / std::format("limit{}", expected.limit));
        four(c);
        // The folder's own time says the opposite (saves copied from another PC).
        fs::last_write_time(c.saves / "c", SaveBackupCase::Hour(0));
        const SaveBackupResult result = BackUpSaves(c.game, L"9.9", expected.limit);
        CHECK(result.outcome == Outcome::Copied && c.Copied() == expected.copied);
        CHECK(result.saves == 4 && result.savesLeftOut == expected.leftOut && result.othersLeftOut == 0);
        CHECK(result.files == 2 * (4 - expected.leftOut) && result.bytes == 1000 * (4 - expected.leftOut));
        CHECK(result.list == (expected.leftOut ? L"not-copied.txt" : L""));
        CHECK(fs::file_size(c.target / "b" / "data.000") == 990 && fs::file_size(c.target / "b" / "info.000") == 10);
        CHECK(fs::last_write_time(c.target / "b" / "data.000") == SaveBackupCase::Hour(10));
        CHECK(!fs::exists(c.work) && std::distance(fs::recursive_directory_iterator(c.saves), {}) == 12);
        CHECK(SaveBackupNotice(result).size() == (expected.leftOut ? 4u : 2u));
        // Finished is finished, also with another limit.
        CHECK(BackUpSaves(c.game, L"9.9", 0).outcome == Outcome::AlreadyDone && c.Copied() == expected.copied);
        // A game folder written with a backslash at its end, as in a drive's root.
        CHECK(BackUpSaves(c.game / L"", L"9.8", expected.limit).outcome == result.outcome);
    }
    {  // No gap: "d" does not fit, so the smaller and older ones are not taken either. The newest is taken in any case.
        const SaveBackupCase c(base / "gap");
        four(c);
        c.PutSave("d", 20, 5000);
        BackUpSaves(c.game, L"9.9", 4000);
        CHECK(c.Copied() == "b not-copied.txt");
        const SaveBackupCase big(base / "big");
        four(big);
        big.PutSave("b", 10, 5000);
        const SaveBackupResult result = BackUpSaves(big.game, L"9.9", 4000);
        CHECK(big.Copied() == "b not-copied.txt" && result.bytes == 5000 && fs::file_size(big.target / "b" / "data.000") == 4990);
    }
    {  // The same time in all: by name, so that every start decides alike.
        const SaveBackupCase c(base / "same");
        for (const char* name : {"c", "a", "d", "b"}) c.PutSave(name, 10);
        BackUpSaves(c.game, L"9.9", 2500);
        CHECK(c.Copied() == "a b not-copied.txt");
    }
    {  // What is no save: small things always come along and count, large ones only behind all saves.
        const SaveBackupCase c(base / "others");
        four(c);
        c.Put(c.saves / "note.txt", std::string(100, 'n'));
        c.Put(c.saves / "not-copied.txt", "from an earlier copy");
        c.Put(c.saves / "old" / "deep" / "data.000", std::string(2 << 20, 'o'));
        fs::create_directories(c.saves / "empty");
        fs::last_write_time(c.saves / "note.txt", SaveBackupCase::Hour(900));
        SaveBackupResult result = BackUpSaves(c.game, L"9.9", 3119);
        CHECK(c.Copied() == "b d empty not-copied-2.txt not-copied.txt note.txt" && result.savesLeftOut == 2 && result.othersLeftOut == 1);
        CHECK(ReadText(c.target / "not-copied.txt") == "from an earlier copy" && result.list == L"not-copied-2.txt");
        fs::remove_all(c.target);
        result = BackUpSaves(c.game, L"9.9", 4120 + (2 << 20) - 1);
        CHECK(c.Copied() == "a b c d empty not-copied-2.txt not-copied.txt note.txt");
        CHECK(result.savesLeftOut == 0 && result.othersLeftOut == 1);
        const auto lines = SaveBackupNotice(result);
        CHECK(lines.size() == 4 && lines[0] == L"Your savegames were copied once, to the folder");
        fs::remove_all(c.target);
        result = BackUpSaves(c.game, L"9.9", 4120 + (2 << 20));
        CHECK(c.Copied() == "a b c d empty not-copied.txt note.txt old" && result.list.empty());
    }
    {  // The text in the copy and the notice name what is missing, the log's numbers fit.
        const SaveBackupCase c(base / "text");
        four(c);
        c.Put(c.saves / L"\u0414\u0440\u0430\u043a\u043e\u043d" / "data.000", "x");
        fs::last_write_time(c.saves / L"\u0414\u0440\u0430\u043a\u043e\u043d" / "data.000", SaveBackupCase::Hour(35));
        const SaveBackupResult result = BackUpSaves(c.game, L"9.9", 2000);
        const std::string text = ReadText(c.target / "not-copied.txt");
        const auto a = text.find("MB  a\r\n"), dragon = text.find("MB  \xD0\x94\xD1\x80"), last = text.find("MB  c\r\n");
        CHECK(a != std::string::npos && dragon != std::string::npos && last != std::string::npos && a < dragon && dragon < last);
        CHECK(text.find("MB  b\r\n") == std::string::npos && text.find("MB  d\r\n") == std::string::npos);
        const auto lines = SaveBackupNotice(result);
        CHECK(lines.size() == 4 && lines[0] == L"Only the newest 2 of your 5 savegames" && lines[2] == L"savegames-backup-v9.9");
        CHECK(lines[3] == L"What is missing: see not-copied.txt there.");
    }
    {  // The disk needs room for what is copied, not for everything; with too little nothing is left behind.
        const SaveBackupCase c(base / "space");
        four(c);
        SaveBackupProbes probes;
        std::uint64_t available = (256ull << 20) + 1999;
        probes.freeBytes = [&] { return available; };
        const SaveBackupResult result = BackUpSaves(c.game, L"9.9", 2500, probes);
        CHECK(result.outcome == Outcome::Failed && result.reason == Reason::NoSpace && !fs::exists(c.target) && !fs::exists(c.work));
        ++available;
        CHECK(BackUpSaves(c.game, L"9.9", 2500, probes).outcome == Outcome::Copied && c.Copied() == "b d not-copied.txt");
    }
    {  // A change while copying spoils a limited copy too, also in a save that is left out.
        const SaveBackupCase c(base / "change");
        four(c);
        for (const char* name : {"b", "c"}) {
            SaveBackupProbes change;
            change.afterFile = [&](std::size_t done) {
                if (done == 4) c.Put(c.saves / name / "data.000", "changed");
            };
            const SaveBackupResult result = BackUpSaves(c.game, L"9.9", 2500, change);
            CHECK(result.outcome == Outcome::Failed && result.reason == Reason::Changed && !fs::exists(c.target) && !fs::exists(c.work));
            c.PutSave(name, name[0] == 'b' ? 10 : 40);
        }
        SaveBackupProbes removed;  // gone while copying; the choice of saves would still be the same
        removed.afterFile = [&](std::size_t) { fs::remove_all(c.saves / "c"); };
        CHECK(BackUpSaves(c.game, L"9.9", 2500, removed).reason == Reason::Changed && !fs::exists(c.target));
        c.PutSave("c", 40);
        // Stopped in the middle: the next start copies again.
        SaveBackupProbes crash;
        crash.afterFile = [](std::size_t done) {
            if (done == 3) throw std::runtime_error("crash");
        };
        try {
            BackUpSaves(c.game, L"9.9", 2500, crash);
            CHECK(false);
        } catch (const std::runtime_error&) {
        }
        CHECK(fs::exists(c.work) && !fs::exists(c.target));
        CHECK(BackUpSaves(c.game, L"9.9", 2500).outcome == Outcome::Copied && c.Copied() == "b d not-copied.txt" && !fs::exists(c.work));
    }
    {  // The copy of an earlier version stays as it is, a finished one or only its empty folder.
        CHECK(std::wstring_view(kSavesChangedIn) == L"0.04");
        for (const bool empty : {false, true}) {
            const SaveBackupCase c(base / (empty ? "marker" : "earlier"));
            four(c);
            const fs::path earlier = c.game / "savegames-backup-v0.03";
            fs::create_directories(earlier);
            if (!empty) c.Put(earlier / "x" / "data.000", "as it was");
            const SaveBackupResult result = BackUpSaves(c.game, kSavesChangedIn, 2500);
            CHECK(result.outcome == Outcome::Copied && fs::exists(c.game / "savegames-backup-v0.04" / "b" / "data.000"));
            CHECK(std::distance(fs::recursive_directory_iterator(earlier), {}) == (empty ? 0 : 2));
            CHECK(empty || ReadText(earlier / "x" / "data.000") == "as it was");
        }
    }

    CHECK(ParseSaveBackupLimit("2048") == 2048ull << 20 && ParseSaveBackupLimit("0") == 0ull && ParseSaveBackupLimit("1") == 1ull << 20);
    CHECK(ParseSaveBackupLimit("17592186044415") == 17592186044415ull << 20);
    for (const char* text : {"", "-1", "2GB", "2048.5", "2,048", "all", "17592186044416", "99999999999999999999999"}) {
        CHECK(!ParseSaveBackupLimit(text));
    }
    fs::remove_all(base);
}

void TestSaveBackup() {
    namespace fs = std::filesystem;
    using namespace ddmod::features;
    using Outcome = SaveBackupResult::Outcome;
    using Reason = SaveBackupResult::Reason;
    const fs::path base = fs::temp_directory_path() / std::format("ddmod_tests_savebackup_{}", GetCurrentProcessId());

    {  // The normal case, the second start and later saves.
        const SaveBackupCase c(base / "normal");
        c.PutSaves();
        const auto old = fs::file_time_type::clock::now() - std::chrono::hours(500);
        fs::last_write_time(c.saves / "one" / "data.000", old);
        fs::last_write_time(c.saves / "one", old);
        const SaveBackupResult first = c.Run();
        CHECK(first.outcome == Outcome::Copied && first.files == 3 && first.bytes == 100004);
        CHECK(first.target == c.target);
        CHECK(ReadText(c.target / "one" / "data.000") == std::string(100000, 'x'));
        CHECK(fs::exists(c.target / "one" / "inv.b2"));
        CHECK(ReadText(c.target / L"H\u00e4ndler \u0414\u0440\u0430\u043a\u043e\u043d" / "info.000") == "info");
        CHECK(fs::last_write_time(c.target / "one" / "data.000") == old);
        CHECK(fs::last_write_time(c.target / "one") == old);
        CHECK(!fs::exists(c.work));
        // Nothing but the saves in the copy, nothing gone from the saves.
        CHECK(std::distance(fs::recursive_directory_iterator(c.target), {}) == 5);
        CHECK(std::distance(fs::recursive_directory_iterator(c.saves), {}) == 5);

        c.Put(c.saves / "two" / "data.000", "later");
        c.Put(c.saves / "one" / "data.000", "changed");
        CHECK(c.Run().outcome == Outcome::AlreadyDone);
        CHECK(!fs::exists(c.target / "two"));
        const fs::path game = c.saves.parent_path();
        CHECK(HoldsSaves(c.target) && !HoldsSaves(game / "none"));
        fs::create_directories(game / "savegames-backup-v0.05-incomplete");
        fs::create_directories(game / "savegames-backup-v0.03");
        fs::create_directories(game / "find/savegames-backup-v0.03");
        CHECK(FindSaveCopy(game / "find", "0.04").empty() && FindSaveCopy(game / "find", "0.03").filename() == "savegames-backup-v0.03");
        fs::create_directories(game / "find/savegames-backup-v0.03-2");
        fs::create_directories(game / "find/savegames-backup-v0.05-2-incomplete");
        CHECK(FindSaveCopy(game / "find", "0.04").empty());
        fs::create_directories(game / "find/savegames-backup-v0.05-2");
        CHECK(FindSaveCopy(game / "find", "0.04").filename() == "savegames-backup-v0.05-2");
        fs::remove_all(game / "find/savegames-backup-v0.05-2");
        fs::create_directories(game / "find/savegames-backup-v0.05");
        CHECK(FindSaveCopy(game / "find", "0.04").filename() == "savegames-backup-v0.05");
        fs::remove_all(game / "savegames-backup-v0.05-incomplete");
        fs::remove_all(game / "savegames-backup-v0.03");
        fs::remove_all(game / "find");
        CHECK(ReadText(c.target / "one" / "data.000").size() == 100000);
        // Another version gets a copy of its own.
        CHECK(BackUpSaves(c.game, L"10.0").outcome == Outcome::Copied);
        CHECK(fs::exists(c.game / "savegames-backup-v10.0" / "two" / "data.000"));

        // The program: nothing changed since, no new copy; changed, a further one, and the earlier stay as they are.
        const auto again = [&](std::uint64_t limit = 0) { return BackUpChangedSaves(c.game, L"10.0", limit); };
        CHECK(again().outcome == Outcome::AlreadyDone && NewestSaveCopy(c.game, L"10.0").filename() == "savegames-backup-v10.0");
        c.Put(c.saves / "two" / "data.000", "LATER");
        SaveBackupResult more = again();
        CHECK(more.outcome == Outcome::Copied && more.target.filename() == "savegames-backup-v10.0-2");
        CHECK(ReadText(c.game / "savegames-backup-v10.0/two/data.000") == "later" && ReadText(more.target / "two" / "data.000") == "LATER");
        more = again();
        CHECK(more.outcome == Outcome::AlreadyDone && more.target.filename() == "savegames-backup-v10.0-2");
        CHECK(again(1).outcome == Outcome::AlreadyDone);  // what fits below the limit is there
        fs::remove_all(c.saves / "two");
        CHECK(again().outcome == Outcome::AlreadyDone);  // the copy has more, not less
        fs::create_directories(c.game / "savegames-backup-v10.0-9");
        more = again();
        CHECK(more.outcome == Outcome::Copied && more.target.filename() == "savegames-backup-v10.0-10" && NewestSaveCopy(c.game, L"10.0") == more.target);
    }
    {  // Stopped in the middle, as by a crash: nothing cleans up, the next start does.
        const SaveBackupCase c(base / "crash");
        c.PutSaves();
        fs::permissions(c.saves / "one" / "inv.b2", fs::perms::_File_attribute_readonly);
        SaveBackupProbes crash;
        crash.afterFile = [](std::size_t done) {
            if (done == 3) throw std::runtime_error("crash");
        };
        bool thrown = false;
        try {
            c.Run(crash);
        } catch (const std::runtime_error&) {
            thrown = true;
        }
        CHECK(thrown && fs::exists(c.work / "savegames") && !fs::exists(c.target));
        CHECK(c.Run().outcome == Outcome::Copied);
        CHECK(fs::exists(c.target / "one" / "inv.b2") && !fs::exists(c.work));
        fs::permissions(c.saves / "one" / "inv.b2", fs::perms::all);
        fs::permissions(c.target / "one" / "inv.b2", fs::perms::all);
    }
    {  // Stopped right after the rename or right after the work folder was made.
        const SaveBackupCase c(base / "edges");
        c.PutSaves();
        fs::create_directories(c.work);
        CHECK(c.Run().outcome == Outcome::Copied && !fs::exists(c.work));
        c.Put(c.work / "RivellonRenewed-unfinished-copy.txt", "x");
        CHECK(c.Run().outcome == Outcome::AlreadyDone && !fs::exists(c.work));
    }
    {  // A folder of that name the mod did not make, and a foreign file in the mod's own.
        const SaveBackupCase c(base / "foreign");
        c.PutSaves();
        c.Put(c.work / "savegames" / "mine.txt", "mine");
        SaveBackupResult result = c.Run();
        CHECK(result.outcome == Outcome::Failed && result.reason == Reason::Leftover);
        CHECK(ReadText(c.work / "savegames" / "mine.txt") == "mine" && !fs::exists(c.target));
        fs::remove_all(c.work);
        c.Put(c.work / "RivellonRenewed-unfinished-copy.txt", "x");
        c.Put(c.work / "mine.txt", "mine");
        result = c.Run();
        CHECK(result.outcome == Outcome::Failed && result.reason == Reason::Leftover);
        CHECK(fs::exists(c.work / "mine.txt") && fs::exists(c.work / "RivellonRenewed-unfinished-copy.txt"));
    }
    {  // Not enough space, then enough; the spare space counts too.
        const SaveBackupCase c(base / "space");
        c.PutSaves();
        SaveBackupProbes probes;
        std::uint64_t available = (256ull << 20) + 100003;
        probes.freeBytes = [&] { return available; };
        const SaveBackupResult result = c.Run(probes);
        CHECK(result.outcome == Outcome::Failed && result.reason == Reason::NoSpace);
        CHECK(!fs::exists(c.target) && !fs::exists(c.work));
        ++available;
        CHECK(c.Run(probes).outcome == Outcome::Copied);
    }
    {  // No saves yet: noted, and saves made later are not copied.
        for (const bool empty : {false, true}) {
            const SaveBackupCase c(base / (empty ? "empty" : "missing"));
            if (empty) fs::create_directories(c.saves / "sub");
            const SaveBackupResult first = c.Run();
            CHECK(first.outcome == Outcome::NothingToDo && first.noSaves);
            CHECK(fs::exists(c.target / "no-savegames.txt") && !fs::exists(c.work));
            CHECK(SaveBackupNotice(first).empty());
            c.PutSaves();
            CHECK(c.Run().outcome == Outcome::AlreadyDone);
            CHECK(!fs::exists(c.target / "one"));
        }
    }
    {  // A file another program holds, then a file that changes meanwhile.
        const SaveBackupCase c(base / "busy");
        c.PutSaves();
        const HANDLE held = CreateFileW((c.saves / "one" / "data.000").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        CHECK(held != INVALID_HANDLE_VALUE);
        SaveBackupResult result = c.Run();
        CHECK(result.outcome == Outcome::Failed && result.reason == Reason::InUse);
        CHECK(result.where.ends_with(L"data.000") && !fs::exists(c.target) && !fs::exists(c.work));
        CloseHandle(held);
        for (const bool added : {false, true}) {
            SaveBackupProbes change;
            change.afterFile = [&](std::size_t done) {
                if (done == 3) c.Put(c.saves / "one" / (added ? "new.000" : "inv.b2"), "now longer");
            };
            result = c.Run(change);
            CHECK(result.outcome == Outcome::Failed && result.reason == Reason::Changed);
            CHECK(!fs::exists(c.target) && !fs::exists(c.work));
        }
        CHECK(c.Run().outcome == Outcome::Copied);
    }
    {  // Another program reads a file of the copy when it gets its name: for a short time, then for good.
        const SaveBackupCase c(base / "scanner");
        c.PutSaves();
        HANDLE reader = INVALID_HANDLE_VALUE;
        SaveBackupProbes probes;
        probes.afterFile = [&](std::size_t done) {
            if (done != 1) return;
            for (const auto& entry : fs::recursive_directory_iterator(c.work / L"savegames")) {
                if (!entry.is_regular_file()) continue;
                reader = CreateFileW(entry.path().c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                     nullptr, OPEN_EXISTING, 0, nullptr);
                break;
            }
        };
        probes.renameTries = 2;
        SaveBackupResult result = c.Run(probes);
        CHECK(reader != INVALID_HANDLE_VALUE);
        CHECK(result.outcome == Outcome::Failed && result.reason == Reason::InUse && !fs::exists(c.target));
        CloseHandle(reader);
        reader = INVALID_HANDLE_VALUE;
        probes.renameTries = 20;
        std::thread closer;
        const auto open = probes.afterFile;
        probes.afterFile = [&](std::size_t done) {
            open(done);
            if (done == 1) closer = std::thread([&] { Sleep(700); CloseHandle(reader); });
        };
        result = c.Run(probes);
        closer.join();
        CHECK(result.outcome == Outcome::Copied && !fs::exists(c.work));
        CHECK(fs::exists(c.target / "one" / "data.000") && fs::file_size(c.target / "one" / "data.000") == 100000);
    }
    {  // No right to write into the game folder. A player without saves is not told.
        const SaveBackupCase c(base / "rights");
        c.PutSaves();
        const std::wstring quoted = L"icacls \"" + c.game.wstring() + L"\" ";
        CHECK(_wsystem((quoted + L"/deny *S-1-1-0:(WD,AD) >nul").c_str()) == 0);
        const SaveBackupResult result = c.Run();
        CHECK(result.outcome == Outcome::Failed && result.reason == Reason::NoAccess);
        CHECK(SaveBackupNotice(result).size() == 4);
        CHECK(_wsystem((quoted + L"/remove:d *S-1-1-0 >nul").c_str()) == 0);
        SaveBackupResult none = result;
        none.noSaves = true;
        CHECK(SaveBackupNotice(none).empty());
        CHECK(c.Run().outcome == Outcome::Copied);
    }
    {  // Links are not followed (junctions need no rights): inside, and savegames itself.
        const SaveBackupCase c(base / "links");
        c.PutSaves();
        const SaveBackupCase other(base / "elsewhere");
        other.PutSaves();
        const auto junction = [](const fs::path& link, const fs::path& to) {
            return _wsystem((L"mklink /J \"" + link.wstring() + L"\" \"" + to.wstring() + L"\" >nul").c_str()) == 0;
        };
        CHECK(junction(c.saves / "link", other.saves));
        SaveBackupResult result = c.Run();
        CHECK(result.outcome == Outcome::Failed && result.reason == Reason::Link && result.where.ends_with(L"\\link"));
        fs::remove(c.saves / "link");
        // In a leftover: neither the link nor what is behind it is deleted.
        c.Put(c.work / "RivellonRenewed-unfinished-copy.txt", "x");
        fs::create_directories(c.work / "savegames");
        CHECK(junction(c.work / "savegames" / "link", other.saves));
        result = c.Run();
        CHECK(result.outcome == Outcome::Failed && result.reason == Reason::Leftover);
        CHECK(fs::exists(other.saves / "one" / "data.000"));
        fs::remove(c.work / "savegames" / "link");
        const SaveBackupCase root(base / "rootlink");
        CHECK(junction(root.saves, other.saves));
        result = root.Run();
        CHECK(result.outcome == Outcome::Failed && result.reason == Reason::Link);
        fs::remove(root.saves);
    }
    {  // Paths far beyond 260 characters, and a name Windows' normal paths cannot hold.
        const SaveBackupCase c(base / "long");
        const std::wstring part(120, L'l');
        const fs::path deep = L"\\\\?\\" + (c.saves / part / part / part).wstring();
        fs::create_directories(deep);
        std::ofstream(deep / "data.000") << "deep";
        fs::create_directories(L"\\\\?\\" + (c.saves / L"dot.").wstring());
        std::ofstream(fs::path(L"\\\\?\\" + (c.saves / L"dot.").wstring()) / "data.000") << "dot";
        const SaveBackupResult result = c.Run();
        CHECK(result.outcome == Outcome::Copied && result.files == 2);
        CHECK(ReadText(L"\\\\?\\" + (c.target / part / part / part / "data.000").wstring()) == "deep");
        CHECK(ReadText(L"\\\\?\\" + (c.target / L"dot." / "data.000").wstring()) == "dot");
    }
    {  // Something else has the name of the copy.
        const SaveBackupCase c(base / "file");
        c.PutSaves();
        c.Put(c.target, "a file");
        CHECK(c.Run().outcome == Outcome::Failed);
        CHECK(ReadText(c.target) == "a file");
    }

    SaveBackupResult copied;
    copied.outcome = Outcome::Copied;
    copied.target = L"C:\\game\\savegames-backup-v0.03";
    CHECK(SaveBackupNotice(copied).back() == L"savegames-backup-v0.03");
    copied.outcome = Outcome::AlreadyDone;
    CHECK(SaveBackupNotice(copied).empty());
    fs::remove_all(L"\\\\?\\" + base.wstring());
}

bool Same(ddmod::overlay::Rgb a, ddmod::overlay::Rgb b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

void TestPixelFormats() {
    using namespace ddmod::overlay;
    CHECK(Pack(PixelFormat::Rgb565, {255, 255, 255}) == 0xFFFF);
    CHECK(Pack(PixelFormat::Rgb555, {255, 255, 255}) == 0x7FFF);
    CHECK(Pack(PixelFormat::Xrgb8888, {0x12, 0x34, 0x56}) == 0x123456);
    CHECK(Pack(PixelFormat::Rgb565, {255, 0, 0}) == 0xF800);
    CHECK(Pack(PixelFormat::Rgb565, {0, 255, 0}) == 0x07E0);
    CHECK(Pack(PixelFormat::Rgb555, {0, 255, 0}) == 0x03E0);
    CHECK(Pack(PixelFormat::Rgb555, {0, 0, 255}) == 0x001F);
    // Expanding 5/6-bit channels reaches full white and black.
    CHECK(Same(Unpack(PixelFormat::Rgb565, 0xFFFF), {255, 255, 255}));
    CHECK(Same(Unpack(PixelFormat::Rgb555, 0x7FFF), {255, 255, 255}));
    CHECK(Same(Unpack(PixelFormat::Rgb565, 0x0000), {0, 0, 0}));
    CHECK(Same(Unpack(PixelFormat::Xrgb8888, 0xFF123456), {0x12, 0x34, 0x56}));  // X byte ignored
    // Round trip keeps the representable bits.
    for (const PixelFormat f : {PixelFormat::Rgb565, PixelFormat::Rgb555}) {
        bool ok = true;
        for (std::uint32_t p = 0; p < 0x10000; ++p) {
            const std::uint32_t v = f == PixelFormat::Rgb555 ? (p & 0x7FFF) : p;
            ok &= Pack(f, Unpack(f, v)) == v;
        }
        CHECK(ok);
    }
}

void TestBlend() {
    using namespace ddmod::overlay;
    const Rgb black{0, 0, 0}, white{255, 255, 255};
    CHECK(Same(Mix(black, white, 0), black));
    CHECK(Same(Mix(black, white, 255), white));
    CHECK(Same(Mix(black, white, 128), {128, 128, 128}));
    CHECK(Same(Mix({100, 200, 50}, {200, 0, 50}, 51), {120, 160, 50}));
}

void TestFillAndMask() {
    using namespace ddmod::overlay;
    // 4x3 RGB565 surface with a padded pitch (12 bytes = 6 pixels); the padding must stay untouched.
    std::uint16_t pixels[3 * 6] = {};
    for (auto& p : pixels) p = 0x1234;
    SurfaceView view{reinterpret_cast<std::uint8_t*>(pixels), 12, 4, 3, PixelFormat::Rgb565};
    const auto at = [&](int x, int y) { return pixels[y * 6 + x]; };

    FillRect(view, -2, -1, 4, 3, {255, 255, 255}, 255);  // clipped to (0,0)-(1,1)
    CHECK(at(0, 0) == 0xFFFF && at(1, 1) == 0xFFFF);
    CHECK(at(2, 0) == 0x1234 && at(0, 2) == 0x1234);
    FillRect(view, 3, 2, 10, 10, {0, 0, 0}, 255);  // clipped to (3,2)
    CHECK(at(3, 2) == 0x0000 && at(4, 2) == 0x1234 && at(5, 2) == 0x1234);  // padding
    FillRect(view, 10, 10, 2, 2, {0, 0, 0}, 255);  // fully outside
    FillRect(view, 0, 0, 4, 3, {0, 0, 0}, 0);      // alpha 0
    CHECK(at(0, 0) == 0xFFFF);

    // Mask 3x2: opaque, half, none / none, opaque, opaque, drawn at (2, 1) -> right column clipped.
    for (auto& p : pixels) p = 0x0000;
    const std::uint8_t mask[] = {255, 128, 0, 0, 255, 255};
    DrawMask(view, 2, 1, mask, 3, 2, 3, {255, 255, 255}, 255);
    CHECK(at(2, 1) == 0xFFFF);
    CHECK(Same(Unpack(PixelFormat::Rgb565, at(3, 1)), Unpack(PixelFormat::Rgb565, Pack(PixelFormat::Rgb565, {128, 128, 128}))));
    CHECK(at(2, 2) == 0x0000 && at(3, 2) == 0xFFFF);
    CHECK(at(4, 1) == 0x0000 && at(4, 2) == 0x0000);  // clipped column lands in the padding
    CHECK(at(1, 1) == 0x0000 && at(2, 0) == 0x0000);

    // 32-bit surface: the X byte is written as 0.
    std::uint32_t wide[2] = {0xAABBCCDD, 0xAABBCCDD};
    SurfaceView view32{reinterpret_cast<std::uint8_t*>(wide), 8, 2, 1, PixelFormat::Xrgb8888};
    FillRect(view32, 1, 0, 1, 1, {0x11, 0x22, 0x33}, 255);
    CHECK(wide[0] == 0xAABBCCDD && wide[1] == 0x00112233);
}

// Glyph source with fixed 2x2 glyphs; 'x' is "missing".
class FakeGlyphs final : public ddmod::overlay::GlyphSource {
public:
    int calls = 0;
    int LineHeight() const override { return 10; }
    bool Rasterize(wchar_t ch, ddmod::overlay::Glyph& out) override {
        ++calls;
        if (ch == L'x') return false;
        out = {};
        out.advance = ch == L'?' ? 7 : 5;
        if (ch == L' ') return true;
        out.width = out.height = 2;
        out.offsetX = 1;
        out.offsetY = 3;
        out.coverage.assign(4, 255);
        return true;
    }
};

void TestGlyphCache() {
    using namespace ddmod::overlay;
    auto source = std::make_unique<FakeGlyphs>();
    FakeGlyphs* fake = source.get();
    GlyphCache cache(std::move(source));
    CHECK(cache.LineHeight() == 10);
    CHECK(MeasureString(cache, L"ab a") == 20);
    CHECK(fake->calls == 3);  // 'a' is rasterized once
    CHECK(cache.Get(L'x').advance == 7);  // missing -> '?'
    const int calls = fake->calls;
    cache.Get(L'x');
    CHECK(fake->calls == calls);  // the fallback is cached too

    std::uint16_t pixels[10 * 10] = {};
    SurfaceView view{reinterpret_cast<std::uint8_t*>(pixels), 20, 10, 10, PixelFormat::Rgb565};
    DrawString(view, cache, 0, 0, L"a a", {255, 255, 255}, false);
    // First 'a' at pen 0: mask at (1,3)-(2,4); the space advances 5; the second 'a' at pen 10 is off-surface.
    CHECK(pixels[3 * 10 + 1] == 0xFFFF && pixels[4 * 10 + 2] == 0xFFFF);
    CHECK(pixels[3 * 10 + 0] == 0 && pixels[2 * 10 + 1] == 0 && pixels[3 * 10 + 3] == 0);
    for (auto& p : pixels) p = 0xFFFF;
    DrawString(view, cache, 0, 0, L"a", {255, 255, 255}, true);  // shadow one pixel down-right
    CHECK(pixels[3 * 10 + 1] == 0xFFFF);                           // text over its shadow
    CHECK(pixels[5 * 10 + 3] != 0 && pixels[5 * 10 + 3] != 0xFFFF);  // shadow only, blended
}

void TestGdiGlyphs() {
    using namespace ddmod::overlay;
    FontSpec spec;  // Tahoma bold 16 px, installed on every Windows
    auto source = CreateGdiGlyphSource(spec);
    CHECK(source != nullptr);
    if (!source) return;
    CHECK(source->LineHeight() >= 16);
    Glyph glyph;
    CHECK(source->Rasterize(L'M', glyph));
    CHECK(glyph.width > 4 && glyph.height > 8 && glyph.advance > glyph.width / 2);
    CHECK(glyph.coverage.size() == static_cast<std::size_t>(glyph.width) * glyph.height);
    bool opaque = false;
    for (const auto c : glyph.coverage) opaque |= c == 255;
    CHECK(opaque);
    CHECK(glyph.offsetY >= 0 && glyph.offsetY + glyph.height <= source->LineHeight());
    Glyph umlaut;
    CHECK(source->Rasterize(L'\u00C4', umlaut) && umlaut.height > glyph.height);  // Ä is taller than M
    Glyph space;
    CHECK(source->Rasterize(L' ', space) && space.coverage.empty() && space.advance > 0);

    FontSpec missing;
    missing.file = std::filesystem::temp_directory_path() / L"ddmod-no-such-font.ttf";
    CHECK(CreateGdiGlyphSource(missing) != nullptr);  // falls back to the installed face
}

// The overlay's glyphs: the bundled DejaVu Sans Condensed Bold through our own rasterizer.
void TestFaceGlyphs() {
    using namespace ddmod::overlay;
    const std::filesystem::path file = std::filesystem::path(DDMOD_SOURCE_DIR) / L"assets" / L"fonts" / L"DejaVuSansCondensed-Bold.ttf";
    const int cell = ddmod::text::CellHeightForEm(file, 16);
    CHECK(cell > 16 && cell < 24);  // the em plus the face's leading
    CHECK(ddmod::text::CellHeightForEm(L"ddmod-no-such-font.ttf", 16) == 0);
    CHECK(CreateFaceGlyphSource(std::make_unique<ddmod::text::TtFace>(L"ddmod-no-such-font.ttf", 20, 700)) == nullptr);
    auto source = CreateFaceGlyphSource(std::make_unique<ddmod::text::TtFace>(file, cell, 700));
    CHECK(source != nullptr);
    if (!source) return;
    CHECK(source->LineHeight() == cell);
    Glyph glyph;
    CHECK(source->Rasterize(L'M', glyph));
    CHECK(glyph.width > 4 && glyph.height > 8 && glyph.advance > glyph.width / 2);
    CHECK(glyph.coverage.size() == static_cast<std::size_t>(glyph.width) * glyph.height);
    bool opaque = false;
    for (const auto c : glyph.coverage) opaque |= c == 255;
    CHECK(opaque);
    CHECK(glyph.offsetY >= 0 && glyph.offsetY + glyph.height <= source->LineHeight());
    Glyph umlaut;
    CHECK(source->Rasterize(L'Ä', umlaut) && umlaut.height > glyph.height);  // Ä is taller than M
    Glyph space;
    CHECK(source->Rasterize(L' ', space) && space.advance > 0);
    Glyph none;
    CHECK(!source->Rasterize(L'', none));  // private use: not in the face
}

// Capitals built by the test (no game data): every letter is a 6x8 block whose rows run from
// `top` to `bottom` in color, and the outermost column is darker by `edge`.
ddmod::text::Capitals TestCapitals(ddmod::overlay::Rgb top, ddmod::overlay::Rgb bottom, float edge) {
    ddmod::text::Capitals caps(26);
    for (auto& g : caps) {
        g.width = 6;
        g.height = 8;
        g.offsetY = 2;
        g.advance = 7;
        g.coverage.assign(48, 255);
        g.colors.resize(48);
        for (int y = 0; y < 8; ++y) {
            const ddmod::overlay::Rgb row = ddmod::text::Shade(top, bottom, y / 7.0f);
            for (int x = 0; x < 6; ++x) {
                const float k = x == 0 || x == 5 ? edge : 1.0f;
                g.colors[static_cast<std::size_t>(y) * 6 + x] = {static_cast<std::uint8_t>(row.r * k),
                                                                 static_cast<std::uint8_t>(row.g * k),
                                                                 static_cast<std::uint8_t>(row.b * k)};
            }
        }
    }
    return caps;
}

// A plain stem from the top to the bottom (no accent).
ddmod::text::Image stem0() {
    ddmod::text::Image img = ddmod::text::MakeImage(2, 10);
    for (int y = 0; y < 10; ++y) img.A(0, y) = 1.0f;
    return img;
}

void TestTextStyle() {
    using namespace ddmod::text;
    CHECK(To565({255, 255, 255}).r == 255 && To565({255, 255, 255}).g == 255);
    CHECK(To565({0x9C, 0x8E, 0x5A}).r == 0x9C && To565({0x9C, 0x8E, 0x5A}).g == 0x8E);
    CHECK(To565({0x9F, 0x8F, 0x5F}).r == 0x9C);  // the low bits are lost, as in the back buffer

    // Measurements: flat color, no edge shading.
    const Capitals flat = TestCapitals({200, 100, 50}, {200, 100, 50}, 1.0f);
    const CapMetrics cap = MeasureCap(flat);
    CHECK(cap.top == 2 && cap.height == 8);
    const auto profile = MeasureProfile(flat);
    CHECK(profile.size() == 16 && profile.front().r == 200 && profile.back().b == 50);
    const Bevel even = MeasureBevel(flat, profile);
    CHECK(std::abs(even.side[2][0] - 1.0f) < 0.01f && std::abs(even.side[0][0] - 1.0f) < 0.01f);
    const Shine still = MeasureShine(flat);
    CHECK(std::abs(still.across[0][0] - 1.0f) < 0.01f && still.texture < 0.001f);
    CHECK(MeasureCap(Capitals{}).height == 0);  // no letters: nothing measured, no crash
    CHECK(MeasureCap(Capitals{}, CapReference::Median).height == 0);

    // Median capitals: an H taller than the others moves the H measure, not the median one.
    Capitals tallH = flat;
    ddmod::overlay::Glyph& h = tallH['H' - 'A'];
    h.offsetY = -3;
    h.height = 13;
    h.coverage.assign(6 * 13, 255);
    h.colors.assign(6 * 13, {200, 100, 50});
    CHECK(MeasureCap(tallH).top == -3 && MeasureCap(tallH).height == 13);
    CHECK(MeasureCap(tallH, CapReference::Median).top == 2 && MeasureCap(tallH, CapReference::Median).height == 8);
    CHECK(MedianCap({1, 5, 3}, {9, 11, 10}).top == 3 && MedianCap({1, 5, 3}, {9, 11, 10}).height == 8);
    CHECK(MedianCap({1}, {}).height == 0);  // mismatched lists: nothing

    // A gradient from top to bottom and darker left/right ends.
    const Capitals shaded = TestCapitals({240, 240, 240}, {80, 80, 80}, 0.5f);
    const auto gradient = MeasureProfile(shaded);
    CHECK(gradient.front().r > gradient.back().r);
    const Bevel sides = MeasureBevel(shaded, gradient);
    CHECK(sides.side[2][0] < 0.7f && sides.side[3][0] < 0.7f);  // outermost column darker
    const Shine across = MeasureShine(shaded);
    CHECK(across.across[0][0] < across.across[0][2]);  // horizontal runs: ends darker than the middle

    // Noise: deterministic, in range.
    CHECK(ValueNoise(5, 7, 2) == ValueNoise(5, 7, 2));
    bool inRange = true;
    for (int i = 0; i < 200; ++i) inRange &= std::abs(ValueNoise(i * 3, i * 7, 2)) <= 1.0f;
    CHECK(inRange);

    // Painting.
    Image mask = MakeImage(8, 8);
    for (int y = 1; y < 7; ++y) {
        for (int x = 1; x < 7; ++x) mask.A(x, y) = 1.0f;
    }
    mask.A(0, 3) = 0.5f;
    const Image ramp = PaintRamp(mask, {255, 255, 255}, {0, 0, 0});
    CHECK(ramp.A(3, 3) == 1.0f && ramp.C(3, 3).r == 255);
    CHECK(ramp.A(0, 3) == 1.0f && ramp.C(0, 3).r > 100 && ramp.C(0, 3).r < 160);  // half coverage: middle of the ramp
    CHECK(ramp.A(0, 0) == 0.0f);

    StyleParams plain;
    plain.profile = std::vector<Rgb>(16, Rgb{200, 100, 48});
    plain.contour = {0, 0, 0};
    const Image painted = PaintStyled(mask, 1, 6, plain);
    CHECK(painted.A(3, 3) == 1.0f && painted.C(3, 3).r == 206 && painted.C(3, 3).b == 49);  // 565 of the profile
    CHECK(painted.A(0, 0) == 0.0f);

    Shine shine;
    shine.across[0][0] = shine.across[0][4] = 0.8f;
    shine.across[0][2] = 1.2f;
    StyleParams glossy = plain;
    glossy.shine = &shine;
    const Image shiny = PaintStyled(mask, 1, 6, glossy);
    CHECK(shiny.C(1, 3).r < shiny.C(3, 3).r);  // stroke end darker than its middle
    glossy.shineStrength = 0.0f;
    CHECK(PaintStyled(mask, 1, 6, glossy).C(1, 3).r == painted.C(1, 3).r);  // strength 0 = no shine
    CHECK(PaintStyled(mask, 1, 6, StyleParams{}).A(3, 3) == 0.0f);         // no profile: nothing drawn

    // Keeping ink below the line top: a dot two rows above a body that starts at row 6, with three
    // empty rows between them, moves down by at most two rows (one empty row stays).
    Image umlaut = MakeImage(4, 10);
    umlaut.A(1, 1) = umlaut.A(1, 2) = 1.0f;
    for (int y = 6; y < 10; ++y) umlaut.A(0, y) = 1.0f;
    CHECK(InkTop(umlaut) == 1 && InkTop(MakeImage(2, 2)) == 2);
    CHECK(LowerAccent(umlaut, 6, 5) == 2 && InkTop(umlaut) == 3 && umlaut.A(1, 4) == 1.0f && umlaut.A(1, 5) == 0.0f);
    CHECK(LowerAccent(umlaut, 6, 5) == 0);  // no gap left to use
    // Dots between the raised arms of a U (no empty row between them and the letter): they still
    // come down, but stay above the capitals' top.
    Image u = MakeImage(8, 10);
    for (int y = 0; y < 10; ++y) u.A(0, y) = u.A(7, y) = 1.0f;
    for (int x = 0; x < 8; ++x) u.A(x, 9) = 1.0f;
    u.A(3, 0) = u.A(4, 0) = 1.0f;
    CHECK(LowerAccent(u, 5, 9) == 3 && u.A(3, 3) == 1.0f && u.A(3, 0) == 0.0f && u.A(0, 0) == 1.0f);
    // A lone accent (the whole mask above the capitals' top, no body): left alone, nothing is
    // written outside the mask.
    Image lone = MakeImage(3, 3);
    lone.A(1, 0) = lone.A(1, 1) = 1.0f;
    CHECK(LowerAccent(lone, 20, 10) == 0 && lone.A(1, 0) == 1.0f);
    // A tall accent scaled into the rows above its letter: 4 rows high, now from row 2 (2 rows).
    Image hat = MakeImage(8, 12);
    for (int y = 0; y < 4; ++y) {
        for (int x = 2; x < 6; ++x) hat.A(x, y) = 1.0f;
    }
    for (int y = 6; y < 12; ++y) {
        for (int x = 0; x < 8; ++x) hat.A(x, y) = 1.0f;
    }
    CHECK(ShrinkAccent(hat, 6, 2) && InkTop(hat) == 2 && hat.A(3, 3) > 0.9f && hat.A(2, 0) == 0.0f);
    CHECK(hat.A(2, 3) < 0.1f && hat.A(4, 3) > 0.9f);  // half as wide, centered on the old middle
    Image plainStem = stem0();
    CHECK(!ShrinkAccent(plainStem, 6, 2));  // no accent: false
    Image stem = MakeImage(2, 10);
    for (int y = 0; y < 10; ++y) stem.A(0, y) = 1.0f;
    CHECK(LowerAccent(stem, 6, 3) == 0);  // a tall stem is no accent
    SqueezeTop(stem, 6, 3);
    CHECK(InkTop(stem) == 3 && stem.A(0, 6) == 1.0f && stem.A(0, 9) == 1.0f);  // the part above row 6 now fills 3..5
    float covered = 0.0f;
    for (int y = 3; y < 6; ++y) covered += stem.A(0, y);
    CHECK(covered > 2.9f);  // compressed, not thinned out

    // Game pixels: transparent stays 0, black stays visible, partial pixels blend into the background.
    Image px = MakeImage(3, 1);
    px.A(1, 0) = 1.0f;
    px.C(1, 0) = {0, 0, 0};
    px.A(2, 0) = 0.5f;
    px.C(2, 0) = {255, 255, 255};
    const auto game = ToGamePixels(px, {0x9C, 0x8E, 0x5A});
    CHECK(game.size() == 3 && game[0] == 0 && game[1] == 1);
    CHECK(game[2] != 0 && (game[2] >> 11) > (0x9C >> 3) && (game[2] >> 11) < 31);
}

int h0Advance(const ddmod::text::GdiFace& font) {
    ddmod::text::GdiFace::Mask m;
    return font.GlyphMask(L'H', 0, m) ? m.advance : 0;
}

void TestGdiFace() {
    using namespace ddmod::text;
    const std::filesystem::path file =
        std::filesystem::path(DDMOD_SOURCE_DIR) / L"assets" / L"fonts" / L"DejaVuSansCondensed-Bold.ttf";
    CHECK(AddFontResourceExW(file.c_str(), FR_PRIVATE, nullptr) > 0);
    const std::wstring face = L"DejaVu Sans Condensed";
    const GdiFace font(face, 20, 700);
    CHECK(font.Valid() && font.ActualFace() == face);
    CHECK(font.CapHeight() > 8 && font.CapTop() > 0 && font.XHeight() < font.CapHeight());
    CHECK(font.Missing(L"ÄéЖ").empty());  // German, French and Cyrillic
    const int height = HeightForCap(face, 700, 12);
    CHECK(GdiFace(face, height, 700).CapHeight() >= 12 && GdiFace(face, height - 1, 700).CapHeight() < 12);
    // CapReference::H is the capital H; the median of a plain sans is within a pixel of it.
    CHECK(font.Capitals(CapReference::H).top == font.CapTop() && font.Capitals(CapReference::H).height == font.CapHeight());
    const CapMetrics median = font.Capitals(CapReference::Median);
    CHECK(std::abs(median.top - font.CapTop()) <= 1 && std::abs(median.height - font.CapHeight()) <= 1);
    const int medianHeight = HeightForCap(face, 700, 12, CapReference::Median);
    CHECK(GdiFace(face, medianHeight, 700).Capitals(CapReference::Median).height >= 12);

    // A line: pen from the pad, advances add up, the H's ink sits where its mask says.
    const Image line = LineMask(font, L"HH", 3);
    CHECK(line.width >= 3 + 2 * h0Advance(font) && line.height == font.CellHeight() + 6);
    CHECK(LineMask(font, L"", 3).width == 6);
    float ink = 0.0f;
    for (int y = 0; y < line.height; ++y) ink = std::max(ink, line.A(3 + 2, y));
    CHECK(ink > 0.5f);  // the H's left stem near the pen start

    GdiFace::Mask h;
    CHECK(font.GlyphMask(L'H', 2, h));
    CHECK(h.mask.width == static_cast<int>(h.mask.alpha.size()) / h.mask.height && h.advance > 0);
    // The mask's top row is the top of the H, minus the pad (the gray bitmap's box may be one row
    // larger than the metrics' box).
    CHECK(std::abs(h.top + 2 - font.CapTop()) <= 1);
    float full = 0.0f;
    for (const float a : h.mask.alpha) full = std::max(full, a);
    CHECK(full == 1.0f && h.mask.A(0, 0) == 0.0f);
    GdiFace::Mask space;
    CHECK(font.GlyphMask(L' ', 0, space) && space.mask.alpha.empty() && space.advance > 0);
    RemoveFontResourceExW(file.c_str(), FR_PRIVATE, nullptr);
}

// Our own rasterizer against GDI for the bundled faces at the heights the glyph renderer uses
// (docs/re/gdi-raster.md): same sizes and advances, overstrike bold, shapes
// within a few percent.
void TestTtFace() {
    using namespace ddmod::text;
    const std::filesystem::path dir = std::filesystem::path(DDMOD_SOURCE_DIR) / L"assets" / L"fonts";
    struct Case {
        const wchar_t* face;
        const wchar_t* file;
        int weight;
        CapReference ref;
        std::vector<int> caps;  // capital heights of the game's fonts in this family
    };
    const Case cases[] = {
        {L"Marcellus SC", L"MarcellusSC-Regular.ttf", 600, CapReference::H, {6, 7, 8, 9, 10}},
        {L"Fondamento", L"Fondamento-Regular.ttf", 400, CapReference::H, {11, 15}},
        {L"Uncial Antiqua", L"UncialAntiqua-Regular.ttf", 600, CapReference::Median, {18, 26}},
        {L"Almendra SC", L"AlmendraSC-Regular.ttf", 600, CapReference::Median, {19, 24, 29}},
    };
    // Every character of code page 1252 the glyph renderer replaces (0x21-0xFF).
    std::wstring chars;
    for (int byte = 0x21; byte < 0x100; ++byte) {
        const char ansi = static_cast<char>(byte);
        wchar_t wide = 0;
        if (MultiByteToWideChar(1252, MB_ERR_INVALID_CHARS, &ansi, 1, &wide, 1) == 1) chars += wide;
    }
    for (const Case& c : cases) {
        const std::filesystem::path file = dir / c.file;
        CHECK(AddFontResourceExW(file.c_str(), FR_PRIVATE, nullptr) > 0);
        CHECK(CanRasterize(file));
        const FaceSource own{c.face, file, Raster::Own}, gdi{c.face, file, Raster::Gdi};
        for (const int cap : c.caps) {
            const int height = HeightForCap(own, c.weight, cap, c.ref);
            CHECK(height == HeightForCap(gdi, c.weight, cap, c.ref));
            const TtFace tt(file, height, c.weight);
            const GdiFace g(c.face, height, c.weight);
            CHECK(tt.Valid() && g.Valid() && tt.Emboldened() == (c.weight >= 600));
            CHECK(tt.Ascent() == g.Ascent() && tt.CellHeight() == g.CellHeight());
            const CapMetrics ct = tt.Capitals(c.ref), cg = g.Capitals(c.ref);
            CHECK(ct.top == cg.top && ct.height == cg.height);
            // The books' automatic line height measures these (glyphtable.cpp, kExtenders).
            CHECK(tt.InkExtent(L"bdfhklgjpqyß") == g.InkExtent(L"bdfhklgjpqyß"));
            int advances = 0;
            double diff = 0.0, ink = 0.0;
            for (const wchar_t ch : chars) {
                if (!g.Missing(std::wstring(1, ch)).empty()) continue;
                Face::Mask a, b;
                CHECK(tt.GlyphMask(ch, 0, a) && g.GlyphMask(ch, 0, b));
                if (a.advance != b.advance) ++advances;
                // Coverage difference in the union of both boxes, relative to GDI's ink.
                const int l = std::min(a.left, b.left), t = std::min(a.top, b.top);
                const int r = std::max(a.left + a.mask.width, b.left + b.mask.width);
                const int bt = std::max(a.top + a.mask.height, b.top + b.mask.height);
                const auto at = [](const Face::Mask& m, int x, int y) {
                    x -= m.left;
                    y -= m.top;
                    return x < 0 || y < 0 || x >= m.mask.width || y >= m.mask.height ? 0.0f : m.mask.A(x, y);
                };
                double glyphDiff = 0.0, glyphInk = 0.0;
                for (int y = t; y < bt; ++y) {
                    for (int x = l; x < r; ++x) {
                        glyphDiff += std::fabs(at(a, x, y) - at(b, x, y));
                        glyphInk += at(b, x, y);
                    }
                }
                // GDI moves some accented capitals of Marcellus SC one pixel down and cuts off their
                // bottom row (À's feet, È's bottom bar); we draw them whole. ASCII and German
                // letters must match.
                if (glyphInk > 0.0 && glyphDiff / glyphInk > 0.25) {
                    CHECK(ch > 0x7F && std::wstring(L"ÄÖÜäöüß").find(ch) == std::wstring::npos);
                    continue;
                }
                diff += glyphDiff;
                ink += glyphInk;
            }
            CHECK(advances == 0);
            CHECK(ink > 0.0 && diff / ink < 0.03);
        }
        // Bold is the regular glyph plus itself one pixel to the right, one pixel more advance.
        if (c.weight >= 600) {
            const TtFace bold(file, 30, 600), regular(file, 30, 400);
            CHECK(!regular.Emboldened());
            Face::Mask b, r;
            CHECK(bold.GlyphMask(L'R', 0, b) && regular.GlyphMask(L'R', 0, r));
            CHECK(b.advance == r.advance + 1 && b.left == r.left && b.top == r.top);
            CHECK(b.mask.width == r.mask.width + 1 && b.mask.height == r.mask.height);
            bool same = true;
            for (int y = 0; y < b.mask.height; ++y) {
                for (int x = 0; x < b.mask.width; ++x) {
                    const float here = x < r.mask.width ? r.mask.A(x, y) : 0.0f;
                    const float left = x > 0 ? r.mask.A(x - 1, y) : 0.0f;
                    same = same && std::fabs(b.mask.A(x, y) - std::min(1.0f, here + left)) < 1e-6f;
                }
            }
            CHECK(same);
        }
        RemoveFontResourceExW(file.c_str(), FR_PRIVATE, nullptr);
    }

    const std::filesystem::path marcellus = dir / L"MarcellusSC-Regular.ttf";
    const TtFace face(marcellus, 17, 600);
    CHECK(face.Missing(L"Äé").empty() && face.Missing(L"AЖ") == L"Ж");  // no Cyrillic in the OFL faces
    Face::Mask space;
    CHECK(face.GlyphMask(L' ', 0, space) && space.mask.alpha.empty() && space.advance > 0);
    Face::Mask h;
    CHECK(face.GlyphMask(L'H', 2, h) && h.mask.A(0, 0) == 0.0f && std::abs(h.top + 2 - face.CapTop()) == 0);
    // The factory: own rasterizer only with a file; a broken file is not readable.
    CHECK(dynamic_cast<TtFace*>(OpenFace({L"Marcellus SC", marcellus, Raster::Own}, 17, 600).get()) != nullptr);
    CHECK(dynamic_cast<GdiFace*>(OpenFace({L"Tahoma", {}, Raster::Own}, 17, 700).get()) != nullptr);
    CHECK(dynamic_cast<GdiFace*>(OpenFace({L"Marcellus SC", marcellus, Raster::Gdi}, 17, 600).get()) != nullptr);
    const std::filesystem::path broken = dir / L"OFL-MarcellusSC.txt";
    CHECK(!CanRasterize(broken) && !TtFace(broken, 17, 600).Valid());
    CHECK(!CanRasterize(dir / L"no-such-file.ttf"));
}

void TestRasterSetting() {
    using ddmod::fonts::ParseRaster;
    using ddmod::text::Raster;
    CHECK(ParseRaster("own") == Raster::Own && ParseRaster("GDI") == Raster::Gdi && !ParseRaster("stb"));
}

// A minimal ML_FONT_01 file built by the test (no game data): 'A' is a 2x2 glyph, 'B' an alias of 'A'.
void TestFntFont() {
    using namespace ddmod::overlay;
    std::vector<std::uint8_t> file(38 + 64, 0);
    std::memcpy(file.data(), "ML_FONT_01", 10);
    const auto put32 = [&](std::size_t at, std::uint32_t v) { std::memcpy(file.data() + at, &v, 4); };
    const auto put16 = [&](std::size_t at, std::uint16_t v) { std::memcpy(file.data() + at, &v, 2); };
    file.resize(22 + 4 * 256 + 16, 0);
    put32(10, 256);
    put32(14, 15);  // line height
    const std::size_t record = file.size();
    const std::int32_t entry = static_cast<std::int32_t>(record - 38);
    put32(22 + 4 * 'A', static_cast<std::uint32_t>(entry));
    put32(22 + 4 * 'B', static_cast<std::uint32_t>(-entry));
    put32(record - 4, static_cast<std::uint32_t>(-3));  // top row 3
    file.resize(record + 18 + 2 * 12 + 6, 0);
    put32(record, 5);       // advance
    put16(record + 4, 'A');
    put16(record + 14, 2);  // width
    put16(record + 16, 2);  // height
    std::size_t at = record + 18;
    const int rows[2][4] = {{1, 0, 0, 2}, {1, 4, 1, 1}};  // count, pixel offset, x, length
    for (const auto& r : rows) {
        put16(at, static_cast<std::uint16_t>(r[0]));
        put32(at + 2, static_cast<std::uint32_t>(r[1]));
        put16(at + 6, static_cast<std::uint16_t>(r[2]));
        put16(at + 8, static_cast<std::uint16_t>(r[3]));
        put16(at + 10, static_cast<std::uint16_t>(r[0]));
        at += 12;
    }
    put16(at, 0xFFFF);
    put16(at + 2, 0xF800);
    put16(at + 4, 0x001F);

    const auto path = std::filesystem::temp_directory_path() / L"ddmod-test.fnt";
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(file.data()),
                                                static_cast<std::streamsize>(file.size()));
    auto source = CreateFntGlyphSource(path);
    CHECK(source != nullptr);
    if (source) {
        CHECK(source->LineHeight() == 15);
        Glyph a, b, c, space;
        CHECK(source->Rasterize(L'A', a));
        CHECK(a.advance == 5 && a.width == 2 && a.height == 2 && a.offsetY == 3);
        CHECK(a.coverage == (std::vector<std::uint8_t>{255, 255, 0, 255}));
        CHECK(a.colors.size() == 4 && Same(a.colors[0], {255, 255, 255}) && Same(a.colors[1], {255, 0, 0}) &&
              Same(a.colors[3], {0, 0, 255}));
        CHECK(source->Rasterize(L'B', b) && b.coverage == a.coverage);  // alias
        CHECK(!source->Rasterize(L'C', c));
        CHECK(!source->Rasterize(L'\u0416', c));  // not in code page 1252
        CHECK(source->Rasterize(L' ', space) && space.coverage.empty() && space.advance >= 3);
    }
    std::filesystem::remove(path);
    std::ofstream(path, std::ios::binary) << "not a font";
    CHECK(CreateFntGlyphSource(path) == nullptr);
    std::filesystem::remove(path);
}

void TestDisplayScaling() {
    using namespace ddmod;
    using features::DpiAwareness;
    // The test program itself is not DPI-aware, like div.exe.
    CHECK(!IsProcessDPIAware());
    const DpiAwareness first = features::DeclareDpiAware();
    CHECK(first == DpiAwareness::PerMonitor || first == DpiAwareness::System);
    CHECK(IsProcessDPIAware());
    // Decided once per process; a second call must not report a failure.
    if (first == DpiAwareness::PerMonitor) CHECK(features::DeclareDpiAware() == DpiAwareness::AlreadySet);
}

void TestDgVoodooConf() {
    using ddmod::features::ConfEdit;
    using ddmod::features::SetConfValue;
    auto watermark = [](std::string& text, bool on) {
        return SetConfValue(text, "DirectX", "dgVoodooWatermark", on ? "true" : "false");
    };
    // Layout as in dgVoodoo's own file: aligned '=', CRLF, the same key name pattern in [Glide].
    const std::string conf =
        "[Glide]\r\n3DfxWatermark                       = true\r\n\r\n"
        "[DirectX]\r\n;dgVoodooWatermark: comment = true\r\n"
        "dgVoodooWatermark                    = true\r\nFastVideoMemoryAccess = false\r\n";
    std::string text = conf;
    CHECK(watermark(text, false) == ConfEdit::Changed);
    CHECK(text.find("dgVoodooWatermark                    = false\r\nFastVideoMemoryAccess") != std::string::npos);
    CHECK(text.find("3DfxWatermark                       = true\r\n") != std::string::npos);
    CHECK(text.find(";dgVoodooWatermark: comment = true") != std::string::npos);
    CHECK(text.size() == conf.size() + 1);
    CHECK(watermark(text, false) == ConfEdit::Unchanged);
    CHECK(watermark(text, true) == ConfEdit::Changed && text == conf);

    std::string bare = "[directx]\ndgVoodooWatermark=\n";  // section name case, no value, LF only
    CHECK(watermark(bare, true) == ConfEdit::Changed && bare == "[directx]\ndgVoodooWatermark= true\n");
    std::string upper = "[DirectX]\ndgVoodooWatermark = TRUE";  // no line end at all
    CHECK(watermark(upper, true) == ConfEdit::Unchanged);
    std::string elsewhere = "[General]\ndgVoodooWatermark = true\n";
    CHECK(watermark(elsewhere, false) == ConfEdit::NotFound);
    std::string longer = "[DirectX]\ndgVoodooWatermarkX = true\n";
    CHECK(watermark(longer, false) == ConfEdit::NotFound);

    // FullscreenAttributes: dgVoodoo writes the empty value as "key = " with a trailing space.
    const std::string ext = "[GeneralExt]\r\nWindowedAttributes                   = \r\n"
                            "FullscreenAttributes                 = \r\nFPSLimit = 0\r\n";
    std::string fs = ext;
    CHECK(SetConfValue(fs, "GeneralExt", "FullscreenAttributes", "") == ConfEdit::Unchanged);
    CHECK(SetConfValue(fs, "GeneralExt", "FullscreenAttributes", "fake") == ConfEdit::Changed);
    CHECK(fs.find("FullscreenAttributes                 = fake\r\nFPSLimit") != std::string::npos);
    CHECK(fs.find("WindowedAttributes                   = \r\n") != std::string::npos);
    CHECK(SetConfValue(fs, "GeneralExt", "FullscreenAttributes", "") == ConfEdit::Changed && fs == ext);
    std::string noSpace = "[GeneralExt]\nFullscreenAttributes=\n";
    CHECK(SetConfValue(noSpace, "GeneralExt", "FullscreenAttributes", "fake") == ConfEdit::Changed &&
          noSpace == "[GeneralExt]\nFullscreenAttributes= fake\n");
    CHECK(SetConfValue(noSpace, "GeneralExt", "FullscreenAttributes", "") == ConfEdit::Changed &&
          noSpace == "[GeneralExt]\nFullscreenAttributes= \n");
}

void TestFontChain() {
    using namespace ddmod::fonts;
    const std::filesystem::path base = L"C:\\mod";
    const auto chain = ParseChain(" Tahoma ,, DejaVu Sans Condensed @ RivellonRenewed\\fonts\\D.ttf , X @ C:\\abs\\x.ttf,@ only.ttf", base);
    CHECK(chain.size() == 3);
    if (chain.size() == 3) {
        CHECK(chain[0].face == L"Tahoma" && chain[0].file.empty());
        CHECK(chain[1].face == L"DejaVu Sans Condensed" && chain[1].file == base / L"RivellonRenewed\\fonts\\D.ttf");
        CHECK(chain[2].face == L"X" && chain[2].file == L"C:\\abs\\x.ttf");
    }
    CHECK(ParseChain("", base).empty());
    const auto defaults = ParseChain(kDefaultChain, base);
    // Only the bundled face; Install-DdMod copies it to exactly this folder.
    CHECK(defaults.size() == 1 && defaults[0].face == L"DejaVu Sans Condensed" &&
          defaults[0].file == base / L"RivellonRenewed\\fonts\\DejaVuSansCondensed-Bold.ttf");

    // An entry without a file is skipped even if the system has that face (no installed fonts),
    // a missing file too; the bundled font loads from its file for this process only.
    const std::filesystem::path assets = std::filesystem::path(DDMOD_SOURCE_DIR) / L"assets";
    CHECK(!Resolve(ParseChain("Tahoma, Arial", base)));
    auto picked = Resolve(ParseChain("Tahoma, Y @ missing.ttf, DejaVu Sans Condensed @ fonts\\DejaVuSansCondensed-Bold.ttf", assets));
    CHECK(picked && picked->face == L"DejaVu Sans Condensed");
    // A file that does not hold the named face is not taken.
    CHECK(!Resolve(ParseChain("Tahoma @ fonts\\DejaVuSansCondensed-Bold.ttf", assets)));
    // Every family's default face is a bundled file.
    for (const Family family : kFamilies) {
        for (const FontEntry& entry : ParseChain(DefaultSettings(family).chain, base)) CHECK(!entry.file.empty());
    }
}

void TestOverlayStatus() {
    using namespace ddmod::overlay;
    StatusMode mode = StatusMode::Off;
    CHECK(ParseStatusMode("banner", mode) && mode == StatusMode::Banner);
    CHECK(ParseStatusMode("Always", mode) && mode == StatusMode::Always);
    CHECK(ParseStatusMode("OFF", mode) && mode == StatusMode::Off);
    mode = StatusMode::Always;
    CHECK(!ParseStatusMode("bannerx", mode) && mode == StatusMode::Always);
    CHECK(!ParseStatusMode("", mode));
    CHECK(StatusShown(StatusMode::Banner, 0.0, 5));
    CHECK(StatusShown(StatusMode::Banner, 4.99, 5));
    CHECK(!StatusShown(StatusMode::Banner, 5.0, 5));
    CHECK(StatusShown(StatusMode::Always, 1e6, 5));
    CHECK(!StatusShown(StatusMode::Off, 0.0, 5));
    // The start notice: hidden in movies, its whole time after the last one, then gone for good.
    StartNoticeClock clock;
    CHECK(clock.Shown(0.0, false, 10));    // frames before the first movie
    CHECK(!clock.Shown(1.0, true, 10));
    CHECK(clock.Shown(40.0, false, 10));   // between two movies
    CHECK(!clock.Shown(41.0, true, 10));
    CHECK(clock.Shown(90.0, false, 10));
    CHECK(clock.Shown(99.9, false, 10));
    CHECK(!clock.Shown(100.0, false, 10));
    CHECK(!clock.Shown(200.0, true, 10));  // "Play intro" in the menu
    CHECK(!clock.Shown(230.0, false, 10));
    // The update notice: until the first click outside a movie, once the menu has been there for a second.
    UntilClick notice;
    CHECK(notice.Shown(0.0, false, 0));
    notice.Click(0.5, false);                // skips what comes before the menu
    CHECK(!notice.Shown(1.0, true, 0));
    notice.Click(20.0, true);                // skips the movie
    CHECK(notice.Shown(30.0, false, 0));
    CHECK(notice.Shown(500.0, false, 0));
    notice.Click(500.5, true);              // a movie that has begun but shown no frame yet
    CHECK(notice.Shown(500.6, false, 0));
    notice.Click(501.0, false);
    CHECK(!notice.Shown(501.1, false, 0));
    CHECK(!notice.Shown(600.0, false, 0));  // gone for good, also for an answer that comes later
    UntilClick timed;                       // without clicks from the input hook
    CHECK(timed.Shown(0.0, false, 15) && timed.Shown(14.9, false, 15) && !timed.Shown(15.0, false, 15) && !timed.Shown(16.0, false, 15));
    // A click counts on the notice's own lines only, not on those of the start notice above it.
    const auto rows = [](Rows r, int top, int bottom) { return r.top == top && r.bottom == bottom; };
    CHECK(rows(LastLines(62, {20, 21, 22, 23}, 2), 103, 148));
    CHECK(rows(LastLines(62, {22, 23}, 2), 62, 107));
    CHECK(rows(LastLines(62, {20, 21}, 0), 103, 103));  // the start notice alone: nothing
    const auto lines = ddmod::features::UpdateNotice("v0.05", "de", 0x09, ddmod::features::UpdateWay::Open);
    CHECK(lines.size() == 2 && lines[0].find(L"0.05") != std::wstring::npos && lines[0].starts_with(L"Neue"));
    CHECK(ddmod::features::UpdateNotice("v0.05", "auto", 0x0C, ddmod::features::UpdateWay::Folder)[0].starts_with(L"Nouvelle"));
    CHECK(ddmod::features::UpdateNotice("v0.05", "auto", 0x19, ddmod::features::UpdateWay::Web)[0].starts_with(L"New"));
    // The banner waits for the main menu; where the mod cannot see it, for the end of the movies.
    CHECK(!BannerMayStart(true, false, false, false) && BannerMayStart(true, true, false, false) && BannerMayStart(true, false, true, false));
    CHECK(BannerMayStart(false, false, false, false) && !BannerMayStart(false, false, false, true) && !BannerMayStart(true, true, false, true));
    // The buttons: not the gap between them, not beside them.
    const ButtonPlace place{16, 58, 200, 36, 8};
    CHECK(ButtonAt(place, 2, 16, 58) == 0 && ButtonAt(place, 2, 215, 93) == 0 && ButtonAt(place, 2, 100, 94) == -1 && ButtonAt(place, 2, 100, 101) == -1);
    CHECK(ButtonAt(place, 2, 100, 102) == 1 && ButtonAt(place, 2, 100, 137) == 1 && ButtonAt(place, 2, 100, 138) == -1 && ButtonAt(place, 2, 100, 146) == -1);
    CHECK(ButtonAt(place, 1, 100, 102) == -1 && ButtonAt(place, 2, 15, 60) == -1 && ButtonAt(place, 2, 216, 60) == -1 && ButtonAt(place, 2, 100, 57) == -1);
    CHECK(ButtonAt({}, 2, 0, 0) == -1);
    CHECK(ddmod::features::ButtonText("", "de", 0x09) == L"Mod-Einstellungen" && ddmod::features::ButtonText("v0.06", "auto", 0x07) == L"Update auf v0.06");
    CHECK(ddmod::features::ButtonText("", "auto", 0x19) == L"Mod settings" && ddmod::features::ButtonText("v0.06", "fr", 0x07).ends_with(L"v0.06"));
    // The game's pointer: the window's point as it is, kept inside the picture.
    const auto at = [](PicturePoint p, int x, int y) { return p.x == x && p.y == y; };
    CHECK(at(GamePointer(100, 60, 1280, 800), 100, 60));
    CHECK(at(GamePointer(2400, 1300, 1920, 1080), 1919, 1079));
    CHECK(at(GamePointer(-5, 20, 1920, 1080), 0, 20));
    {
        using ddmod::update::ReleaseOf;
        const std::string from = "https://github.com/a/b/releases/download/", hash(64, 'a');
        const auto json = [&](const std::string& name, const std::string& url, const std::string& digest, const std::string& size) {
            return "{\"tag_name\":\"v0.05\",\"name\":\"Rivellon Renewed v0.05\",\"assets\":[{\"url\":\"x\",\"name\":\"RivellonRenewed-0.05.zip\",\"uploader\":{\"id\":7},"
                   "\"size\":5,\"digest\":\"sha256:" + std::string(64, 'b') + "\",\"browser_download_url\":\"" + from + "v0.05/z.zip\"},"
                   "{\"url\":\"y\",\"name\": \"" + name + "\",\"size\": " + size + ",\"digest\":\"" + digest + "\",\"browser_download_url\":\"" + url + "\"}],"
                   "\"body\":\"\\\"name\\\":\\\"RivellonRenewed-0.05.exe\\\"\"}";
        };
        const std::string exe = "RivellonRenewed-0.05.exe", url = from + "v0.05/" + exe;
        const auto good = ReleaseOf(json(exe, url, "sha256:" + hash, "8215552"), from);
        CHECK(good.tag == "v0.05" && good.url == url && good.sha256 == std::string(64, 'A') && good.size == 8215552);
        // Without a program that can be checked only the version counts.
        for (const auto& bad : {json("other.exe", url, "sha256:" + hash, "5"), json(exe, "https://example.org/" + exe, "sha256:" + hash, "5"),
                                json(exe, url, "", "5"), json(exe, url, "sha256:12", "5"), json(exe, url, "sha256:" + hash, "0"),
                                json(exe, url, "sha256:" + hash, "999999999"), json(exe, from + "../" + exe, "sha256:" + hash, "5")}) {
            const auto r = ReleaseOf(bad, from);
            CHECK(r.tag == "v0.05" && r.url.empty());
        }
        CHECK(ReleaseOf("{\"tag_name\": \"<b>\"}", from).tag.empty() && ReleaseOf("", from).tag.empty());
    }
    bool gameLook = false;
    CHECK(ParseBannerLook("Game", gameLook) && gameLook);
    CHECK(ParseBannerLook("plain", gameLook) && !gameLook);
    CHECK(!ParseBannerLook("fancy", gameLook) && !gameLook);

    // The banner: three parts in the menu and interface families; a folder without the game's
    // fonts gives no image (the overlay falls back to the plain line).
    const auto parts = DefaultBanner(L"Rivellon Renewed", L"0.01", L"active");
    CHECK(parts.size() == 3 && parts[0].font == "fontbig24" && parts[0].text == L"RIVELLON RENEWED" && parts[0].family == ddmod::fonts::Family::Menu);
    CHECK(parts[1].font == "fontn2" && parts[2].font == "fontgr1" && parts[2].text == L"active");
    CHECK(RenderBanner(std::filesystem::temp_directory_path() / L"ddmod-no-game-fonts", parts).image.width == 0);
}

}  // namespace

// Without an argument all tests run. "2/6" runs the second of six parts, so that six processes can share the work;
// each part prints how long its tests took. The parts together are the whole table.
// The INI in a folder whose name no single code page can hold: the narrow path would throw or miss it.
void TestConfigPath() {
    namespace fs = std::filesystem;
    using namespace ddmod;
    const fs::path dir = fs::temp_directory_path() /
                         (std::format(L"ddmod_config_{}_", GetCurrentProcessId()) + L"\u0418\u0433\u0440\u0430_\u65E5\u672C_\u00E4");
    std::error_code ec;
    fs::create_directories(dir, ec);
    const fs::path file = dir / L"RivellonRenewed.ini";
    // 0xE4 in the value: the bytes must come back as they stand in the file.
    std::ofstream(file, std::ios::binary) << "; first comment\r\n[Features]\r\nFog = 0 ; note\r\nName=\xE4x\r\nScale=12\r\n";
    try {
        config::Load(file);
        CHECK(config::Exists());
        CHECK(!config::GetBool("Features", "Fog", true));
        CHECK(config::GetString("Features", "Name", "") == "\xE4x");
        CHECK(config::GetInt("Features", "Scale", 0) == 12);
        CHECK(config::GetInt("Features", "Missing", 7) == 7);
        CHECK(config::SetString("Features", "Fog", "1"));
        CHECK(config::GetBool("Features", "Fog", false));
        CHECK(config::CleanValue(" 0 ; note") == "0" && config::CleanValue("\"a b\"\t") == "a b" && config::CleanValue(" ; note").empty() && config::CleanValue("").empty());
        std::ifstream in(file, std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(in)), {});
        CHECK(text.starts_with("; first comment\r\n[Features]\r\nFog =1\r\n"));
        CHECK(text.find("Name=\xE4x") != std::string::npos);
    } catch (const std::exception& e) {
        std::printf("TestConfigPath: %s\n", e.what());
        CHECK(!"the folder name threw");
    }
    config::Load({});  // the other tests run without an INI
    fs::remove_all(dir, ec);
}

void TestIniFile() {
    using namespace ddmod::setup;
    const std::string a = "; head\r\n\r\n[One]\r\n; first\r\n; second\r\nFog=1\r\nName = x y \r\n\r\n[Two]\r\nFog=2\r\n";
    const auto e = ParseIni(a);
    CHECK(e.size() == 3);
    CHECK(e[0].section == "One" && e[0].key == "Fog" && e[0].value == "1" && e[0].comment == "first\nsecond");
    CHECK(e[1].value == "x y" && e[1].comment.empty());
    CHECK(ddmod::config::ParseBool("Off") == false && ddmod::config::ParseBool("yes") == true && !ddmod::config::ParseBool("") && !ddmod::config::ParseBool("2"));
    CHECK(IniValue(e, "two", "FOG") == "2" && IniValue(e, "Two", "None", "z") == "z");
    CHECK(SetIniValue(a, "Two", "Fog", "0").ends_with("[Two]\r\nFog=0\r\n"));
    CHECK(SetIniValue(a, "One", "Fog", "0").find("second\r\nFog=0\r\nName = x y ") != std::string::npos);
    CHECK(SetIniValue(a, "One", "New", "5").find("Name = x y \r\nNew=5\r\n\r\n[Two]") != std::string::npos);
    CHECK(SetIniValue(a, "Three", "New", "5").ends_with("Fog=2\r\n\r\n[Three]\r\nNew=5\r\n"));
    CHECK(SetIniValue("[A]\nx=1", "A", "y", "2") == "[A]\nx=1\ny=2\n");
    // Update: the player's change stays, an untouched old default gives way, dropped keys go.
    const std::string fresh = "[A]\nx=1\ny=new\nz=3\n", old = "[A]\nx=0\ny=old\ngone=1\n", before = "[A]\nx=1\ny=old\ngone=1\n";
    CHECK(MergeIni(fresh, old, before) == "[A]\nx=0\ny=new\nz=3\n");
    CHECK(MergeIni(fresh, old, "") == "[A]\nx=0\ny=old\nz=3\n");

    // Comments behind a value are no part of it, and stay when it is written.
    const std::string noted = "[A]\r\nx=0 ; why\r\ny=\t\"old\" ;\r\nz= ; empty\r\n";
    const auto n = ParseIni(noted);
    CHECK(n.size() == 3 && n[0].value == "0" && n[0].behind == " ; why" && n[1].value == "\"old\"" && n[1].behind == " ;" && n[2].value.empty());
    CHECK(ParseIni("[A]\nx = 'a b' \n")[0].value == "a b" && SetIniValue("[A]\nx = 'a b' \n", "A", "x", "c") == "[A]\nx = c \n");  // as Windows does
    CHECK(SetIniValue(noted, "A", "x", "1").starts_with("[A]\r\nx=1 ; why\r\n"));
    CHECK(SetIniValue(noted, "A", "y", "new").find("\r\ny=\tnew ;\r\n") != std::string::npos);
    CHECK(SetIniValue(noted, "A", "z", "5").ends_with("\r\nz=5 ; empty\r\n"));
    CHECK(MergeIni(fresh, "[A]\nx=0 ; why\ny=new ; mine\n", before) == "[A]\nx=0 ; why\ny=new ; mine\nz=3\n");

    // A default that changed since v0.04 arrives with a file of that time; the player's own choice later stays.
    const std::string movies = "[General]\nProgramLanguage=auto\n[Display]\nFullScreenMovies=1\n", off = "[Display]\nFullScreenMovies=0\n";
    CHECK(MergeIni(movies, off, "") == movies && MergeIni(movies, off, movies) == movies);
    CHECK(MergeIni(movies, "[General]\nProgramLanguage=de\n" + off, "") == "[General]\nProgramLanguage=de\n[Display]\nFullScreenMovies=1\n");
    CHECK(MergeIni(movies, "[General]\nProgramLanguage=auto\n" + off, movies) == "[General]\nProgramLanguage=auto\n" + off);

    // UTF-16 in both orders, with and without its mark, becomes text; what is no text is refused.
    const auto wide = [](const std::wstring& text, bool big, bool mark) {
        std::string out;
        for (const wchar_t c : (mark ? L"\xFEFF" : L"") + text) {
            const char low = static_cast<char>(c & 255), high = static_cast<char>(c >> 8);
            out += {big ? high : low, big ? low : high};
        }
        return out;
    };
    for (const auto& [big, mark] : {std::pair{false, true}, {true, true}, {false, false}}) CHECK(IniText(wide(L"[A]\r\nx=0", big, mark)) == "[A]\r\nx=0");
    CHECK(IniText("\xEF\xBB\xBF[A]") == "[A]" && IniText("[A]\nx=\xE4") == "[A]\nx=\xE4" && IniText("") == "");
    CHECK(!IniText(std::string("[A]\0x", 5)) && (GetACP() == CP_UTF8 || !IniText(wide(L"; \u65E5\u0414\u00E4\u0E01", false, true))));
}

// The last input decides whose buttons the program shows; the Deck's own arrive as keys.
void TestLauncherKeys() {
    using namespace ddmod::launcher;
    const auto is = [](KeyReader& r, unsigned key, Key want, Device device, bool repeated = false) {
        const auto press = r.Read(key, repeated);
        return press && press->key == want && press->device == device;
    };
    KeyReader pc(false);
    CHECK(pc.Start() == Device::Keyboard && pc.Mouse() == Device::Keyboard);
    CHECK(is(pc, VK_SPACE, Key::Ok, Device::Keyboard) && is(pc, VK_DOWN, Key::Down, Device::Keyboard, true));
    CHECK(!pc.Read(VK_RETURN, true) && !pc.Read('C', false) && !pc.Read(VK_MENU, false));
    // The stick to the left as the very first input must not choose (it started the game).
    KeyReader fresh(true), stick(true);
    CHECK(is(fresh, 'A', Key::Left, Device::Gamepad) && is(fresh, 'B', Key::Down, Device::Gamepad) && is(fresh, 'A', Key::Ok, Device::Gamepad));
    CHECK(is(stick, 'W', Key::Up, Device::Gamepad) && is(stick, 'T', Key::Left, Device::Gamepad) && is(stick, 'A', Key::Left, Device::Gamepad));
    KeyReader deck(true);
    CHECK(deck.Start() == Device::Gamepad && deck.Mouse() == Device::Gamepad);
    CHECK(is(deck, VK_SPACE, Key::Ok, Device::Gamepad) && is(deck, 'C', Key::Back, Device::Gamepad) && is(deck, 'E', Key::Back, Device::Gamepad));
    CHECK(is(deck, 'Q', Key::Language, Device::Gamepad) && is(deck, VK_CONTROL, Key::PreviousPage, Device::Gamepad) && is(deck, VK_MENU, Key::NextPage, Device::Gamepad));
    CHECK(is(deck, 'M', Key::Up, Device::Gamepad) && is(deck, 'B', Key::Down, Device::Gamepad) && is(deck, 'T', Key::Left, Device::Gamepad) && is(deck, 'I', Key::Right, Device::Gamepad));
    CHECK(is(deck, VK_UP, Key::Up, Device::Gamepad) && is(deck, VK_RETURN, Key::Ok, Device::Gamepad));
    CHECK(is(deck, 'A', Key::Ok, Device::Gamepad) && is(deck, 'S', Key::Down, Device::Gamepad) && is(deck, 'A', Key::Left, Device::Gamepad));
    deck.SetPlugged(true);
    CHECK(deck.Mouse() == Device::Keyboard && is(deck, VK_UP, Key::Up, Device::Keyboard) && is(deck, 'C', Key::Back, Device::Gamepad));

    // With the Deck's own reports a real keyboard and mouse are told apart from its controls.
    const auto from = [&](unsigned key, bool own) { return deck.Read(key, false, own); };
    CHECK(from(VK_SPACE, true)->device == Device::Gamepad && from(VK_SPACE, false)->device == Device::Keyboard);
    CHECK(from('C', true)->key == Key::Back && from(VK_UP, true)->device == Device::Gamepad);
    CHECK(deck.Mouse(true) == Device::Gamepad && deck.Mouse(false) == Device::Keyboard && pc.Mouse(true) == Device::Keyboard);
    // Another controller on the Deck: not the Deck's own hand, but Steam sends the keys of its layout.
    CHECK(from('C', false)->key == Key::Back && from('C', false)->device == Device::Gamepad && from(VK_CONTROL, false)->key == Key::PreviousPage);
    CHECK(from('M', false)->key == Key::Up && from('L', false)->device == Device::Keyboard && !from('X', false) && !pc.Read('C', false, false));
    std::array<std::uint8_t, 64> report{1, 0, 9, 60, 7, 7, 7, 7};
    CHECK(!DeckControlsUsed(report) && !DeckControlsUsed({}));
    report[48] = 0xC4, report[49] = 0x03, report[24] = 0xFF;  // a stick at rest, the motion sensor
    report[13] = 0xC0;                                        // thumbs on the sticks
    CHECK(!DeckControlsUsed(report));
    report[51] = 0x80;
    CHECK(DeckControlsUsed(report));
    report[51] = 0, report[10] = 0x10;  // a finger on the right trackpad
    CHECK(DeckControlsUsed(report));
    report[2] = 4;
    CHECK(!DeckControlsUsed(report));
    CHECK(DeckPartOf("DRIVER=hid-steam\nHID_ID=0003:000028DE:00001205\n") == DeckPart::Controls && DeckPartOf("HID_ID=0018:00002808:00001015\n") == DeckPart::Screen);
    CHECK(DeckPartOf("HID_ID=0005:0000245A:00008276\n") == DeckPart::None && DeckPartOf("") == DeckPart::None);

    // Reading that ends, as after sleep, begins again, also under another number.
    {
        namespace fs = std::filesystem;
        const fs::path root = fs::temp_directory_path() / std::format("ddmod_deck_{}", GetCurrentProcessId());
        std::error_code ec;
        const auto plug = [&](const std::string& name, bool used) {
            report[2] = 9, report[10] = used ? 0x10 : 0;
            fs::create_directories(root / "dev", ec);
            fs::create_directories(root / "sys/class/hidraw" / name / "device", ec);
            std::ofstream(root / "dev" / name, std::ios::binary).write(reinterpret_cast<const char*>(report.data()), 64);
            std::ofstream(root / "sys/class/hidraw" / name / "device/uevent") << "HID_ID=0003:000028DE:00001205\n";
        };
        plug("hidraw1", false);
        DeckInput& input = *new DeckInput(root, 20);  // its threads stay until the process ends
        input.Start();
        Sleep(300);  // the file is at its end
        CHECK(!input.Works() && !input.Used(60000));
        fs::remove_all(root, ec);
        plug("hidraw3", true);
        for (int i = 0; i < 100 && !input.Used(60000); ++i) Sleep(50);
        CHECK(input.Used(60000));
        fs::remove_all(root, ec);
    }

    const std::string own = "I: Bus=0011 Vendor=0001 Product=0001 Version=ab83\nH: Handlers=sysrq kbd leds event3 \n\n"
                            "I: Bus=0003 Vendor=28de Product=1205 Version=0111\nH: Handlers=event5 mouse0 \n\n"
                            "I: Bus=0018 Vendor=2808 Product=1015 Version=0100\nH: Handlers=event8 mouse1 \n";
    CHECK(!KeyboardOrMousePlugged("") && !KeyboardOrMousePlugged(own));
    CHECK(!KeyboardOrMousePlugged(own + "\nI: Bus=0005 Vendor=054c Product=0ce6\nH: Handlers=event20 js0\n"));
    CHECK(!KeyboardOrMousePlugged(own + "\nI: Bus=0003 Vendor=0d8c Product=0014\nH: Handlers=kbd event20\n"));
    CHECK(KeyboardOrMousePlugged(own + "\nI: Bus=0003 Vendor=046d Product=c52b\nH: Handlers=event20 mouse3\n"));
    CHECK(KeyboardOrMousePlugged(own + "\nI: Bus=0005 Vendor=046d Product=b35b\nH: Handlers=sysrq kbd leds event21"));
}

// The pages without a window: what clicks, keys and the wheel do.
void TestLauncherUi() {
    namespace fs = std::filesystem;
    using namespace ddmod;
    using namespace ddmod::launcher;
    const fs::path root = fs::temp_directory_path() / std::format("ddmod_ui_{}", GetCurrentProcessId()), game = root / "game";
    std::error_code ec;
    const auto put = [&](const fs::path& p, const std::string& s) {
        fs::create_directories(p.parent_path(), ec);
        std::ofstream(p, std::ios::binary) << s;
    };
    const auto get = [&](const fs::path& p) {
        std::string s;
        setup::ReadFile(p, s);
        return s;
    };
    for (const auto& [id, name] : {std::pair{FaceId::Title, "UncialAntiqua-Regular.ttf"}, {FaceId::Label, "MarcellusSC-Regular.ttf"}, {FaceId::Text, "DejaVuSansCondensed-Bold.ttf"}}) {
        for (const auto& file : fs::recursive_directory_iterator(fs::path(DDMOD_SOURCE_DIR) / "assets")) {
            if (file.path().filename() != name) continue;
            const std::string data = get(file.path());
            SetFace(id, {reinterpret_cast<const std::uint8_t*>(data.data()), data.size()});
        }
    }
    SetSettingTexts(setup::ParseSettingTexts(get(fs::path(DDMOD_SOURCE_DIR) / "assets/launcher/settings.txt")));
    const std::string ini = "[Display]\r\nResolution=auto\r\n[Features]\r\nShadows=Off ; mine\r\nFog=1\r\n[Sight]\r\nRange=Original\r\n";
    put(game / "div.exe", "game");
    put(game / "winmm.dll", "loader");
    put(game / "DDraw.dll", "other");
    put(game / "RivellonRenewed.asi", std::string("xx\0" "0.02\0yy", 10));
    put(game / "RivellonRenewed.ini", ini);

    int quits = 0, urls = 0, folders = 0;
    Host host;
    host.quit = [&] { ++quits; };
    host.openUrl = [&](const std::wstring&) { ++urls; };
    host.pickFolder = [&] { ++folders; return fs::path(); };
    Canvas canvas;
    canvas.Resize(1280, 800);
    const auto open = [&] { return Ui(host, root / "downloads/Setup.exe", setup::Package(), game, false, Device::Keyboard); };
    const auto at = [&](Ui& ui, float y, unsigned long time) {  // the middle of the home menu, and the rows of a page
        ui.OnClick(640, y, Device::Keyboard, time);
        ui.Draw(canvas);
    };
    // Play, Settings, Uninstall, Other folder, Credits, Quit.
    constexpr float kTop = 320, kStep = 58;
    {
        // The second half of a double click does not reach the page that came.
        Ui ui = open();
        ui.Draw(canvas);
        const unsigned long now = GetTickCount();
        at(ui, kTop + kStep, now);
        for (int i = 0; i < 9; ++i) at(ui, kTop + kStep, now + 20);
        CHECK(get(game / "RivellonRenewed.ini") == ini);
        at(ui, kTop + kStep, GetTickCount() + 10000);
        CHECK(get(game / "RivellonRenewed.ini") != ini);  // a later click does
        put(game / "RivellonRenewed.ini", ini);
    }
    {
        Ui ui = open();
        ui.Draw(canvas);
        const unsigned long now = GetTickCount();
        for (float y = 280; y < 700; y += 20) at(ui, kTop + 2 * kStep, now), at(ui, y, now + 20);
        CHECK(fs::exists(game / "RivellonRenewed.asi") && quits == 0);
    }
    {
        // A new version takes the first place, the focus stays where it was, and a click on its way does nothing.
        Ui ui = open();
        ui.Draw(canvas);
        const unsigned long now = GetTickCount();
        ui.OnUpdateFound({"v99.0"});
        ui.Draw(canvas);
        at(ui, 300, now + 20);
        CHECK(urls == 0);
        ui.OnKey(Key::Up, Device::Keyboard);  // from Play
        ui.OnKey(Key::Ok, Device::Keyboard);
        CHECK(urls == 1);
        for (int i = 0; i < 4; ++i) ui.OnKey(Key::Down, Device::Keyboard);
        ui.OnKey(Key::Ok, Device::Keyboard);
        CHECK(folders == 1);  // another copy of the game can be chosen
    }
    {
        // Opened from the game's button for a new version: its page comes up when GitHub has answered, once.
        Ui ui = open();
        ui.Show("update");
        ui.OnUpdateFound({"v0.01"});  // not newer
        ui.OnKey(Key::Down, Device::Keyboard);
        const int before = urls;
        ui.OnUpdateFound({"v99.0"});  // without a file to download: the web page
        CHECK(urls == before + 1);
        ui.OnUpdateFound({"v99.0"});
        CHECK(urls == before + 1);
    }
    {
        // Words the mod understands count as the value they stand for, and the comment stays.
        Ui ui = open();
        ui.Show("settings1:4");
        ui.OnKey(Key::Left, Device::Keyboard);
        CHECK(get(game / "RivellonRenewed.ini").find("Shadows=1 ; mine\r\n") != std::string::npos);
        ui.Show("settings2:1");
        ui.OnKey(Key::Right, Device::Keyboard);
        CHECK(get(game / "RivellonRenewed.ini").find("Range=screen\r\n") != std::string::npos);
    }
    {
        // Small steps of a wheel add up. Before the next picture there is nothing under the pointer.
        Ui ui = open();
        ui.Show("all-open:1");
        ui.Draw(canvas);
        const std::vector<std::uint32_t> before(canvas.Pixels(), canvas.Pixels() + 1280 * 800);
        for (int i = 0; i < 8; ++i) ui.OnWheel(-0.1f, Device::Keyboard);
        ui.Draw(canvas);
        CHECK(!std::equal(before.begin(), before.end(), canvas.Pixels()));
        ui.OnKey(Key::Back, Device::Keyboard);
        for (float y = 180; y < 700; y += 20) ui.OnMouseMove(300, y, Device::Keyboard);
        ui.OnKey(Key::Ok, Device::Keyboard);
    }
    {
        // A game that does not start is no reason to close.
        Ui ui = open();
        fs::remove(game / "div.exe", ec);
        ui.OnKey(Key::Ok, Device::Keyboard);
        CHECK(quits == 0);
        ui.Draw(canvas);
    }
    fs::remove_all(root, ec);
}

// Every key of the INI has a text in all languages, and its default can be chosen.
void TestSettingTexts() {
    using namespace ddmod::setup;
    std::string file, ini, error;
    CHECK(ReadFile(std::filesystem::path(DDMOD_SOURCE_DIR) / L"assets/launcher/settings.txt", file));
    CHECK(ReadFile(std::filesystem::path(DDMOD_SOURCE_DIR) / L"config/RivellonRenewed.ini", ini));
    const auto texts = ParseSettingTexts(file, &error);
    if (!error.empty()) std::printf("  settings.txt: %s\n", error.c_str());
    CHECK(error.empty());
    const auto entries = ParseIni(ini);
    std::set<const SettingText*> used;
    std::set<std::pair<std::string, std::string>> names;
    for (const auto& e : entries) {
        const SettingText* t = FindSettingText(texts, e.section, e.key);
        const auto offered = [&] {
            for (const auto& c : t->choices) {
                if (c.value == e.value) return true;
            }
            return t->choices.empty() && (e.value == "0" || e.value == "1" || e.key == "Face" || e.key == "Chain" || e.section == "Keys");
        };
        const bool good = t && offered();
        if (!good) std::printf("  settings.txt, [%s] %s: %s\n", e.section.c_str(), e.key.c_str(), t ? "the default is no choice" : "no text");
        CHECK(good);
        used.insert(t);
    }
    for (const SettingText& t : texts) {
        const bool pair = !t.before[0].empty() && !t.after[0].empty() && t.about[0].empty();
        const bool good = (pair || (t.before[0].empty() && t.after[0].empty() && !t.about[0].empty())) &&
                          (used.contains(&t) || t.section.starts_with('#')) && names.emplace(t.section, t.key).second;
        if (!good) std::printf("  settings.txt, [%s] %s: twice, without a key, or explanation and pair mixed\n", t.section.c_str(), t.key.c_str());
        CHECK(good);
    }
    CHECK(ParseSettingTexts("@ A b | x | y\n", &(error = {})).empty() && !error.empty());
}

void TestSetup() {
    namespace fs = std::filesystem;
    using namespace ddmod;
    using setup::Outcome;
    std::error_code ec;
    const fs::path root = fs::temp_directory_path() / (std::format(L"ddmod_setup_{}_", GetCurrentProcessId()) + L"\u0418\u00E4");
    const fs::path pack = root / L"pack", game = root / L"game";
    const auto put = [&](const fs::path& p, const std::string& s) {
        fs::create_directories(p.parent_path(), ec);
        std::ofstream(p, std::ios::binary) << s;
    };
    const auto get = [&](const fs::path& p) {
        std::string s = "(missing)";
        setup::ReadFile(p, s);
        return s;
    };
    const auto hash = [](const std::string& s) {
        std::string h = sha256::ToHex(sha256::Of({reinterpret_cast<const std::uint8_t*>(s.data()), s.size()}));
        for (char& c : h) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return h;
    };
    const setup::Pins pins{{"winmm.dll", hash("loader2"), {hash("loader1")}},
                           {{"DDraw.dll", hash("dd2"), {hash("dd1")}}, {"dgVoodoo.conf", hash("conf"), {}, true}}};
    const std::string ini = "[A]\r\nx=1\r\ny=1\r\n";
    put(pack / "winmm.dll", "loader2");
    put(pack / "RivellonRenewed.asi", "asi2");
    put(pack / "RivellonRenewed.ini", ini);
    put(pack / "RivellonRenewed.exe", "exe2");
    put(pack / "RivellonRenewed/fonts/f.ttf", "font");
    put(pack / "RivellonRenewed/dgvoodoo2/DDraw.dll", "dd2");
    put(pack / "RivellonRenewed/dgvoodoo2/dgVoodoo.conf", "conf");
    const auto options = [&] { return setup::Options{pack, game, "0.05", true}; };

    CHECK(setup::Install(options(), pins).outcome == Outcome::NoGame);
    put(game / "div.exe", "game");
    put(game / "savegames/1/data", "save");
    CHECK(!setup::Inspect(game, pins).installed);
    CHECK(setup::Install(options(), pins).outcome == Outcome::Ok);
    setup::Status s = setup::Inspect(game, pins);
    CHECK(s.installed && s.version == "0.05" && s.dgVoodoo && s.dgVoodooOurs);
    CHECK(get(game / "RivellonRenewed.asi") == "asi2" && get(game / "RivellonRenewed/fonts/f.ttf") == "font");
    CHECK(get(game / "RivellonRenewed.exe") == "exe2" && get(game / "RivellonRenewed.ini") == ini);
    CHECK(get(game / "RivellonRenewed/dgvoodoo-installed.txt") == "DDraw.dll\r\ndgVoodoo.conf\r\n");
    for (const auto& f : fs::recursive_directory_iterator(game)) CHECK(f.path().extension() != ".rrnew");

    // Update: changed value and dgVoodoo.conf stay, a new default arrives.
    put(game / "RivellonRenewed.ini", "[A]\r\nx=0\r\ny=1\r\n");
    put(game / "dgVoodoo.conf", "mine");
    put(pack / "RivellonRenewed.ini", "[A]\r\nx=1\r\ny=2\r\nz=3\r\n");
    CHECK(setup::Install(options(), pins).outcome == Outcome::Ok);
    CHECK(get(game / "RivellonRenewed.ini") == "[A]\r\nx=0\r\ny=2\r\nz=3\r\n" && get(game / "dgVoodoo.conf") == "mine");
    CHECK(get(game / "RivellonRenewed.ini.old") == "[A]\r\nx=0\r\ny=1\r\n");  // the file as it was

    // One file that cannot be replaced: everything is as before, and it says why. The mod comes last, so all others
    // had been replaced by then.
    const auto present = [&] {
        std::map<std::wstring, std::string> files;
        for (const auto& f : fs::recursive_directory_iterator(game)) {
            if (f.is_regular_file()) files[f.path().native()] = get(f.path());
        }
        return files;
    };
    {
        for (const char* file : {"winmm.dll", "RivellonRenewed.exe", "RivellonRenewed/fonts/f.ttf"}) put(pack / file, get(pack / file) + "+");
        put(pack / "RivellonRenewed.asi", "asi3");
        put(pack / "RivellonRenewed/fonts/new/g.ttf", "new");
        put(game / "RivellonRenewed.ini", "[A]\r\nx=7\r\n");
        setup::Pins newer = pins;
        newer.loader.sha256 = hash("loader2+");
        newer.loader.earlier = {hash("loader2")};
        setup::Options hasty = options();
        hasty.patience = 200;
        for (const DWORD share : {DWORD{FILE_SHARE_READ}, DWORD{0}}) {
            const HANDLE held = CreateFileW((game / "RivellonRenewed.asi").c_str(), GENERIC_READ, share, nullptr, OPEN_EXISTING, 0, nullptr);
            auto before = present();
            const setup::Result blocked = setup::Install(hasty, newer);
            CHECK(blocked.outcome == Outcome::CannotWrite && blocked.reason == setup::Reason::InUse && blocked.detail == L"RivellonRenewed.asi");
            CHECK(present() == before && !fs::exists(game / "RivellonRenewed/fonts/new"));
            CloseHandle(held);
        }
        // Held for a moment only, and files with a write protection: both are no obstacle.
        for (const char* file : {"winmm.dll", "RivellonRenewed.ini"}) SetFileAttributesW((game / file).c_str(), FILE_ATTRIBUTE_READONLY);
        const HANDLE held = CreateFileW((game / "RivellonRenewed.asi").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        std::thread letGo([&] { Sleep(400); CloseHandle(held); });
        CHECK(setup::Install(options(), newer).outcome == Outcome::Ok);
        letGo.join();
        CHECK(get(game / "RivellonRenewed.asi") == "asi3" && get(game / "winmm.dll") == "loader2+" && get(game / "RivellonRenewed.ini").find("x=7") != std::string::npos);
        for (const auto& [name, data] : present()) CHECK(!name.ends_with(L".rrnew") && !name.ends_with(L".rrold"));
        fs::remove_all(pack / "RivellonRenewed/fonts/new", ec);
        put(pack / "winmm.dll", "loader2"), put(game / "winmm.dll", "loader2");
        put(pack / "RivellonRenewed.exe", "exe2"), put(pack / "RivellonRenewed.asi", "asi2"), put(pack / "RivellonRenewed/fonts/f.ttf", "font");
    }

    // An INI whose values cannot be read stops everything; UTF-16 is read.
    {
        put(game / "RivellonRenewed.ini", std::string("[A]\0x=0", 7));
        const auto before = present();
        CHECK(setup::Install(options(), pins).outcome == Outcome::IniUnreadable && present() == before);
        put(game / "RivellonRenewed.ini", "[A]\r\nx=0\r\n");
        const HANDLE held = CreateFileW((game / "RivellonRenewed.ini").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        CHECK(setup::Install(options(), pins).outcome == Outcome::IniUnreadable);
        CloseHandle(held);
        put(game / "RivellonRenewed.ini", std::string("\xFF\xFE[\0A\0]\0\n\0x\0=\0""5\0", 16));
        CHECK(setup::Install(options(), pins).outcome == Outcome::Ok && get(game / "RivellonRenewed.ini").starts_with("[A]\r\nx=5\r\n"));
    }

    // What a killed installation left behind goes, files of others with such an ending stay.
    for (const char* file : {"winmm.dll.rrold", "RivellonRenewed.ini.rrnew", "RivellonRenewed/fonts/f.ttf.rrnew", "other.txt.rrnew"}) put(game / file, "x");
    CHECK(setup::Install(options(), pins).outcome == Outcome::Ok);
    CHECK(!fs::exists(game / "winmm.dll.rrold") && !fs::exists(game / "RivellonRenewed.ini.rrnew") && !fs::exists(game / "RivellonRenewed/fonts/f.ttf.rrnew"));
    CHECK(get(game / "other.txt.rrnew") == "x");

    // The version comes from the mod itself, else from the note beside it.
    CHECK(setup::VersionIn(std::string("a\0" "1.2\0b.\0" "0.04\0c", 15)).empty());  // two of them: not certain
    CHECK(setup::VersionIn(std::string("a.b\0" "0.04\0..\0", 12)) == "0.04" && setup::VersionIn("0.04").empty());

    // An earlier loader and an earlier dgVoodoo2 that an older setup installed are updated.
    put(game / "winmm.dll", "loader1");
    put(game / "DDraw.dll", "dd1");
    put(game / "RivellonRenewed/dgvoodoo-installed.txt", "\xEF\xBB\xBF" "DDraw.dll\r\nDDraw.dll\r\n");
    CHECK(setup::Inspect(game, pins).dgVoodooOld);
    CHECK(setup::Install(options(), pins).outcome == Outcome::Ok);
    CHECK(get(game / "winmm.dll") == "loader2" && get(game / "DDraw.dll") == "dd2" && !setup::Inspect(game, pins).dgVoodooOld);

    // A downloaded program that still runs from its folder leaves only that.
    put(game / "RivellonRenewed/update/RivellonRenewed-update.exe", "running");
    setup::Result r = setup::Uninstall(game, game / "RivellonRenewed/update/RivellonRenewed-update.exe", pins);
    CHECK(r.outcome == Outcome::Ok && r.programStays && !fs::exists(game / "RivellonRenewed/fonts") && fs::exists(game / "RivellonRenewed/update/RivellonRenewed-update.exe"));
    CHECK(!fs::exists(game / "RivellonRenewed.ini.old"));
    CHECK(setup::Install(options(), pins).outcome == Outcome::Ok);

    // Uninstalling leaves the game, its saves and changed files.
    put(game / "savegames-backup-v0.04/1/data", "copy");
    r = setup::Uninstall(game, game / "RivellonRenewed.exe", pins);
    CHECK(r.outcome == Outcome::Ok && r.programStays && r.saveCopies.size() == 1);
    CHECK(!fs::exists(game / "winmm.dll") && !fs::exists(game / "RivellonRenewed") && !fs::exists(game / "DDraw.dll"));
    CHECK(get(game / "div.exe") == "game" && get(game / "savegames/1/data") == "save");
    CHECK(setup::Uninstall(game, pack / "RivellonRenewed.exe", pins).outcome == Outcome::Ok);
    CHECK(!fs::exists(game / "RivellonRenewed.exe"));

    // Files of others: a foreign DDraw.dll stays and the mod comes without dgVoodoo2, a foreign
    // winmm.dll stops the setup; neither is removed later.
    put(game / "DDraw.dll", "other");
    r = setup::Install(options(), pins);
    CHECK(r.outcome == Outcome::Ok && r.dgVoodooSkipped && get(game / "DDraw.dll") == "other");
    put(game / "winmm.dll", "other");
    put(game / "RivellonRenewed.asi", "asi1");
    CHECK(setup::Install(options(), pins).outcome == Outcome::ForeignLoader && get(game / "RivellonRenewed.asi") == "asi1");
    CHECK(setup::Uninstall(game, {}, pins).outcome == Outcome::Ok);
    CHECK(get(game / "winmm.dll") == "other" && get(game / "DDraw.dll") == "other");
    fs::remove(game / "winmm.dll");
    fs::remove(game / "DDraw.dll");

    // A damaged download changes nothing.
    put(pack / "RivellonRenewed/dgvoodoo2/DDraw.dll", "broken");
    r = setup::Install(options(), pins);
    CHECK(r.outcome == Outcome::PackageBroken && r.detail.ends_with(L"DDraw.dll") && !fs::exists(game / "winmm.dll"));
    CHECK(setup::Install({pack, game, "0.05", false}, pins).outcome == Outcome::Ok && !fs::exists(game / "DDraw.dll"));
    put(pack / "winmm.dll", "broken");
    CHECK(setup::Install(options(), pins).outcome == Outcome::PackageBroken);
    put(pack / "winmm.dll", "loader2");
    put(pack / "RivellonRenewed/dgvoodoo2/DDraw.dll", "dd2");

    // The same files as one block of bytes, as the program carries them.
    {
        const setup::Package files(pack);
        const std::string bytes = files.ToBytes();
        const auto view = [](const std::string& s) { return std::span(reinterpret_cast<const std::uint8_t*>(s.data()), s.size()); };
        CHECK(setup::Package::FromBytes(view(bytes)).files == files.files && files.files.size() == 7);
        CHECK(setup::Package::FromBytes(view(bytes.substr(0, bytes.size() - 1))).files.empty());
        CHECK(setup::Package::FromBytes(view("something else")).files.empty());
        setup::Package outside;
        outside.files["../x"] = "x";
        CHECK(setup::Package::FromBytes(view(outside.ToBytes())).files.empty());
        setup::Uninstall(game, {}, pins);
        setup::Package bare = setup::Package::FromBytes(view(bytes));
        bare.files.erase("RivellonRenewed.exe");
        put(root / L"downloads/Setup (1).exe", "program");
        CHECK(setup::Install({bare, game, "0.05", true, root / L"downloads/Setup (1).exe"}, pins).outcome == Outcome::Ok);
        CHECK(get(game / "RivellonRenewed.exe") == "program" && get(game / "RivellonRenewed.asi") == "asi2");
        // Run again from the game folder: the running program is left alone.
        CHECK(setup::Install({bare, game, "0.05", true, game / "RivellonRenewed.exe"}, pins).outcome == Outcome::Ok);
        CHECK(!setup::GameRuns(game));
    }

    // A file that cannot be written (a folder in its place) stops the setup before any change.
    setup::Uninstall(game, {}, pins);
    fs::create_directories(game / "RivellonRenewed.asi.rrnew/x", ec);
    CHECK(setup::Install(options(), pins).outcome == Outcome::CannotWrite && !fs::exists(game / "winmm.dll"));
    fs::remove_all(game / "RivellonRenewed.asi.rrnew", ec);

    // The zip unpacked into the game folder: only dgVoodoo2 and the notes are added.
    fs::copy(pack, game, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
    CHECK(setup::Install({game, game, "0.05", true}, pins).outcome == Outcome::Ok);
    s = setup::Inspect(game, pins);
    CHECK(s.installed && s.dgVoodooOurs && s.version == "0.05");
    // Uninstalled and installed again in the same run: the program still has the files and puts them back.
    {
        const setup::Options again{game, game, "0.05", true};
        setup::Uninstall(game, game / "RivellonRenewed.exe", pins);
        CHECK(!setup::Inspect(game, pins).installed && setup::Install(again, pins).outcome == Outcome::Ok);
        CHECK(setup::Inspect(game, pins).installed && get(game / "RivellonRenewed/fonts/f.ttf") == "font" && get(game / "RivellonRenewed.ini") == get(pack / "RivellonRenewed.ini"));
    }
    fs::remove_all(root, ec);

    CHECK(update::Newer("v0.10", "0.9") && update::Newer("1.0", "0.05") && update::Newer("0.4.1", "0.4"));
    CHECK(!update::Newer("v0.04", "0.04") && !update::Newer("0.03", "0.04") && !update::Newer("", "0.04") && !update::Newer("v1-rc", "0.04"));
    const auto libraries = setup::SteamLibraries("\"libraryfolders\"\n{\n\t\"0\"\n\t{\n\t\t\"path\"\t\t\"C:\\\\Steam\"\n\t}\n\t\"1\"\n\t{\n\t\t\"path\"\t\"D:\\\\Games x\"\n\t}\n}\n");
    CHECK(libraries.size() == 2 && libraries[0] == "C:\\Steam" && libraries[1] == "D:\\Games x");
    CHECK(setup::SteamInstallDir("\"AppState\"\n{\n\t\"installdir\"\t\t\"divine_divinity\"\n}\n") == "divine_divinity");

    // The checksums are those of the PowerShell setup.
    std::string script;
    CHECK(setup::ReadFile(fs::path(DDMOD_SOURCE_DIR) / "setup/setup.ps1", script));
    std::vector<setup::PinnedFile> all = setup::ReleasePins().dgVoodoo;
    all.push_back(setup::ReleasePins().loader);
    for (const setup::PinnedFile& f : all) {
        CHECK(script.find("'" + f.sha256 + "'") != std::string::npos);
        for (const std::string& h : f.earlier) CHECK(script.find("'" + h + "'") != std::string::npos);
    }
}

int main(int argc, char** argv) {
    struct Test {
        const char* name;
        void (*run)();
    };
    constexpr Test kTests[] = {
        {"Sha256", &TestSha256}, {"PatternParse", &TestPatternParse}, {"PatternFind", &TestPatternFind},
        {"Scanner", &TestScanner}, {"Hooks", &TestHooks}, {"FontModeHook", &TestFontModeHook}, {"FogHook", &TestFogHook},
        {"ShadowsHook", &TestShadowsHook}, {"Resolution", &TestResolution}, {"FontModeSignature", &TestFontModeSignature},
        {"Movement", &TestMovement}, {"Sight", &TestSight}, {"CombatSight", &TestCombatSight},
        {"SwapReach", &TestSwapReach}, {"Arrows", &TestArrows}, {"SkillText", &TestSkillText},
        {"LightCircle", &TestLightCircle}, {"InsideFloor", &TestInsideFloor}, {"Minimap", &TestMinimap},
        {"Reveal", &TestReveal}, {"TalkDistance", &TestTalkDistance}, {"ItemSkillFix", &TestItemSkillFix},
        {"SkillSteps", &TestSkillSteps}, {"DeathAnimationFix", &TestDeathAnimationFix},
        {"FrostWeapons", &TestFrostWeapons},
        {"SkillDamage", &TestSkillDamage},
        {"SkillTables", &TestSkillTables}, {"Disguise", &TestDisguise}, {"SkillGameOrder", &TestSkillGameOrder},
        {"SplitFixes", &TestSplitFixes},
        {"PauseDuplicationFix", &TestPauseDuplicationFix}, {"ResurrectFix", &TestResurrectFix},
        {"MovieFix", &TestMovieFix}, {"LoadingMessages", &TestLoadingMessages}, {"MainMenuWatch", &TestMainMenuWatch}, {"PauseLog", &TestPauseLog}, {"GardenKey", &TestGardenKey}, {"KeptItems", &TestKeptItems},
        {"GoldCount", &TestGoldCount}, {"EquipmentClick", &TestEquipmentClick},
        {"HighlightCrash", &TestHighlightCrash},
        {"TempCopyOwner", &TestTempCopyOwner},
        {"LoadWindowPause", &TestLoadWindowPause}, {"StoryEdits", &TestStoryEdits},
        {"StoryDamage1", &TestStoryDamage<0>}, {"StoryDamage2", &TestStoryDamage<1>},
        {"StoryDamage3", &TestStoryDamage<2>}, {"StoryDamage4", &TestStoryDamage<3>},
        {"StoryDamage5", &TestStoryDamage<4>}, {"StoryDamage6", &TestStoryDamage<5>},
        {"StoryLoad", &TestStoryLoad},
        {"RegionFix", &TestRegionFix}, {"LoadFileLeakFix", &TestLoadFileLeakFix}, {"PatrolFix", &TestPatrolFix},
        {"PatchedSavesFix", &TestPatchedSavesFix}, {"DialogEdits", &TestDialogEdits}, {"DialogLoad", &TestDialogLoad},
        {"MovieVolume", &TestMovieVolume}, {"MovieScaler", &TestMovieScaler}, {"MovieScreen", &TestMovieScreen}, {"MovieSignatures", &TestMovieSignatures}, {"StartupLogo", &TestStartupLogo}, {"MissedIntro", &TestMissedIntro}, {"ArrowMask", &TestArrowMask}, {"ShortLabels", &TestShortLabels},
        {"Spacing", &TestSpacing}, {"GlyphTable", &TestGlyphTable}, {"Families", &TestFamilies},
        {"FontColors", &TestFontColors}, {"EditionAndCharset", &TestEditionAndCharset},
        {"TextLanguage", &TestTextLanguage}, {"KeyCombo", &TestKeyCombo}, {"LogRotation", &TestLogRotation},
        {"ConfigPath", &TestConfigPath}, {"IniFile", &TestIniFile}, {"SettingTexts", &TestSettingTexts}, {"Setup", &TestSetup},
        {"LauncherKeys", &TestLauncherKeys}, {"LauncherUi", &TestLauncherUi},
        {"LogArchive", &TestLogArchive}, {"SaveBackup", &TestSaveBackup}, {"SaveBackupLimit", &TestSaveBackupLimit}, {"PixelFormats", &TestPixelFormats},
        {"Blend", &TestBlend}, {"FillAndMask", &TestFillAndMask}, {"GlyphCache", &TestGlyphCache},
        {"GdiGlyphs", &TestGdiGlyphs}, {"FaceGlyphs", &TestFaceGlyphs}, {"TextStyle", &TestTextStyle},
        {"GdiFace", &TestGdiFace}, {"TtFace", &TestTtFace}, {"RasterSetting", &TestRasterSetting},
        {"FntFont", &TestFntFont}, {"FontChain", &TestFontChain}, {"DgVoodooConf", &TestDgVoodooConf},
        {"DisplayScaling", &TestDisplayScaling}, {"OverlayStatus", &TestOverlayStatus},
    };
    unsigned part = 1, parts = 1;
    if (argc > 2 || (argc == 2 && (sscanf_s(argv[1], "%u/%u", &part, &parts) != 2 || part < 1 || part > parts))) {
        std::printf("usage: ddmod_tests [part/parts]\n");
        return 2;
    }
    unsigned index = 0, ran = 0;
    for (const Test& test : kTests) {
        if (index++ % parts != part - 1) continue;
        const ULONGLONG start = GetTickCount64();
        test.run();
        ++ran;
        if (const ULONGLONG took = GetTickCount64() - start; parts > 1 && took >= 500) {
            std::printf("%s: %.1f s\n", test.name, static_cast<double>(took) / 1000);
        }
    }
    std::printf("%u of %zu tests, %d checks, %d failed\n", ran, std::size(kTests), g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
