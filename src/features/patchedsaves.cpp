#include "features/patchedsaves.h"

#include <array>
#include <cstring>
#include <optional>

#include "core/config.h"
#include "core/log.h"
#include "core/patch.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

using Jump = std::array<std::uint8_t, 5>;

// The jump that replaces the call: to the target of the game's own "je" at `place`.
std::optional<Jump> JumpToNext(std::uintptr_t place) {
    const auto* code = reinterpret_cast<const std::uint8_t*>(place);
    if (!place || code[0] != 0x0F || code[1] != 0x84 || code[kNoFirstNameCallOffset] != 0xE8) return std::nullopt;
    std::int32_t ownJump = 0;  // relative to the end of the six-byte je
    std::memcpy(&ownJump, code + 2, sizeof(ownJump));
    const std::int32_t relative = ownJump + 6 - static_cast<std::int32_t>(kNoFirstNameCallOffset + Jump{}.size());
    Jump jump{0xE9};
    std::memcpy(jump.data() + 1, &relative, sizeof(relative));
    return jump;
}

}  // namespace

bool InstallPatchedSavesFixAt(std::uintptr_t countOwnBonus, std::uintptr_t writeOwnBonus) {
    const auto count = JumpToNext(countOwnBonus);
    const auto write = JumpToNext(writeOwnBonus);
    // If only one could be written, the game would end at the other as in the original.
    return count && write && patch::WriteCode("CountOwnBonus", countOwnBonus + kNoFirstNameCallOffset, *count) &&
           patch::WriteCode("WriteOwnBonus", writeOwnBonus + kNoFirstNameCallOffset, *write);
}

bool InstallPatchedSavesFix() {
    if (!config::GetBool("Fixes", "PatchedSaves", true)) {
        log::Info("Patched saves: saving as in the original ([Fixes] PatchedSaves=0)");
        return false;
    }
    const std::uintptr_t count = game::Resolve({"CountOwnBonus", kCountOwnBonusPattern});
    const std::uintptr_t write = game::Resolve({"WriteOwnBonus", kWriteOwnBonusPattern});
    if (!InstallPatchedSavesFixAt(count, write)) {
        log::Warn("Patched saves: game code not found - saving as in the original");
        return false;
    }
    log::Info("Patched saves: games from patch 1.33/1.34 can be saved ([Fixes] PatchedSaves=1)");
    return true;
}

}  // namespace ddmod::features
