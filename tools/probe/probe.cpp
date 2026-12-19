// ddmod_probe.asi - developer tool, not shipped. Logs game state for bug research from inside the
// process, so it works the same on Windows and on the Steam Deck (tools that read the memory from
// outside exist only for Windows) and sees every game tick. It only reads; no game rule changes.
// Log: ddmod_probe.log next to the .asi (the start before: ddmod_probe.prev.log).
//
// Watched (docs/re/engine-bugs.md):
//   HERO   base sight and base resistances, at every load and on every change
//   AGENT  frozen, dying and corpse marks, death animation and stun counter of every agent
//   DEATH  the death animation's "make the corpse" callback: the tick it waits for, and whether
//          that tick came, was skipped, or the animation ended without it
//   STUCK  an agent that is dying, has no animation any more and never became a corpse
//
// Fixed addresses of 1.0062A: the tool does nothing unless the SHA-256 of div.exe matches.

#include <cstdint>
#include <map>
#include <vector>

#include <windows.h>

#include "core/hooks.h"
#include "core/log.h"
#include "core/paths.h"
#include "game/exe.h"
#include "game/window.h"

namespace {

using namespace ddmod;

constexpr std::uintptr_t kTick = 0x505BC0;           // game tick, run by the main loop
constexpr std::uintptr_t kDie = 0x4188E0;            // agent's die method (this in ecx)
constexpr std::uintptr_t kMakeCorpse = 0x4160E0;     // corpse and loot (this in ecx)
constexpr std::uintptr_t kFrostStart = 0x4D0930;     // effect 30 (weapons, arrows) starts
constexpr std::uintptr_t kAnimStep = 0x40E4D0;       // one animation part (this in ecx; part, stun)
constexpr std::uintptr_t kDeathCallback = 0x414FE0;  // set in the part that ends the death animation
constexpr std::uintptr_t kAgentManager = 0x658D50;
constexpr std::uintptr_t kHeroVtable = 0x6098CC;

constexpr std::uint32_t kDying = 0x80, kCorpse = 0x100;  // agent +0x220
constexpr std::uint32_t kFrozen = 0x200;                 // agent +0x224
constexpr std::uint32_t kStuckTicks = 50;                // ticks without an animation before it is reported

// Registers as `pushad` leaves them, then the hooked function's own stack.
struct Frame {
    std::uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;
    std::uint32_t returnAddress;
    std::uint32_t args[4];
};

std::uint32_t U32(std::uintptr_t address) { return *reinterpret_cast<const std::uint32_t*>(address); }

struct AgentState {
    std::uint32_t id, address, vtable, flags, flags2, animation, stun;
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
            g_now[count++] = {id, a, U32(a), U32(a + 0x220), U32(a + 0x224), U32(a + 0x2E0), U32(a + 0x2AC)};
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

struct Known {
    AgentState state;
    std::uint32_t withoutAnimation = 0;
    bool reported = false;
};
std::map<std::uint32_t, Known> g_known;
Hero g_hero;

struct Death {
    std::uint32_t agent, wanted, last;
};
std::map<std::uint32_t, Death> g_deaths;  // by animation part

void OnHero(const Hero& hero) {
    if (hero.address != g_hero.address || hero.stats != g_hero.stats) {
        g_known.clear();
        g_deaths.clear();
    } else if (memcmp(hero.base, g_hero.base, sizeof hero.base) == 0) {
        return;
    }
    g_hero = hero;
    const int* b = hero.base;
    log::Info("{:>7} HERO   {:08X}: base sight {}, base resistances {}/{}/{}/{}", g_tick, hero.address, b[0], b[1],
              b[2], b[3], b[4]);
}

void OnAgent(const AgentState& s) {
    auto [it, added] = g_known.try_emplace(s.id, Known{s});
    Known& known = it->second;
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

void __cdecl OnTick(const Frame* /*frame*/) {
    ++g_tick;
    std::uint32_t count = 0;
    Hero hero;
    if (!ReadAgents(count, hero) || !hero.address || !hero.stats) return;
    OnHero(hero);
    for (std::uint32_t i = 0; i < count; ++i) OnAgent(g_now[i]);
}

std::uint32_t AgentId(std::uint32_t address) {
    for (const auto& [id, known] : g_known) {
        if (known.state.address == address) return id;
    }
    return 0xFFFFFFFF;
}

void LogCall(const char* what, const Frame* frame) {
    const std::uint32_t a = frame->ecx;
    log::Info("{:>7} CALL   {} agent {} from {:08X} (flags {:08X} {:08X}, stun {})", g_tick, what,
              static_cast<int>(AgentId(a)), frame->returnAddress, U32(a + 0x220), U32(a + 0x224), U32(a + 0x2AC));
}
void __cdecl OnDie(const Frame* frame) { LogCall("die", frame); }
void __cdecl OnMakeCorpse(const Frame* frame) { LogCall("make corpse", frame); }
void __cdecl OnFrostStart(const Frame* /*frame*/) { log::Info("{:>7} CALL   frost effect starts", g_tick); }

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
        log::Info("{:>7} DEATH  {}: callback due at tick {} of the animation, part {}-{}, now {}", g_tick, agent, wanted,
                  U32(part + 0x08), U32(part + 0x0C), elapsed);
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
PROBE_DETOUR(Die, OnDie)
PROBE_DETOUR(MakeCorpse, OnMakeCorpse)
PROBE_DETOUR(FrostStart, OnFrostStart)
PROBE_DETOUR(AnimStep, OnAnimStep)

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
        {"Die", kDie, &DetourDie, &g_originalDie},
        {"MakeCorpse", kMakeCorpse, &DetourMakeCorpse, &g_originalMakeCorpse},
        {"FrostStart", kFrostStart, &DetourFrostStart, &g_originalFrostStart},
        {"AnimStep", kAnimStep, &DetourAnimStep, &g_originalAnimStep},
    };
    bool ok = true;
    for (const auto& h : list) {
        ok = hooks::CreateRaw(h.name, reinterpret_cast<void*>(h.target), reinterpret_cast<void*>(h.detour),
                              h.original) && ok;
    }
    if (ok && hooks::EnableAll()) log::Info("Probe ready");
    else log::Error("Probe hooks failed - nothing is measured");
}

}  // namespace

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID /*reserved*/) {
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
