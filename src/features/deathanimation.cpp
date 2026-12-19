#include "features/deathanimation.h"

#include <cstring>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

using StartFn = std::uintptr_t(__thiscall*)(void* animation, void* agent, const std::uint32_t* clock);
StartFn g_start = nullptr;

std::uintptr_t __fastcall StartDetour(void* animation, void* /*edx*/, void* agent, const std::uint32_t* clock) {
    const std::uintptr_t result = g_start(animation, agent, clock);
    std::memcpy(static_cast<std::uint8_t*>(animation) + kAnimationLastStepField, clock, sizeof(*clock));
    return result;
}

}  // namespace

bool InstallDeathAnimationFixAt(void* animationStart) {
    return hooks::CreateRaw("AnimationStart", animationStart, reinterpret_cast<void*>(&StartDetour),
                            reinterpret_cast<void**>(&g_start)) &&
           hooks::Enable("AnimationStart");
}

bool InstallDeathAnimationFix() {
    if (!config::GetBool("Fixes", "DeathAnimation", true)) {
        log::Info("Death animation: as in the original ([Fixes] DeathAnimation=0)");
        return false;
    }
    const std::uintptr_t start = game::Resolve({"AnimationStart", kAnimationStartPattern, 0, kAnimationStartRva});
    if (!start || !InstallDeathAnimationFixAt(reinterpret_cast<void*>(start))) {
        log::Warn("Death animation: game code not found - as in the original");
        return false;
    }
    log::Info("Death animation: a stun with the killing blow no longer disturbs it ([Fixes] DeathAnimation=1)");
    return true;
}

}  // namespace ddmod::features
