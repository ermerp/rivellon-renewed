#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace ddmod::features {

// Fixes in the one function through which every use of an object goes, on the ground and in a bag. It is hooked once,
// for all of them:
// - The key to Nericon's garden also fitted one wing of the graveyard's gate and was used up there; the garden then
//   stayed shut (docs/re/quest-order.md). Now that wing takes no key, like the other one.
// - Rob's bottle and Anthrabert's wine vanish when they are used. The story rules (storyfixes.h) take that property
//   away only while the item lies on the hero's map; here it goes at the use, also from an item in a bag. The game
//   writes the item back into the bag without the property, so the next save has it right.

// A click on an object: opens, locks, combines (__thiscall; x, y, object, agent, mode, ?; 0x18 bytes of arguments).
// Returns an object or nothing; its callers go on with it.
inline constexpr std::string_view kUseObjectPattern =
    "6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 81 EC 44 03 00 00 A1 ?? ?? ?? ?? 33 C4 89 84 24 40 03 00 00 53 55 56 57 "
    "A1 ?? ?? ?? ?? 33 C4 50 8D 84 24 58 03 00 00 64 A3 00 00 00 00 8B 9C 24 70 03";
inline constexpr std::uint32_t kUseObjectRva = 0x188B00;
// The place of a key with this number in an inventory, -1 = none (__thiscall). Only the function above calls it.
inline constexpr std::string_view kFindKeyPattern =
    "53 55 56 57 8B F9 8B 5F 0C 33 F6 85 DB 7E 3C 8B 6C 24 14 8B 4F 04 85 F6 7C 0F 3B 71 04 7D 0A 8B 41 08 0F AF C6 03 "
    "01 EB 02 33 C0 8B 48 14 F6 C1 10";
inline constexpr std::uint32_t kFindKeyRva = 0xAEF00;

// The number of a named object, read from the table of names at the start of a story file.
std::optional<std::uint16_t> StoryObjectNumber(std::span<const std::uint8_t> story, std::string_view name);
// The number of the name a placed object carries (its properties begin with their flags); nothing if it has none.
std::optional<std::uint16_t> ObjectName(const void* object);

// What the fixes look for, by the numbers of their names in the story; 0 = not wanted or not named there.
struct ObjectUseNames {
    std::uint16_t gate = 0, bottle = 0, wine = 0;
};
// Reads the numbers of those that are wanted; a name that is missing gives one warning.
ObjectUseNames ReadObjectUseNames(std::span<const std::uint8_t> story, bool garden, bool bottle, bool wine);

// Takes "vanishes when used" away from the bottle or the wine, and logs it; anything else stays untouched. An item
// with the right name but without the other properties of the two stays too, with one warning per start.
bool KeepWhenUsed(void* object, const ObjectUseNames& names);

// Without a gate or without `findKey` the key's part is left out, and only `useObject` is hooked.
bool InstallObjectUseFixesAt(void* useObject, void* findKey, const ObjectUseNames& names);

// Applies [Fixes] GardenKey, StoryRobBottle and StoryWineMerchant (each 1 = on, default). With all three off nothing
// is hooked.
bool InstallObjectUseFixes();

}  // namespace ddmod::features
