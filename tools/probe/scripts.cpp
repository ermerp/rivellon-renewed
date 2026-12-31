#include "scripts.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <map>
#include <mutex>
#include <set>
#include <vector>

#include <intrin.h>
#include <windows.h>

#include "core/hooks.h"
#include "core/log.h"

namespace probe {
namespace {

using namespace ddmod;

// 1.0062A, docs/re/load-leak.md.
constexpr std::uintptr_t kWalker = 0x4329A0;    // agent method: runs the move script
constexpr std::uintptr_t kInsert = 0x42FBA0;    // agent method (position, command)
constexpr std::uintptr_t kRemove = 0x42FAA0;    // agent method (position)
constexpr std::uintptr_t kRepair = 0x42F8F0;    // agent method: Larian's repair of two patrols
constexpr std::uintptr_t kLengths = 0x64A7B0;   // words per command
constexpr std::uintptr_t kAgentManager = 0x658D50;
constexpr int kKnown = 0x7A;                    // highest command with a length

std::uint32_t U32(std::uintptr_t a) { return *reinterpret_cast<const std::uint32_t*>(a); }
std::int16_t S16(std::uintptr_t a) { return *reinterpret_cast<const std::int16_t*>(a); }

struct Script {
    std::uint32_t agent, code, name;
    int number, count, position, restart;
};
Script Read(std::uint32_t a) {
    return {a, U32(a + 0x2B4), U32(a + 0x21C), S16(a + 0x214), S16(a + 0x2B8), S16(a + 0x2BA), S16(a + 0x2BC)};
}

std::string Words(const Script& s) {
    std::string out;
    for (int i = 0; i < s.count && i < 400; ++i) out += std::format("{}{}", i ? " " : "", S16(s.code + 2 * i));
    return out;
}
std::string Head(const Script& s) {
    return std::format("agent {} '{}' at {:08X}: script {:08X}, {} words, position {}, restart {}", s.number,
                       s.name ? reinterpret_cast<const char*>(s.name) : "", s.agent, s.code, s.count, s.position,
                       s.restart);
}

// What is wrong with a script, empty if nothing.
std::string Faults(const Script& s) {
    if (s.count <= 0 || !s.code) return {};
    std::string out;
    std::vector<bool> start(s.count + 1, false);
    std::vector<std::pair<int, int>> jumps;
    int p = 0;
    while (p < s.count) {
        start[p] = true;
        const int command = S16(s.code + 2 * p);
        const int length = command > 0 && command <= kKnown ? S16(kLengths + 2 * command) : 0;
        if (length <= 0) {
            out += std::format(" unknown command {} at {};", command, p);
            break;
        }
        if ((command == 0x10 || command == 0x11 || command == 0x6D) && p + 1 < s.count) {
            jumps.emplace_back(p, S16(s.code + 2 * p + 2));
        }
        p += length;
    }
    if (p > s.count) out += std::format(" last command ends at {};", p);
    for (const auto& [from, to] : jumps) {
        if (to < 0 || to >= s.count || !start[to]) out += std::format(" jump at {} to {};", from, to);
    }
    if (s.position < 0 || s.position >= s.count) out += " position outside;";
    else if (!start[s.position]) out += " position inside a command;";
    return out;
}

std::map<std::uint32_t, std::string> g_reported;  // by agent address

void Check(std::uint32_t agent, const char* when) {
    const Script s = Read(agent);
    const std::string faults = Faults(s);
    auto& last = g_reported[agent];
    const std::string state = faults.empty() ? "" : std::format("{}{:X}{}", s.number, s.code, faults);
    if (state == last) return;
    last = state;
    if (faults.empty()) return;
    log::Warn("        SCRIPT {} {} -{} words: {}", when, Head(s), faults, Words(s));
    if (s.position < 0 || s.position >= s.count) {
        const std::uint32_t at = s.code + 2 * s.position;
        MEMORY_BASIC_INFORMATION m{};
        VirtualQuery(reinterpret_cast<void*>(at), &m, sizeof(m));
        log::Warn("        SCRIPT the game reads {:08X} now: {}", at,
                  m.State == MEM_COMMIT && !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD)) ? "mapped" : "NOT MAPPED");
    }
}

using WalkerFn = int(__fastcall*)(std::uint32_t, int);
using InsertFn = int(__fastcall*)(std::uint32_t, int, int, const std::int16_t*);
using RemoveFn = int(__fastcall*)(std::uint32_t, int, int);
WalkerFn g_walker, g_repair;
InsertFn g_insert;
RemoveFn g_remove;

int __fastcall OnWalker(std::uint32_t agent, int edx) {
    Check(agent, "before the run");
    const int result = g_walker(agent, edx);
    Check(agent, "after the run");
    return result;
}
int __fastcall OnRepair(std::uint32_t agent, int edx) {
    const int number = S16(agent + 0x214);
    const std::string before = number >= 490 && number <= 505 ? Words(Read(agent)) : "";
    const int position = S16(agent + 0x2BA);
    Check(agent, "read from the file");
    const int result = g_repair(agent, edx);
    if (!before.empty() && (before != Words(Read(agent)) || position != S16(agent + 0x2BA))) {
        log::Info("        SCRIPT repaired by the game (position was {}): {}", position, Head(Read(agent)));
    }
    Check(agent, "after the game's repair");
    return result;
}
int __fastcall OnInsert(std::uint32_t agent, int edx, int position, const std::int16_t* command) {
    const int result = g_insert(agent, edx, position, command);
    log::Info("        SCRIPT command {} inserted at {} from {:08X}: {}", *command, static_cast<std::int16_t>(position),
              reinterpret_cast<std::uint32_t>(_ReturnAddress()), Head(Read(agent)));
    Check(agent, "after an insertion");
    return result;
}
int __fastcall OnRemove(std::uint32_t agent, int edx, int position) {
    const int result = g_remove(agent, edx, position);
    log::Info("        SCRIPT command removed at {} from {:08X}: {}", static_cast<std::int16_t>(position),
              reinterpret_cast<std::uint32_t>(_ReturnAddress()), Head(Read(agent)));
    Check(agent, "after a removal");
    return result;
}

