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
using PropsLoadFn = void(__thiscall*)(void* props, const char* binary, const char* text);

SkillGame g_game;
ShotDamageFn g_shotDamage = nullptr;
PropsLoadFn g_propsLoad = nullptr;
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

void RaiseSpearTable(void* props) {
    int* shares = reinterpret_cast<FindTableFn>(g_game.findTable)(props, "SpearThrowDamageModifier", nullptr);
    if (!shares) return;
    RaiseSpearShares(std::span<int, kDamageSteps>(shares, kDamageSteps));
    log::Debug("Thrown spear: {}-{} % of the spear's damage", shares[0], shares[kDamageSteps - 1]);
}

void __fastcall PropsLoadDetour(void* props, void* /*edx*/, const char* binary, const char* text) {
    // Looking up a table reads the file first if it is not read yet, and so comes here again.
    static bool inside = false;
    g_propsLoad(props, binary, text);
    if (inside) return;
    inside = true;
    RaiseSpearTable(props);
    inside = false;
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
    const std::uint8_t code[] = {kPushTargetRegister};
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

SpearThrow ParseSpearThrow(std::string_view text, bool& valid) {
    valid = true;
    if (text == "text") return SpearThrow::Text;
    if (text == "strong") return SpearThrow::Strong;
    valid = text == "original";
    return SpearThrow::Original;
}

void RaiseSpearShares(std::span<int, kDamageSteps> shares) {
    const int raise = std::max(0, 100 - shares[0]);
    for (int& share : shares) share += raise;
}

bool InstallSpearDamageAt(std::uintptr_t spear) {
    const std::uint8_t code[] = {0x90, 0x90};
    return patch::WriteCode("SpearThrow", spear + kSpearConditionOffset, code);
}

void InstallSkillDamage() {
    const bool trueShot = IsOn("TrueShot", "True Shot"), crossbow = IsOn("CrossbowExpertise", "Crossbow Expertise"),
               lightning = IsOn("LightningDamage", "Lightning Damage"), shield = IsOn("ShieldExpertise", "Shield Expertise");
    bool valid = true;
    const std::string spearText = config::GetString("Fixes", "SpearThrow", "original");
    const SpearThrow spear = ParseSpearThrow(spearText, valid);
    if (!valid) log::Warn("[Fixes] SpearThrow=\"{}\" is not original, text or strong - using original", spearText);

    SkillGame game;
    std::uintptr_t shot = 0;
    if (trueShot || crossbow || shield || spear == SpearThrow::Strong) {
        shot = game::Resolve({"ShotDamage", kShotDamagePattern, 0, kShotDamageRva});
        const std::uintptr_t part = game::Resolve({"ShotSkill", kShotSkillPattern, 0, kShotSkillRva});
        if (shot && part == shot + kShotSkillPart) {
            game.skills = Operand<void* const*>(shot + kShotSkillsOperand);
            game.view = Operand<void* const*>(shot + kShotViewOperand);
            game.props = Operand<void*>(shot + kShotPropsOperand);
            game.summonShare = Operand<const int* const*>(shot + kShotSummonShareOperand);
            game.findSkill = CallTarget(shot + kShotFindSkillCall);
            game.findTable = CallTarget(shot + kShotFindTableCall);
            game.random = CallTarget(shot + kShotRandomCall);
            g_game = game;
        } else {
            shot = 0;
        }
    }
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
    if (spear == SpearThrow::Original) {
        log::Info("Thrown spear: a share of 100 damage, as in the original ([Fixes] SpearThrow=original)");
        return;
    }
    const bool strong = spear == SpearThrow::Strong;
    const std::uintptr_t throwing = game::Resolve({"SpearThrow", kSpearThrowPattern, 0, kSpearThrowRva});
    const std::uintptr_t load = strong ? game::Resolve({"PropsLoad", kPropsLoadPattern, 0, kPropsLoadRva}) : 0;
    const bool ready = throwing && (!strong || (shot && load));
    // The shares first: if that fails, the spear stays as in the original.
    if (!ready ||
        (strong && !(hooks::CreateRaw("PropsLoad", reinterpret_cast<void*>(load), reinterpret_cast<void*>(&PropsLoadDetour),
                                      reinterpret_cast<void**>(&g_propsLoad)) &&
                     hooks::Enable("PropsLoad"))) ||
        !InstallSpearDamageAt(throwing)) {
        log::Warn("Thrown spear: game code not found - as in the original");
        return;
    }
    if (strong && *Operand<const int*>(load + kPropsLoadedOperand)) RaiseSpearTable(game.props);
    log::Info("Thrown spear: {} of the spear's damage ([Fixes] SpearThrow={})", strong ? "100-140 %" : "60-100 %",
              strong ? "strong" : "text");
}

}  // namespace ddmod::features
