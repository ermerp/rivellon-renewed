// ddmod_probe.asi - developer tool, not shipped. Logs game state for bug research from inside the
// process, so it works the same on Windows and on the Steam Deck (tools that read the memory from
// outside exist only for Windows) and sees every game tick. It only reads, unless told otherwise by
// the command file (below).
// Log: ddmod_probe.log next to the .asi (the start before: ddmod_probe.prev.log).
//
// Watched (docs/re/engine-bugs.md):
//   HERO   base sight and base resistances, at every load and on every change
//   AGENT  frozen, dying and corpse marks, death animation and stun counter of every agent
//   DEATH  the death animation's "make the corpse" callback: the tick it waits for, and whether
//          that tick came, was skipped, or the animation ended without it
//   STUCK  an agent that is dying, has no animation any more and never became a corpse
//   ACTION the hero's action (agent +0x216; 8 = stands ready with a bow, 9 = shoots), his picture and
//          whether the action has pictures
//   BUILD  the pictures of one of the hero's actions are put together again (loading builds all of
//          them another way, so it logs nothing)
//   CLASS  an agent's class changed (polymorph, shapeshift, ghost): old and new name, hero's marks
//   CALL   change class / end effects: entries of the functions a polymorph goes through, with the
//          nesting depth (NESTED = entered again before the first call returned)
//   HEALTH an agent's health changed: old and new value (from tick to tick)
//   HURT   the agent's damage method: victim, attacker, damage before armour, kind (1 lightning)
//   EFFECT an effect of a hit is asked for: source, target, effect, value and the fifth argument
//   CRASH  an access violation or DebugBreak: address, registers, code addresses on the stack
//   BADARG the C runtime's check for a wrong argument or index, which ends the game: its caller and
//          code addresses on the stack
//
// Commands: lines in ddmod_probe.cmd next to the .asi, read within a second and then deleted. They
// CHANGE the game - throwaway saves only:
//   list [<radius>]          agents around the hero: place, health, chance of the second kind of death
//   frost <id>|hero [<value>]  the game's own "freeze agent" method, as a trap calls it
//   hit <id>|hero <effect> <value>  the effect of a weapon's charm, as a hit calls it (30 frost)
//   resist <id>|hero [<value>]  shows the spirit resistance, or sets it (until the game counts it again)
//   life <id>|hero <value>   sets the health (and the maximum, if that is smaller)
//   chance <id> <percent>    chance of the second kind of death, for the agent's whole class
//   die <id> early|late [<ticks> [<stun>]]  the game's die method, <ticks> from now, before or after
//                            the effects (frost, ...) of that tick are run; <stun>: right after it
//                            the game's stun method with that many ticks, as a stunning blow does
//   cast <effect> <id>|hero [<level 0-99> [<class>|- [<force>]]]  starts a spell effect on the agent
//                            as the story does (23 polymorph, 44 necro shift, 50 shapeshift, 53
//                            ghost); <class>: name of the new class, <force> 1: no resistance check
//   hold <n>                 opens config.div <n> times with the game's own fopen and keeps it open:
//                            occupies streams of the 256 the game has (docs/re/load-leak.md)
//   movie <n>                a movie as the story starts it: 0 kz, 1 scene1, 2 scene2
//   story, call, query, kill, streams   the quest story, see story.h
//   script <id>, files       move scripts and open files, see scripts.h (also what is logged there)
//
// Fixed addresses of 1.0062A: the tool does nothing unless the SHA-256 of div.exe matches.

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <windows.h>

#include "core/hooks.h"
#include "core/log.h"
#include "core/paths.h"
#include "game/exe.h"
#include "game/window.h"
#include "scripts.h"
#include "skills.h"
#include "story.h"

