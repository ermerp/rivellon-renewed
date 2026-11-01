#include "features/sight.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <string>
#include <unordered_set>
#include <utility>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

using HeroSeesAgentFn = int(__thiscall*)(void* viewer, int agentId);
using AgentClickFn = int(__thiscall*)(void* player);
using FightFn = int(__thiscall*)(void* controller);
using ScanFn = void(__thiscall*)(void* viewer);
using DistanceFn = int(__cdecl*)(int x1, int y1, int x2, int y2);

HeroSeesAgentFn g_heroSeesAgent = nullptr;
AgentClickFn g_agentClick = nullptr;
HeroSeesAgentFn g_seesEnemy = nullptr;
FightFn g_fight[std::size(kFightRvas)] = {};
ScanFn g_perceptionScan = nullptr;
DistanceFn g_distance = nullptr;
void* g_scanViewer = nullptr;  // set while an agent's perception scan runs
bool g_probing = false;        // set while the distance detour asks "sees as an enemy"
const int* g_screenWidth = nullptr;
void* g_hero = nullptr;      // learned from the hero -> agent test
int g_combatDepth = 0;       // > 0 while a fight controller runs with the attacker's sight set
bool g_inClick = false;
int g_loggedWidth = -1;
std::unordered_set<int> g_loggedAgents;  // LogLevel=debug: each agent once

std::string Lower(std::string_view text) {
    std::string value(text);
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

template <typename T>
T* Field(void* object, std::size_t offset) {
    return reinterpret_cast<T*>(static_cast<std::uint8_t*>(object) + offset);
}

// An agent's current sight, or nullptr.
int* AgentSight(void* agent) {
    if (!agent) return nullptr;
    void* stats = *Field<void*>(agent, kAgentStatsField);
    return stats ? Field<int>(stats, kStatsSightField) : nullptr;
}

// The hero's current sight, or nullptr while the test's object has no hero.
int* HeroSight(void* viewer) {
    if (!viewer) return nullptr;
    void* hero = *Field<void*>(viewer, kViewerHeroField);
    if (hero) g_hero = hero;
    return AgentSight(hero);
}

int ExtraTilesNow() { return g_screenWidth ? ExtraSightTiles(*g_screenWidth) : 0; }

// See FontInitDetour (fontmode.cpp) for the __fastcall stand-in of __thiscall. The sight is
// raised only for the call; the game reads it once, then measures and checks the line of sight.
int __fastcall HeroSeesAgentDetour(void* viewer, void* /*edx*/, int agentId) {
    const int width = g_screenWidth ? *g_screenWidth : 0;
    const int extra = g_inClick ? 0 : ExtraSightTiles(width);
    if (width != g_loggedWidth) {
        g_loggedWidth = width;
        log::Info("Sight: +{} tiles for the hero at {} px screen width", ExtraSightTiles(width), width);
    }
    int* sight = HeroSight(viewer);
    if (!sight || extra == 0) return g_heroSeesAgent(viewer, agentId);
    // LogLevel=debug: also ask with the original sight and log the agents only the mod shows.
    const int before = log::Enabled(log::Level::Debug) ? g_heroSeesAgent(viewer, agentId) : -1;
    const int original = *sight;
    *sight = original + extra;
    const int result = g_heroSeesAgent(viewer, agentId);
    *sight = original;
    if (before == 0 && result != 0 && g_loggedAgents.insert(agentId).second) {
        log::Debug("Sight: agent {} visible only with the larger sight", agentId);
    }
    return result;
}

// Runs `call` with the observer's sight set for [Sight] Combat and puts the value back.
template <typename Call>
int WithCombatSight(void* observer, bool targetIsHero, Call call) {
    int* sight = AgentSight(observer);
    if (!sight || !g_hero) return call();
    const int original = *sight;
    *sight = CombatSight(original, observer == g_hero, targetIsHero, ExtraTilesNow());
    const int result = call();
    *sight = original;
    return result;
}

int __fastcall SeesEnemyDetour(void* viewer, void* /*edx*/, int agentId) {
    // Inside a fight controller the attacker's sight is already set.
    if (g_combatDepth > 0 || !viewer || !g_hero) return g_seesEnemy(viewer, agentId);
    const bool targetIsHero = agentId == *Field<std::uint16_t>(g_hero, kAgentIdField);
    return WithCombatSight(*Field<void*>(viewer, kViewerHeroField), targetIsHero,
                           [&] { return g_seesEnemy(viewer, agentId); });
}

template <std::size_t N>
int __fastcall FightDetour(void* controller, void* /*edx*/) {
    void* attacker = *Field<void*>(controller, kFightAttackerField);
    void* record = *Field<void*>(controller, kFightTargetRecordField);
    void* target = record ? *Field<void*>(record, kTargetRecordAgentField) : nullptr;
    ++g_combatDepth;
    const int result = WithCombatSight(attacker, target && target == g_hero, [&] { return g_fight[N](controller); });
    --g_combatDepth;
    return result;
}

void __fastcall PerceptionScanDetour(void* viewer, void* /*edx*/) {
    void* outer = g_scanViewer;
    g_scanViewer = viewer;
    g_perceptionScan(viewer);
    g_scanViewer = outer;
}

int __cdecl DistanceDetour(int x1, int y1, int x2, int y2) {
    const int distance = g_distance(x1, y1, x2, y2);
    if (!g_scanViewer || g_probing || !g_hero) return distance;
    if (x2 != *Field<int>(g_hero, kAgentX) + *Field<int>(g_hero, kAgentDx) ||
        y2 != *Field<int>(g_hero, kAgentY) + *Field<int>(g_hero, kAgentDy)) {
        return distance;
    }
    void* observer = *Field<void*>(g_scanViewer, kViewerHeroField);
    int* sight = observer && observer != g_hero ? AgentSight(observer) : nullptr;
    if (!sight || *sight <= 0) return distance;
    const int original = *sight;
    const int scaled = CombatSight(original, false, true, ExtraTilesNow());
    if (scaled <= original || distance > scaled * kTileSize) return distance;
    // Enemy with a free line of sight at the scaled range? The game's own test answers both.
    g_probing = true;
    *sight = scaled;
    const int enemy = g_seesEnemy(g_scanViewer, *Field<std::uint16_t>(g_hero, kAgentIdField));
    *sight = original;
    g_probing = false;
    return enemy ? distance * original / scaled : distance;
}

template <std::size_t... N>
constexpr std::array<void*, sizeof...(N)> FightDetours(std::index_sequence<N...>) {
    return {reinterpret_cast<void*>(&FightDetour<N>)...};
}

int __fastcall AgentClickDetour(void* player, void* /*edx*/) {
    g_inClick = true;
    const int result = g_agentClick(player);
    g_inClick = false;
    return result;
}

}  // namespace

