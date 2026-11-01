#include "features/minimap.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "features/sight.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

using MinimapAgentsFn = void(__thiscall*)(void* minimap, void* surface, int x, int y, int* depth);
using PartyGetterFn = void*(__thiscall*)(void* party, int index);

MinimapAgentsFn g_minimapAgents = nullptr;
void* const* g_player = nullptr;
PartyGetterFn g_partyGetter = nullptr;
const int* g_screenWidth = nullptr;
int g_loggedExtra = -1;

std::string Lower(std::string_view text) {
    std::string value(text);
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

template <typename T>
T* Field(void* object, std::size_t offset) {
    return reinterpret_cast<T*>(static_cast<std::uint8_t*>(object) + offset);
}

// The hero's current sight, got the way the marker pass gets it, or nullptr.
int* HeroSight(void* minimap) {
    for (const std::size_t field : kMinimapMarkerFields) {
        if (*Field<int>(minimap, field) == -1) return nullptr;
    }
    void* player = *g_player;
    if (!player) return nullptr;
    void* party = *Field<void*>(player, kPlayerPartyField);
    if (!party) return nullptr;
    void* hero = g_partyGetter(party, 0);
    if (!hero) return nullptr;
    void* stats = *Field<void*>(hero, kAgentStatsField);
    return stats ? Field<int>(stats, kStatsSightField) : nullptr;
}

// See FontInitDetour (fontmode.cpp) for the __fastcall stand-in of __thiscall. The pass reads the
// sight once at its start, so the raised value never outlives the call.
void __fastcall MinimapAgentsDetour(void* minimap, void* /*edx*/, void* surface, int x, int y, int* depth) {
    const int extra = ExtraSightTiles(*g_screenWidth);
    int* sight = extra > 0 ? HeroSight(minimap) : nullptr;
    if (!sight) {
        g_minimapAgents(minimap, surface, x, y, depth);
        return;
    }
    if (extra != g_loggedExtra) {
        g_loggedExtra = extra;
        log::Debug("Minimap: +{} tiles for the persons it shows", extra);
    }
    const int original = *sight;
    *sight = original + extra;
    g_minimapAgents(minimap, surface, x, y, depth);
    *sight = original;
}

}  // namespace

SightMinimap ParseSightMinimap(std::string_view text, bool& valid) {
    const std::string value = Lower(text);
    valid = true;
    if (value == "screen") return SightMinimap::Screen;
    if (value == "original") return SightMinimap::Original;
    valid = false;
    return SightMinimap::Screen;
}

bool InstallMinimapAt(void* minimapAgents, void* const* player, void* partyGetter, const int* screenWidth) {
    g_player = player;
    g_partyGetter = reinterpret_cast<PartyGetterFn>(partyGetter);
    g_screenWidth = screenWidth;
    g_loggedExtra = -1;
    return hooks::CreateRaw("MinimapAgents", minimapAgents, reinterpret_cast<void*>(&MinimapAgentsDetour),
                            reinterpret_cast<void**>(&g_minimapAgents)) &&
           hooks::Enable("MinimapAgents");
}

bool InstallMinimap() {
    bool valid = true;
    if (ParseSightRange(config::GetString("Sight", "Range", "screen"), valid) == SightRange::Original) return false;
    const std::string text = config::GetString("Sight", "Minimap", "screen");
    const SightMinimap mode = ParseSightMinimap(text, valid);
    if (!valid) log::Warn("[Sight] Minimap=\"{}\" is not screen or original - using screen", text);
    if (mode == SightMinimap::Original) {
        log::Info("Minimap: persons as in the original ([Sight] Minimap=original)");
        return false;
    }
    const std::uintptr_t agents = game::Resolve({"MinimapAgents", kMinimapAgentsPattern, 0, kMinimapAgentsRva});
    const std::uintptr_t circle = game::Resolve({"ScreenWidth", kScreenWidthPattern, 0, kScreenWidthRva});
    if (!agents || !circle) {
        log::Warn("Minimap: game code not found - persons as in the original");
        return false;
    }
    std::uintptr_t player = 0, width = 0;
    std::int32_t rel = 0;
    std::memcpy(&player, reinterpret_cast<const void*>(agents + kMinimapPlayerOperandOffset), sizeof(player));
    std::memcpy(&rel, reinterpret_cast<const void*>(agents + kMinimapPartyGetterCallOffset), sizeof(rel));
    std::memcpy(&width, reinterpret_cast<const void*>(circle + kScreenWidthOperandOffset), sizeof(width));
    const std::uintptr_t getter = agents + kMinimapPartyGetterCallOffset + 4 + rel;
    if (!InstallMinimapAt(reinterpret_cast<void*>(agents), reinterpret_cast<void* const*>(player),
                          reinterpret_cast<void*>(getter), reinterpret_cast<const int*>(width))) {
        return false;
    }
    log::Info("Minimap: shows the persons the hero sees on screen ([Sight] Minimap=screen)");
    return true;
}

}  // namespace ddmod::features