namespace {

using namespace ddmod;

constexpr std::uintptr_t kTick = 0x505BC0;           // game tick, run by the main loop
constexpr std::uintptr_t kDie = 0x4188E0;            // agent's die method (this in ecx)
constexpr std::uintptr_t kMakeCorpse = 0x4160E0;     // corpse and loot (this in ecx)
constexpr std::uintptr_t kFrostStart = 0x4D0930;     // effect 30 (weapons, arrows) starts
constexpr std::uintptr_t kAnimStep = 0x40E4D0;       // one animation part (this in ecx; part, stun)
constexpr std::uintptr_t kAfterEffects = 0x4C7880;   // called by the tick right after the effects
constexpr std::uintptr_t kFreezeAgent = 0x429950;    // agent method (value, 1, attacker id or -1)
constexpr std::uintptr_t kWeaponEffect = 0x4C6500;   // (source, target, effect, value, 0, 0): charm of a weapon
constexpr std::uintptr_t kWeaponEffects = 0x6DFE18;  // its this
constexpr std::uintptr_t kHurtAgent = 0x417B40;      // agent method (attacker, damage, kind, ...)
constexpr std::uintptr_t kStunAgent = 0x429A20;      // agent method (ticks)
constexpr std::size_t kDieSlot = 0x34;               // the die method in the agent's vtable
constexpr std::uintptr_t kDeathCallback = 0x414FE0;  // set in the part that ends the death animation
constexpr std::uintptr_t kBuildAction = 0x43B2B0;    // visualizer (ecx) puts an action's pictures together (action)
constexpr std::uintptr_t kAgentManager = 0x658D50;
constexpr std::uintptr_t kEffectManager = 0x658C38;
constexpr std::uintptr_t kClock = 0x658C1C;
constexpr std::uintptr_t kStartEffect = 0x4DF5D0;    // effect manager (ecx) starts an effect (record)
constexpr std::uintptr_t kEndEffects = 0x4D3DD0;     // effect manager (ecx) ends an agent's effects (id, except)
constexpr std::uintptr_t kChangeClass = 0x42F860;    // agent method (class or -1 = back, keep)
constexpr std::uintptr_t kFindClass = 0x422680;      // agent manager (ecx): class number of a name, or -1
constexpr std::uintptr_t kBadArgument = 0x5E5E68;   // import thunk of _invalid_parameter_noinfo
constexpr std::uintptr_t kHeroVtable = 0x6098CC;
constexpr std::uintptr_t kGameOpen = 0x5E5CB8;       // import thunk of the game's fopen

constexpr std::uint32_t kDying = 0x80, kCorpse = 0x100;  // agent +0x220
constexpr std::uint32_t kFrozen = 0x200;                 // agent +0x224
constexpr std::uint32_t kStuckTicks = 50;                // ticks without an animation before it is reported

// Registers as `pushad` leaves them, then the hooked function's own stack.
struct Frame {
    std::uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;
    std::uint32_t returnAddress;
    std::uint32_t args[5];
};

std::uint32_t U32(std::uintptr_t address) { return *reinterpret_cast<const std::uint32_t*>(address); }

struct AgentState {
    std::uint32_t id, address, vtable, flags, flags2, animation, stun, health;
    bool SameAs(const AgentState& o) const {
        return address == o.address && ((flags ^ o.flags) & (kDying | kCorpse)) == 0 &&
               ((flags2 ^ o.flags2) & kFrozen) == 0 && (stun != 0) == (o.stun != 0) &&
               (!(flags & kDying) || animation == o.animation);
    }
    bool Notable() const { return (flags & (kDying | kCorpse)) || (flags2 & kFrozen) || stun; }
};

constexpr std::uint32_t kMaxAgents = 4096;
AgentState g_now[kMaxAgents];
std::uint32_t g_tick = 0;

struct Hero {
    std::uint32_t address = 0, stats = 0;
    int base[5] = {};
};

// Copies what is watched; false while the agent table cannot be read (during a load). No C++
// objects with destructors in here - __try does not allow them.
bool ReadAgents(std::uint32_t& count, Hero& hero) {
    count = 0;
    __try {
        const std::uint32_t manager = U32(kAgentManager);
        if (!manager) return false;
        const std::uint32_t ids = U32(manager), listed = U32(manager + 4), table = U32(manager + 0xC);
        if (!ids || !table || listed > 20000) return false;
        for (std::uint32_t i = 0; i < listed && count < kMaxAgents; ++i) {
            const std::uint32_t id = U32(ids + 4 * i);
            const std::uint32_t a = U32(table + 4 * id);
            if (!a) continue;
            g_now[count++] = {id, a, U32(a), U32(a + 0x220), U32(a + 0x224), U32(a + 0x2E0), U32(a + 0x2AC),
                              U32(a + 0x2C) ? U32(U32(a + 0x2C) + 4) : 0};
            if (U32(a) == kHeroVtable && !hero.address) {
                hero.address = a;
                hero.stats = U32(a + 0x2C);
                if (hero.stats) {
                    hero.base[0] = static_cast<int>(U32(hero.stats + 0x54));
                    for (int r = 0; r < 4; ++r) hero.base[1 + r] = static_cast<int>(U32(hero.stats + 0x5C + 4 * r));
                }
            }
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// What the hero shows. Visualizer (agent +0x2E4): actions from +0x08, 0x1C bytes each, marks at
// +0x14 (1 = has pictures, 4 = must be put together again); +0x238 picture, +0x23B direction.
struct Shown {
    std::uint32_t visualizer = 0, action = 0, marks = 0, animation = 0, flags = 0;
    bool operator==(const Shown&) const = default;
};
Shown ReadShown(std::uint32_t agent) {
    Shown s;
    s.visualizer = U32(agent + 0x2E4);
    s.action = *reinterpret_cast<const std::uint8_t*>(agent + 0x216);
    s.animation = U32(agent + 0x2E0);
    s.flags = U32(agent + 0x220) & 0x20008002;  // combat mode, ranged weapon, last picture held
    if (s.visualizer) s.marks = *reinterpret_cast<const std::uint8_t*>(s.visualizer + 0x1C + s.action * 0x1C);
    return s;
}
Shown g_shown;

struct Known {
    AgentState state;
    std::uint32_t withoutAnimation = 0;
    std::uint32_t record = 0;  // class record, agent +0x228
    bool reported = false;
};
std::map<std::uint32_t, Known> g_known;
Hero g_hero;

struct Death {
    std::uint32_t agent, wanted, last;
};
std::map<std::uint32_t, Death> g_deaths;  // by animation part

struct PendingDeath {
    std::uint32_t id, tick;
    bool late;
    int stun;
};
std::vector<PendingDeath> g_pending;

void OnHero(const Hero& hero) {
    if (hero.address != g_hero.address || hero.stats != g_hero.stats) {
        g_known.clear();
        g_deaths.clear();
        g_pending.clear();
    } else if (memcmp(hero.base, g_hero.base, sizeof hero.base) == 0) {
        return;
    }
    g_hero = hero;
    const int* b = hero.base;
    log::Info("{:>7} HERO   {:08X}: base sight {}, base resistances {}/{}/{}/{}", g_tick, hero.address, b[0], b[1],
              b[2], b[3], b[4]);
}

const char* ClassName(std::uint32_t record) {
    const std::uint32_t name = record ? U32(record + 0x114) : 0;
    return name ? reinterpret_cast<const char*>(name) : "?";
}

void OnAgent(const AgentState& s) {
    auto [it, added] = g_known.try_emplace(s.id, Known{s});
    Known& known = it->second;
    const std::uint32_t record = U32(s.address + 0x228);
    if (!added && known.state.address == s.address && known.record != record) {
        log::Info("{:>7} CLASS  {}: {} -> {}, clock {}, effects on the list {}", g_tick, s.id, ClassName(known.record),
                  ClassName(record), U32(U32(kClock)), U32(U32(kEffectManager) + 0x184));
    }
    known.record = record;
    if (added ? s.Notable() : !s.SameAs(known.state)) {
        log::Info("{:>7} AGENT  {}:{}{}{}{}{} animation {:08X} (flags {:08X} {:08X}, vtable {:08X}){}", g_tick, s.id,
                  s.flags & kDying ? " dying" : "", s.flags & kCorpse ? " corpse" : "",
                  s.flags2 & kFrozen ? " frozen" : "", s.stun ? " stunned" : "", s.Notable() ? "" : " normal",
                  s.animation, s.flags, s.flags2, s.vtable, added ? " [first seen]" : "");
    }
    known.state = s;
    const bool stuck = (s.flags & kDying) && !(s.flags & kCorpse) && !s.animation;
    if (!stuck) {
        known.withoutAnimation = 0;
        known.reported = false;
    } else if (++known.withoutAnimation >= kStuckTicks && !known.reported) {
        known.reported = true;
        log::Warn("{:>7} STUCK  {}: dying without animation and without corpse (flags {:08X} {:08X})", g_tick, s.id,
                  s.flags, s.flags2);
    }
}

void OnShown(std::uint32_t agent) {
    const Shown s = ReadShown(agent);
    if (s == g_shown) return;
    g_shown = s;
    log::Info("{:>7} ACTION {} marks {:X}, animation {:08X}, flags {:08X}, picture {}, visualizer {:08X}", g_tick,
              s.action, s.marks, s.animation, s.flags,
              s.visualizer ? *reinterpret_cast<const std::uint8_t*>(s.visualizer + 0x238) : 0, s.visualizer);
}

std::uint32_t AgentAddress(std::uint32_t id) {
    const auto it = g_known.find(id);
    return it == g_known.end() ? 0 : it->second.state.address;
}

void RunDeaths(bool late) {
    for (std::size_t i = 0; i < g_pending.size();) {
        const PendingDeath d = g_pending[i];
        if (d.late != late || d.tick > g_tick) {
            ++i;
            continue;
        }
        g_pending.erase(g_pending.begin() + static_cast<std::ptrdiff_t>(i));
        const std::uint32_t a = AgentAddress(d.id);
        if (!a || (U32(a + 0x220) & (kDying | kCorpse))) continue;
        log::Info("{:>7} CMD    die {} {}", g_tick, d.id, late ? "late" : "early");
        using DieFn = void(__thiscall*)(std::uint32_t, int);
        reinterpret_cast<DieFn>(U32(U32(a) + kDieSlot))(a, 0);
        if (d.stun > 0) reinterpret_cast<DieFn>(kStunAgent)(a, d.stun);
    }
}

int Place(std::uint32_t a, int axis) {
    return static_cast<int>(U32(a + 4 + 4 * axis) + U32(a + 0x1C + 4 * axis));
}

void ListAgents(int radius) {
    for (const auto& [id, known] : g_known) {
        const std::uint32_t a = known.state.address;
        const int dx = Place(a, 0) - Place(g_hero.address, 0), dy = Place(a, 1) - Place(g_hero.address, 1);
        if (std::abs(dx) > radius || std::abs(dy) > radius) continue;
        const std::uint32_t stats = U32(a + 0x2C), record = U32(a + 0x228);
        log::Info("{:>7} LIST   {}: at {:+},{:+}, health {}/{}, second death {} %, picture {}, flags {:08X} {:08X}{}",
                  g_tick, id, dx, dy, stats ? static_cast<int>(U32(stats + 4)) : 0,
                  stats ? static_cast<int>(U32(stats + 0xC)) : 0, record ? static_cast<int>(U32(record + 0x314)) : 0,
                  U32(a + 0x2E4) ? "yes" : "no", known.state.flags, known.state.flags2,
                  a == g_hero.address ? " HERO" : "");
    }
}

// The record the story's polymorph call fills (0x50 bytes; 0x58 here, the longest form, rest 0).
void CastEffect(std::istringstream& in, const std::string& line) {
    std::uint32_t effect = 0;
    std::string who, name = "-";
    int level = 99, force = 0;
    in >> effect >> who;
    if (int v = 0; in >> v) level = v;
    if (std::string n; in >> n) name = n;
    if (int f = 0; in >> f) force = f;
    const bool hero = who == "hero";
    const std::uint32_t a = hero ? g_hero.address : AgentAddress(static_cast<std::uint32_t>(std::atoi(who.c_str())));
    if (!a) {
        log::Warn("{:>7} CMD    no such agent: {}", g_tick, line);
        return;
    }
    const int target = *reinterpret_cast<const std::uint16_t*>(a + 0x214);
    using FindFn = int(__thiscall*)(std::uint32_t, const char*);
    const int wanted = name == "-" ? -1 : reinterpret_cast<FindFn>(kFindClass)(U32(kAgentManager), name.c_str());
    int record[0x58 / 4] = {};
    record[0] = effect == 23 ? 0x50 : 0x58;
    record[1] = static_cast<int>(effect);
    record[2] = effect == 23 ? -1 : target;        // caster
    record[3] = target;
    record[4] = effect == 23 ? 0x108 : 0xA;        // 8 target is an agent, 2 caster is one, 0x100 none
    record[5] = level;
    record[0x44 / 4] = -1;
    record[0x48 / 4] = wanted;
    record[0x4C / 4] = force;
    if (effect != 23) record[0x44 / 4] = wanted;   // shapeshift reads its class here
    using StartFn = std::uint32_t(__thiscall*)(std::uint32_t, int*);
    const std::uint32_t node = reinterpret_cast<StartFn>(kStartEffect)(U32(kEffectManager), record);
    if (node) *reinterpret_cast<std::uint32_t*>(node + 0x24) = 0;
    const std::uint32_t stats = U32(a + 0x2C);
    log::Info("{:>7} CMD    {} -> agent {} ({}), class number {}, effect {:08X}, spirit resistance {}, clock {}", g_tick,
              line, target, ClassName(U32(a + 0x228)), wanted, node, stats ? static_cast<int>(U32(stats + 0x34)) : 0,
              U32(U32(kClock)));
}

// Occupies streams of the game's C runtime for good, so that a leak reaches the limit sooner.
void HoldStreams(std::istringstream& in) {
    int count = 0;
    in >> count;
    using OpenFn = void*(__cdecl*)(const char*, const char*);
    int opened = 0;
    for (int i = 0; i < count; ++i) opened += reinterpret_cast<OpenFn>(kGameOpen)("config.div", "rb") != nullptr;
    log::Info("{:>7} CMD    hold {}: {} opened", g_tick, count, opened);
}

constexpr std::uint32_t kNextMovie = 0x6496CC;  // read by the main loop, -1 = none

void RunCommands() {
    const std::filesystem::path file = paths::ModDir() / L"ddmod_probe.cmd";
    std::error_code ignored;
    if (!std::filesystem::exists(file, ignored)) return;
    std::vector<std::string> lines;
    {
        std::ifstream in(file);
        for (std::string line; std::getline(in, line);) lines.push_back(line);
    }
    std::filesystem::remove(file, ignored);
    for (const std::string& line : lines) {
        std::istringstream in(line);
        std::string verb;
        in >> verb;
        if (verb.empty()) continue;
        if (verb == "list") {
            int radius = 0;
            ListAgents(in >> radius ? radius : 800);
            continue;
        }
        if (verb == "cast") {
            CastEffect(in, line);
            continue;
        }
        if (verb == "hold") {
            HoldStreams(in);
            continue;
        }
        if (verb == "movie") {
            int number = -1;
            in >> number;
            if (number >= 0 && number <= 2) *reinterpret_cast<int*>(kNextMovie) = number;
            log::Info("{:>7} CMD    {}", g_tick, line);
            continue;
        }
        if (probe::StoryCommand(verb, line.substr(line.find(verb) + verb.size()))) continue;
        if (probe::ScriptCommand(verb, line.substr(line.find(verb) + verb.size()))) continue;
        if (probe::SkillCommand(verb, line.substr(line.find(verb) + verb.size()))) continue;
        std::string who;
        in >> who;
        const bool heroToo = verb == "frost" || verb == "resist" || verb == "hit" || verb == "life";
        const std::uint32_t id = static_cast<std::uint32_t>(std::atoi(who.c_str()));
        const std::uint32_t a = who == "hero" ? g_hero.address : in ? AgentAddress(id) : 0;
        if (!a || (a == g_hero.address && !heroToo)) {
            log::Warn("{:>7} CMD    no such agent (or the hero): {}", g_tick, line);
            continue;
        }
        if (verb == "frost") {
            int value = 0;
            if (!(in >> value)) value = 20;
            using FreezeFn = void(__thiscall*)(std::uint32_t, int, int, int);
            reinterpret_cast<FreezeFn>(kFreezeAgent)(a, value, 1, -1);
        } else if (verb == "hit") {
            int effect = 0, value = 0;
            in >> effect >> value;
            const int heroId = *reinterpret_cast<const std::uint16_t*>(g_hero.address + 0x214);
            using HitFn = int(__thiscall*)(std::uint32_t, int, int, int, int, int, int);
            reinterpret_cast<HitFn>(kWeaponEffect)(kWeaponEffects, heroId, *reinterpret_cast<const std::uint16_t*>(a + 0x214),
                                                   effect, value, 0, 0);
        } else if (verb == "resist") {
            const std::uint32_t stats = U32(a + 0x2C);
            // The base value too: a hit works the current one out from it again.
            if (int value = 0; stats && in >> value) {
                *reinterpret_cast<int*>(stats + 0x34) = value;
                *reinterpret_cast<int*>(stats + 0x68) = value;
            }
            log::Info("{:>7} CMD    {}: spirit resistance {} (base {})", g_tick, who,
                      stats ? static_cast<int>(U32(stats + 0x34)) : -1, stats ? static_cast<int>(U32(stats + 0x68)) : -1);
        } else if (verb == "life") {
            const std::uint32_t stats = U32(a + 0x2C);
            if (int value = 0; stats && in >> value) {
                *reinterpret_cast<int*>(stats + 4) = value;
                if (static_cast<int>(U32(stats + 0xC)) < value) *reinterpret_cast<int*>(stats + 0xC) = value;
            }
        } else if (verb == "chance") {
            std::uint32_t percent = 0;
            const std::uint32_t record = U32(a + 0x228);
            if (record && in >> percent) *reinterpret_cast<std::uint32_t*>(record + 0x314) = percent;
        } else if (verb == "die") {
            std::string when;
            std::uint32_t ticks = 0;
            in >> when;
            if (!(in >> ticks)) ticks = 0;
            int stun = 0;
            if (!(in >> stun)) stun = 0;
            g_pending.push_back({id, g_tick + ticks, when == "late", stun});
        } else {
            log::Warn("{:>7} CMD    unknown: {}", g_tick, line);
            continue;
        }
        log::Info("{:>7} CMD    {}", g_tick, line);
    }
}

std::map<std::uint32_t, std::pair<std::uint32_t, int>> g_health;  // by agent id: address, health

void OnHealth(const AgentState& s) {
    const int now = static_cast<int>(s.health);
    const auto [at, fresh] = g_health.try_emplace(s.id, s.address, now);
    if (!fresh && at->second.first == s.address && at->second.second != now) {
        log::Info("{:>7} HEALTH {}: {} -> {} ({:+})", g_tick, s.id, at->second.second, now, now - at->second.second);
    }
    at->second = {s.address, now};
}

void __cdecl OnTick(const Frame* /*frame*/) {
    ++g_tick;
    std::uint32_t count = 0;
    Hero hero;
    if (!ReadAgents(count, hero) || !hero.address || !hero.stats) return;
    OnHero(hero);
    OnShown(hero.address);
    for (std::uint32_t i = 0; i < count; ++i) {
        OnAgent(g_now[i]);
        OnHealth(g_now[i]);
    }
    if (g_tick % 10 == 0) RunCommands();
    RunDeaths(false);
}
void __cdecl OnAfterEffects(const Frame* /*frame*/) { RunDeaths(true); }

std::uint32_t AgentId(std::uint32_t address) {
    for (const auto& [id, known] : g_known) {
        if (known.state.address == address) return id;
    }
    return 0xFFFFFFFF;
}

void __cdecl OnHurt(const Frame* frame) {
    log::Info("{:>7} HURT   {} by {}: {} damage, kind {}, from {:08X}", g_tick, static_cast<int>(AgentId(frame->ecx)),
              static_cast<int>(AgentId(frame->args[0])), static_cast<int>(frame->args[1]),
              static_cast<int>(frame->args[2]), frame->returnAddress);
}
void __cdecl OnWeaponEffect(const Frame* frame) {
    log::Info("{:>7} EFFECT {} on {}: effect {}, value {}, fifth {}, from {:08X}", g_tick, static_cast<int>(frame->args[0]),
              static_cast<int>(frame->args[1]), static_cast<int>(frame->args[2]), static_cast<int>(frame->args[3]),
              frame->args[4] != 0 ? "set" : "0", frame->returnAddress);
}

void LogCall(const char* what, const Frame* frame) {
    const std::uint32_t a = frame->ecx;
    log::Info("{:>7} CALL   {} agent {} from {:08X} (flags {:08X} {:08X}, stun {})", g_tick, what,
              static_cast<int>(AgentId(a)), frame->returnAddress, U32(a + 0x220), U32(a + 0x224), U32(a + 0x2AC));
}
// Calls that have not returned yet: a frame further up whose return address still stands in its place.
struct OpenCall {
    const std::uint32_t* at;
    std::uint32_t returnAddress;
};
std::vector<OpenCall> g_open;

void LogNested(const char* what, const Frame* frame, std::uint32_t agent) {
    const std::uint32_t* const at = &frame->returnAddress;
    while (!g_open.empty() && (g_open.back().at <= at || *g_open.back().at != g_open.back().returnAddress)) {
        g_open.pop_back();
    }
    g_open.push_back({at, frame->returnAddress});
    static std::uint32_t logged = 0;
    if (++logged > 20000) return;
    log::Info("{:>7} CALL   {} agent {} ({}, {}) from {:08X}, depth {}{}", g_tick, what, static_cast<int>(agent),
              static_cast<int>(frame->args[0]), static_cast<int>(frame->args[1]), frame->returnAddress, g_open.size(),
              g_open.size() > 1 ? " NESTED" : "");
}
void __cdecl OnChangeClass(const Frame* frame) { LogNested("change class", frame, AgentId(frame->ecx)); }
void __cdecl OnEndEffects(const Frame* frame) { LogNested("end effects", frame, frame->args[0]); }

void __cdecl OnDie(const Frame* frame) { LogCall("die", frame); }
void __cdecl OnMakeCorpse(const Frame* frame) { LogCall("make corpse", frame); }
// Effect: +0x0C its request (+0x08 caster, +0x0C target, +0x14 strength).
void __cdecl OnFrostStart(const Frame* frame) {
    const std::uint32_t request = U32(frame->args[0] + 0x0C);
    log::Info("{:>7} CALL   frost effect starts: agent {} from {}, strength {}", g_tick,
              static_cast<int>(U32(request + 0x0C)), static_cast<int>(U32(request + 0x08)), static_cast<int>(U32(request + 0x14)));
}

// Animation object: +0x14 start, +0x1C agent id, +0x20 -> clock. Part: +0x08 first tick, +0x0C end,
// +0x14 tick of the callback, +0x18 callback (cleared once it has run).
void __cdecl OnAnimStep(const Frame* frame) {
    const std::uint32_t part = frame->args[0], stun = frame->args[1];
    if (U32(part + 0x18) != kDeathCallback) return;
    const std::uint32_t animation = frame->ecx;
    const std::uint32_t agent = U32(animation + 0x1C);
    const std::uint32_t elapsed = U32(U32(animation + 0x20)) - U32(animation + 0x14);
    const std::uint32_t wanted = U32(part + 0x14);
    auto [it, added] = g_deaths.try_emplace(part, Death{agent, wanted, elapsed});
    // The memory of a finished part may be used again for another agent's death.
    if (!added && it->second.agent != agent) {
        it->second = {agent, wanted, elapsed};
        added = true;
    }
    Death& death = it->second;
    if (added) {
        log::Info("{:>7} DEATH  {}: callback due at tick {} of the animation, part {}-{}, now {}, stun {}, last clock {:08X}",
                  g_tick, agent, wanted, U32(part + 0x08), U32(part + 0x0C), static_cast<int>(elapsed), stun,
                  U32(animation + 0x10));
    } else if (!stun && elapsed > death.last + 1) {
        log::Info("{:>7} DEATH  {}: clock jumped {} -> {}", g_tick, agent, death.last, elapsed);
    }
    if (!stun && static_cast<int>(elapsed) > static_cast<int>(wanted) &&
        (added || static_cast<int>(death.last) <= static_cast<int>(wanted))) {
        log::Warn("{:>7} DEATH  {}: callback tick {} MISSED (now {}, before {})", g_tick, agent, wanted, elapsed,
                  death.last);
    } else if (!stun && elapsed == wanted) {
        log::Info("{:>7} DEATH  {}: callback tick {} reached", g_tick, agent, wanted);
        g_deaths.erase(it);
        return;
    }
    death.last = elapsed;
}

void __cdecl OnBuildAction(const Frame* frame) {
    const std::uint32_t agent = U32(frame->ecx + 0x23C);
    if (!agent || U32(agent) != kHeroVtable) return;
    const Shown s = ReadShown(agent);
    log::Info("{:>7} BUILD  action {} from {:08X} (current {} marks {:X}, flags {:08X}, inventory {}, equipment {:08X})",
              g_tick, frame->args[0], frame->returnAddress, s.action, s.marks, s.flags,
              static_cast<int>(U32(agent + 0x240)), U32(agent + 0x23C));
}

// Code addresses on the stack from `esp` on, most of them return addresses.
std::string CodeOnStack(std::uint32_t esp) {
    std::string callers;
    for (std::uint32_t i = 0, found = 0; i < 400 && found < 14; ++i) {
        const std::uint32_t v = U32(esp + 4 * i);
        if (v >= 0x401000 && v < 0x609000) {
            callers += std::format(" {:08X}", v);
            ++found;
        }
    }
    return callers;
}

void __cdecl OnBadArgument(const Frame* frame) {
    static int reports = 0;
    if (++reports > 20) return;
    log::Error("{:>7} BADARG from {:08X}; ebx {:08X} esi {:08X} edi {:08X} ebp {:08X}; stack{}", g_tick,
               frame->returnAddress, frame->ebx, frame->esi, frame->edi, frame->ebp,
               CodeOnStack(reinterpret_cast<std::uint32_t>(&frame->args[0])));
}

LONG CALLBACK OnException(EXCEPTION_POINTERS* info) {
    const DWORD code = info->ExceptionRecord->ExceptionCode;
    if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_BREAKPOINT && code != EXCEPTION_STACK_OVERFLOW) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    static int reports = 0;
    const CONTEXT& c = *info->ContextRecord;
    // ReadAgents handles its own faults during a load - only faults in div.exe count.
    if (c.Eip < 0x401000 || c.Eip >= 0x609000) {
        if (code == EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    }
    if (++reports > 5) return EXCEPTION_CONTINUE_SEARCH;
    const std::string callers = CodeOnStack(c.Esp);
    const ULONG_PTR* what = info->ExceptionRecord->ExceptionInformation;
    log::Error("{:>7} CRASH  {:08X} at {:08X}, access {} of {:08X}; eax {:08X} ebx {:08X} ecx {:08X} edx {:08X} esi {:08X} edi {:08X} ebp {:08X}; stack{}",
               g_tick, code, c.Eip, what[0], what[1], c.Eax, c.Ebx, c.Ecx, c.Edx, c.Esi, c.Edi, c.Ebp, callers);
    return EXCEPTION_CONTINUE_SEARCH;
}

// Detours that keep every register and the stack as they are, so they fit any calling convention.
#define PROBE_DETOUR(name, handler)        \
    void* g_original##name = nullptr;      \
    __declspec(naked) void Detour##name() { \
        __asm { pushad }                   \
        __asm { mov eax, esp }             \
        __asm { cld }                      \
        __asm { push eax }                 \
        __asm { call handler }             \
        __asm { add esp, 4 }               \
        __asm { popad }                    \
        __asm { jmp g_original##name }     \
    }

PROBE_DETOUR(Tick, OnTick)
PROBE_DETOUR(Hurt, OnHurt)
PROBE_DETOUR(WeaponEffect, OnWeaponEffect)
PROBE_DETOUR(Die, OnDie)
PROBE_DETOUR(MakeCorpse, OnMakeCorpse)
PROBE_DETOUR(FrostStart, OnFrostStart)
PROBE_DETOUR(AnimStep, OnAnimStep)
PROBE_DETOUR(AfterEffects, OnAfterEffects)
PROBE_DETOUR(BuildAction, OnBuildAction)
PROBE_DETOUR(ChangeClass, OnChangeClass)
PROBE_DETOUR(EndEffects, OnEndEffects)
PROBE_DETOUR(BadArgument, OnBadArgument)

void OnGameWindow(HWND /*window*/) {
    // RivellonRenewed.asi sets its hooks when the window appears. Two copies of MinHook that stop
    // each other's thread at the same moment would hang, so this one comes well after.
    Sleep(2000);
    if (!hooks::Init()) return;
    const struct {
        const char* name;
        std::uintptr_t target;
        void (*detour)();
        void** original;
    } list[] = {
        {"Tick", kTick, &DetourTick, &g_originalTick},
        {"Hurt", kHurtAgent, &DetourHurt, &g_originalHurt},
        {"WeaponEffect", kWeaponEffect, &DetourWeaponEffect, &g_originalWeaponEffect},
        {"Die", kDie, &DetourDie, &g_originalDie},
        {"MakeCorpse", kMakeCorpse, &DetourMakeCorpse, &g_originalMakeCorpse},
        {"FrostStart", kFrostStart, &DetourFrostStart, &g_originalFrostStart},
        {"AnimStep", kAnimStep, &DetourAnimStep, &g_originalAnimStep},
        {"AfterEffects", kAfterEffects, &DetourAfterEffects, &g_originalAfterEffects},
        {"BuildAction", kBuildAction, &DetourBuildAction, &g_originalBuildAction},
        {"ChangeClass", kChangeClass, &DetourChangeClass, &g_originalChangeClass},
        {"EndEffects", kEndEffects, &DetourEndEffects, &g_originalEndEffects},
        {"BadArgument", kBadArgument, &DetourBadArgument, &g_originalBadArgument},
    };
    bool ok = probe::CreateStoryHooks() && probe::CreateScriptHooks();
    for (const auto& h : list) {
        ok = hooks::CreateRaw(h.name, reinterpret_cast<void*>(h.target), reinterpret_cast<void*>(h.detour),
                              h.original) && ok;
    }
    AddVectoredExceptionHandler(1, &OnException);
    if (ok && hooks::EnableAll()) log::Info("Probe ready");
    else log::Error("Probe hooks failed - nothing is measured");
}

}  // namespace

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID /*reserved*/) {
    // The game's C runtime still closes files after this DLL has destroyed its objects.
    if (reason == DLL_PROCESS_DETACH) probe::EndScriptHooks();
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(instance);
    paths::Init(instance);
    log::Open(paths::ModDir() / L"ddmod_probe.log", log::Level::Info);
    game::IdentifyExe(paths::ExePath());
    if (!game::Exe().verified || reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)) != 0x400000) {
        log::Warn("Probe off: only for the verified 1.0062A div.exe");
        return TRUE;
    }
    game::WatchForMainWindow(&OnGameWindow);
    return TRUE;
}