std::recursive_mutex g_lock;
std::map<void*, std::string> g_open;    // stream -> path
std::map<void*, std::string> g_closed;  // last path of a closed stream
int g_fileReports = 0;
bool g_ending = false;  // the maps and the lock are no longer to be used

using OpenFn = void*(__cdecl*)(const char*, const char*);
using CloseFn = int(__cdecl*)(void*);
using GetsFn = char*(__cdecl*)(char*, int, void*);
using ReadFn = std::size_t(__cdecl*)(void*, std::size_t, std::size_t, void*);
using SeekFn = int(__cdecl*)(void*, long, int);
using EofFn = int(__cdecl*)(void*);
OpenFn g_fopen;
CloseFn g_fclose;
GetsFn g_fgets;
ReadFn g_fread;
SeekFn g_fseek;
EofFn g_feof;

void Use(const char* what, void* stream, void* caller) {
    if (g_ending) return;
    std::lock_guard guard(g_lock);
    if (g_open.contains(stream) || !g_closed.contains(stream) || ++g_fileReports > 200) return;
    log::Error("        FILE   {} of CLOSED stream {} ('{}') from {}", what, stream, g_closed[stream], caller);
}
void* __cdecl OnOpen(const char* path, const char* mode) {
    void* stream = g_fopen(path, mode);
    if (g_ending) return stream;
    std::lock_guard guard(g_lock);
    if (stream) {
        if (g_open.contains(stream)) log::Error("        FILE   stream {} given twice: '{}', '{}'", stream, g_open[stream], path);
        g_open[stream] = path;
        g_closed.erase(stream);
    }
    return stream;
}
int __cdecl OnClose(void* stream) {
    void* const caller = _ReturnAddress();
    if (g_ending) return g_fclose(stream);
    std::lock_guard guard(g_lock);
    const auto it = g_open.find(stream);
    if (it == g_open.end()) {
        if (g_closed.contains(stream)) log::Error("        FILE   DOUBLE CLOSE of {} ('{}') from {}", stream, g_closed[stream], caller);
    } else {
        if (it->second.ends_with(".key")) log::Info("        FILE   close {} '{}' from {}", stream, it->second, caller);
        g_closed[stream] = it->second;
        g_open.erase(it);
    }
    return g_fclose(stream);
}
char* __cdecl OnGets(char* to, int size, void* stream) {
    Use("fgets", stream, _ReturnAddress());
    return g_fgets(to, size, stream);
}
std::size_t __cdecl OnRead(void* to, std::size_t size, std::size_t count, void* stream) {
    Use("fread", stream, _ReturnAddress());
    return g_fread(to, size, count, stream);
}
int __cdecl OnSeek(void* stream, long offset, int origin) {
    Use("fseek", stream, _ReturnAddress());
    return g_fseek(stream, offset, origin);
}
int __cdecl OnEof(void* stream) {
    Use("feof", stream, _ReturnAddress());
    return g_feof(stream);
}

template <typename Fn>
bool Hook(const char* name, void* target, Fn detour, Fn* original) {
    return target && hooks::CreateRaw(name, target, reinterpret_cast<void*>(detour), reinterpret_cast<void**>(original));
}

}  // namespace

bool ScriptCommand(const std::string& verb, const std::string& arguments) {
    if (verb == "script") {
        const std::uint32_t manager = U32(kAgentManager);
        const std::uint32_t agent = U32(U32(manager + 0xC) + 4 * (std::atoi(arguments.c_str()) & 0xFFFF));
        if (!agent) return log::Info("        CMD    no agent {}", arguments), true;
        const Script s = Read(agent);
        log::Info("        CMD    {} -{} words: {}", Head(s), Faults(s), Words(s));
    } else if (verb == "files") {
        std::lock_guard guard(g_lock);
        std::map<std::string, int> paths;
        for (const auto& [stream, path] : g_open) ++paths[path];
        for (const auto& [path, n] : paths) log::Info("        CMD    open {}x '{}'", n, path);
        log::Info("        CMD    {} streams open", g_open.size());
    } else {
        return false;
    }
    return true;
}

void EndScriptHooks() { g_ending = true; }

bool CreateScriptHooks() {
    const HMODULE runtime = GetModuleHandleW(L"MSVCR90.dll");
    const auto of = [&](const char* name) { return runtime ? reinterpret_cast<void*>(GetProcAddress(runtime, name)) : nullptr; };
    return Hook("Walker", reinterpret_cast<void*>(kWalker), &OnWalker, &g_walker) &&
           Hook("Repair", reinterpret_cast<void*>(kRepair), &OnRepair, &g_repair) &&
           Hook("ScriptInsert", reinterpret_cast<void*>(kInsert), &OnInsert, &g_insert) &&
           Hook("ScriptRemove", reinterpret_cast<void*>(kRemove), &OnRemove, &g_remove) &&
           Hook("fopen", of("fopen"), &OnOpen, &g_fopen) && Hook("fclose", of("fclose"), &OnClose, &g_fclose) &&
           Hook("fgets", of("fgets"), &OnGets, &g_fgets) && Hook("fread", of("fread"), &OnRead, &g_fread) &&
           Hook("fseek", of("fseek"), &OnSeek, &g_fseek) && Hook("feof", of("feof"), &OnEof, &g_feof);
}

}  // namespace probe
