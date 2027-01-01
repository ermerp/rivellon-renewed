#include "features/notresponding.h"

#include <windows.h>

#include "core/config.h"
#include "core/log.h"

namespace ddmod::features {

void ApplyNotRespondingFix(bool wine) {
    if (wine) return;
    if (!config::GetBool("Fixes", "NotResponding", true)) {
        log::Info("Loading: Windows may call the game \"not responding\" ([Fixes] NotResponding=0)");
        return;
    }
    DisableProcessWindowsGhosting();  // for the whole process; has no result
    log::Info("Loading: Windows does not replace the window while the game loads ([Fixes] NotResponding=1)");
}

}  // namespace ddmod::features
