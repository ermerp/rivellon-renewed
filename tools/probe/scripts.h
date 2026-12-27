#pragma once

#include <string>

namespace probe {

// SCRIPT  the agents' move scripts: every script is checked before the game runs it (a command the
//         game does not know, a position or a jump target that is not the start of a command, a
//         position outside), and every insertion or removal of a command is logged
// FILE    fopen/fclose/reads of the game's C runtime: a close or a read of a stream that is not
//         open, and every close of a hero's .key file with stream and caller
// Commands: script <agent number>  shows the agent's script; files  the open streams.
bool ScriptCommand(const std::string& verb, const std::string& arguments);
bool CreateScriptHooks();
// Before the DLL ends: from then on the file functions go straight to the game's C runtime.
void EndScriptHooks();

}  // namespace probe
