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
    kStoryBrokenWheel = 1u << 0,     // Pedro's scene only with the clue his dialog needs
    kStoryWeather = 1u << 1,         // the talking tree's storm ends with the tree
    kStoryTownCrier = 1u << 2,       // the scene in Glenborus plays once
    kStoryRalphCamera = 1u << 3,     // the camera returns to the hero
    kStoryMerchantsGuild = 1u << 4,  // joining for gold works, and is paid once
    kStoryZombieJake = 1u << 5,      // the scene in the cellar does not stay open, so saving works
    kStoryJoram = 1u << 6,           // Joram is protected like other persons of the story
    kStoryTipsixKey = 1u << 7,       // the key exists even if Tipsix is exposed or dead too early
    kStoryElrathKey = 1u << 8,       // the key to Dr. Elrath's house is found only when it is needed
    kStoryRobBottle = 1u << 9,       // the bottle of Rob's second test does not vanish when used
    kStoryVictor = 1u << 10,         // Victor and Antoinette leave when they have walked away, not before
    kStoryGarthTrade = 1u << 11,     // Garth trades on his own terms
    kStorySlasher = 1u << 12,        // Smiruk's scene ends when the hero attacks the orcs
    kStoryCorinnaWine = 1u << 13,    // Corinna tastes the wine she was given
    kStoryVampire = 1u << 14,        // nobody dies before the scene in the vampire's cave is over
    kStoryMarkham = 1u << 15,        // Sir Markham waits with his talk for the end of the scene
    kStoryBridgeTrolls = 1u << 16,   // the fight at the bridge waits until the hero sees the trolls
    kStoryFinnigan = 1u << 17,       // Finnigan's lock picks stay visible when they are dropped
    kStoryHolyWeapons = 1u << 18,    // the statue takes the holy weapons also after a tomb was opened
    kStoryCybuGuards = 1u << 19,     // the scene with Cybu ends also if a guard of Ralph's has died
    kStoryNemrisStatue = 1u << 20,   // a hero who breaks off the riddles can be attacked again
    kStoryTalkingTree = 1u << 21,    // the branch and the herb appear at the dead tree as well
    kStoryBeesGarden = 1u << 22,     // Lysandra or Ragon comes, whoever killed the other; the scene plays once; no key lost by closing
    kStoryWineMerchant = 1u << 23,   // the wine for Corinna survives the arrest of the merchant
    kStoryRalphRoom = 1u << 24,      // Commander Ralph does not stay locked in his private room
    kStoryMitoxPoison = 1u << 25,    // Captain Mitox gives the poison for the well again if it is lost
    kStoryPedroNote = 1u << 26,      // Pedro has his note also if he is killed before any talk
    kStorySceneDeaths = 1u << 27,    // four scenes no longer wait for a person who is dead
    kStorySceneTalks = 1u << 28,     // two talks inside a scene cannot be closed before the line that ends it
    kStoryVarlatRing = 1u << 29,     // Varlat does not leave with his gift because his talk was closed
    kStoryCellarGuard = 1u << 30,    // the dead guard above the castle's prison does not send the hero away
};
inline constexpr unsigned kAllStoryFixes = (1u << 31) - 1;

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

// Applies the [Fixes] Story* switches (all on by default).
bool InstallStoryFixes();

}  // namespace ddmod::features
