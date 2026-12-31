#include "features/highlightcrash.h"

#include <cstring>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

using FreeAgentFn = void(__thiscall*)(void* table, int number);
FreeAgentFn g_freeAgent = nullptr;
int* g_highlight = nullptr;

void __fastcall FreeAgentDetour(void* table, void* /*edx*/, int number) {
    if (number != kNoHighlight && *g_highlight == number) {
        *g_highlight = kNoHighlight;
        log::Debug("Highlight: creature {} under the cursor is removed, highlight ended", number);
    }
    g_freeAgent(table, number);
}

}  // namespace

int* HighlightOf(const std::uint8_t* use) {
    int* read = nullptr;
    int* cleared = nullptr;
    std::memcpy(&read, use + kHighlightReadOperand, sizeof(read));
    std::memcpy(&cleared, use + kHighlightClearOperand, sizeof(cleared));
    return read == cleared ? read : nullptr;
}

bool InstallHighlightCrashFixAt(void* freeAgent, int* highlight) {
    if (!highlight) return false;
    g_highlight = highlight;
    return hooks::CreateRaw("FreeAgent", freeAgent, reinterpret_cast<void*>(&FreeAgentDetour),
                            reinterpret_cast<void**>(&g_freeAgent)) &&
           hooks::Enable("FreeAgent");
}

bool InstallHighlightCrashFix() {
    if (!config::GetBool("Fixes", "HighlightCrash", true)) {
        log::Info("Highlight: kept when its creature is removed, as in the original ([Fixes] HighlightCrash=0)");
        return false;
    }
    const std::uintptr_t freeAgent = game::Resolve({"FreeAgent", kFreeAgentPattern, 0, kFreeAgentRva});
    const std::uintptr_t use = game::Resolve({"HighlightUse", kHighlightUsePattern, 0, kHighlightUseRva});
    int* const highlight = use ? HighlightOf(reinterpret_cast<const std::uint8_t*>(use)) : nullptr;
    if (!freeAgent || !InstallHighlightCrashFixAt(reinterpret_cast<void*>(freeAgent), highlight)) {
        log::Warn("Highlight: game code not found - a crash after a teleport stays possible, as in the original");
        return false;
    }
    log::Info("Highlight: ends when the creature under the cursor is removed ([Fixes] HighlightCrash=1)");
    return true;
}

}  // namespace ddmod::features
