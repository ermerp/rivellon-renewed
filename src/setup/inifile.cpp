#include "setup/inifile.h"

#include <algorithm>
#include <cctype>

namespace ddmod::setup {

namespace {

std::string_view Trim(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    return s;
}

bool Same(std::string_view a, std::string_view b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](unsigned char x, unsigned char y) {
        return std::tolower(x) == std::tolower(y);
    });
}

struct Line {
    std::size_t begin = 0, end = 0;  // without the line break
    std::size_t next = 0;
};

// Calls f(line) for every line of `text` until it returns false.
template <typename F>
void EachLine(std::string_view text, F f) {
    for (std::size_t at = 0; at < text.size();) {
        Line line;
        line.begin = at;
        const std::size_t lf = text.find('\n', at);
        line.next = lf == std::string_view::npos ? text.size() : lf + 1;
        line.end = lf == std::string_view::npos ? text.size() : lf;
        if (line.end > line.begin && text[line.end - 1] == '\r') --line.end;
        if (!f(line)) return;
        at = line.next;
    }
}

bool IsSection(std::string_view line, std::string_view& name) {
    if (line.size() < 2 || line.front() != '[') return false;
    const std::size_t close = line.find(']');
    if (close == std::string_view::npos) return false;
    name = Trim(line.substr(1, close - 1));
    return true;
}

}  // namespace

std::vector<IniEntry> ParseIni(std::string_view text) {
    std::vector<IniEntry> out;
    std::string section, comment;
    EachLine(text, [&](const Line& l) {
        const std::string_view line = Trim(text.substr(l.begin, l.end - l.begin));
        std::string_view name;
        if (line.empty()) {
            comment.clear();
        } else if (line.front() == ';') {
            std::string_view words = line.substr(1);
            if (!words.empty() && words.front() == ' ') words.remove_prefix(1);
            if (!comment.empty()) comment += '\n';
            comment += words;
        } else if (IsSection(line, name)) {
            section = name;
            comment.clear();
        } else if (const std::size_t eq = line.find('='); eq != std::string_view::npos) {
            out.push_back({section, std::string(Trim(line.substr(0, eq))), std::string(Trim(line.substr(eq + 1))), comment});
            comment.clear();
        }
        return true;
    });
    return out;
}

std::string IniValue(const std::vector<IniEntry>& entries, std::string_view section, std::string_view key,
                     std::string_view fallback) {
    for (const IniEntry& e : entries) {
        if (Same(e.section, section) && Same(e.key, key)) return e.value;
    }
    return std::string(fallback);
}

std::string SetIniValue(std::string_view text, std::string_view section, std::string_view key, std::string_view value) {
    bool inside = false, seen = false;
    std::size_t from = std::string_view::npos, to = 0;  // the value's place
    std::size_t sectionEnd = text.size();               // after the section's last line with content
    EachLine(text, [&](const Line& l) {
        const std::string_view line = text.substr(l.begin, l.end - l.begin);
        const std::string_view words = Trim(line);
        std::string_view name;
        if (IsSection(words, name)) {
            if (inside) return false;
            inside = Same(name, section);
            if (inside) {
                seen = true;
                sectionEnd = l.next;
            }
            return true;
        }
        if (!inside || words.empty()) return true;
        sectionEnd = l.next;
        const std::size_t eq = line.find('=');
        if (words.front() == ';' || eq == std::string_view::npos || !Same(Trim(line.substr(0, eq)), key)) return true;
        from = l.begin + eq + 1;
        to = l.end;
        return false;
    });
    std::string out(text);
    if (from != std::string_view::npos) return out.replace(from, to - from, value);
    const std::string eol = text.find("\r\n") != std::string_view::npos || text.empty() ? "\r\n" : "\n";
    std::string add;
    const std::size_t at = seen ? sectionEnd : text.size();
    if (at > 0 && text[at - 1] != '\n') add += eol;
    if (!seen) add += (text.empty() ? "" : eol) + "[" + std::string(section) + "]" + eol;
    add += std::string(key) + "=" + std::string(value) + eol;
    return out.insert(at, add);
}

std::string MergeIni(std::string_view fresh, std::string_view old, std::string_view oldDefault) {
    const std::vector<IniEntry> now = ParseIni(fresh), theirs = ParseIni(old), before = ParseIni(oldDefault);
    std::string out(fresh);
    static const std::string kNone("\x01", 1);  // no INI value looks like this
    for (const IniEntry& e : now) {
        const std::string value = IniValue(theirs, e.section, e.key, kNone);
        if (value == kNone || value == e.value) continue;
        if (!before.empty() && IniValue(before, e.section, e.key, kNone) == value) continue;
        out = SetIniValue(out, e.section, e.key, value);
    }
    return out;
}

}  // namespace ddmod::setup
