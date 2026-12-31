#include "features/shadows.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/paths.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

using ApplyConfigFn = int(__cdecl*)(void* block, void* window, void* callback, int a, int b);

ApplyConfigFn g_applyConfig = nullptr;
bool g_wanted = true;
bool g_started = false;  // the first call (the renderer start) has gone through
bool g_current = true;   // the value the game applies at present
void (*g_onChange)(bool shadowsOn) = nullptr;

bool ShadowsIn(const void* block) {
    std::uint32_t value = 0;
    std::memcpy(&value, static_cast<const std::uint8_t*>(block) + kShadowsField, sizeof(value));
    return value != 0;
}

int __cdecl ApplyConfigDetour(void* block, void* window, void* callback, int a, int b) {
    if (block) {
        if (!g_started) {
            g_started = true;
            if (ShadowsIn(block) != g_wanted) {
                const std::uint32_t value = g_wanted ? 1 : 0;
                std::memcpy(static_cast<std::uint8_t*>(block) + kShadowsField, &value, sizeof(value));
                log::Info("3D shadows: {} at the renderer start ([Features] Shadows={})", g_wanted ? "on" : "off",
                          g_wanted ? 1 : 0);
            }
            g_current = g_wanted;
        } else if (ShadowsIn(block) != g_current) {
            g_current = ShadowsIn(block);
            if (g_onChange) g_onChange(g_current);
        }
    }
    return g_applyConfig(block, window, callback, a, b);
}

// The performance page's choice goes into the INI, so the next start begins with it.
void SaveShadowsSetting(bool shadowsOn) {
    if (config::SetString("Features", "Shadows", shadowsOn ? "1" : "0")) {
        log::Info("3D shadows: switched {} in the game's performance settings - [Features] Shadows={} saved",
                  shadowsOn ? "on" : "off", shadowsOn ? 1 : 0);
    } else {
        log::Warn("3D shadows: switched {} in the game's performance settings, but {} cannot be written",
                  shadowsOn ? "on" : "off", paths::ToUtf8(config::File()));
    }
}

}  // namespace

std::optional<bool> ParseShadows(std::string_view text, bool& valid) {
    std::string value(text);
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    valid = true;
    if (value == "1" || value == "on" || value == "true" || value == "yes") return true;
    if (value == "0" || value == "off" || value == "false" || value == "no") return false;
    if (value == "keep") return std::nullopt;
    valid = false;
    return true;
}

bool InstallShadowsAt(void* applyConfig, bool shadowsOn, void (*onChange)(bool shadowsOn)) {
    g_wanted = shadowsOn;
    g_current = shadowsOn;
    g_started = false;
    g_onChange = onChange;
    return hooks::CreateRaw("ApplyRendererConfig", applyConfig, reinterpret_cast<void*>(&ApplyConfigDetour),
                            reinterpret_cast<void**>(&g_applyConfig)) &&
           hooks::Enable("ApplyRendererConfig");
}

bool InstallShadows() {
    const std::string text = config::GetString("Features", "Shadows", "1");
    bool valid = true;
    const std::optional<bool> shadows = ParseShadows(text, valid);
    if (!valid) log::Warn("[Features] Shadows=\"{}\" is not 1, 0 or keep - using 1", text);
    if (!shadows) {
        log::Info("3D shadows as slashed-d3d6.cfg says ([Features] Shadows=keep)");
        return false;
    }
    const std::uintptr_t apply =
        game::Resolve({"ApplyRendererConfig", kApplyRendererConfigPattern, 0, kApplyRendererConfigRva});
    if (!apply || !InstallShadowsAt(reinterpret_cast<void*>(apply), *shadows, &SaveShadowsSetting)) {
        log::Warn("3D shadows: game code not found - as slashed-d3d6.cfg says");
        return false;
    }
    log::Info("3D shadows: {} ([Features] Shadows={})", *shadows ? "on" : "off", *shadows ? 1 : 0);
    return true;
}

}  // namespace ddmod::features
