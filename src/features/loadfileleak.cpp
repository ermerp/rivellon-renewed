#include "features/loadfileleak.h"

#include <array>
#include <cstring>
#include <utility>

#include <windows.h>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/patch.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

using ReaderFn = void(__thiscall*)(void* table, const char* path);
using OpenFn = void*(__cdecl*)(const char* path, const char* mode);

ReaderFn g_reader = nullptr;
OpenFn g_open = nullptr;
CloseFn g_close = nullptr;
void* g_stream = nullptr;  // opened by the running reader (game thread only)

void* __cdecl OpenDetour(const char* path, const char* mode) {
    g_stream = g_open(path, mode);
    return g_stream;
}

void __fastcall ReaderDetour(void* table, void* /*edx*/, const char* path) {
    g_stream = nullptr;
    g_reader(table, path);
    void* stream = std::exchange(g_stream, nullptr);
    if (!stream) return;
    const int result = g_close(stream);
    log::Debug("Load file leak: {} closed ({})", path, result);
}

// Target of the E8 call at `call`, 0 if there is none.
std::uintptr_t CallTarget(const std::uint8_t* call) {
    if (*call != 0xE8) return 0;
    std::int32_t relative = 0;
    std::memcpy(&relative, call + 1, sizeof(relative));
    return reinterpret_cast<std::uintptr_t>(call) + 5 + relative;
}

}  // namespace

CloseFn CloseOfSameRuntime(const void* openThunk) {
    const auto* code = static_cast<const std::uint8_t*>(openThunk);
    if (!code || code[0] != 0xFF || code[1] != 0x25) return nullptr;
    void* const* import = nullptr;
    std::memcpy(&import, code + 2, sizeof(import));
    HMODULE runtime = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            static_cast<LPCWSTR>(*import), &runtime)) {
        return nullptr;
    }
    return reinterpret_cast<CloseFn>(GetProcAddress(runtime, "fclose"));
}

bool InstallLoadFileLeakFixAt(void* reader, CloseFn close) {
    std::uint8_t* call = static_cast<std::uint8_t*>(reader) + kKeyReaderOpenCallOffset;
    const std::uintptr_t open = CallTarget(call);
    if (!open || !close) return false;
    g_open = reinterpret_cast<OpenFn>(open);
    g_close = close;
    g_stream = nullptr;
    // The hook comes first: alone it closes nothing, while a redirected call without it would only
    // note streams.
    if (!hooks::CreateRaw("KeyReader", reader, reinterpret_cast<void*>(&ReaderDetour),
                          reinterpret_cast<void**>(&g_reader)) ||
        !hooks::Enable("KeyReader")) {
        return false;
    }
    std::array<std::uint8_t, 5> code{0xE8};
    const std::uintptr_t relative =
        reinterpret_cast<std::uintptr_t>(&OpenDetour) - (reinterpret_cast<std::uintptr_t>(call) + code.size());
    std::memcpy(code.data() + 1, &relative, sizeof(relative));
    return patch::WriteCode("KeyReaderOpen", reinterpret_cast<std::uintptr_t>(call), code);
}

bool InstallLoadFileLeakFix() {
    if (!config::GetBool("Fixes", "LoadFileLeak", true)) {
        log::Info("Load file leak: as in the original ([Fixes] LoadFileLeak=0)");
        return false;
    }
    const std::uintptr_t reader = game::Resolve({"KeyReader", kKeyReaderPattern, 0, kKeyReaderRva});
    const std::uintptr_t end = game::Resolve({"KeyReaderEnd", kKeyReaderEndPattern, 0, kKeyReaderEndRva});
    if (!reader || end != reader + (kKeyReaderEndRva - kKeyReaderRva)) {
        log::Warn("Load file leak: game code not found - as in the original");
        return false;
    }
    const auto* call = reinterpret_cast<const std::uint8_t*>(reader + kKeyReaderOpenCallOffset);
    const CloseFn close = CloseOfSameRuntime(reinterpret_cast<const void*>(CallTarget(call)));
    if (!close || !InstallLoadFileLeakFixAt(reinterpret_cast<void*>(reader), close)) {
        log::Warn("Load file leak: could not be fixed - as in the original");
        return false;
    }
    log::Info("Load file leak: the hero's animation table is closed after reading ([Fixes] LoadFileLeak=1)");
    return true;
}

}  // namespace ddmod::features
