#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace ddmod::features {

// Fixes of faults in the game's story rules (docs/re/story-fixes.md). The rules stand in story.000,
// in the installed game and in every save. When the game loads one, the mod hands it a corrected
// temporary copy; the file itself is never changed. Each fix has its own switch in [Fixes]. Rules are
// found by what they say, and a rule that looks different from what is expected stays as it is.

enum StoryFix : unsigned {
    kStoryDemonOfLies = 1u << 0,     // the end of the game, whoever kills the demon
    kStoryBrokenWheel = 1u << 1,     // Pedro's scene only with the clue his dialog needs
    kStoryWeather = 1u << 2,         // the talking tree's storm ends with the tree
    kStoryTownCrier = 1u << 3,       // the scene in Glenborus plays once
    kStoryRalphCamera = 1u << 4,     // the camera returns to the hero
    kStoryMerchantsGuild = 1u << 5,  // joining for gold works, and is paid once
    kStoryZombieJake = 1u << 6,      // the scene in the cellar does not stay open, so saving works
    kStoryJoram = 1u << 7,           // Joram is protected like other persons of the story
    kStoryTipsixKey = 1u << 8,       // the key exists even if Tipsix is exposed or dead too early
    kStoryElrathKey = 1u << 9,       // the key to Dr. Elrath's house is found only when it is needed
    kStoryRobBottle = 1u << 10,      // the bottle of Rob's second test does not vanish when used
    kStoryVictor = 1u << 11,         // Victor and Antoinette are gone after they have walked away
    kStoryGarthTrade = 1u << 12,     // Garth trades on his own terms (off by default)
};
inline constexpr unsigned kAllStoryFixes = (1u << 13) - 1;

struct StoryResult {
    std::vector<std::uint8_t> data;  // the corrected story; empty if there is nothing to change
    unsigned applied = 0;
    unsigned present = 0;  // the rule is right already (Larian's patch 1.34, or a save of this mod)
    unsigned unknown = 0;  // the rule looks different from what is expected: left alone
    bool readable = false;
};

// Corrects a story file in memory. The result has been read again and every fix found in it.
StoryResult FixStory(std::span<const std::uint8_t> story, unsigned wanted);

// COsiris::Load (__thiscall, path; returns success) in OsirisDLL.dll. Every story file the game loads
// goes through it: a new game, a save, and both files when an older save is brought up to date.
inline constexpr const char* kStoryLoadExport = "?Load@COsiris@@QAE_NPBD@Z";

// Hooks the function. hooks::Init must have succeeded. Exposed for the unit tests.
bool InstallStoryFixesAt(void* load, unsigned wanted);

// Applies the [Fixes] Story* switches (on by default except Garth's trade).
bool InstallStoryFixes();

}  // namespace ddmod::features
