#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "features/skilltables.h"  // kAgentFlags, kTableFirstNameless

namespace ddmod::features {

// Frost of weapons works by luck (docs/re/frost.md). In the original every blow with a frost weapon freezes
// its target for the same time, whatever the strength of the frost and the target's resistance. With the
// mod a landed blow has a chance to freeze, stronger frost more often and longer; half of the target's spirit
// resistance counts against both. After the thaw the target is safe from frost weapons for as long as it was
// frozen, a person with a name of their own for twice as long: all bosses of the story have one, ordinary enemies
// mostly not. A blow on a frozen or safe target does nothing.
//
// All times are the game's world steps, as everything else in a fight. A frost that takes effect is the game's
// own effect with other lengths, so it ends by itself, also in a save and without the mod. The safe time is only
// kept in memory: after a load a target can be frozen a little earlier, nobody stays frozen.
// Traps and the Freeze spell keep their rules. The end of a frost no longer takes a running Freeze spell along, nor
// the end of a spell, also of a resisted one, a running frost.

// Gives a blow the effect of a charm (__thiscall; source, target, effect, strength, 0, 0), up to and with the case
// that covers frost. Traps do not come here.
inline constexpr std::string_view kWeaponEffectPattern =
    "6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 81 EC 94 00 00 00 53 56 57 A1 ?? ?? ?? ?? 33 C4 50 8D 84 24 A4 00 00 00 "
    "64 A3 00 00 00 00 8B B4 24 BC 00 00 00 8D 46 E7 83 F8 3E 0F 87 ?? ?? ?? ?? 0F B6 80 ?? ?? ?? ?? FF 24 85 ?? ?? ?? "
    "?? 8B 8C 24 B8 00 00 00 8B 94 24 B4 00 00 00 8B 84 24 C0 00 00 00 89 4C 24 1C C7 44 24 10 44 00 00 00 89 74 24 14 "
    "89 54 24 18 C7 44 24 20 0A 00 00 00 89 44 24 24 8D 4C 24 10 51 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 85 C0 74 07 C7 40 "
    "24 00 00 00 00 B8 01 00 00 00";
inline constexpr std::uint32_t kWeaponEffectRva = 0xC6500;
inline constexpr std::size_t kWeaponEffectManagerOperand = 0x89;  // the effect manager's pointer variable

// The end of a frost (__cdecl, the running effect): takes the frozen mark away, whoever set it.
inline constexpr std::string_view kFrostEndPattern =
    "56 8B 74 24 08 8B 46 08 B1 04 57 84 48 3C 74 1D 8B 15 ?? ?? ?? ?? 8B 40 20 8B 52 0C 8B 04 82 85 C0 74 0A 81 A0 24 "
    "02 00 00 FF FD FF FF 8B 06 8B 7E 0C 84 48 3C 74 2A 83 7F 40 00 7E 24";
inline constexpr std::uint32_t kFrostEndRva = 0xD0B10;
inline constexpr std::size_t kFrostEndAgentsOperand = 0x12;  // the agent manager's pointer variable

// The end of a Freeze spell (__cdecl, the running effect), also of a resisted one: takes the same mark away.
inline constexpr std::string_view kSpellEndPattern =
    "56 8B 74 24 08 8B 46 08 B1 04 84 48 3C 74 1D 8B 15 ?? ?? ?? ?? 8B 40 20 8B 52 0C 8B 04 82 85 C0 74 0A 81 A0 24 "
    "02 00 00 FF FD FF FF 8B 06 84 48 3C 74 24 8B 0D";
inline constexpr std::uint32_t kSpellEndRva = 0xD60E0;

// A check of the hour that names the variable of the world clock. The clock's first number counts the world
// steps of the whole game; a save keeps it.
inline constexpr std::string_view kWorldClockPattern =
    "8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 83 F8 05 7E 28 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 83 F8 16 7D 18 A1 ?? ?? ?? ?? 8B 40 04";
inline constexpr std::uint32_t kWorldClockRva = 0xD5A8;
inline constexpr std::size_t kWorldClockOperand = 2;

inline constexpr int kFrostEffect = 30;
inline constexpr int kFreezeSpellEffect = 5;

// Effect manager: its places for running effects.
inline constexpr std::size_t kEffectPlaces = 0x17C;  // how many
inline constexpr std::size_t kEffectTable = 0x180;
inline constexpr std::size_t kEffectSize = 0x54;
// A running effect. Its four parts are counted in world steps; the ice is drawn during the third one.
inline constexpr std::size_t kEffectTargetCount = 0x04;
inline constexpr std::size_t kEffectTargets = 0x08;
inline constexpr std::size_t kEffectRequest = 0x0C;
inline constexpr std::size_t kEffectParts = 0x14;
inline constexpr std::size_t kEffectInUse = 0x28;
inline constexpr std::size_t kEffectLength = 0x4C;
inline constexpr std::size_t kTargetSize = 0x58;
inline constexpr std::size_t kTargetAgent = 0x20;
inline constexpr std::size_t kTargetFlags = 0x3C;
inline constexpr std::uint32_t kTargetIsAgent = 4;
inline constexpr std::size_t kRequestEffect = 0x04;
inline constexpr std::size_t kRequestStepsLeft = 0x3C;

inline constexpr std::size_t kAgentTable = 0x0C;  // agent manager: agents by number
inline constexpr std::size_t kAgentStats = 0x2C;
inline constexpr std::uint32_t kAgentDying = 0x180;
inline constexpr std::size_t kAgentFlags2 = 0x224;
inline constexpr std::uint32_t kAgentFrozen = 0x200;
inline constexpr std::size_t kStatsSpiritResistance = 0x34;  // with everything worn and learned

inline constexpr int kSureFrost = 200 * 100;  // a chance that never fails

struct FrostOdds {
    int chance;  // out of kSureFrost
    int steps;   // how long the target stays frozen
};
// What a blow can do. A strength between two grades counts as the lower one, as in the game's own tables; the
// weakest grade also covers everything below it.
FrostOdds FrostOfBlow(int strength, int spiritResistance);

// World steps a target stays safe from frost weapons after a frost of this length.
int SafeSteps(int frozenSteps, bool hasName);

// Restarts the dice, for the unit tests.
void SeedFrost(std::uint32_t seed);

struct FrostGame {
    void* weaponEffect = nullptr;
    void* frostEnd = nullptr;
    void* spellEnd = nullptr;
    // The game's pointer variables; empty until a game runs.
    const void* const* effects = nullptr;
    void* const* agents = nullptr;
    const int* const* clock = nullptr;
};
// Hooks all three functions or none. hooks::Init must have succeeded. Exposed for the unit tests.
bool InstallFrostWeaponsAt(const FrostGame& game);

// Applies [Fixes] FrostWeapons (1 = on, default).
bool InstallFrostWeapons();

}  // namespace ddmod::features
