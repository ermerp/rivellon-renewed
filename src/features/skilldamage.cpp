#include "features/skilldamage.h"

#include <algorithm>
#include <cstring>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/patch.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

// See FontInitDetour (fontmode.cpp) for the __fastcall stand-in of __thiscall.
using ShotDamageFn = void(__thiscall*)(void* stats, int* damage);
using FindSkillFn = const void*(__thiscall*)(void* skills, int id);
using FindTableFn = int*(__thiscall*)(void* props, const char* name, int* count);
using WeaponKindFn = int(__thiscall*)(void* unused, const void* item);
using RandomFn = int(__cdecl*)();

SkillGame g_game;
ShotDamageFn g_shotDamage = nullptr;
bool g_trueShot = false;
bool g_crossbow = false;
const int* const* g_bashDamage = nullptr;

template <typename T>
T Read(const void* base, std::size_t offset) {
    T value{};
    std::memcpy(&value, static_cast<const std::uint8_t*>(base) + offset, sizeof(value));
    return value;
}

template <typename T>
T Operand(std::uintptr_t at) {
    return reinterpret_cast<T>(Read<std::uintptr_t>(reinterpret_cast<const void*>(at), 0));
}

void* CallTarget(std::uintptr_t call) {
    return reinterpret_cast<void*>(call + 5 + Read<std::int32_t>(reinterpret_cast<const void*>(call), 1));
}

// The skill if the hero has it.
const void* Skill(int id) {
    return *g_game.skills ? reinterpret_cast<FindSkillFn>(g_game.findSkill)(*g_game.skills, id) : nullptr;
}

// A step table; the game keeps it in the same place until it exits.
const int* Table(const char* name) {
    return reinterpret_cast<FindTableFn>(g_game.findTable)(g_game.props, name, nullptr);
}

int Roll(int range) { return range > 0 ? reinterpret_cast<RandomFn>(g_game.random)() % range : 0; }

int g_logs = 0;
constexpr int kMaxLogs = 200;  // per session, [General] Debug=1 only

void AddTrueShot(int place, int& damage) {
    static const int* fixed = nullptr;
    static const int* random = nullptr;
    const void* skill = Skill(kTrueShotSkill);
    if (!skill) return;
    if (!fixed) fixed = Table("AccuracyDamageBoost");
    if (!random) random = Table("AccuracyRandomDamageBoost");
    if (!fixed || !random) return;
    const int points = Read<int>(skill, kSkillPointsField);
    int given = fixed[0];  // what the game has added
    int due = StepEntry(fixed, points) + Roll(StepEntry(random, points));
    if (place > 0) {
        const void* summon = Skill(kSummonSkill);
        const int* shares = g_game.summonShare ? *g_game.summonShare : nullptr;
        if (!summon || !shares) return;
        const int share = StepEntry(shares, Read<int>(summon, kSkillPointsField));
        given = given * share / 100;
        due = due * share / 100;
    }
    damage += due - given;
    if (g_logs < kMaxLogs && ++g_logs) log::Debug("True Shot: +{} instead of +{}, shot {}", due, given, damage);
}

void AddCrossbow(const void* stats, int& damage) {
    static const int* fixed = nullptr;
    static const int* random = nullptr;
    const void* weapon = Read<const void*>(stats, kStatsWeaponField);
    if (!weapon || reinterpret_cast<WeaponKindFn>(g_game.weaponKind)(nullptr, weapon) != kCrossbowKind) return;
    const void* skill = Skill(kCrossbowSkill);
    if (!skill) return;
    if (!fixed) fixed = Table("CrossbowExtraDamage");
    if (!random) random = Table("CrossbowExtraRandomDamage");
    if (!fixed || !random) return;
    const int points = Read<int>(skill, kSkillPointsField);
    const int extra = StepEntry(fixed, points) + Roll(StepEntry(random, points));
    damage += extra;
    if (g_logs < kMaxLogs && ++g_logs) log::Debug("Crossbow Expertise: +{}, shot {}", extra, damage);
}

void __fastcall ShotDamageDetour(void* stats, void* /*edx*/, int* damage) {
    g_shotDamage(stats, damage);
    if (!stats || !damage || !*g_game.view) return;
    const int place = PartyPlace(*g_game.view, Read<int>(stats, kStatsAgentField));
    if (place < 0) return;
    if (g_trueShot) AddTrueShot(place, *damage);
    if (g_crossbow && place == 0) AddCrossbow(stats, *damage);  // weapon skills are the hero's alone
}

// Damage of a bash; `offset`: the step's place in the tables, in bytes.
int __stdcall BashDamage(int offset) {
    static const int* random = nullptr;
    if (!random) random = Table("ShieldBashRandomDamage");
    const int step = std::clamp(offset / static_cast<int>(sizeof(int)), 0, kDamageSteps - 1);
    const int fixed = (*g_bashDamage)[step];
    const int extra = random ? Roll(random[step]) : 0;
    if (g_logs < kMaxLogs && ++g_logs) log::Debug("Shield bash: {} + {}", fixed, extra);
    return fixed + extra;
}

bool IsOn(const char* key, const char* what) {
    if (config::GetBool("Fixes", key, true)) return true;
    log::Info("{}: as in the original ([Fixes] {}=0)", what, key);
    return false;
}

}  // namespace

int StepEntry(const int* table, int points) { return table[std::clamp(points / 20, 0, kDamageSteps - 1)]; }

int PartyPlace(const void* view, int agent) {
    const void* party = Read<const void*>(view, kViewPartyField);
    if (!party) return -1;
    const auto* entries = Read<const std::uint8_t*>(party, 0);
    const int count = Read<int>(party, sizeof(void*));
    for (int i = 0; entries && i < count; ++i) {
        const std::uint8_t* entry = entries + i * kPartyEntrySize;
        if (Read<int>(entry, 0) == agent) return (entry[4] & kPartyNoSkills) ? -1 : i;
    }
    return -1;
}

