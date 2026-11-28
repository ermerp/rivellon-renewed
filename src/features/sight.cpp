#include "features/sight.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <string>
#include <unordered_set>
#include <utility>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "game/exe.h"
#include "input/input.h"
#include "overlay/overlay.h"

namespace ddmod::features {
namespace {

using HeroSeesAgentFn = int(__thiscall*)(void* viewer, int agentId);
using AgentClickFn = int(__thiscall*)(void* player);
using FightFn = int(__thiscall*)(void* controller);
using ScanFn = void(__thiscall*)(void* viewer);
using DistanceFn = int(__cdecl*)(int x1, int y1, int x2, int y2);
using ShotFn = void(__cdecl*)(void* attacker, void* record);
using ArrowPathFn = void(__cdecl*)(int a0, int h0, int c0, int a1, int h1, int c1, void* path, int* life, float speed);
using SkillByNameFn = void*(__fastcall*)(void* manager, void* edx, const char* name);

HeroSeesAgentFn g_heroSeesAgent = nullptr;
AgentClickFn g_agentClick = nullptr;
HeroSeesAgentFn g_seesEnemy = nullptr;
FightFn g_fight[std::size(kFightRvas)] = {};
ScanFn g_perceptionScan = nullptr;
DistanceFn g_distance = nullptr;
void* g_scanViewer = nullptr;  // set while an agent's perception scan runs
bool g_probing = false;        // set while the distance detour asks "sees as an enemy"
const int* g_screenWidth = nullptr;
void* g_hero = nullptr;      // learned from the hero -> agent test
int g_combatDepth = 0;       // > 0 while a fight controller runs with the attacker's sight set
bool g_inClick = false;
void* g_raisedAgent = nullptr;  // the agent whose sight WithCombatSight has raised, and its own value
int g_raisedOriginal = 0;
ShotFn g_shot = nullptr;
ArrowPathFn g_arrowPath = nullptr;
void* const* g_agentTable = nullptr;
SightAimLead g_aimLead = SightAimLead::Extra;
int g_arrowSpeed = kMinArrowSpeed;  // percent or kArrowSpeedSkill; both change only on the game thread
SkillByNameFn g_skillByName = nullptr;
void* const* g_skillManager = nullptr;
void* g_shotTarget = nullptr;  // set while a shot builds its arrow
float g_shotShare = 0.0f;
int g_shotSpeed = kMinArrowSpeed;  // percent for the arrow being built
int g_shotStep = 0;
int g_shotDistance = 0;
int g_loggedWidth = -1;
std::unordered_set<int> g_loggedAgents;  // LogLevel=debug: each agent once

std::string Lower(std::string_view text) {
    std::string value(text);
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

template <typename T>
T* Field(void* object, std::size_t offset) {
    return reinterpret_cast<T*>(static_cast<std::uint8_t*>(object) + offset);
}

// An agent's current sight, or nullptr.
int* AgentSight(void* agent) {
    if (!agent) return nullptr;
    void* stats = *Field<void*>(agent, kAgentStatsField);
    return stats ? Field<int>(stats, kStatsSightField) : nullptr;
}

// The hero's current sight, or nullptr while the test's object has no hero.
int* HeroSight(void* viewer) {
    if (!viewer) return nullptr;
    void* hero = *Field<void*>(viewer, kViewerHeroField);
    if (hero) g_hero = hero;
    return AgentSight(hero);
}

int ExtraTilesNow() { return g_screenWidth ? ExtraSightTiles(*g_screenWidth) : 0; }

// See FontInitDetour (fontmode.cpp) for the __fastcall stand-in of __thiscall. The sight is
// raised only for the call; the game reads it once, then measures and checks the line of sight.
int __fastcall HeroSeesAgentDetour(void* viewer, void* /*edx*/, int agentId) {
    const int width = g_screenWidth ? *g_screenWidth : 0;
    const int extra = g_inClick ? 0 : ExtraSightTiles(width);
    if (width != g_loggedWidth) {
        g_loggedWidth = width;
        log::Info("Sight: +{} tiles for the hero at {} px screen width", ExtraSightTiles(width), width);
    }
    int* sight = HeroSight(viewer);
    if (!sight || extra == 0) return g_heroSeesAgent(viewer, agentId);
    // LogLevel=debug: also ask with the original sight and log the agents only the mod shows.
    const int before = log::Enabled(log::Level::Debug) ? g_heroSeesAgent(viewer, agentId) : -1;
    const int original = *sight;
    *sight = original + extra;
    const int result = g_heroSeesAgent(viewer, agentId);
    *sight = original;
    if (before == 0 && result != 0 && g_loggedAgents.insert(agentId).second) {
        log::Debug("Sight: agent {} visible only with the larger sight", agentId);
    }
    return result;
}

// Whether enemies' sight against the hero is scaled right now (not while he sneaks).
bool HeroScaledNow() {
    if (!g_hero) return false;
    const std::uint32_t flags = *Field<std::uint32_t>(g_hero, kAgentFlagsField);
    static bool s_sneaking = false;
    const bool sneaking = (flags & kAgentSneakFlag) != 0;
    if (sneaking != s_sneaking) {
        s_sneaking = sneaking;
        log::Debug("Sight: the hero {} sneaking", sneaking ? "starts" : "stops");
    }
    return ScalesAgainstHero(flags);
}

// Runs `call` with the observer's sight set for [Sight] Combat and puts the value back.
template <typename Call>
int WithCombatSight(void* observer, bool targetIsHero, Call call) {
    int* sight = AgentSight(observer);
    if (!sight || !g_hero) return call();
    if (targetIsHero && observer != g_hero && !HeroScaledNow()) return call();
    const int original = *sight;
    void* const outerAgent = g_raisedAgent;
    const int outerOriginal = g_raisedOriginal;
    if (observer != g_raisedAgent) {
        g_raisedAgent = observer;
        g_raisedOriginal = original;
    }
    *sight = CombatSight(original, observer == g_hero, targetIsHero, ExtraTilesNow());
    const int result = call();
    *sight = original;
    g_raisedAgent = outerAgent;
    g_raisedOriginal = outerOriginal;
    return result;
}

// An agent's sight without the raise of WithCombatSight.
int OwnSight(void* agent) {
    if (agent == g_raisedAgent) return g_raisedOriginal;
    const int* sight = AgentSight(agent);
    return sight ? *sight : 0;
}

void* AgentByIndex(int index) {
    void* table = g_agentTable ? *g_agentTable : nullptr;
    if (!table || index < 0 || index >= *Field<int>(table, kAgentCountField)) return nullptr;
    void** agents = *Field<void**>(table, kAgentListField);
    return agents ? agents[index] : nullptr;
}

// The game's distance between two agents, as the fight controllers measure it.
int AgentDistance(void* from, void* to) {
    const int x1 = *Field<int>(from, kAgentX) + *Field<int>(from, kAgentDx);
    const int y1 = *Field<int>(from, kAgentY) + *Field<int>(from, kAgentDy);
    const int x2 = *Field<int>(to, kAgentX) + *Field<int>(to, kAgentDx);
    const int y2 = *Field<int>(to, kAgentY) + *Field<int>(to, kAgentDy);
    if (g_distance) return g_distance(x1, y1, x2, y2);
    return static_cast<int>(std::lround(std::hypot(static_cast<double>(x2 - x1), static_cast<double>(y2 - y1))));
}

// The hero's Elven Sight step (the skill manager holds the player's skills), 0 if unknown.
int ElvenSightStep() {
    void* manager = g_skillManager ? *g_skillManager : nullptr;
    void* skill = manager && g_skillByName ? g_skillByName(manager, nullptr, kElvenSightSkill) : nullptr;
    if (!skill) return 0;
    return SkillStep(*Field<int>(skill, kSkillLearnedField) != 0, *Field<int>(skill, kSkillValueField));
}

void __cdecl ShotDetour(void* attacker, void* record) {
    void* target = record ? AgentByIndex(*Field<int>(record, kShotTargetField)) : nullptr;
    if (!attacker || !target || g_shotTarget) return g_shot(attacker, record);
    g_shotDistance = AgentDistance(attacker, target);
    g_shotShare = 0.0f;
    g_shotSpeed = kMinArrowSpeed;
    g_shotStep = 0;
    if (attacker == g_hero) {  // only the player's archery improves
        const bool skill = g_aimLead == SightAimLead::Skill || g_arrowSpeed == kArrowSpeedSkill;
        g_shotStep = skill ? ElvenSightStep() : 0;
        g_shotShare = g_aimLead == SightAimLead::Skill
                          ? SkillLeadShare(g_shotStep, g_shotDistance)
                          : LeadShare(g_aimLead, g_shotDistance, OwnSight(attacker) * kTileSize);
        g_shotSpeed = g_arrowSpeed == kArrowSpeedSkill ? SkillArrowSpeed(g_shotStep) : g_arrowSpeed;
    }
    g_shotTarget = target;
    g_shot(attacker, record);  // frees the record
    g_shotTarget = nullptr;
}

// Path space: a = x + y, c = -2y (docs/re/visibility.md, "Arrow flight").
void __cdecl ArrowPathDetour(int a0, int h0, int c0, int a1, int h1, int c1, void* path, int* life, float speed) {
    void* target = g_shotTarget;
    if (!target || speed <= 0.0f) return g_arrowPath(a0, h0, c0, a1, h1, c1, path, life, speed);
    speed = speed * static_cast<float>(g_shotSpeed) / 100.0f;
    float flight = -1.0f;
    float lead = 0.0f;
    if (*Field<int>(target, kAgentMoveSteps) > 0) {
        const float vx = *Field<float>(target, kAgentVelocityX);
        const float vy = *Field<float>(target, kAgentVelocityY);
        const float va = vx + vy;
        const float vc = -2.0f * vy;
        flight = InterceptTicks(static_cast<float>(a1 - a0), static_cast<float>(c1 - c0), va, vc, speed);
        if (flight > 0.0f) {
            lead = flight * g_shotShare;
            a1 += static_cast<int>(std::lround(va * lead));
            c1 += static_cast<int>(std::lround(vc * lead));
        }
    }
    g_arrowPath(a0, h0, c0, a1, h1, c1, path, life, speed);
    if (!life) return;
    const int before = *life;
    const double length = std::hypot(static_cast<double>(a1 - a0), static_cast<double>(c1 - c0));
    const int needed = static_cast<int>(std::ceil(length / speed)) + kArrowLifeMarginTicks;
    if (*life < needed) *life = needed;
    log::Debug("Sight: arrow at agent {}: distance {}, lead {:.1f} of {:.1f} ticks, speed {} % (Elven Sight {}), "
               "flight {} -> {} ticks",
               *Field<std::uint16_t>(target, kAgentIdField), g_shotDistance, lead, flight, g_shotSpeed, g_shotStep,
               before, *life);
}

int __fastcall SeesEnemyDetour(void* viewer, void* /*edx*/, int agentId) {
    // Inside a fight controller the attacker's sight is already set.
    if (g_combatDepth > 0 || !viewer || !g_hero) return g_seesEnemy(viewer, agentId);
    const bool targetIsHero = agentId == *Field<std::uint16_t>(g_hero, kAgentIdField);
    return WithCombatSight(*Field<void*>(viewer, kViewerHeroField), targetIsHero,
                           [&] { return g_seesEnemy(viewer, agentId); });
}

template <std::size_t N>
int __fastcall FightDetour(void* controller, void* /*edx*/) {
    void* attacker = *Field<void*>(controller, kFightAttackerField);
    void* record = *Field<void*>(controller, kFightTargetRecordField);
    void* target = record ? *Field<void*>(record, kTargetRecordAgentField) : nullptr;
    ++g_combatDepth;
    const int result = WithCombatSight(attacker, target && target == g_hero, [&] { return g_fight[N](controller); });
    --g_combatDepth;
    return result;
}

void __fastcall PerceptionScanDetour(void* viewer, void* /*edx*/) {
    void* outer = g_scanViewer;
    g_scanViewer = viewer;
    g_perceptionScan(viewer);
    g_scanViewer = outer;
}

int __cdecl DistanceDetour(int x1, int y1, int x2, int y2) {
    const int distance = g_distance(x1, y1, x2, y2);
    if (!g_scanViewer || g_probing || !g_hero || !HeroScaledNow()) return distance;
    if (x2 != *Field<int>(g_hero, kAgentX) + *Field<int>(g_hero, kAgentDx) ||
        y2 != *Field<int>(g_hero, kAgentY) + *Field<int>(g_hero, kAgentDy)) {
        return distance;
    }
    void* observer = *Field<void*>(g_scanViewer, kViewerHeroField);
    int* sight = observer && observer != g_hero ? AgentSight(observer) : nullptr;
    if (!sight || *sight <= 0) return distance;
    const int original = *sight;
    const int scaled = CombatSight(original, false, true, ExtraTilesNow());
    if (scaled <= original || distance > scaled * kTileSize) return distance;
    // Enemy with a free line of sight at the scaled range? The game's own test answers both.
    g_probing = true;
    *sight = scaled;
    const int enemy = g_seesEnemy(g_scanViewer, *Field<std::uint16_t>(g_hero, kAgentIdField));
    *sight = original;
    g_probing = false;
    return enemy ? distance * original / scaled : distance;
}

template <std::size_t... N>
constexpr std::array<void*, sizeof...(N)> FightDetours(std::index_sequence<N...>) {
    return {reinterpret_cast<void*>(&FightDetour<N>)...};
}

using SwapStartFn = void(__thiscall*)(void* move, int targetId);
using TextByIdFn = const char*(__thiscall*)(void* texts, int group, int id);
using SayFn = void(__cdecl*)(void* speech, const char* text);
SwapStartFn g_swapStart = nullptr;
void* g_texts = nullptr;
TextByIdFn g_textById = nullptr;
SayFn g_say = nullptr;

// [Sight] Combat=original: the Wizard's swap reaches only whom the original sight would draw.
void __fastcall SwapStartDetour(void* move, void* /*edx*/, int targetId) {
    void* agent = move ? AgentByIndex(*Field<int>(move, kSwapMoveAgentField)) : nullptr;
    void* viewer = agent ? *Field<void*>(agent, kAgentViewerField) : nullptr;
    if (targetId == -1 || !agent || agent != g_hero || !viewer || !g_heroSeesAgent ||
        *Field<int>(move, kSwapMoveRunningField) != 0 || g_heroSeesAgent(viewer, targetId) != 0) {
        return g_swapStart(move, targetId);
    }
    log::Debug("Sight: swap with agent {} refused - beyond the original sight ([Sight] Combat=original)", targetId);
    void* speech = *Field<void*>(agent, kAgentSpeechField);
    if (!speech || !g_texts || !g_textById || !g_say) return;
    if (const char* text = g_textById(g_texts, kTextGroupInterface, kTextCannotDoThatHere)) g_say(speech, text);
}

int __fastcall AgentClickDetour(void* player, void* /*edx*/) {
    g_inClick = true;
    const int result = g_agentClick(player);
    g_inClick = false;
    return result;
}

constexpr const char* kAimNames[] = {"extra", "full", "off", "skill"};

std::string SpeedName(int percent) { return percent == kArrowSpeedSkill ? "skill" : std::to_string(percent); }

// Test hotkeys (game thread): change the value for the next shot and show it.
void OnCycleAimLead() {
    g_aimLead = NextAimLead(g_aimLead);
    const char* name = kAimNames[static_cast<int>(g_aimLead)];
    log::Info("Sight: arrows lead walking targets: {} (hotkey)", name);
    overlay::ShowNotice(L"AimLead=" + std::wstring(name, name + std::strlen(name)), 3);
}

void OnCycleArrowSpeed() {
    g_arrowSpeed = NextArrowSpeed(g_arrowSpeed);
    const std::string name = SpeedName(g_arrowSpeed);
    log::Info("Sight: the hero's arrows fly at {} % of the game's speed (hotkey)", name);
    overlay::ShowNotice(L"ArrowSpeed=" + std::wstring(name.begin(), name.end()), 3);
}

}  // namespace

SightRange ParseSightRange(std::string_view text, bool& valid) {
    const std::string value = Lower(text);
    valid = true;
    if (value == "screen") return SightRange::Screen;
    if (value == "original") return SightRange::Original;
    valid = false;
    return SightRange::Screen;
}

SightCombat ParseSightCombat(std::string_view text, bool& valid) {
    const std::string value = Lower(text);
    valid = true;
    if (value == "screen") return SightCombat::Screen;
    if (value == "original") return SightCombat::Original;
    valid = false;
    return SightCombat::Screen;
}

SightClicks ParseSightClicks(std::string_view text, bool& valid) {
    const std::string value = Lower(text);
    valid = true;
    if (value == "follow") return SightClicks::Follow;
    if (value == "original") return SightClicks::Original;
    valid = false;
    return SightClicks::Follow;
}

SightAimLead ParseSightAimLead(std::string_view text, bool& valid) {
    const std::string value = Lower(text);
    valid = true;
    if (value == "extra") return SightAimLead::Extra;
    if (value == "full") return SightAimLead::Full;
    if (value == "off") return SightAimLead::Off;
    if (value == "skill") return SightAimLead::Skill;
    valid = false;
    return SightAimLead::Extra;
}

SightAimLead NextAimLead(SightAimLead mode) {
    switch (mode) {
        case SightAimLead::Extra: return SightAimLead::Full;
        case SightAimLead::Full: return SightAimLead::Off;
        case SightAimLead::Off: return SightAimLead::Skill;
        default: return SightAimLead::Extra;
    }
}

int ParseArrowSpeed(std::string_view text, bool& valid) {
    std::string value = Lower(text);
    valid = true;
    if (value == "skill") return kArrowSpeedSkill;
    if (!value.empty() && value.back() == '%') value.pop_back();
    valid = !value.empty() && value.size() <= 4 &&
            std::all_of(value.begin(), value.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
    if (!valid) return kMinArrowSpeed;
    return std::clamp(std::stoi(value), kMinArrowSpeed, kMaxArrowSpeed);
}

int NextArrowSpeed(int percent) {
    if (percent == kArrowSpeedSkill) return kMinArrowSpeed;
    const int next = percent + kArrowSpeedStep;
    return next > kMaxArrowSpeed ? kArrowSpeedSkill : next;
}

int SkillStep(bool learned, int value) {
    return learned ? std::clamp(value / 20 + 1, 1, kSkillSteps) : 0;
}

int SkillArrowSpeed(int step) {
    return kMinArrowSpeed + (kMaxArrowSpeed - kMinArrowSpeed) * std::clamp(step, 0, kSkillSteps) / kSkillSteps;
}

float SkillLeadShare(int step, int distance) {
    const float extra = LeadShare(SightAimLead::Extra, distance, kOriginalHeroSight * kTileSize);
    return extra + (1.0f - extra) * static_cast<float>(std::clamp(step, 0, kSkillSteps)) / kSkillSteps;
}

float InterceptTicks(float da, float dc, float va, float vc, float speed) {
    // |d + v t| = speed * t  ->  (speed^2 - v.v) t^2 - 2 (d.v) t - d.d = 0, the positive root.
    const float spare = speed * speed - (va * va + vc * vc);
    if (spare <= 0.0f) return -1.0f;
    const float dv = da * va + dc * vc;
    return (dv + std::sqrt(dv * dv + spare * (da * da + dc * dc))) / spare;
}

float LeadShare(SightAimLead mode, int distance, int originalReach) {
    if (mode == SightAimLead::Off || distance <= 0) return 0.0f;
    if (mode == SightAimLead::Full) return 1.0f;
    return distance > originalReach ? 1.0f - static_cast<float>(originalReach) / static_cast<float>(distance) : 0.0f;
}

int ExtraSightTiles(int screenWidth) {
    const int extraPixels = (screenWidth - kOriginalScreenWidth) / 2;
    return extraPixels > 0 ? (extraPixels + kTileSize - 1) / kTileSize + kEdgeMarginTiles : 0;
}

int CombatSight(int sight, bool observerIsHero, bool targetIsHero, int extraTiles) {
    if (extraTiles <= 0) return sight;
    if (observerIsHero) return sight + extraTiles;
    if (!targetIsHero) return sight;
    const int scaled = kOriginalHeroSight + extraTiles;
    return (sight * scaled + kOriginalHeroSight / 2) / kOriginalHeroSight;
}

bool ScalesAgainstHero(std::uint32_t heroFlags) { return (heroFlags & kAgentSneakFlag) == 0; }

bool InstallCombatSightAt(void* seesEnemy, void* const* fight, std::size_t fightCount, void* perceptionScan,
                          void* distance) {
    if (fightCount != std::size(g_fight)) return false;
    if (!hooks::CreateRaw("SeesEnemy", seesEnemy, reinterpret_cast<void*>(&SeesEnemyDetour),
                          reinterpret_cast<void**>(&g_seesEnemy)) ||
        !hooks::Enable("SeesEnemy")) {
        return false;
    }
    static constexpr const char* kNames[] = {"Fight0", "Fight1", "Fight2", "Fight3"};
    const auto detours = FightDetours(std::make_index_sequence<std::size(kFightRvas)>{});
    for (std::size_t i = 0; i < fightCount; ++i) {
        if (!hooks::CreateRaw(kNames[i], fight[i], detours[i], reinterpret_cast<void**>(&g_fight[i])) ||
            !hooks::Enable(kNames[i])) {
            return false;
        }
    }
    if (!perceptionScan || !distance) return true;
    g_scanViewer = nullptr;
    g_probing = false;
    return hooks::CreateRaw("PerceptionScan", perceptionScan, reinterpret_cast<void*>(&PerceptionScanDetour),
                            reinterpret_cast<void**>(&g_perceptionScan)) &&
           hooks::CreateRaw("Distance", distance, reinterpret_cast<void*>(&DistanceDetour),
                            reinterpret_cast<void**>(&g_distance)) &&
           hooks::Enable("PerceptionScan") && hooks::Enable("Distance");
}

bool InstallArrowsAt(void* shot, void* arrowPath, void* const* agentTable, SightAimLead aimLead, int speedPercent,
                     void* skillByName, void* const* skillManager) {
    g_agentTable = agentTable;
    g_aimLead = aimLead;
    g_arrowSpeed =
        speedPercent == kArrowSpeedSkill ? kArrowSpeedSkill : std::clamp(speedPercent, kMinArrowSpeed, kMaxArrowSpeed);
    g_skillByName = reinterpret_cast<SkillByNameFn>(skillByName);
    g_skillManager = skillManager;
    g_shotTarget = nullptr;
    return hooks::CreateRaw("Shot", shot, reinterpret_cast<void*>(&ShotDetour), reinterpret_cast<void**>(&g_shot)) &&
           hooks::CreateRaw("ArrowPath", arrowPath, reinterpret_cast<void*>(&ArrowPathDetour),
                            reinterpret_cast<void**>(&g_arrowPath)) &&
           hooks::Enable("Shot") && hooks::Enable("ArrowPath");
}

bool InstallSightAt(void* heroSeesAgent,void* agentClick, const int* screenWidth, SightClicks clicks) {
    g_screenWidth = screenWidth;
    g_hero = nullptr;
    g_combatDepth = 0;
    g_inClick = false;
    g_raisedAgent = nullptr;
    g_distance = nullptr;
    g_loggedWidth = -1;
    if (!hooks::CreateRaw("HeroSeesAgent", heroSeesAgent, reinterpret_cast<void*>(&HeroSeesAgentDetour),
                          reinterpret_cast<void**>(&g_heroSeesAgent)) ||
        !hooks::Enable("HeroSeesAgent")) {
        return false;
    }
    if (clicks == SightClicks::Follow) return true;
    return hooks::CreateRaw("AgentClick", agentClick, reinterpret_cast<void*>(&AgentClickDetour),
                            reinterpret_cast<void**>(&g_agentClick)) &&
           hooks::Enable("AgentClick");
}

bool InstallSwapReachAt(void* swapStart, void* const* agentTable, void* texts, void* textById, void* say) {
    if (!g_heroSeesAgent) return false;
    if (agentTable) g_agentTable = agentTable;
    g_texts = texts;
    g_textById = reinterpret_cast<TextByIdFn>(textById);
    g_say = reinterpret_cast<SayFn>(say);
    return hooks::CreateRaw("SwapStart", swapStart, reinterpret_cast<void*>(&SwapStartDetour),
                            reinterpret_cast<void**>(&g_swapStart)) &&
           hooks::Enable("SwapStart");
}

namespace {

// Target of the E8 call at `call`.
void* CallTarget(std::uintptr_t call) {
    std::int32_t rel = 0;
    std::memcpy(&rel, reinterpret_cast<const void*>(call + 1), sizeof(rel));
    return reinterpret_cast<void*>(call + 5 + static_cast<std::uintptr_t>(rel));
}

void InstallSwapReach() {
    const std::uintptr_t start = game::Resolve({"SwapStart", kSwapStartPattern, 0, kSwapStartRva});
    if (!start) {
        log::Warn("Sight: swap code not found - the Wizard's swap reaches the whole screen");
        return;
    }
    std::uintptr_t table = 0, texts = 0;
    std::memcpy(&table, reinterpret_cast<const void*>(start + kSwapAgentTableOperandOffset), sizeof(table));
    std::memcpy(&texts, reinterpret_cast<const void*>(start + kSwapTextsOperandOffset), sizeof(texts));
    if (!InstallSwapReachAt(reinterpret_cast<void*>(start), reinterpret_cast<void* const*>(table),
                            reinterpret_cast<void*>(texts), CallTarget(start + kSwapTextCallOffset),
                            CallTarget(start + kSwapSayCallOffset))) {
        log::Warn("Sight: swap hook failed - the Wizard's swap reaches the whole screen");
        return;
    }
    log::Info("Sight: the Wizard's swap keeps the original reach ([Sight] Combat=original)");
}

}  // namespace

bool InstallSight() {
    const std::string rangeText = config::GetString("Sight", "Range", "screen");
    bool valid = true;
    const SightRange range = ParseSightRange(rangeText, valid);
    if (!valid) log::Warn("[Sight] Range=\"{}\" is not screen or original - using screen", rangeText);
    if (range == SightRange::Original) {
        log::Info("Sight: original ([Sight] Range=original)");
        return false;
    }
    const std::string clicksText = config::GetString("Sight", "Clicks", "follow");
    const SightClicks clicks = ParseSightClicks(clicksText, valid);
    if (!valid) log::Warn("[Sight] Clicks=\"{}\" is not follow or original - using follow", clicksText);

    const std::uintptr_t test = game::Resolve({"HeroSeesAgent", kHeroSeesAgentPattern, 0, kHeroSeesAgentRva});
    const std::uintptr_t circle = game::Resolve({"ScreenWidth", kScreenWidthPattern, 0, kScreenWidthRva});
    const std::uintptr_t click =
        clicks == SightClicks::Original ? game::Resolve({"AgentClick", kAgentClickPattern, 0, kAgentClickRva}) : 0;
    if (!test || !circle || (clicks == SightClicks::Original && !click)) {
        log::Warn("Sight: game code not found - sight as in the original");
        return false;
    }
    std::uintptr_t width = 0;
    std::memcpy(&width, reinterpret_cast<const void*>(circle + kScreenWidthOperandOffset), sizeof(width));
    if (!InstallSightAt(reinterpret_cast<void*>(test), reinterpret_cast<void*>(click),
                        reinterpret_cast<const int*>(width), clicks)) {
        return false;
    }
    log::Info("Sight: the hero sees to the screen's edge ([Sight] Range=screen, Clicks={})",
              clicks == SightClicks::Follow ? "follow" : "original");

    const std::string combatText = config::GetString("Sight", "Combat", "screen");
    const SightCombat combat = ParseSightCombat(combatText, valid);
    if (!valid) log::Warn("[Sight] Combat=\"{}\" is not screen or original - using screen", combatText);
    if (combat == SightCombat::Original) {
        log::Info("Sight: combat ranges as in the original ([Sight] Combat=original)");
        InstallSwapReach();
        return true;
    }
    const std::uintptr_t seesEnemy = game::Resolve({"SeesEnemy", kSeesEnemyPattern, 0, kSeesEnemyRva});
    void* fight[std::size(kFightRvas)] = {};
    bool found = seesEnemy != 0;
    for (std::size_t i = 0; i < std::size(kFightRvas); ++i) {
        fight[i] = reinterpret_cast<void*>(game::Resolve({"Fight", kFightPatterns[i], 0, kFightRvas[i]}));
        found = found && fight[i];
    }
    const std::uintptr_t scan = game::Resolve({"PerceptionScan", kPerceptionScanPattern, 0, kPerceptionScanRva});
    const std::uintptr_t distance = game::Resolve({"Distance", kDistancePattern, 0, kDistanceRva});
    found = found && scan && distance;
    if (!found || !InstallCombatSightAt(reinterpret_cast<void*>(seesEnemy), fight, std::size(fight),
                                        reinterpret_cast<void*>(scan), reinterpret_cast<void*>(distance))) {
        log::Warn("Sight: fight code not found - combat ranges as in the original");
        return true;
    }
    log::Info("Sight: the hero's bow reaches what he sees, enemies watching him see as far unless he sneaks "
              "([Sight] Combat=screen)");

    const std::string aimText = config::GetString("Sight", "AimLead", "skill");
    const SightAimLead aimLead = ParseSightAimLead(aimText, valid);
    if (!valid) log::Warn("[Sight] AimLead=\"{}\" is not extra, full, off or skill - using extra", aimText);
    const std::string speedText = config::GetString("Sight", "ArrowSpeed", "skill");
    const int speed = ParseArrowSpeed(speedText, valid);
    if (!valid) log::Warn("[Sight] ArrowSpeed=\"{}\" is not a percentage or skill - using 100", speedText);
    const std::uintptr_t skillByName = game::Resolve({"SkillByName", kSkillByNamePattern, 0, kSkillByNameRva});
    const std::uintptr_t skillUser = game::Resolve({"SkillManager", kSkillManagerPattern, 0, kSkillManagerRva});
    std::uintptr_t skillManager = 0;
    if (skillUser) {
        std::memcpy(&skillManager, reinterpret_cast<const void*>(skillUser + kSkillManagerOperandOffset),
                    sizeof(skillManager));
    }
    if (!skillByName || !skillManager) log::Warn("Sight: skill code not found - skill counts as Elven Sight 0");
    const std::uintptr_t shot = game::Resolve({"Shot", kShotPattern, 0, kShotRva});
    const std::uintptr_t arrowPath = game::Resolve({"ArrowPath", kArrowPathPattern, 0, kArrowPathRva});
    if (!shot || !arrowPath) {
        log::Warn("Sight: arrow code not found - arrows fly as in the original");
        return true;
    }
    std::uintptr_t table = 0;
    std::memcpy(&table, reinterpret_cast<const void*>(shot + kShotAgentTableOperandOffset), sizeof(table));
    if (!InstallArrowsAt(reinterpret_cast<void*>(shot), reinterpret_cast<void*>(arrowPath),
                         reinterpret_cast<void* const*>(table), aimLead, speed,
                         skillByName && skillManager ? reinterpret_cast<void*>(skillByName) : nullptr,
                         reinterpret_cast<void* const*>(skillManager))) {
        log::Warn("Sight: arrow hooks failed - arrows fly as in the original");
        return true;
    }
    log::Info("Sight: arrows fly as far as the bow reaches, the hero's lead walking targets ([Sight] AimLead={}, "
              "ArrowSpeed={})",
              kAimNames[static_cast<int>(aimLead)], SpeedName(g_arrowSpeed));
    input::RegisterHotkey("CycleAimLead", "", &OnCycleAimLead);
    input::RegisterHotkey("CycleArrowSpeed", "", &OnCycleArrowSpeed);
    return true;
}

}  // namespace ddmod::features
