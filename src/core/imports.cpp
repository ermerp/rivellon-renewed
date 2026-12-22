#include "core/imports.h"

#include <cstdint>
#include <cstring>

namespace ddmod::imports {

void** Find(HMODULE module, const char* function) {
    const auto* base = reinterpret_cast<const std::uint8_t*>(module);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return nullptr;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
    const IMAGE_DATA_DIRECTORY& imports = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (nt->Signature != IMAGE_NT_SIGNATURE || !imports.VirtualAddress) return nullptr;
    for (const auto* dll = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + imports.VirtualAddress); dll->Name;
         ++dll) {
        if (!dll->OriginalFirstThunk || !dll->FirstThunk) continue;
        const auto* names = reinterpret_cast<const IMAGE_THUNK_DATA32*>(base + dll->OriginalFirstThunk);
        const auto* places = reinterpret_cast<const IMAGE_THUNK_DATA32*>(base + dll->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++places) {
            if (IMAGE_SNAP_BY_ORDINAL32(names->u1.Ordinal)) continue;
            const auto* name = reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData);
            if (std::strcmp(reinterpret_cast<const char*>(name->Name), function) == 0) {
                return reinterpret_cast<void**>(const_cast<DWORD*>(&places->u1.Function));
            }
        }
    }
    return nullptr;
}

bool Redirect(HMODULE module, const char* function, void* detour, void** original) {
    void** place = Find(module, function);
    if (!place) return false;
    if (*place == detour) return true;
    DWORD old = 0;
    if (!VirtualProtect(place, sizeof(void*), PAGE_READWRITE, &old)) return false;
    *original = *place;
    *place = detour;
    VirtualProtect(place, sizeof(void*), old, &old);
    return true;
}

}  // namespace ddmod::imports
