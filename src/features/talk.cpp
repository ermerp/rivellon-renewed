#include "features/talk.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstring>

#include <windows.h>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "features/movement.h"
#include "features/sight.h"
#include "game/exe.h"
#include "input/input.h"

namespace ddmod::features {
namespace {

using TalkRequestFn = void(__cdecl*)(int heroId, int personId);
using PlayerFrameFn = void(__thiscall*)(void* player, int unused);
using ClickMoveFn = void(__thiscall*)(void* selection, int x, int y);
using FreeSpotFn = int(__thiscall*)(void* map, int* x, int* y, int a, int refX, int refY, int b);

TalkRequestFn g_talkRequest = nullptr;
PlayerFrameFn g_playerFrame = nullptr;
ClickMoveFn g_clickMove = nullptr;
FreeSpotFn g_freeSpot = nullptr;
void* const* g_agentTable = nullptr;
void* const* g_map = nullptr;
int g_tiles = kDefaultTalkTiles;
void* g_player = nullptr;  // learned from the frame

// The request held back while the hero runs (game thread only).
struct Pending {
    bool active = false;
    int hero = -1;
    int person = -1;
    bool run = false;
    unsigned start = 0;
    unsigned moved = 0;  // time of the last move, 0 = none yet
    unsigned still = 0;  // since when the hero stands without arriving, 0 = he walks
    int aimX = 0;
    int aimY = 0;
    int moves = 0;
};
Pending g_pending;

template <typename T>
T* Field(void* object, std::size_t offset) {
    return reinterpret_cast<T*>(static_cast<std::uint8_t*>(object) + offset);
}

std::string Lower(std::string_view text) {
    std::string value(text);
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

void* AgentById(int id) {
    void* table = g_agentTable ? *g_agentTable : nullptr;
    if (!table || id < 0 || id >= *Field<int>(table, kAgentCountField)) return nullptr;
    void** agents = *Field<void**>(table, kAgentListField);
    return agents ? agents[id] : nullptr;
}

int PositionX(void* agent) { return *Field<int>(agent, kAgentX) + *Field<int>(agent, kAgentDx); }
int PositionY(void* agent) { return *Field<int>(agent, kAgentY) + *Field<int>(agent, kAgentDy); }

int Distance(void* from, void* to) {
    const double dx = PositionX(to) - PositionX(from);
    const double dy = PositionY(to) - PositionY(from);
    return static_cast<int>(std::lround(std::hypot(dx, dy)));
}

// Sends the hero (the whole selection, as a click does) to a free spot next to the person.
bool MoveTo(void* hero, void* person, unsigned now) {
    void* selection = g_player ? *Field<void*>(g_player, kPlayerSelectionField) : nullptr;
    void* map = g_map ? *g_map : nullptr;
    if (!selection || !map) return false;
    int x = PositionX(person);
    int y = PositionY(person);
    g_pending.aimX = x;
    g_pending.aimY = y;
    if (!g_freeSpot(map, &x, &y, 3, PositionX(hero), PositionY(hero), 2)) return false;
    SetForcedRun(g_pending.run);
    g_clickMove(selection, x, y);
    SetForcedRun(false);
    g_pending.moved = now;
    g_pending.still = 0;
    ++g_pending.moves;
    return true;
}

void Drop(const char* why) {
    if (!g_pending.active) return;
    log::Debug("Talk: request for agent {} dropped ({})", g_pending.person, why);
    g_pending.active = false;
}

void Update(unsigned now) {
    void* hero = AgentById(g_pending.hero);
    void* person = AgentById(g_pending.person);
    if (!hero || !person) return Drop("agent gone");
    const int distance = Distance(hero, person);
    if (!NeedsApproach(distance, g_tiles)) {
        g_pending.active = false;
        // The click handler's own condition, checked again now that the hero has arrived.
        if (*Field<int>(person, kAgentBusyField) != -1) {
            log::Debug("Talk: agent {} reached at {} px but busy", g_pending.person, distance);
            return;
        }
        log::Debug("Talk: agent {} reached at {} px - talking", g_pending.person, distance);
        g_talkRequest(g_pending.hero, g_pending.person);
        return;
    }
    if (now - g_pending.start > kTalkGiveUpMs) return Drop("not reached in time");
    const bool walking = *Field<int>(hero, kAgentMoveSteps) > 0;
    if (walking) {
        g_pending.still = 0;
    } else if (g_pending.still == 0) {
        g_pending.still = now;
    }
    const bool stuck = g_pending.moved != 0 && g_pending.still != 0 && now - g_pending.still > kTalkStuckMs;
    const bool personMoved = g_pending.moved != 0 && now - g_pending.moved > kTalkFollowMs &&
                             std::hypot(PositionX(person) - g_pending.aimX, PositionY(person) - g_pending.aimY) >
                                 kTalkFollowPixels;
    if (g_pending.moved != 0 && !stuck && !personMoved) return;
    if (stuck && g_pending.moves >= kTalkRetries) return Drop("the hero cannot get there");
    if (!MoveTo(hero, person, now)) return Drop("no way there");
}

void __cdecl TalkRequestDetour(int heroId, int personId) {
    void* hero = AgentById(heroId);
    void* person = AgentById(personId);
    const int distance = hero && person ? Distance(hero, person) : 0;
    if (!g_player || !hero || !person || !NeedsApproach(distance, g_tiles)) {
        g_pending.active = false;
        g_talkRequest(heroId, personId);
        return;
    }
    if (g_pending.active && g_pending.person == personId) return;  // press and release of one click
    const bool run = RunsToTalk(distance, g_tiles);
    log::Debug("Talk: agent {} is {} px away - the hero {} there first", personId, distance, run ? "runs" : "walks");
    g_pending = Pending{true, heroId, personId, run, GetTickCount()};
}

void __fastcall PlayerFrameDetour(void* player, void* /*edx*/, int unused) {
    g_player = player;
    if (g_pending.active) Update(GetTickCount());
    g_playerFrame(player, unused);
}

}  // namespace

std::optional<int> ParseTalkDistance(std::string_view text, bool& valid) {
    valid = true;
    const std::string value = Lower(text);
    if (value == "original") return std::nullopt;
    int tiles = 0;
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), tiles);
    if (error == std::errc() && end == value.data() + value.size() && !value.empty()) {
        return std::clamp(tiles, 1, kMaxTalkTiles);
    }
    valid = false;
    return kDefaultTalkTiles;
}

