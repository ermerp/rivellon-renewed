#pragma once
// Skill part of ddmod_probe.asi: shows and changes the hero's skills, to test what worn items do to them
// (docs/re/engine-bugs.md). Lines in ddmod_probe.cmd:
//   skill show <id>         value, learned points and name of a skill (25 Ranger sight, 28 Antimagic, 108 Elven Sight)
//   skill learn <id>        the hero learns a step, by the game's own function
//   skill worn              lists the skills of the worn items and remembers their types
//   skill swap <from> <to>  a remembered type gives another skill from now on (do it while the item is not worn)

#include <string>

namespace probe {

bool SkillCommand(const std::string& verb, const std::string& arguments);  // false = not one of these

}  // namespace probe
