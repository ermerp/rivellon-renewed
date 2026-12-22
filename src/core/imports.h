#pragma once

#include <windows.h>

namespace ddmod::imports {

// The place in a module's import table that holds the address of a function; nullptr if it does not
// import it by name.
void** Find(HMODULE module, const char* function);

// Puts `detour` there and remembers the address that stood there before. Calls the module makes through
// its import table then go to the detour; other modules are not affected.
bool Redirect(HMODULE module, const char* function, void* detour, void** original);

}  // namespace ddmod::imports
