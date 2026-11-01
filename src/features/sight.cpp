#include "features/sight.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>
#include <unordered_set>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

using HeroSeesAgentFn = int(__thiscall*)(void* viewer, int agentId);
using AgentClickFn = int(__thiscall*)(void* player);

HeroSeesAgentFn g_heroSeesAgent = nullptr;
AgentClickFn g_agentClick = nullptr;
const int* g_screenWidth = nullptr;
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

// The hero's current sight, or nullptr while the test's object has no hero.
int* HeroSight(void* viewer) {
    if (!viewer) return nullptr;
    void* hero = *Field<void*>(viewer, kViewerHeroField);
    if (!hero) return nullptr;
    void* stats = *Field<void*>(hero, kAgentStatsField);
    return stats ? Field<int>(stats, kStatsSightField) : nullptr;
}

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
    }    return result;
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

bool InstallSightAt(void* heroSeesAgent, void* agentClick, const int* screenWidth, SightClicks clicks) {
    g_screenWidth = screenWidth;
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
    return true;
}

}  // namespace ddmod::features
