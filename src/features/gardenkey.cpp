#include "features/gardenkey.h"

#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/paths.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

constexpr std::string_view kGate = "OBJECT_rich_graveyard_gate2";
constexpr std::uint32_t kObjectKind = 5;
constexpr std::size_t kFlagsField = 0x30;      // which properties the object has, one bit each
constexpr std::size_t kPropertiesField = 0x34;  // their values one after the other, high byte first
constexpr int kNameProperty = 8;
constexpr std::uint8_t kSizes[kNameProperty] = {2, 1, 1, 2, 2, 2, 2, 0};  // bytes of the properties before it

using UseObjectFn = void*(__thiscall*)(void* map, int x, int y, void* object, void* agent, int mode, int more);
using FindKeyFn = int(__thiscall*)(void* inventory, int number);

UseObjectFn g_useObject = nullptr;
FindKeyFn g_findKey = nullptr;
std::uint16_t g_gate = 0;
bool g_atGate = false;  // game thread only

void* __fastcall UseObjectDetour(void* map, void* /*edx*/, int x, int y, void* object, void* agent, int mode, int more) {
    const bool before = g_atGate;
    g_atGate = object && ObjectName(object) == g_gate;
    void* const result = g_useObject(map, x, y, object, agent, mode, more);
    g_atGate = before;
    return result;
}

int __fastcall FindKeyDetour(void* inventory, void* /*edx*/, int number) {
    const int place = g_findKey(inventory, number);
    if (!g_atGate || place < 0) return place;
    log::Debug("Garden key: kept, the graveyard's gate does not take it");
    return -1;
}

}  // namespace

std::optional<std::uint16_t> StoryObjectNumber(std::span<const std::uint8_t> story, std::string_view name) {
    constexpr std::uint8_t kMask = 0xAD;
    std::size_t at = 1;
    while (at < story.size() && story[at]) ++at;
    at += 1 + 4 + 128 + 4;
    const auto number = [&](std::uint32_t& value) {
        if (at + sizeof(value) > story.size()) return false;
        std::memcpy(&value, story.data() + at, sizeof(value));
        at += sizeof(value);
        return true;
    };
    std::uint32_t names = 0;
    if (!number(names)) return std::nullopt;
    std::optional<std::uint16_t> found;
    for (; names; --names) {
        std::string text;
        while (at < story.size() && story[at] != kMask) text += static_cast<char>(story[at++] ^ kMask);
        at += 2;  // the end of the name, one byte more
        std::uint32_t id[4] = {};
        for (std::uint32_t& part : id) {
            if (!number(part)) return std::nullopt;
        }
        if (text != name) continue;
        if (found || id[0] != kObjectKind || id[1] == 0 || id[1] > 0xFFFF) return std::nullopt;
        found = static_cast<std::uint16_t>(id[1]);
    }
    return found;
}

std::optional<std::uint16_t> ObjectName(const void* object) {
    const auto* bytes = static_cast<const std::uint8_t*>(object);
    std::uint32_t flags = 0;
    std::memcpy(&flags, bytes + kFlagsField, sizeof(flags));
    if (!(flags >> kNameProperty & 1)) return std::nullopt;
    std::size_t at = kPropertiesField;
    for (int i = 0; i < kNameProperty; ++i) {
        if (flags >> i & 1) at += kSizes[i];
    }
    return static_cast<std::uint16_t>(bytes[at] << 8 | bytes[at + 1]);
}

bool InstallGardenKeyFixAt(void* useObject, void* findKey, std::uint16_t gate) {
    if (!useObject || !findKey || !gate) return false;
    g_gate = gate;
    g_atGate = false;
    return hooks::CreateRaw("UseObject", useObject, reinterpret_cast<void*>(&UseObjectDetour),
                            reinterpret_cast<void**>(&g_useObject)) &&
           hooks::CreateRaw("FindKey", findKey, reinterpret_cast<void*>(&FindKeyDetour),
                            reinterpret_cast<void**>(&g_findKey)) &&
           hooks::EnableGroup({"UseObject", "FindKey"});
}

bool InstallGardenKeyFix() {
    if (!config::GetBool("Fixes", "GardenKey", true)) {
        log::Info("Garden key: as in the original ([Fixes] GardenKey=0)");
        return false;
    }
    std::ifstream in(paths::ExePath().parent_path() / L"main" / L"startup" / L"story.000", std::ios::binary);
    const std::vector<std::uint8_t> story{std::istreambuf_iterator<char>(in), {}};
    const auto gate = StoryObjectNumber(story, kGate);
    if (!gate) {
        log::Warn("Garden key: the graveyard's gate is not named in the story - as in the original");
        return false;
    }
    const std::uintptr_t use = game::Resolve({"UseObject", kUseObjectPattern, 0, kUseObjectRva});
    const std::uintptr_t find = game::Resolve({"FindKey", kFindKeyPattern, 0, kFindKeyRva});
    if (!use || !find || !InstallGardenKeyFixAt(reinterpret_cast<void*>(use), reinterpret_cast<void*>(find), *gate)) {
        log::Warn("Garden key: game code not found - as in the original");
        return false;
    }
    log::Info("Garden key: the graveyard's gate no longer uses it up ([Fixes] GardenKey=1)");
    return true;
}

}  // namespace ddmod::features
