#pragma once
// Story part of ddmod_probe.asi: logs the events and engine calls of the quest story and issues engine
// calls and queries, to reach a scene without playing up to it (docs/re/story-fixes.md).
// Lines in ddmod_probe.cmd:
//   story 1|0                log story events (EVENT) and engine calls (STORY) from now on, or stop
//   call <name> <value>|...  an engine call as the story makes it, e.g.
//                            call TeleportToLocation ENGINE_GAME|NPC_Hero|LOCATION_stps_Ralph
//   query <name> <value>|... an engine query, "?" for the values it fills in, e.g.
//                            query AmountInInventory NPC_Hero|OBJECT_CLASS_Pile_of_gold|?
//   spell <effect> <agent> [<level>]  the hero casts a spell effect on an agent (32 = resurrect)
//   kill <agent>             the hero kills an agent anywhere: kill events and die method, as a blow does
//   where <object>           place of an object on the map (world pixels); not found inside a container
//   streams                  open streams of the game's C runtime (docs/re/load-leak.md)
// Names as in main\startup\story.000, or #<number> for persons and objects without one.

#include <cstdint>
#include <string>

namespace probe {

bool StoryCommand(const std::string& verb, const std::string& arguments);  // false = not one of these
bool CreateStoryHooks();                                                   // enabled by the caller

}  // namespace probe
