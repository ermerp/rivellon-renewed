#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

// What RivellonRenewed.exe says about every key of the INI: assets/launcher/settings.txt.
namespace ddmod::setup {

using Said = std::array<std::wstring, 3>;  // English, German, French

struct SettingText {
    struct Choice {
        std::string value;
        Said name;
    };
    std::string section, key;
    Said name;
    Said before, after;  // the original and the game with the mod; both empty for a plain explanation
    Said about;
    std::vector<Choice> choices;  // empty: a key only the file can change
};

// `error`, if given, gets the first line that is not as the head of the file describes it.
std::vector<SettingText> ParseSettingTexts(std::string_view file, std::string* error = nullptr);
// The text of a key; a section with * stands for all that begin so. nullptr: none.
const SettingText* FindSettingText(const std::vector<SettingText>& all, std::string_view section, std::string_view key);

}  // namespace ddmod::setup
