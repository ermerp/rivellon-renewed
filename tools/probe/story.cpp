#include "story.h"

#include <cstdlib>
#include <exception>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <vector>

#include <windows.h>

#include "core/hooks.h"
#include "core/log.h"
#include "core/paths.h"

namespace probe {
namespace {

using namespace ddmod;

// 1.0062A; what the game registers with the story engine at 0x516B90.
constexpr std::uintptr_t kHandle = 0x516AA0;  // handle of a name's four numbers
constexpr std::uintptr_t kCall = 0x516AC0;    // engine call (handle, values)
constexpr std::uintptr_t kQuery = 0x516B30;   // engine query (handle, values)
constexpr std::uintptr_t kEvent = 0x6063E0;   // import of COsiris::Event
constexpr std::uintptr_t kOsiris = 0x60640C;  // import of the engine's object
constexpr std::uintptr_t kEffectManager = 0x658C38;
constexpr std::uintptr_t kStartEffect = 0x4DF5D0;  // effect manager (ecx) starts an effect (record)
constexpr std::uintptr_t kAgentManager = 0x658D50;
constexpr std::uintptr_t kKilledEvents = 0x510100;  // raises NpcKilled and NpcKilledBy (victim, killer)
constexpr std::uint32_t kHeroVtable = 0x6098CC;
constexpr std::uintptr_t kObjectMap = 0x658BDC;   // -> the map with the objects
constexpr std::uintptr_t kFindObject = 0x585D10;  // map (ecx) finds a named object (number, x, y, slot, item)
constexpr std::uint32_t kDieSlot = 0x34;  // the die method in the agent's vtable

struct Value {
    std::uint8_t type;
    std::uint32_t value;
    Value* next;
};
struct Function {
    std::uint32_t handle;
    std::vector<std::uint32_t> types;
};
std::map<std::string, std::uint32_t> g_objects;
std::map<std::uint32_t, std::string> g_objectNames, g_functionNames;
std::map<std::string, Function> g_functions;  // by "name/number of values"
bool g_logging = false;

// Names and functions stand at the start of the story file.
bool ReadNames() {
    if (!g_functions.empty()) return true;
    std::ifstream in(paths::ExePath().parent_path() / L"main" / L"startup" / L"story.000", std::ios::binary);
    const std::string data{std::istreambuf_iterator<char>(in), {}};
    std::size_t p = 1;
    const auto byte = [&] { return static_cast<std::uint8_t>(data.at(p++)); };
    const auto number = [&] {
        std::uint32_t v = 0;
        for (int i = 0; i < 4; ++i) v |= static_cast<std::uint32_t>(byte()) << (8 * i);
        return v;
    };
    const auto text = [&] {
        std::string s;
        for (std::uint8_t c = byte(); c != 0xAD; c = byte()) s += static_cast<char>(c ^ 0xAD);
        return s;
    };
    using HandleFn = std::uint32_t(__cdecl*)(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t);
    const auto handle = [&] {
        std::uint32_t id[4];
        for (auto& v : id) v = number();
        return reinterpret_cast<HandleFn>(kHandle)(id[0], id[1], id[2], id[3]);
    };
    try {
        while (byte() != 0) {
        }
        p += 4 + 128 + 4;
        for (std::uint32_t n = number(); n; --n) {
            const std::string name = text();
            byte();
            const std::uint32_t h = handle();
            g_objects[name] = h;
            g_objectNames.try_emplace(h, name);
        }
        for (std::uint32_t n = number(); n; --n) {
            p += 16;
            const int kind = byte();
            const std::uint32_t h = handle();
            const std::string name = text();
            const std::uint32_t mask = number();
            p += mask;
            Function f{h, {}};
            for (int values = byte(); values; --values) f.types.push_back(number());
            if (kind > 3) continue;  // facts and procedures of the story itself
            g_functionNames.try_emplace(h, name);
            g_functions[std::format("{}/{}", name, f.types.size())] = f;
        }
    } catch (const std::exception&) {
        log::Warn("        CMD    story.000 not readable");
        g_functions.clear();
        return false;
    }
    return true;
}

std::string Show(const Value* v) {
    std::string s;
    for (; v; v = v->next) {
        if (!s.empty()) s += ", ";
        if (v->type == 3) {
            s += std::format("\"{}\"", v->value ? reinterpret_cast<const char*>(v->value) : "");
        } else if (v->type == 1) {
            s += std::to_string(static_cast<int>(v->value));
        } else if (v->type == 2) {
            s += std::format("{}", *reinterpret_cast<const float*>(&v->value));
        } else if (const auto it = g_objectNames.find(v->value); it != g_objectNames.end()) {
            s += it->second;
        } else {
            s += std::format("<{}:{:X}>", static_cast<int>(v->type), v->value);
        }
    }
    return s;
}

void Run(const std::string& verb, const std::string& arguments) {
    if (!ReadNames()) return;
    std::istringstream in(arguments);
    std::string name, rest;
    in >> name;
    std::getline(in >> std::ws, rest);
    std::vector<std::string> texts;
    std::istringstream parts(rest);
    for (std::string part; std::getline(parts, part, '|');) {
        while (!part.empty() && (part.back() == '\r' || part.back() == ' ')) part.pop_back();
        texts.push_back(part);
    }
    const auto f = g_functions.find(std::format("{}/{}", name, texts.size()));
    if (f == g_functions.end()) {
        log::Warn("        CMD    no such story function with {} values: {}", texts.size(), name);
        return;
    }
    std::vector<Value> values(texts.size() + 1);
    for (std::size_t i = 0; i < texts.size(); ++i) {
        Value& v = values[i];
        v = {static_cast<std::uint8_t>(f->second.types[i]), 0, i + 1 < texts.size() ? &values[i + 1] : nullptr};
        if (texts[i] == "?") {
            v.type = 0;
        } else if (v.type == 1) {
            v.value = static_cast<std::uint32_t>(std::atoi(texts[i].c_str()));
        } else if (v.type == 2) {
            *reinterpret_cast<float*>(&v.value) = static_cast<float>(std::atof(texts[i].c_str()));
        } else if (v.type == 3) {
            v.value = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(texts[i].c_str()));
        } else if (texts[i].starts_with('#')) {
            using HandleFn = std::uint32_t(__cdecl*)(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t);
            v.value = reinterpret_cast<HandleFn>(kHandle)(v.type, std::strtoul(texts[i].c_str() + 1, nullptr, 10), 0, 0);
        } else if (const auto o = g_objects.find(texts[i]); o != g_objects.end()) {
            v.value = o->second;
        } else {
            log::Warn("        CMD    no such name: {}", texts[i]);
            return;
        }
    }
    Value* const first = texts.empty() ? nullptr : values.data();
    bool ok = false;
    if (verb == "event") {
        using EventFn = bool(__thiscall*)(void*, std::uint32_t, Value*);
        void* const osiris = *reinterpret_cast<void* const*>(kOsiris);
        ok = (*reinterpret_cast<EventFn*>(kEvent))(osiris, f->second.handle, first);
    } else {
        using CallFn = bool(__cdecl*)(std::uint32_t, Value*);
        ok = reinterpret_cast<CallFn>(verb == "call" ? kCall : kQuery)(f->second.handle, first);
    }
    for (std::size_t i = 0; i < texts.size(); ++i) values[i].type = static_cast<std::uint8_t>(f->second.types[i]);
    log::Info("        CMD    {} {}({}) -> {}", verb, name, Show(first), ok);
}

// The hero casts a spell effect on an agent, as a learned spell does (record as in probe.cpp "cast").
void Spell(const std::string& arguments) {
    std::istringstream in(arguments);
    int effect = 0, target = 0, level = 99;
    if (!(in >> effect >> target)) return;
    if (int v = 0; in >> v) level = v;
    int record[0x58 / 4] = {0x58, effect, 0, target, 0xA, level};
    record[0x44 / 4] = record[0x48 / 4] = -1;
    using StartFn = std::uint32_t(__thiscall*)(std::uint32_t, int*);
    const std::uint32_t manager = *reinterpret_cast<const std::uint32_t*>(kEffectManager);
    const std::uint32_t node = reinterpret_cast<StartFn>(kStartEffect)(manager, record);
    if (node) *reinterpret_cast<std::uint32_t*>(node + 0x24) = 0;
    log::Info("        CMD    hero casts effect {} on agent {}: {:08X}", effect, target, node);
}

// Kills an agent anywhere on the maps as a blow of the hero does: the events first, then the die method.
void Kill(const std::string& arguments) {
    const auto u32 = [](std::uint32_t address) { return *reinterpret_cast<const std::uint32_t*>(address); };
    const std::uint32_t manager = u32(kAgentManager), agents = u32(manager + 0xC);
    const auto agent = [&](std::uint32_t id) { return u32(agents + 4 * id); };
    std::uint32_t hero = 0xFFFFFFFF;  // the hero is number 0
    for (std::uint32_t i = 0; i < u32(manager + 4) && hero == 0xFFFFFFFF; ++i) {
        const std::uint32_t id = u32(u32(manager) + 4 * i);
        if (agent(id) && u32(agent(id)) == kHeroVtable) hero = id;
    }
    const std::uint32_t id = static_cast<std::uint32_t>(std::atoi(arguments.c_str()));
    if (hero == 0xFFFFFFFF || id == hero || id > 0xFFFF || !agent(id) || (u32(agent(id) + 0x214) & 0xFFFF) != id) {
        log::Warn("        CMD    no such agent (or the hero): {}", id);
        return;
    }
    using KilledFn = void(__cdecl*)(std::uint32_t, std::uint32_t);
    using DieFn = void(__thiscall*)(std::uint32_t, int);
    reinterpret_cast<KilledFn>(kKilledEvents)(id, hero);
    reinterpret_cast<DieFn>(u32(u32(agent(id)) + kDieSlot))(agent(id), 0);
    log::Info("        CMD    agent {} killed by the hero ({})", id, hero);
}

// _flushall returns the number of open streams, stdin, stdout and stderr included.
void CountStreams() {
    const HMODULE runtime = GetModuleHandleW(L"MSVCR90.dll");
    using FlushAllFn = int(__cdecl*)();
    const auto flush = runtime ? reinterpret_cast<FlushAllFn>(GetProcAddress(runtime, "_flushall")) : nullptr;
    log::Info("        CMD    streams: {} open", flush ? flush() : -1);
}

void Log(const char* what, std::uint32_t handle, const Value* values) {
    if (!g_logging) return;
    const auto it = g_functionNames.find(handle);
    log::Info("        {}  {}({})", what, it == g_functionNames.end() ? std::format("{:X}", handle) : it->second,
              Show(values));
}
void __cdecl OnCall(std::uint32_t handle, const Value* values) { Log("STORY", handle, values); }
void __cdecl OnEvent(std::uint32_t handle, const Value* values) { Log("EVENT", handle, values); }

void* g_call = nullptr;
void* g_event = nullptr;

// Both functions get (handle, values) on the stack; the detours keep registers and stack.
#define STORY_DETOUR(name, handler, original) \
    __declspec(naked) void name() {           \
        __asm { pushad }                      \
        __asm { cld }                         \
        __asm { push dword ptr [esp + 40] }   \
        __asm { push dword ptr [esp + 40] }   \
        __asm { call handler }                \
        __asm { add esp, 8 }                  \
        __asm { popad }                       \
        __asm { jmp original }                \
    }
STORY_DETOUR(CallDetour, OnCall, g_call)
STORY_DETOUR(EventDetour, OnEvent, g_event)

// Place of an object that stands or lies on a map; the game does not find one inside a container.
void Where(const std::string& arguments) {
    if (!ReadNames()) return;
    std::istringstream in(arguments);
    std::string name;
    in >> name;
    const auto object = g_objects.find(name);
    if (object == g_objects.end()) {
        log::Warn("        CMD    no such name: {}", name);
        return;
    }
    using FindFn = int(__thiscall*)(std::uint32_t, std::uint32_t, int*, int*, int*, std::uint32_t*);
    int x = -1, y = -1, slot = -1;
    std::uint32_t item = 0;
    const std::uint32_t map = *reinterpret_cast<const std::uint32_t*>(kObjectMap);
    const int found = reinterpret_cast<FindFn>(kFindObject)(map, object->second >> 4 & 0xFFFF, &x, &y, &slot, &item);
    log::Info("        CMD    where {}: {} {},{}", name, found ? "at" : "not on the map", x, y);
}

}  // namespace

bool StoryCommand(const std::string& verb, const std::string& arguments) {
    if (verb == "story") {
        g_logging = std::atoi(arguments.c_str()) != 0 && ReadNames();
        log::Info("        CMD    story log {}", g_logging ? "on" : "off");
    } else if (verb == "call" || verb == "query" || verb == "event") {
        Run(verb, arguments);
    } else if (verb == "spell") {
        Spell(arguments);
    } else if (verb == "kill") {
        Kill(arguments);
    } else if (verb == "where") {
        Where(arguments);
    } else if (verb == "streams") {
        CountStreams();
    } else {
        return false;
    }
    return true;
}

bool CreateStoryHooks() {
    void* const event = *reinterpret_cast<void* const*>(kEvent);
    return hooks::CreateRaw("StoryCall", reinterpret_cast<void*>(kCall), reinterpret_cast<void*>(&CallDetour), &g_call) &&
           hooks::CreateRaw("StoryEvent", event, reinterpret_cast<void*>(&EventDetour), &g_event);
}

}  // namespace probe
