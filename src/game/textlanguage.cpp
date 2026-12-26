#include "game/textlanguage.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>

#include "core/config.h"
#include "core/log.h"
#include "core/paths.h"

namespace ddmod::game {
namespace {

TextLanguage g_texts = TextLanguage::Unknown;

// Shares in the five known skills.txt: bytes above 0x7F among all letters DE 1 %, EN 0 %, FR 3 %,
// RU 51 %, KO 45 %; the words below among all words 4 to 10 % in their own language, none elsewhere.
constexpr std::size_t kForeignScriptPercent = 25;
constexpr std::size_t kScriptMatchPercent = 90;
constexpr std::size_t kWordsPerMille = 15;

struct Words {
    TextLanguage language;
    std::array<std::string_view, 7> words;
};
constexpr Words kWords[] = {
    {TextLanguage::German, {"der", "die", "und", "ihr", "das", "eure", "euer"}},
    {TextLanguage::English, {"the", "and", "of", "your", "you", "with", "to"}},
    {TextLanguage::French, {"les", "vous", "une", "votre", "vos", "dans", "est"}},
};

bool IsAsciiLetter(std::uint8_t c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }

TextLanguage LatinLanguage(std::string_view bytes) {
    std::size_t total = 0;
    std::size_t hits[std::size(kWords)] = {};
    std::string word;
    const auto finish = [&] {
        if (word.empty()) return;
        ++total;
        for (std::size_t i = 0; i < std::size(kWords); ++i) {
            const auto& words = kWords[i].words;
            if (std::find(words.begin(), words.end(), word) != words.end()) ++hits[i];
        }
        word.clear();
    };
    for (const char ch : bytes) {
        const auto c = static_cast<std::uint8_t>(ch);
        if (IsAsciiLetter(c)) {
            word += static_cast<char>(c | 0x20);
        } else if (c >= 0x80) {
            word += ch;
        } else {
            finish();
        }
    }
    finish();
    const auto best = static_cast<std::size_t>(std::max_element(std::begin(hits), std::end(hits)) - std::begin(hits));
    if (hits[best] == 0 || hits[best] * 1000 < total * kWordsPerMille) return TextLanguage::Unknown;
    for (std::size_t i = 0; i < std::size(kWords); ++i) {
        if (i != best && hits[i] * 2 > hits[best]) return TextLanguage::Unknown;
    }
    return kWords[best].language;
}

std::optional<std::string> ReadAll(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return std::nullopt;
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

}  // namespace

const char* TextLanguageName(TextLanguage language) {
    switch (language) {
        case TextLanguage::German: return "German";
        case TextLanguage::English: return "English";
        case TextLanguage::French: return "French";
        case TextLanguage::Russian: return "Russian";
        case TextLanguage::Korean: return "Korean";
        case TextLanguage::OtherScript: return "another script";
        case TextLanguage::Unknown: break;
    }
    return "unknown";
}

TextLanguage DetectTextLanguage(std::string_view bytes) {
    std::size_t ascii = 0, high = 0, cyrillic = 0;
    std::size_t pairs = 0, hangul = 0;
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        const auto c = static_cast<std::uint8_t>(bytes[i]);
        if (IsAsciiLetter(c)) ++ascii;
        if (c < 0x80) continue;
        ++high;
        if (c >= 0xC0 || c == 0xA8 || c == 0xB8) ++cyrillic;  // the alphabet and the letter yo in 1251
    }
    if (high == 0 || high * 100 < (high + ascii) * kForeignScriptPercent) return LatinLanguage(bytes);
    if (cyrillic * 100 >= high * kScriptMatchPercent) return TextLanguage::Russian;
    // Code page 949: the common syllables have a lead byte 0xB0-0xC8 and a second byte from 0xA1.
    for (std::size_t i = 0; i + 1 < bytes.size(); ++i) {
        const auto lead = static_cast<std::uint8_t>(bytes[i]);
        if (lead < 0x81) continue;
        const auto trail = static_cast<std::uint8_t>(bytes[++i]);
        ++pairs;
        if (lead >= 0xB0 && lead <= 0xC8 && trail >= 0xA1) ++hangul;
    }
    if (pairs != 0 && hangul * 100 >= pairs * kScriptMatchPercent) return TextLanguage::Korean;
    return TextLanguage::OtherScript;
}

std::optional<TextLanguage> DetectFileLanguage(const std::filesystem::path& file) {
    const auto bytes = ReadAll(file);
    if (!bytes) return std::nullopt;
    return DetectTextLanguage(*bytes);
}

std::string_view LanguageFolder(std::string_view config) {
    constexpr std::string_view kKey = "language";
    std::string_view folder;
    while (!config.empty()) {
        const std::size_t end = config.find('\n');
        std::string_view line = config.substr(0, end);
        config.remove_prefix(end == std::string_view::npos ? config.size() : end + 1);
        line.remove_prefix(std::min(line.find_first_not_of(" \t"), line.size()));
        if (!line.starts_with(kKey)) continue;
        line.remove_prefix(kKey.size());
        const std::size_t digit = line.find_first_not_of(" \t");
        if (digit == 0 || digit == std::string_view::npos) continue;
        line.remove_prefix(digit);
        int number = 0;
        if (std::from_chars(line.data(), line.data() + line.size(), number).ec != std::errc()) continue;
        folder = number == 1 ? "english" : number == 2 ? "german" : number == 3 ? "french" : "";
    }
    return folder;
}

bool LooksAtTexts() {
    static const bool looks = [] {
        const std::string value = config::GetString("General", "TextLanguage", "auto");
        if (value == "folder") return false;
        if (value != "auto" && !value.empty())
            log::Warn("[General] TextLanguage=\"{}\" is not auto or folder - using auto", value);
        return true;
    }();
    return looks;
}

TextLanguage IdentifyTextLanguage(const std::filesystem::path& gameDir) {
    g_texts = TextLanguage::Unknown;
    if (!LooksAtTexts()) {
        log::Info("Game texts: language by the folder name ([General] TextLanguage=folder)");
        return g_texts;
    }
    // The order in which the game reads its settings: a later line wins.
    std::string settings;
    for (const wchar_t* name : {L"config.lcl", L"config.div"}) {
        if (const auto text = ReadAll(gameDir / name)) settings += *text + "\n";
    }
    const std::string_view folder = LanguageFolder(settings);
    if (folder.empty()) {
        log::Warn("Game texts: no known language in config.lcl - language of the texts not checked");
        return g_texts;
    }
    const std::filesystem::path file = gameDir / "localizations" / folder / "skills.txt";
    const auto language = DetectFileLanguage(file);
    if (!language) {
        log::Warn("Game texts: cannot read {} - language of the texts not checked", paths::ToUtf8(file));
        return g_texts;
    }
    g_texts = *language;
    log::Info("Game texts: {} (localizations\\{}\\skills.txt)", TextLanguageName(g_texts), folder);
    return g_texts;
}

TextLanguage Texts() { return g_texts; }

}  // namespace ddmod::game
