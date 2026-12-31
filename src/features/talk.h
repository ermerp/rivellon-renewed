#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace ddmod::features {

// Talk distance (docs/re/visibility.md, "Clicks on persons and talking"). A click on a friendly
// person turns the hero to it and queues the story event "the hero wants to talk" (hero id, person
// id); the story script opens the dialog. The game never walks the hero there - only the sight
// test on clicks kept the distance short, so with the larger sight (Range=screen, Clicks=follow)
// he talks across the screen. [Sight] TalkDistance holds the event back while the person is
// farther away: the hero goes there with the click move (pathfinding to a free spot next to the
// person, followed while it walks) - running from afar, walking when he starts at most
// kTalkWalkTiles beyond the distance (unless the game's always-run is on) - and once he is within
// the distance the event goes to the game unchanged. A new press of the left button or 20 s
// without arriving drops it.

// The event queue call (__cdecl; hero id, person id), called only by the agent click handler.
inline constexpr std::string_view kTalkRequestPattern =
    "56 68 CE 01 00 00 68 ?? ?? ?? ?? 6A 0C E8 ?? ?? ?? ?? 83 C4 0C 85 C0 74 0B C7 40 08 00 00 00 00 8B F0 EB 02 "
    "33 F6 0F B7";
// RVA of the match in the verified 1.0062A build (fallback only, rule 8).
inline constexpr std::uint32_t kTalkRequestRva = 0x10DA50;

// The click move (__thiscall on the player's selection, world x, world y): sends every selected
// party member there with pathfinding, running if the always-run getter says so. Its code loads
// the agent table global (operand at kClickMoveAgentTableOperandOffset) and the map global
// (kClickMoveMapOperandOffset).
inline constexpr std::string_view kClickMovePattern =
    "8B 41 04 83 EC 0C 53 8B 19 85 C0 0F 84 ?? ?? ?? ?? 55 56 57 48 F6 43 04 02 89 44 24 18 0F 84 ?? ?? ?? ?? 8B 0D "
    "?? ?? ?? ?? 8B 51 0C 8B 03 8B 34 82 83 A6 20 02 00 00 FB 8B CE E8 ?? ?? ?? ?? 8B 6E 1C 03 6E 04 83 C8 FF 89 86 "
    "C8 03 00 00 89 86 C4 03 00 00 89 86 C0 03 00 00 89 6C 24 14 8B 7E 20 03 7E 08 8B C7 99 83 E2 1F 03 C2 8B C8 8D "
    "04 2F 99 83 E2 1F C1 F9 05 03 C2 C1 E1 0A C1 F8 05 03 C1 8B 0D ?? ?? ?? ??";
inline constexpr std::uint32_t kClickMoveRva = 0x1173E0;
inline constexpr std::size_t kClickMoveAgentTableOperandOffset = 0x25;
inline constexpr std::size_t kClickMoveMapOperandOffset = 0x84;

// The free spot search the click uses before it moves (__thiscall on the map; x in/out, y in/out,
// 3, reference x, reference y, 2 - the values the click passes; returns non-zero if it found one).
inline constexpr std::string_view kFreeSpotPattern =
    "83 EC 34 8B 44 24 38 53 8B 18 55 56 57 8B F9 8B 4C 24 4C 8B 09 8D 04 19 99 83 E2 1F 03 C2";
inline constexpr std::uint32_t kFreeSpotRva = 0x16F110;

// The player's mouse handler, called every frame (__thiscall on the player; one argument, which it never reads but
// removes from the stack).
inline constexpr std::string_view kPlayerFramePattern =
    "51 53 56 8B F1 8B 06 8B 48 20 89 8E 1C 05 00 00 8B 48 24 8B 9E 1C 05 00 00 89 8E 20 05 00 00 8B 00 8B 50 08";
inline constexpr std::uint32_t kPlayerFrameRva = 0xA8A50;

// The player's selection (the click move's object) and an agent's "busy" field: the click handler
// queues the event only while it is -1.
inline constexpr std::size_t kPlayerSelectionField = 0x4B4;
inline constexpr std::size_t kAgentBusyField = 0x1B0;

inline constexpr int kDefaultTalkTiles = 3;
// Starting at most this many tiles beyond the talk distance the hero walks, farther he runs.
inline constexpr int kTalkWalkTiles = 2;
inline constexpr int kMaxTalkTiles = 20;
// The hero follows a walking person: a new move when it is this far from the last aim point.
inline constexpr int kTalkFollowPixels = 32;
inline constexpr unsigned kTalkFollowMs = 500;
// A new move when the hero stands still this long without arriving; the request is dropped
// after kTalkRetries such moves or kTalkGiveUpMs.
inline constexpr unsigned kTalkStuckMs = 600;
inline constexpr int kTalkRetries = 3;
inline constexpr unsigned kTalkGiveUpMs = 20000;

// [Sight] TalkDistance: tiles (1 to kMaxTalkTiles) or "original" (nullopt: talk at any distance the
// click allows). Invalid text gives the default and `valid` = false.
std::optional<int> ParseTalkDistance(std::string_view text, bool& valid);
std::string TalkDistanceText(std::optional<int> tiles);

// Whether the hero must go up to a person `distance` world units away first, and whether he runs.
bool NeedsApproach(int distance, int tiles);
bool RunsToTalk(int distance, int tiles);

// Hooks the event call at `talkRequest` and the player's frame at `playerFrame`; the others are
// called. hooks::Init must have succeeded. Exposed for the unit tests.
bool InstallTalkDistanceAt(void* talkRequest, void* playerFrame, void* clickMove, void* freeSpot,
                           void* const* agentTable, void* const* map, int tiles);

// Drops a pending request (the input hook calls it for every press of the left button).
void OnTalkButtonDown(unsigned timeMs, int x, int y);

// Applies [Sight] TalkDistance; call after hooks::Init and game::IdentifyExe.
bool InstallTalkDistance();

}  // namespace ddmod::features
