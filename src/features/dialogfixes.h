#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include <windows.h>

namespace ddmod::features {

// Fixes of faults in the game's dialogs (docs/re/dialogs.md). The dialogs stand in dialogs.div of the
// language folder, which the game reads at the start and at every load of a save. The mod has it read a
// corrected temporary copy; the file itself is never changed. What a line does is compared with what is
// expected first, and a dialog that looks different stays as it is.

enum DialogFix : unsigned {
    kDialogMardaneus = 1u << 0,  // George's murderer can be reported by a hero who never worked for George
    kDialogZaknadrix = 1u << 1,  // the imp's dialog always leads on to the magic sphere
    kDialogTrevor = 1u << 2,     // Tingalf can be reported only after Trevor has asked for it, and then always
    kDialogMalachias = 1u << 3,  // the beggar takes gold more than once
    kDialogJoram = 1u << 4,      // no word of the sick Mardaneus after his cure
    kDialogMardaneusCouncil = 1u << 5,  // the murderer can be reported in the council as well
    kDialogHomer = 1u << 6,      // Homer's quest is there also for a hero who heard of the trolls before
    kDialogAlix = 1u << 7,       // General Alix asks again after a refusal, also when the healers have left already
    kDialogMitox = 1u << 8,      // Captain Mitox gives the explosives again if they are lost
    // A reward is not lost if the talk ends just before it (one key):
    kDialogMarcusReward = 1u << 9,         // for the caravan, and with it Marcus' later talks
    kDialogEleanalessaPicture = 1u << 10,  // the picture of the necklace
    kDialogEleanPicture = 1u << 11,        // the same for a heroine
    kDialogGavanarielBow = 1u << 12,       // the Bow of Hilfin
    kDialogFinnGold = 1u << 13,            // 200 gold for the lifted curse
};
inline constexpr unsigned kAllDialogFixes = (1u << 14) - 1;

struct DialogResult {
    std::vector<std::uint8_t> data;  // the corrected file; empty if there is nothing to change
    unsigned applied = 0;
    unsigned present = 0;  // right already (Larian's patch 1.34)
    unsigned unknown = 0;  // not as expected: left alone
    bool readable = false;
};

// Corrects dialogs.div in memory. The result has been read again and every fix found in it.
DialogResult FixDialogs(std::span<const std::uint8_t> data, unsigned wanted);

// Corrects the state of a running game (dialogs.000 of a save): opens lines again that are closed by
// mistake - for a hero who is stuck in Zaknadrix' dialog, for one who was never paid by
// Trevor, for one whose gold Malachias no longer takes, and for one who missed a reward.
DialogResult FixDialogState(std::span<const std::uint8_t> data, unsigned wanted);

// Exports of DivDialogSystem.dll: read the dialogs of a folder; read the state of a save.
inline constexpr char kDialogReadExport[] = "?LoadDialogSystem@CDivDialogSystem@@QAEXPADP6AXH_N@Z@Z";
inline constexpr char kDialogStateExport[] = "?Load@CDivDialogSystem@@QAE_NPAD@Z";

// Hooks both functions and the file opening of the module they belong to (its import of CreateFileA).
// Exposed for the unit tests.
bool InstallDialogFixesAt(HMODULE module, void* read, void* state, unsigned wanted);

// Applies the [Fixes] Dialog* switches (1 = on, default).
bool InstallDialogFixes();

}  // namespace ddmod::features