SightRange ParseSightRange(std::string_view text, bool& valid) {
    const std::string value = Lower(text);
    valid = true;
    if (value == "screen") return SightRange::Screen;
    if (value == "original") return SightRange::Original;
    valid = false;
    return SightRange::Screen;
}

SightCombat ParseSightCombat(std::string_view text, bool& valid) {
    const std::string value = Lower(text);
    valid = true;
    if (value == "screen") return SightCombat::Screen;
    if (value == "original") return SightCombat::Original;
    valid = false;
    return SightCombat::Screen;
}

SightClicks ParseSightClicks(std::string_view text, bool& valid) {
    const std::string value = Lower(text);
    valid = true;
    if (value == "follow") return SightClicks::Follow;
    if (value == "original") return SightClicks::Original;
    valid = false;
    return SightClicks::Follow;
}

int ExtraSightTiles(int screenWidth) {
    const int extraPixels = (screenWidth - kOriginalScreenWidth) / 2;
    return extraPixels > 0 ? (extraPixels + kTileSize - 1) / kTileSize + kEdgeMarginTiles : 0;
}

int CombatSight(int sight, bool observerIsHero, bool targetIsHero, int extraTiles) {
    if (extraTiles <= 0) return sight;
    if (observerIsHero) return sight + extraTiles;
    if (!targetIsHero) return sight;
    const int scaled = kOriginalHeroSight + extraTiles;
    return (sight * scaled + kOriginalHeroSight / 2) / kOriginalHeroSight;
}

bool InstallCombatSightAt(void* seesEnemy, void* const* fight, std::size_t fightCount, void* perceptionScan,
                          void* distance) {
    if (fightCount != std::size(g_fight)) return false;
    if (!hooks::CreateRaw("SeesEnemy", seesEnemy, reinterpret_cast<void*>(&SeesEnemyDetour),
                          reinterpret_cast<void**>(&g_seesEnemy)) ||
        !hooks::Enable("SeesEnemy")) {
        return false;
    }
    static constexpr const char* kNames[] = {"Fight0", "Fight1", "Fight2", "Fight3"};
    const auto detours = FightDetours(std::make_index_sequence<std::size(kFightRvas)>{});
    for (std::size_t i = 0; i < fightCount; ++i) {
        if (!hooks::CreateRaw(kNames[i], fight[i], detours[i], reinterpret_cast<void**>(&g_fight[i])) ||
            !hooks::Enable(kNames[i])) {
            return false;
        }
    }
    if (!perceptionScan || !distance) return true;
    g_scanViewer = nullptr;
    g_probing = false;
    return hooks::CreateRaw("PerceptionScan", perceptionScan, reinterpret_cast<void*>(&PerceptionScanDetour),
                            reinterpret_cast<void**>(&g_perceptionScan)) &&
           hooks::CreateRaw("Distance", distance, reinterpret_cast<void*>(&DistanceDetour),
                            reinterpret_cast<void**>(&g_distance)) &&
           hooks::Enable("PerceptionScan") && hooks::Enable("Distance");
}