std::string TalkDistanceText(std::optional<int> tiles) { return tiles ? std::to_string(*tiles) : "original"; }

bool NeedsApproach(int distance, int tiles) { return distance > tiles * kTileSize; }

bool RunsToTalk(int distance, int tiles) { return distance > (tiles + kTalkWalkTiles) * kTileSize; }

bool InstallTalkDistanceAt(void* talkRequest, void* playerFrame, void* clickMove, void* freeSpot,
                           void* const* agentTable, void* const* map, int tiles) {
    g_clickMove = reinterpret_cast<ClickMoveFn>(clickMove);
    g_freeSpot = reinterpret_cast<FreeSpotFn>(freeSpot);
    g_agentTable = agentTable;
    g_map = map;
    g_tiles = tiles;
    g_player = nullptr;
    g_pending = Pending{};
    return hooks::CreateRaw("TalkRequest", talkRequest, reinterpret_cast<void*>(&TalkRequestDetour),
                            reinterpret_cast<void**>(&g_talkRequest)) &&
           hooks::CreateRaw("PlayerFrame", playerFrame, reinterpret_cast<void*>(&PlayerFrameDetour),
                            reinterpret_cast<void**>(&g_playerFrame)) &&
           hooks::EnableGroup({"TalkRequest", "PlayerFrame"});
}

void OnTalkButtonDown(unsigned /*timeMs*/, int /*x*/, int /*y*/) { Drop("new click"); }

bool InstallTalkDistance() {
    const std::string text = config::GetString("Sight", "TalkDistance", std::to_string(kDefaultTalkTiles).c_str());
    bool valid = true;
    const std::optional<int> tiles = ParseTalkDistance(text, valid);
    if (!valid) log::Warn("[Sight] TalkDistance=\"{}\" is not a number of tiles or original - using {}", text, kDefaultTalkTiles);
    if (!tiles) {
        log::Info("Talk: from any distance a click reaches, as in the original ([Sight] TalkDistance=original)");
        return false;
    }
    const std::uintptr_t request = game::Resolve({"TalkRequest", kTalkRequestPattern, 0, kTalkRequestRva});
    const std::uintptr_t frame = game::Resolve({"PlayerFrame", kPlayerFramePattern, 0, kPlayerFrameRva});
    const std::uintptr_t move = game::Resolve({"ClickMove", kClickMovePattern, 0, kClickMoveRva});
    const std::uintptr_t spot = game::Resolve({"FreeSpot", kFreeSpotPattern, 0, kFreeSpotRva});
    if (!request || !frame || !move || !spot || !InstallForcedRun()) {
        log::Warn("Talk: game code not found - talking as in the original");
        return false;
    }
    std::uintptr_t table = 0, map = 0;
    std::memcpy(&table, reinterpret_cast<const void*>(move + kClickMoveAgentTableOperandOffset), sizeof(table));
    std::memcpy(&map, reinterpret_cast<const void*>(move + kClickMoveMapOperandOffset), sizeof(map));
    if (!InstallTalkDistanceAt(reinterpret_cast<void*>(request), reinterpret_cast<void*>(frame),
                               reinterpret_cast<void*>(move), reinterpret_cast<void*>(spot),
                               reinterpret_cast<void* const*>(table), reinterpret_cast<void* const*>(map), *tiles)) {
        return false;
    }
    input::AddLeftButtonObserver(&OnTalkButtonDown);
    log::Info("Talk: the hero goes up to persons farther than {} tiles before talking ([Sight] TalkDistance={})",
              *tiles, *tiles);
    return true;
}

}  // namespace ddmod::features
