#pragma once

#include <filesystem>
#include <optional>
#include <string_view>

namespace ddmod::game {

// The language the game's texts really have. The folder name does not tell: the Russian data lies in
// localizations\german, the Korean fan translation in localizations\english (docs/re/game-version.md).
enum class TextLanguage {
    German,
    English,
    French,
    Russian,      // code page 1251
    Korean,       // code page 949, two bytes per letter
    OtherScript,  // mostly letters beyond ASCII, but neither Russian nor Korean
    Unknown,      // a Latin script in another language, or nothing to go by
};

const char* TextLanguageName(TextLanguage language);

// Language of the bytes of a text file (skills.txt): the share of bytes above 0x7F and their pattern
// tell the script, frequent words the language of Latin texts.
TextLanguage DetectTextLanguage(std::string_view bytes);

// Same for a file; nothing if it cannot be read.
std::optional<TextLanguage> DetectFileLanguage(const std::filesystem::path& file);

// Folder name below localizations\ for the last "language #" line in `config` (config.lcl or
// config.div), empty if there is none or the number is not known.
std::string_view LanguageFolder(std::string_view config);

// False if [General] TextLanguage=folder: the mod goes by the folder name, as before v0.04.
bool LooksAtTexts();

// Looks at the texts the game in `gameDir` will load, once at startup (the game's own reader has not
// run yet), and logs the result. Unknown with TextLanguage=folder.
TextLanguage IdentifyTextLanguage(const std::filesystem::path& gameDir);
// The result of IdentifyTextLanguage.
TextLanguage Texts();

}  // namespace ddmod::game
