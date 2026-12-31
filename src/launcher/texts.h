#pragma once

#include <string>
#include <vector>

// Everything RivellonRenewed.exe says, in English and German.
namespace ddmod::launcher {

struct Words {
    const wchar_t* en;
    const wchar_t* de;
};
void SetGerman(bool german);
const wchar_t* Say(const Words& words);
// `words` with %1 replaced.
std::wstring Say(const Words& words, const std::wstring& one);

struct SettingKey {
    const char* section;
    const char* key;
};
struct Choice {
    const char* value;
    Words name;
};
enum class Special { None, AllSettings, OpenFile, ChooseFolder };
// One line of the settings. Several keys are switched together; they show "mixed" while they differ.
struct Setting {
    Words name;
    Words note;
    std::vector<SettingKey> keys;
    std::vector<Choice> choices;
    Special special = Special::None;
};
struct Page {
    Words name;
    std::vector<Setting> settings;
};
const std::vector<Page>& Pages();

struct Credit {
    const wchar_t* name;  // nullptr: `what` is a heading
    Words what;
};
const std::vector<Credit>& Credits();

}  // namespace ddmod::launcher
