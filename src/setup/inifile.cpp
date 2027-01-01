#include "setup/inifile.h"

#include <algorithm>
#include <cctype>
#include <iterator>

#include <windows.h>

#include "core/config.h"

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

// Where the value stands in `raw`, the text after the "=": [from, to), with its quotation marks.
struct Place {
    std::size_t from = 0, to = 0;
};
Place PlaceOf(std::string_view raw) {
    const std::string_view value = config::CleanValue(raw);
    if (value.empty()) {
        const std::string_view front = raw.substr(0, raw.find(';'));
        return {0, Trim(front).empty() ? 0 : static_cast<std::size_t>(Trim(front).data() + Trim(front).size() - raw.data())};
    }
    Place p{static_cast<std::size_t>(value.data() - raw.data()), 0};
    p.to = p.from + value.size();
    if (p.from > 0 && p.to < raw.size() && raw[p.from - 1] == raw[p.to] && (raw[p.to] == '"' || raw[p.to] == '\'')) --p.from, ++p.to;
    return p;
}

// Defaults of v0.01 to v0.04 that a later version changed.
struct OldDefault {
    std::string_view section, key, value;
};
constexpr OldDefault kOldDefaults[] = {{"Display", "FullScreenMovies", "0"}};

}  // namespace

std::optional<std::string> IniText(std::string bytes) {
    const auto at = [&](std::size_t i) { return i < bytes.size() ? static_cast<unsigned char>(bytes[i]) : 256; };
    if (at(0) == 0xEF && at(1) == 0xBB && at(2) == 0xBF) return bytes.substr(3);
    const bool big = at(0) == 0xFE && at(1) == 0xFF, mark = big || (at(0) == 0xFF && at(1) == 0xFE);
    if (!mark && at(1) != 0) {
        if (bytes.find('\0') != std::string::npos) return std::nullopt;  // no text at all
        return bytes;
    }
    std::wstring wide;
    for (std::size_t i = mark ? 2 : 0; i + 1 < bytes.size(); i += 2) wide += static_cast<wchar_t>(big ? at(i) << 8 | at(i + 1) : at(i + 1) << 8 | at(i));
    if (wide.empty()) return std::string();
    const int length = static_cast<int>(wide.size());
    std::string out(static_cast<std::size_t>(WideCharToMultiByte(CP_ACP, 0, wide.data(), length, nullptr, 0, nullptr, nullptr)), '\0');
    WideCharToMultiByte(CP_ACP, 0, wide.data(), length, out.data(), static_cast<int>(out.size()), nullptr, nullptr);
    std::wstring back(wide.size() + 1, L'\0');
    back.resize(static_cast<std::size_t>(MultiByteToWideChar(CP_ACP, 0, out.data(), static_cast<int>(out.size()), back.data(), static_cast<int>(back.size()))));
    if (back != wide || out.find('\0') != std::string::npos) return std::nullopt;
    return out;
}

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
            const std::string_view raw = line.substr(eq + 1);
            out.push_back({section, std::string(Trim(line.substr(0, eq))), std::string(config::CleanValue(raw)), std::string(raw.substr(PlaceOf(raw).to)), comment});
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
        const Place place = PlaceOf(line.substr(eq + 1));
        from = l.begin + eq + 1 + place.from;
        to = l.begin + eq + 1 + place.to;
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
    // Every version since v0.05 has this key; a language chosen in the program puts it into an older file too.
    const bool early = before.empty() || IniValue(theirs, "General", "ProgramLanguage", kNone) == kNone;
    const auto untouched = [&](const IniEntry& e, const std::string& value) {
        if (IniValue(before, e.section, e.key, kNone) == value) return true;
        return early && std::any_of(std::begin(kOldDefaults), std::end(kOldDefaults), [&](const OldDefault& d) {
                   return Same(d.section, e.section) && Same(d.key, e.key) && d.value == value;
               });
    };
    for (const IniEntry& e : now) {
        const auto it = std::find_if(theirs.begin(), theirs.end(), [&](const IniEntry& t) { return Same(t.section, e.section) && Same(t.key, e.key); });
        if (it == theirs.end()) continue;
        const std::string& value = it->value == e.value || untouched(e, it->value) ? e.value : it->value;
        if (value != e.value || !it->behind.empty()) out = SetIniValue(out, e.section, e.key, value + it->behind);
    }
    return out;
}

}  // namespace ddmod::setup
