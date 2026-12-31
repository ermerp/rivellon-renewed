#include "features/objectuse.h"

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
constexpr std::string_view kBottle = "OBJECT_rob_test2_bottle";
constexpr std::string_view kWine = "OBJECT_Z_Summoner_Wine";
constexpr std::uint32_t kObjectKind = 5;
constexpr std::size_t kFlagsField = 0x30;      // which properties the object has, one bit each
constexpr std::size_t kPropertiesField = 0x34;  // their values one after the other, high byte first
constexpr int kNameProperty = 8;
constexpr std::uint32_t kVanishes = 1u << 9;  // property 9, "vanishes when used"; it has no value
// The other properties both items have wherever they lie, on the ground and in a bag: 7, 8, 13, 16 and 18. (The number
// of their kind is no help: it is another one in a bag.)
constexpr std::uint32_t kItemProperties = 1u << 7 | 1u << 8 | 1u << 13 | 1u << 16 | 1u << 18;
constexpr std::uint8_t kSizes[kNameProperty] = {2, 1, 1, 2, 2, 2, 2, 0};  // bytes of the properties before it

using UseObjectFn = void*(__thiscall*)(void* map, int x, int y, void* object, void* agent, int mode, int more);
using FindKeyFn = int(__thiscall*)(void* inventory, int number);

UseObjectFn g_useObject = nullptr;
FindKeyFn g_findKey = nullptr;
ObjectUseNames g_names;
bool g_atGate = false;  // game thread only

void* __fastcall UseObjectDetour(void* map, void* /*edx*/, int x, int y, void* object, void* agent, int mode, int more) {
    const bool before = g_atGate;
    g_atGate = g_names.gate && object && ObjectName(object) == g_names.gate;
    if (object) KeepWhenUsed(object, g_names);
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

ObjectUseNames ReadObjectUseNames(std::span<const std::uint8_t> story, bool garden, bool bottle, bool wine) {
    const auto number = [&](bool wanted, std::string_view name, std::string_view what) -> std::uint16_t {
        if (!wanted) return 0;
        const auto found = StoryObjectNumber(story, name);
        if (!found) log::Warn("{} is not named in the story - as in the original", what);
        return found.value_or(0);
    };
    return {number(garden, kGate, "Garden key: the graveyard's gate"),
            number(bottle, kBottle, "Item kept when used: Rob's bottle"),
            number(wine, kWine, "Item kept when used: Anthrabert's wine")};
}

bool KeepWhenUsed(void* object, const ObjectUseNames& names) {
    const auto name = ObjectName(object);
    if (!name || !*name || (*name != names.bottle && *name != names.wine)) return false;
    const std::string_view what = *name == names.bottle ? "Rob's bottle" : "Anthrabert's wine";
    auto* bytes = static_cast<std::uint8_t*>(object);
    std::uint32_t flags = 0;
    std::memcpy(&flags, bytes + kFlagsField, sizeof(flags));
    if (!(flags & kVanishes)) return false;
    if ((flags & kItemProperties) != kItemProperties) {
        static bool warned = false;
        if (!warned) log::Warn("Item kept when used: {} has other properties than expected ({:#x}) - left as it is", what, flags);
        warned = true;
        return false;
    }
    flags &= ~kVanishes;
    std::memcpy(bytes + kFlagsField, &flags, sizeof(flags));
    log::Info("Item kept when used: {} had \"vanishes when used\", taken away", what);
    return true;
}

bool InstallObjectUseFixesAt(void* useObject, void* findKey, const ObjectUseNames& names) {
    const bool key = names.gate && findKey;
    if (!useObject || (!key && !names.bottle && !names.wine)) return false;
    g_names = names;
    if (!key) g_names.gate = 0;
    g_atGate = false;
    if (!hooks::CreateRaw("UseObject", useObject, reinterpret_cast<void*>(&UseObjectDetour),
                          reinterpret_cast<void**>(&g_useObject))) {
        return false;
    }
    if (!key) return hooks::Enable("UseObject");
    return hooks::CreateRaw("FindKey", findKey, reinterpret_cast<void*>(&FindKeyDetour),
                            reinterpret_cast<void**>(&g_findKey)) &&
           hooks::EnableGroup({"UseObject", "FindKey"});
}

bool InstallObjectUseFixes() {
    const bool garden = config::GetBool("Fixes", "GardenKey", true);
    const bool bottle = config::GetBool("Fixes", "StoryRobBottle", true);
    const bool wine = config::GetBool("Fixes", "StoryWineMerchant", true);
    if (!garden) log::Info("Garden key: as in the original ([Fixes] GardenKey=0)");
    if (!garden && !bottle && !wine) return false;

    std::ifstream in(paths::ExePath().parent_path() / L"main" / L"startup" / L"story.000", std::ios::binary);
    const std::vector<std::uint8_t> story{std::istreambuf_iterator<char>(in), {}};
    const ObjectUseNames names = ReadObjectUseNames(story, garden, bottle, wine);
    if (!names.gate && !names.bottle && !names.wine) return false;

    const std::uintptr_t use = game::Resolve({"UseObject", kUseObjectPattern, 0, kUseObjectRva});
    const std::uintptr_t find = names.gate ? game::Resolve({"FindKey", kFindKeyPattern, 0, kFindKeyRva}) : 0;
    const bool installed =
        use && InstallObjectUseFixesAt(reinterpret_cast<void*>(use), reinterpret_cast<void*>(find), names);
    if (names.gate) {
        if (installed && find) {
            log::Info("Garden key: the graveyard's gate no longer uses it up ([Fixes] GardenKey=1)");
        } else {
            log::Warn("Garden key: game code not found - as in the original");
        }
    }
    if (names.bottle || names.wine) {
        const std::string_view what = !names.wine     ? "Rob's bottle"
                                      : !names.bottle ? "Anthrabert's wine"
                                                      : "Rob's bottle and Anthrabert's wine";
        if (installed) {
            log::Info("Items kept when used: watching for {}, also in a bag", what);
        } else {
            log::Warn("Items kept when used: game code not found - {} in a bag as in the original", what);
        }
    }
    return installed;
}

}  // namespace ddmod::features