bool InstallSightAt(void* heroSeesAgent, void* agentClick, const int* screenWidth, SightClicks clicks) {
    g_screenWidth = screenWidth;
    g_hero = nullptr;
    g_combatDepth = 0;
    g_inClick = false;
    g_loggedWidth = -1;
    if (!hooks::CreateRaw("HeroSeesAgent", heroSeesAgent, reinterpret_cast<void*>(&HeroSeesAgentDetour),
                          reinterpret_cast<void**>(&g_heroSeesAgent)) ||
        !hooks::Enable("HeroSeesAgent")) {
        return false;
    }
    if (clicks == SightClicks::Follow) return true;
    return hooks::CreateRaw("AgentClick", agentClick, reinterpret_cast<void*>(&AgentClickDetour),
                            reinterpret_cast<void**>(&g_agentClick)) &&
           hooks::Enable("AgentClick");
}

bool InstallSight() {
    const std::string rangeText = config::GetString("Sight", "Range", "screen");
    bool valid = true;
    const SightRange range = ParseSightRange(rangeText, valid);
    if (!valid) log::Warn("[Sight] Range=\"{}\" is not screen or original - using screen", rangeText);
    if (range == SightRange::Original) {
        log::Info("Sight: original ([Sight] Range=original)");
        return false;
    }
    const std::string clicksText = config::GetString("Sight", "Clicks", "follow");
    const SightClicks clicks = ParseSightClicks(clicksText, valid);
    if (!valid) log::Warn("[Sight] Clicks=\"{}\" is not follow or original - using follow", clicksText);

    const std::uintptr_t test = game::Resolve({"HeroSeesAgent", kHeroSeesAgentPattern, 0, kHeroSeesAgentRva});
    const std::uintptr_t circle = game::Resolve({"ScreenWidth", kScreenWidthPattern, 0, kScreenWidthRva});
    const std::uintptr_t click =
        clicks == SightClicks::Original ? game::Resolve({"AgentClick", kAgentClickPattern, 0, kAgentClickRva}) : 0;
    if (!test || !circle || (clicks == SightClicks::Original && !click)) {
        log::Warn("Sight: game code not found - sight as in the original");
        return false;
    }
    std::uintptr_t width = 0;
    std::memcpy(&width, reinterpret_cast<const void*>(circle + kScreenWidthOperandOffset), sizeof(width));
    if (!InstallSightAt(reinterpret_cast<void*>(test), reinterpret_cast<void*>(click),
                        reinterpret_cast<const int*>(width), clicks)) {
        return false;
    }
    log::Info("Sight: the hero sees to the screen's edge ([Sight] Range=screen, Clicks={})",
              clicks == SightClicks::Follow ? "follow" : "original");

    const std::string combatText = config::GetString("Sight", "Combat", "screen");
    const SightCombat combat = ParseSightCombat(combatText, valid);
    if (!valid) log::Warn("[Sight] Combat=\"{}\" is not screen or original - using screen", combatText);
    if (combat == SightCombat::Original) {
        log::Info("Sight: combat ranges as in the original ([Sight] Combat=original)");
        return true;
    }
    const std::uintptr_t seesEnemy = game::Resolve({"SeesEnemy", kSeesEnemyPattern, 0, kSeesEnemyRva});
    void* fight[std::size(kFightRvas)] = {};
    bool found = seesEnemy != 0;
    for (std::size_t i = 0; i < std::size(kFightRvas); ++i) {
        fight[i] = reinterpret_cast<void*>(game::Resolve({"Fight", kFightPatterns[i], 0, kFightRvas[i]}));
        found = found && fight[i];
    }
    const std::uintptr_t scan = game::Resolve({"PerceptionScan", kPerceptionScanPattern, 0, kPerceptionScanRva});
    const std::uintptr_t distance = game::Resolve({"Distance", kDistancePattern, 0, kDistanceRva});
    found = found && scan && distance;
    if (!found || !InstallCombatSightAt(reinterpret_cast<void*>(seesEnemy), fight, std::size(fight),
                                        reinterpret_cast<void*>(scan), reinterpret_cast<void*>(distance))) {
        log::Warn("Sight: fight code not found - combat ranges as in the original");
        return true;
    }
    log::Info("Sight: the hero's bow reaches what he sees, enemies watching him see as far ([Sight] Combat=screen)");
    return true;
}

}  // namespace ddmod::features