bool InstallShotSkillsAt(void* shotDamage, const SkillGame& game, bool trueShot, bool crossbow) {
    g_game = game;
    g_trueShot = trueShot;
    g_crossbow = crossbow;
    return hooks::CreateRaw("ShotDamage", shotDamage, reinterpret_cast<void*>(&ShotDamageDetour),
                            reinterpret_cast<void**>(&g_shotDamage)) &&
           hooks::Enable("ShotDamage");
}

bool InstallLightningAt(std::uintptr_t hit) {
    const std::uintptr_t push = hit + kLightningArgumentOffset;
    if (Read<std::uint8_t>(reinterpret_cast<const void*>(push), 0) != kPushZeroRegister) return false;
    const std::uint8_t code[] = {kPushStatsRegister};
    return patch::WriteCode("LightningHit", push, code);
}

bool InstallShieldBashAt(std::uintptr_t bash, const SkillGame& game) {
    g_game = game;
    g_bashDamage = Operand<const int* const*>(bash + kShieldBashTableOperand);
    const std::uintptr_t at = bash + kShieldBashAddOffset;
    // push esi (step * 4); call BashDamage; add [esp+4C],eax; nop - ecx, edx and eax are free here
    std::array<std::uint8_t, 13> code = {0x56, 0xE8, 0, 0, 0, 0, 0x01, 0x44, 0x24, 0x4C, 0x90, 0x90, 0x90};
    const auto relative = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&BashDamage) - (at + 6));
    std::memcpy(&code[2], &relative, sizeof(relative));
    return patch::WriteCode("ShieldBash", at, code);
}

bool InstallSpearDamageAt(std::uintptr_t spear) {
    const std::uint8_t code[] = {0x90, 0x90};
    return patch::WriteCode("SpearThrow", spear + kSpearConditionOffset, code);
}

std::uintptr_t ResolveSkillGame(SkillGame& game) {
    // Once the damage of shots is hooked, its signature no longer matches: the first result is kept.
    static SkillGame found;
    static std::uintptr_t foundShot = 0;
    if (foundShot) {
        game = found;
        return foundShot;
    }
    const std::uintptr_t shot = game::Resolve({"ShotDamage", kShotDamagePattern, 0, kShotDamageRva});
    const std::uintptr_t part = game::Resolve({"ShotSkill", kShotSkillPattern, 0, kShotSkillRva});
    if (!shot || part != shot + kShotSkillPart) return 0;
    game.skills = Operand<void* const*>(shot + kShotSkillsOperand);
    game.view = Operand<void* const*>(shot + kShotViewOperand);
    game.props = Operand<void*>(shot + kShotPropsOperand);
    game.summonShare = Operand<const int* const*>(shot + kShotSummonShareOperand);
    game.findSkill = CallTarget(shot + kShotFindSkillCall);
    game.findTable = CallTarget(shot + kShotFindTableCall);
    game.random = CallTarget(shot + kShotRandomCall);
    found = game;
    foundShot = shot;
    return shot;
}

void InstallSkillDamage() {
    const bool trueShot = IsOn("TrueShot", "True Shot"), crossbow = IsOn("CrossbowExpertise", "Crossbow Expertise"),
               lightning = IsOn("LightningDamage", "Lightning Damage"), shield = IsOn("ShieldExpertise", "Shield Expertise"),
               spear = IsOn("SpearThrow", "Thrown spear");

    SkillGame game;
    const std::uintptr_t shot = trueShot || crossbow || shield ? ResolveSkillGame(game) : 0;
    if (trueShot || crossbow) {
        const std::uintptr_t kind = crossbow ? game::Resolve({"WeaponKind", kWeaponKindPattern, 0, kWeaponKindRva}) : 0;
        game.weaponKind = reinterpret_cast<void*>(kind);
        if (!shot || (crossbow && !kind) ||
            !InstallShotSkillsAt(reinterpret_cast<void*>(shot), game, trueShot, crossbow)) {
            log::Warn("True Shot and Crossbow Expertise: game code not found - as in the original");
        } else {
            if (trueShot) log::Info("True Shot: every step gives its full damage ([Fixes] TrueShot=1)");
            if (crossbow) log::Info("Crossbow Expertise: bolts do the extra damage ([Fixes] CrossbowExpertise=1)");
        }
    }
    if (lightning) {
        const std::uintptr_t hit = game::Resolve({"LightningHit", kLightningHitPattern, 0, kLightningHitRva});
        if (hit && InstallLightningAt(hit)) {
            log::Info("Lightning Damage: strikes with its chance ([Fixes] LightningDamage=1)");
        } else {
            log::Warn("Lightning Damage: game code not found - as in the original");
        }
    }
    if (shield) {
        const std::uintptr_t bash = game::Resolve({"ShieldBash", kShieldBashPattern, 0, kShieldBashRva});
        if (shot && bash && InstallShieldBashAt(bash, game)) {
            log::Info("Shield Expertise: a bash does its random damage too ([Fixes] ShieldExpertise=1)");
        } else {
            log::Warn("Shield Expertise: game code not found - as in the original");
        }
    }
    if (spear) {
        const std::uintptr_t throwing = game::Resolve({"SpearThrow", kSpearThrowPattern, 0, kSpearThrowRva});
        if (throwing && InstallSpearDamageAt(throwing)) {
            log::Info("Thrown spear: a share of the spear's own damage ([Fixes] SpearThrow=1)");
        } else {
            log::Warn("Thrown spear: game code not found - as in the original");
        }
    }
}

}  // namespace ddmod::features
