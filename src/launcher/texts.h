#pragma once

#include <string>
#include <vector>

// Everything RivellonRenewed.exe says, in every language it speaks.
namespace ddmod::launcher {

struct Words {
    const wchar_t* en;
    const wchar_t* de;
    const wchar_t* fr;
};

// The languages to choose from, English first: it is the one for every system without its own.
enum class Language { English, German, French };
struct LanguageName {
    const char* code;  // in the INI and on the command line
    int system;        // Windows' number for it (LANG_...)
    const wchar_t* name;
};
const std::vector<LanguageName>& Languages();
void SetLanguage(Language language);
Language CurrentLanguage();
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
// A setting's before/after pictures, in the order of the resources from IDR_PAIRS on.
enum class Pair { None = -1, Sight, Light, Shadows, Shroud, Letter, Dialog, Quests, QuestsGerman, TalksGerman };
enum class Special { None, AllSettings, OpenFile, ChooseFolder };
// One line of the settings. Several keys are switched together; they show "mixed" while they differ.
struct Setting {
    Words name;
    Words note;
    std::vector<SettingKey> keys;
    std::vector<Choice> choices;
    Special special = Special::None;
    Pair pair = Pair::None;
    Pair pairGerman = Pair::None;  // pictures with German texts, if there are own ones
    Pair Pictures() const { return CurrentLanguage() == Language::German && pairGerman != Pair::None ? pairGerman : pair; }
};
struct Page {
    Words name;
    std::vector<Setting> settings;
};
const std::vector<Page>& Pages();

// The sections of the list of all settings; every key of the INI belongs to exactly one.
const std::vector<Words>& Groups();
int GroupOf(const std::string& section, const std::string& key);

struct Credit {
    const wchar_t* name;  // nullptr: `what` is a heading
    Words what;
};
const std::vector<Credit>& Credits();

}  // namespace ddmod::launcher
