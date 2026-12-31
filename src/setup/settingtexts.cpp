#include "setup/settingtexts.h"

#include <algorithm>

#include <windows.h>

namespace ddmod::setup {

namespace {

std::string_view Trim(std::string_view s) {
    const auto blank = [](char c) { return c == ' ' || c == '\r'; };
    while (!s.empty() && blank(s.front())) s.remove_prefix(1);
    while (!s.empty() && blank(s.back())) s.remove_suffix(1);
    return s;
}

std::wstring Wide(std::string_view s) {
    std::wstring out(static_cast<std::size_t>(MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), static_cast<int>(out.size()));
    return out;
}

// The parts between the bars of a line.
std::vector<std::string_view> Parts(std::string_view line) {
    std::vector<std::string_view> parts;
    for (;;) {
        const std::size_t bar = line.find('|');
        parts.push_back(Trim(line.substr(0, bar)));
        if (bar == std::string_view::npos) return parts;
        line.remove_prefix(bar + 1);
    }
}

}  // namespace

std::vector<SettingText> ParseSettingTexts(std::string_view file, std::string* error) {
    std::vector<SettingText> all;
    while (!file.empty()) {
        const std::size_t end = std::min(file.find('\n'), file.size());
        const std::string_view line = Trim(file.substr(0, end));
        file.remove_prefix(std::min(end + 1, file.size()));
        if (line.empty() || line.front() == '#') continue;
        const char kind = line.front();
        const std::vector<std::string_view> parts = Parts(line.substr(1));
        const std::size_t first = kind == '@' || kind == '?' ? 1 : 0;  // the languages begin here
        bool good = parts.size() == first + 3 && (kind == '@' || !all.empty());
        for (const std::string_view part : parts) good = good && !part.empty();
        const std::size_t space = parts[0].find(' ');
        if (kind == '@' && space == std::string_view::npos) good = false;
        if (!good || std::string_view("@<>=?").find(kind) == std::string_view::npos) {
            if (error && error->empty()) *error = line;
            continue;
        }
        const Said said{Wide(parts[first]), Wide(parts[first + 1]), Wide(parts[first + 2])};
        switch (kind) {
        case '@':
            all.emplace_back();
            all.back().section = parts[0].substr(0, space);
            all.back().key = Trim(parts[0].substr(space));
            all.back().name = said;
            break;
        case '<': all.back().before = said; break;
        case '>': all.back().after = said; break;
        case '=': all.back().about = said; break;
        default: all.back().choices.push_back({std::string(parts[0]), said}); break;
        }
    }
    return all;
}

const SettingText* FindSettingText(const std::vector<SettingText>& all, std::string_view section, std::string_view key) {
    const SettingText* found = nullptr;
    for (const SettingText& t : all) {
        if (t.key != key) continue;
        if (t.section == section) return &t;
        if (t.section.ends_with('*') && section.starts_with(std::string_view(t.section).substr(0, t.section.size() - 1))) found = &t;
    }
    return found;
}

}  // namespace ddmod::setup
