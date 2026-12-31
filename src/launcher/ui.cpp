#include "launcher/ui.h"

#include <algorithm>
#include <cmath>

#include <windows.h>

#include "core/paths.h"

namespace ddmod::launcher {

namespace fs = std::filesystem;
using setup::Outcome;

namespace {

constexpr Color kMetal{0xD6, 0xCC, 0xA6}, kMetalOn{0xF2, 0xCB, 0x4E};
constexpr Color kWhite{0xE8, 0xE6, 0xDA}, kSoft{0xB4, 0xBA, 0xB8}, kOn{0xFF, 0xDE, 0x5A}, kGold{0xD8, 0xB4, 0x5A};
constexpr Color kLine{0x8A, 0x81, 0x54, 200}, kPanel{4, 7, 12, 188};
constexpr Rect kPanelRect{150, 160, 980, 540};
constexpr float kRowHeight = 58, kRowsTop = 176;
constexpr int kMaxRows = 6;
constexpr const char* kReleases = "https://github.com/ermerp/rivellon-renewed/releases/latest";

std::wstring Wide(const std::string& ascii) { return {ascii.begin(), ascii.end()}; }

// Upper case with the letters the title face draws as capitals (also umlauts).
std::wstring Upper(std::wstring s) {
    CharUpperBuffW(s.data(), static_cast<DWORD>(s.size()));
    return s;
}

const Setting* SettingAt(int page, int row) {
    const std::vector<Setting>& all = Pages()[page].settings;
    return row >= 0 && row < static_cast<int>(all.size()) ? &all[row] : nullptr;
}

}  // namespace

Ui::Ui(Host host, fs::path program, fs::path game, bool wine)
    : host_(std::move(host)), program_(std::move(program)), package_(program_.parent_path()), game_(std::move(game)), wine_(wine) {
    if (wine_) device_ = Device::Gamepad;
    Refresh();
}

void Ui::Refresh() {
    status_ = {};
    ini_.clear();
    packageDiffers_ = false;
    if (!game_.empty()) {
        status_ = setup::Inspect(game_);
        setup::ReadFile(game_ / (std::wstring(paths::kFileStem) + L".ini"), ini_);
        std::string ours, theirs;
        const std::wstring asi = std::wstring(paths::kFileStem) + L".asi";
        if (setup::ReadFile(package_ / asi, ours) && setup::ReadFile(game_ / asi, theirs)) packageDiffers_ = ours != theirs;
    }
    entries_ = setup::ParseIni(ini_);

    menu_.clear();
    const auto add = [&](Act act, const Words& name) { menu_.push_back({act, Say(name)}); };
    if (game_.empty()) {
        add(Act::Folder, {L"Choose folder", L"Ordner wählen"});
    } else if (!status_.installed || (!wine_ && !status_.dgVoodoo)) {
        add(Act::Install, {L"Install", L"Installieren"});
        if (status_.installed) add(Act::Play, {L"Play", L"Spielen"});
        else add(Act::Folder, {L"Other folder", L"Anderer Ordner"});
    } else {
        // First, because whoever opens a new package wants it. Never offers to go back to an older version.
        if (packageDiffers_ && !setup::Newer(status_.version, DDMOD_VERSION)) {
            menu_.push_back({Act::Install, Say({L"Update to v%1", L"Update auf v%1"}, Wide(DDMOD_VERSION))});
        }
        add(Act::Play, {L"Play", L"Spielen"});
    }
    if (status_.installed) add(Act::Settings, {L"Settings", L"Einstellungen"});
    if (!release_.empty()) menu_.push_back({Act::Release, Say({L"New version %1", L"Neue Version %1"}, Wide(release_))});
    if (status_.installed) add(Act::Remove, {L"Uninstall", L"Deinstallieren"});
    add(Act::Credits, {L"Credits", L"Credits"});
    add(Act::Quit, {L"Quit", L"Beenden"});
}

bool Ui::WantsUpdateCheck() const { return setup::IniValue(entries_, "General", "UpdateCheck", "1") != "0"; }

void Ui::OnUpdateFound(const std::string& version) {
    if (!setup::Newer(version, DDMOD_VERSION)) return;
    release_ = version;
    const Act act = screen_ == Screen::Home && focus_ < static_cast<int>(menu_.size()) ? menu_[focus_].act : Act::Play;
    Refresh();
    if (screen_ != Screen::Home) return;
    focus_ = 0;
    for (int i = 0; i < static_cast<int>(menu_.size()); ++i) {
        if (menu_[i].act == act) focus_ = i;
    }
}

void Ui::Go(Screen screen) {
    const Screen before = screen_;
    screen_ = screen;
    focus_ = first_ = 0;
    scroll_ = 0;
    if (screen == Screen::Home) {
        Refresh();
        const Act from = before == Screen::Credits ? Act::Credits : before == Screen::Settings ? Act::Settings : Act::Home;
        for (int i = 0; i < static_cast<int>(menu_.size()); ++i) {
            if (menu_[i].act == from) focus_ = i;
        }
    }
}

void Ui::Tell(std::wstring title, std::wstring text, std::vector<Item> items) {
    messageTitle_ = std::move(title);
    messageText_ = std::move(text);
    messageItems_ = std::move(items);
    Go(Screen::Message);
}

void Ui::TellResult(const setup::Result& r, bool removed) {
    const std::wstring back = Say({L"Back", L"Zurück"});
    if (r.outcome == Outcome::Ok) {
        std::wstring text;
        if (removed) {
            text = Say({L"The mod is gone, the game runs as the original again. Your saves are untouched.",
                        L"Die Mod ist entfernt, das Spiel läuft wieder im Original. Deine Spielstände sind unverändert."});
            if (!r.saveCopies.empty()) {
                text += L"\n";
                text += Say({L"The copies of your saves stay in the game folder (savegames-backup).", L"Die Kopien deiner Spielstände bleiben im Spielordner (savegames-backup)."});
            }
            if (r.programStays) {
                text += L"\n";
                text += Say({L"This program cannot delete itself. You can delete RivellonRenewed.exe from the game folder now.",
                             L"Dieses Programm kann sich nicht selbst löschen. Du kannst RivellonRenewed.exe jetzt aus dem Spielordner löschen."});
            }
            Tell(Say({L"Uninstalled", L"Deinstalliert"}), text, {{Act::Home, back}, {Act::Quit, Say({L"Quit", L"Beenden"})}});
            return;
        }
        text = Say({L"The mod is ready. Start the game as usual, through Steam, GOG or here.",
                    L"Die Mod ist bereit. Starte das Spiel wie gewohnt über Steam, GOG oder hier."});
        if (r.dgVoodooSkipped) {
            text += L"\n";
            text += Say({L"The game folder already holds DirectX files of another program or version (DDraw.dll). They stay, so dgVoodoo2 was not installed.",
                         L"Im Spielordner liegen schon DirectX-Dateien eines anderen Programms oder einer anderen Version (DDraw.dll). Sie bleiben, dgVoodoo2 wurde deshalb nicht installiert."});
        }
        if (wine_) {
            text += L"\n";
            text += Say({L"Steam Deck: the game needs this line in its launch options in Steam: WINEDLLOVERRIDES=\"winmm=n,b\" %command%",
                         L"Steam Deck: Das Spiel braucht in Steam diese Zeile in den Startoptionen: WINEDLLOVERRIDES=\"winmm=n,b\" %command%"});
        }
        Tell(Say({L"Installed", L"Installiert"}), text,
             {{Act::Play, Say({L"Play", L"Spielen"})}, {Act::Settings, Say({L"Settings", L"Einstellungen"})}, {Act::Home, back}});
        return;
    }
    std::wstring text;
    switch (r.outcome) {
    case Outcome::NoGame:
        text = Say({L"There is no div.exe in this folder.", L"In diesem Ordner liegt keine div.exe."});
        break;
    case Outcome::GameRunning:
        text = Say({L"Divine Divinity is running. Quit the game first.", L"Divine Divinity läuft noch. Beende zuerst das Spiel."});
        break;
    case Outcome::PackageBroken:
        text = Say({L"%1 is missing or damaged. Nothing was changed. Unpack the whole download into a folder and start this program there. If the file vanishes again, look into the history of your antivirus program.",
                    L"%1 fehlt oder ist beschädigt. Es wurde nichts geändert. Entpacke den ganzen Download in einen Ordner und starte dieses Programm dort. Verschwindet die Datei wieder, sieh im Verlauf deines Virenscanners nach."},
                   r.detail);
        break;
    case Outcome::ForeignLoader:
        text = Say({L"The game folder already holds a %1 of another program or mod. Nothing was changed. Remove or rename it if you want to use Rivellon Renewed.",
                    L"Im Spielordner liegt schon eine %1 eines anderen Programms oder einer anderen Mod. Es wurde nichts geändert. Entferne sie oder benenne sie um, wenn du Rivellon Renewed nutzen willst."},
                   r.detail);
        break;
    case Outcome::CannotWrite:
        text = Say({L"%1 cannot be written to the game folder. Nothing was changed. Is there free space, and may you write to this folder? If not, start this program as administrator.",
                    L"%1 lässt sich nicht in den Spielordner schreiben. Es wurde nichts geändert. Ist noch Platz frei, und darfst du in diesen Ordner schreiben? Falls nicht, starte dieses Programm als Administrator."},
                   r.detail);
        break;
    default:
        text = Say({L"%1 could not be replaced or removed, the rest is done. Close programs that use the game folder and try again.",
                    L"%1 ließ sich nicht ersetzen oder entfernen, der Rest ist erledigt. Schließe Programme, die den Spielordner benutzen, und versuche es noch einmal."},
                   r.detail);
        break;
    }
    Tell(Say({L"That did not work", L"Das ging nicht"}), text, {{Act::Home, back}});
}

void Ui::ChooseFolder() {
    const fs::path dir = host_.pickFolder ? host_.pickFolder() : fs::path();
    if (dir.empty()) return;
    if (!setup::IsGameFolder(dir)) {
        TellResult({Outcome::NoGame}, false);
        return;
    }
    game_ = dir;
    Go(Screen::Home);
}

void Ui::Do(Act act) {
    switch (act) {
    case Act::Play:
        if (setup::Play(game_)) host_.quit();
        break;
    case Act::Install:
        TellResult(setup::Install({package_, game_, DDMOD_VERSION, !wine_}), false);
        break;
    case Act::Settings:
        Refresh();
        Go(Screen::Settings);
        break;
    case Act::Release:
        host_.openUrl(Wide(kReleases));
        break;
    case Act::Remove:
        Tell(Say({L"Uninstall?", L"Deinstallieren?"}),
             Say({L"Removes the mod, its settings and logs from the game folder. Your saves stay.",
                  L"Entfernt die Mod mit ihren Einstellungen und Protokollen aus dem Spielordner. Deine Spielstände bleiben."}),
             {{Act::Home, Say({L"Back", L"Zurück"})}, {Act::RemoveNow, Say({L"Uninstall", L"Deinstallieren"})}});
        break;
    case Act::RemoveNow:
        TellResult(setup::Uninstall(game_, program_), true);
        break;
    case Act::Credits:
        Go(Screen::Credits);
        break;
    case Act::Folder:
        ChooseFolder();
        break;
    case Act::Quit:
        host_.quit();
        break;
    case Act::Home:
        Go(Screen::Home);
        break;
    }
}

void Ui::SetValue(const std::vector<SettingKey>& keys, const std::string& value) {
    // Read again first: the player may have the file open in an editor too.
    const fs::path file = game_ / (std::wstring(paths::kFileStem) + L".ini");
    std::string text;
    if (!setup::ReadFile(file, text)) return;
    for (const SettingKey& k : keys) text = setup::SetIniValue(text, k.section, k.key, value);
    if (!setup::WriteFile(file, text)) {
        TellResult({Outcome::CannotWrite, file.filename().native()}, false);
        return;
    }
    ini_ = std::move(text);
    entries_ = setup::ParseIni(ini_);
}

std::vector<Ui::Row> Ui::Rows() const {
    std::vector<Row> rows;
    if (screen_ == Screen::All) {
        for (const setup::IniEntry& e : entries_) {
            const bool flag = e.value == "0" || e.value == "1";
            std::string note = e.comment;
            std::replace(note.begin(), note.end(), '\n', ' ');
            std::wstring value = Wide(e.value);
            if (flag) value = Say(e.value == "1" ? Words{L"On", L"An"} : Words{L"Off", L"Aus"});
            else if (value.size() > 24) value = value.substr(0, 22) + L"…";
            rows.push_back({Wide(e.key) + L"  (" + Wide(e.section) + L")", value, Wide(note), flag});
        }
        return rows;
    }
    for (const Setting& s : Pages()[page_].settings) {
        Row row{Say(s.name), {}, Say(s.note), !s.keys.empty()};
        if (s.special != Special::None) row.value = Say({L"Open", L"Öffnen"});
        for (std::size_t i = 0; i < s.keys.size(); ++i) {
            const std::string value = setup::IniValue(entries_, s.keys[i].section, s.keys[i].key, s.choices.front().value);
            std::wstring name = Wide(value);
            for (const Choice& c : s.choices) {
                if (value == c.value) name = Say(c.name);
            }
            if (i > 0 && name != row.value) {
                row.value = Say({L"Mixed", L"Gemischt"});
                break;
            }
            row.value = name;
        }
        rows.push_back(std::move(row));
    }
    return rows;
}

void Ui::Change(int row, int direction) {
    if (screen_ == Screen::All) {
        if (row < 0 || row >= static_cast<int>(entries_.size())) return;
        const setup::IniEntry e = entries_[row];
        if (e.value == "0" || e.value == "1") SetValue({{e.section.c_str(), e.key.c_str()}}, e.value == "0" ? "1" : "0");
        return;
    }
    const Setting* s = SettingAt(page_, row);
    if (!s) return;
    if (s->special == Special::AllSettings) {
        Go(Screen::All);
        return;
    }
    if (s->special == Special::ChooseFolder) {
        ChooseFolder();
        return;
    }
    const int count = static_cast<int>(s->choices.size());
    // Where all keys stand together; mixed or unknown values go to the first choice.
    int at = -1;
    for (int c = 0; c < count; ++c) {
        if (std::all_of(s->keys.begin(), s->keys.end(), [&](const SettingKey& k) {
                return setup::IniValue(entries_, k.section, k.key, s->choices.front().value) == s->choices[c].value;
            })) {
            at = c;
        }
    }
    const int next = at < 0 ? 0 : (at + direction + count) % count;
    SetValue(s->keys, s->choices[next].value);
}

int Ui::Count() const {
    switch (screen_) {
    case Screen::Home: return static_cast<int>(menu_.size());
    case Screen::Message: return static_cast<int>(messageItems_.size());
    case Screen::Settings: return static_cast<int>(Pages()[page_].settings.size());
    case Screen::All: return static_cast<int>(entries_.size());
    default: return 0;
    }
}

int Ui::VisibleRows() const { return std::min(kMaxRows, Count()); }

void Ui::KeepVisible() {
    if (screen_ != Screen::All && screen_ != Screen::Settings) return;
    first_ = std::clamp(first_, focus_ - VisibleRows() + 1, focus_);
    first_ = std::clamp(first_, 0, std::max(0, Count() - VisibleRows()));
}

void Ui::OnKey(Key key, Device device) {
    device_ = device;
    if (key == Key::Back) {
        if (screen_ == Screen::Home) host_.quit();
        else if (screen_ == Screen::All) {
            Go(Screen::Settings);
        } else {
            Go(Screen::Home);
        }
        return;
    }
    if (screen_ == Screen::Credits) {
        if (key == Key::Up) OnWheel(1);
        if (key == Key::Down) OnWheel(-1);
        if (key == Key::PreviousPage) OnWheel(6);
        if (key == Key::NextPage) OnWheel(-6);
        if (key == Key::Ok) Go(Screen::Home);
        return;
    }
    const int count = Count();
    if (count == 0) return;
    const bool rows = screen_ == Screen::Settings || screen_ == Screen::All;
    switch (key) {
    case Key::Up: focus_ = (focus_ + count - 1) % count; break;
    case Key::Down: focus_ = (focus_ + 1) % count; break;
    case Key::Left:
    case Key::Right:
        if (rows && !(screen_ == Screen::Settings && SettingAt(page_, focus_)->keys.empty())) Change(focus_, key == Key::Left ? -1 : 1);
        break;
    case Key::Ok:
        if (rows) Change(focus_, 1);
        else Do(screen_ == Screen::Home ? menu_[focus_].act : messageItems_[focus_].act);
        break;
    case Key::PreviousPage:
    case Key::NextPage: {
        const int step = key == Key::NextPage ? 1 : -1;
        if (screen_ == Screen::Settings) {
            const int pages = static_cast<int>(Pages().size());
            page_ = (page_ + step + pages) % pages;
            focus_ = first_ = 0;
        } else if (screen_ == Screen::All) {
            focus_ = std::clamp(focus_ + step * kMaxRows, 0, count - 1);
        }
        break;
    }
    default: break;
    }
    KeepVisible();
}

void Ui::OnMouseMove(float x, float y) {
    for (const Hot& h : hot_) {
        if (h.part >= -1 && h.part <= 1 && h.rect.Has(x, y)) focus_ = h.index;
    }
}

void Ui::OnClick(float x, float y) {
    device_ = Device::Keyboard;
    // The arrows lie on top of their row and are listed after it.
    for (auto h = hot_.rbegin(); h != hot_.rend(); ++h) {
        if (!h->rect.Has(x, y)) continue;
        const Hot hit = *h;
        if (hit.part == 3) {
            OnKey(Key::Back, device_);
        } else if (hit.part == 2) {
            page_ = hit.index;
            focus_ = first_ = 0;
        } else {
            focus_ = hit.index;
            if (screen_ == Screen::Home || screen_ == Screen::Message) OnKey(Key::Ok, device_);
            else Change(hit.index, hit.part < 0 ? -1 : 1);
        }
        return;
    }
}

void Ui::OnWheel(float lines) {
    if (screen_ == Screen::Credits) {
        scroll_ = std::clamp(scroll_ - lines * 48, 0.0f, std::max(0.0f, creditsHeight_ - (kPanelRect.h - 40)));
    } else if (screen_ == Screen::All) {
        first_ = std::clamp(first_ - static_cast<int>(std::lround(lines * 3)), 0, std::max(0, Count() - VisibleRows()));
        focus_ = std::clamp(focus_, first_, first_ + VisibleRows() - 1);
    }
}

void Ui::Show(const std::string& page) {
    if (page.starts_with("settings")) {
        Go(Screen::Settings);
        if (page.size() > 8) page_ = std::clamp(page[8] - '1', 0, static_cast<int>(Pages().size()) - 1);
    } else if (page == "all") {
        Go(Screen::All);
    } else if (page == "credits") {
        Go(Screen::Credits);
    } else if (page == "remove") {
        Do(Act::Remove);
    } else if (page == "installed") {
        TellResult({}, false);
    } else if (page == "failed") {
        TellResult({Outcome::PackageBroken, L"RivellonRenewed.asi"}, false);
    }
}

void Ui::Panel(Canvas& c, const Rect& r) {
    c.Fill(r, kPanel);
    c.Frame(r, 1, kLine);
    c.Frame({r.x + 5, r.y + 5, r.w - 10, r.h - 10}, 1, kLine);
}

void Ui::DrawMenu(Canvas& c, float top) {
    const std::vector<Item>& items = screen_ == Screen::Home ? menu_ : messageItems_;
    const float step = items.size() > 6 ? 54.0f : 58.0f;
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        const float y = top + i * step;
        const float width = c.Metal(31, Upper(items[i].name), Canvas::kWidth / 2, y, i == focus_ ? kMetalOn : kMetal);
        hot_.push_back({{Canvas::kWidth / 2 - width / 2 - 24, y - 12, width + 48, step}, i, 0});
    }
}

void Ui::DrawHome(Canvas& c) {
    c.Metal(66, L"RIVELLON", Canvas::kWidth / 2, 78, kMetal);
    c.Metal(38, L"RENEWED", Canvas::kWidth / 2, 172, kMetal);
    DrawMenu(c, menu_.size() > 6 ? 296.0f : 316.0f);
    float y = 706;
    const auto line = [&](const std::wstring& text) {
        c.Text(FaceId::Label, 14, text, 44, y, kSoft);
        y += 26;
    };
    if (game_.empty()) {
        line(Say({L"Divine Divinity was not found.", L"Divine Divinity wurde nicht gefunden."}));
        line(Say({L"Choose the folder with div.exe.", L"Wähle den Ordner mit der Datei div.exe."}));
        return;
    }
    const std::wstring version = status_.version.empty() ? L"" : L" v" + Wide(status_.version);
    line(status_.installed ? Say({L"Mod%1 installed", L"Mod%1 installiert"}, version) : std::wstring(Say({L"Mod not installed", L"Mod nicht installiert"})));
    std::wstring where = game_.native();
    while (where.size() > 8 && c.TextWidth(FaceId::Text, 11, where) > 560) where = L"…" + where.substr(std::min<std::size_t>(where.size(), 6));
    c.Text(FaceId::Text, 11, where, 44, y, kSoft);
}

void Ui::DrawRows(Canvas& c) {
    const bool all = screen_ == Screen::All;
    c.Metal(34, Upper(Say(all ? Words{L"All settings", L"Alle Einstellungen"} : Words{L"Settings", L"Einstellungen"})), Canvas::kWidth / 2, 40, kMetal);
    if (!all) {
        float width = 0;
        constexpr float kGap = 48;
        for (const Page& p : Pages()) width += c.TextWidth(FaceId::Label, 19, Say(p.name)) + kGap;
        float x = (Canvas::kWidth - width + kGap) / 2;
        for (int i = 0; i < static_cast<int>(Pages().size()); ++i) {
            const float w = c.Text(FaceId::Label, 19, Say(Pages()[i].name), x, 112, i == page_ ? kOn : kSoft);
            if (i == page_) c.Fill({x - 8, 141, w + 16, 2}, kGold);
            hot_.push_back({{x - kGap / 2, 100, w + kGap, 46}, i, 2});
            x += w + kGap;
        }
    }
    Panel(c, kPanelRect);
    const std::vector<Row> rows = Rows();
    const float x0 = kPanelRect.x + 28, x1 = kPanelRect.x + kPanelRect.w - 28;
    for (int i = first_; i < std::min(first_ + VisibleRows(), static_cast<int>(rows.size())); ++i) {
        const Row& row = rows[i];
        const float y = kRowsTop + (i - first_) * kRowHeight;
        const bool on = i == focus_;
        const Rect line{x0 - 12, y, x1 - x0 + 24, kRowHeight - 2};
        if (on) c.Fill(line, {0xFF, 0xD8, 0x50, 34});
        c.Fill({x0 - 12, y + kRowHeight - 2, x1 - x0 + 24, 1}, {0x8A, 0x81, 0x54, 70});
        hot_.push_back({line, i, 0});
        const float ty = y + 19;
        c.Text(FaceId::Label, 18, row.name, x0, ty, on ? kOn : kWhite);
        float right = x1;
        if (row.changeable) {
            c.Text(FaceId::Text, 13, L"\u25B6", x1, ty + 2, on ? kOn : kSoft, Align::Right);
            hot_.push_back({{x1 - 26, y, 38, kRowHeight}, i, 1});
            right = x1 - 30;
        }
        const float w = c.Text(FaceId::Label, 18, row.value, right, ty, on ? kOn : kWhite, Align::Right);
        if (row.changeable) {
            c.Text(FaceId::Text, 13, L"\u25C0", right - w - 14, ty + 2, on ? kOn : kSoft, Align::Right);
            hot_.push_back({{right - w - 48, y, 40, kRowHeight}, i, -1});
        }
    }
    if (static_cast<int>(rows.size()) > VisibleRows()) {
        const float h = kRowHeight * VisibleRows(), part = h * VisibleRows() / rows.size();
        const float at = (h - part) * first_ / (rows.size() - VisibleRows());
        c.Fill({kPanelRect.x + kPanelRect.w - 12, kRowsTop + at, 4, part}, kLine);
    }
    if (focus_ < static_cast<int>(rows.size())) {
        float y = kRowsTop + kMaxRows * kRowHeight + 18;
        std::vector<std::wstring> lines = c.Wrap(FaceId::Text, 13, rows[focus_].note, x1 - x0);
        constexpr std::size_t kLines = 6;
        if (lines.size() > kLines) {
            lines.resize(kLines);
            lines.back() += L" …";
        }
        for (const std::wstring& l : lines) {
            c.Text(FaceId::Text, 13, l, x0, y, kSoft);
            y += 24;
        }
    }
}

void Ui::DrawCredits(Canvas& c) {
    c.Metal(34, L"CREDITS", Canvas::kWidth / 2, 40, kMetal);
    const Rect panel{kPanelRect.x, 110, kPanelRect.w, kPanelRect.h + 50};
    Panel(c, panel);
    c.Clip({panel.x + 8, panel.y + 12, panel.w - 16, panel.h - 24});
    const float x = panel.x + 40, width = panel.w - 80, top = panel.y + 30;
    float y = top - scroll_;
    bool first = true;
    for (const Credit& credit : Credits()) {
        if (!credit.name) {
            if (!first) y += 18;
            c.Text(FaceId::Label, 20, Say(credit.what), x, y, kGold);
            y += 42;
        } else {
            c.Text(FaceId::Label, 17, credit.name, x, y, kWhite);
            y += 27;
            for (const std::wstring& line : c.Wrap(FaceId::Text, 12, Say(credit.what), width)) {
                c.Text(FaceId::Text, 12, line, x, y, kSoft);
                y += 22;
            }
            y += 10;
        }
        first = false;
    }
    c.ClipOff();
    creditsHeight_ = y + scroll_ - top - 50;
    const float most = std::max(1.0f, creditsHeight_ - (kPanelRect.h - 40)), h = panel.h - 40;
    const float part = h * std::min(1.0f, panel.h / std::max(panel.h, creditsHeight_));
    c.Fill({panel.x + panel.w - 14, panel.y + 20 + (h - part) * std::min(1.0f, scroll_ / most), 4, part}, kLine);
}

void Ui::DrawMessage(Canvas& c) {
    c.Metal(38, Upper(messageTitle_), Canvas::kWidth / 2, 110, kMetal);
    std::vector<std::wstring> lines;
    for (std::size_t at = 0; at <= messageText_.size();) {
        const std::size_t end = std::min(messageText_.find(L'\n', at), messageText_.size());
        if (at > 0) lines.emplace_back();
        for (std::wstring& l : c.Wrap(FaceId::Text, 15, messageText_.substr(at, end - at), 860)) lines.push_back(std::move(l));
        at = end + 1;
    }
    float height = 0;
    for (const std::wstring& l : lines) height += l.empty() ? 12.0f : 29.0f;
    const Rect panel{170, 200, 940, height + 56};
    Panel(c, panel);
    float y = panel.y + 34;
    for (const std::wstring& l : lines) {
        c.Text(FaceId::Text, 15, l, Canvas::kWidth / 2, y, kWhite, Align::Center);
        y += l.empty() ? 12.0f : 29.0f;
    }
    DrawMenu(c, panel.y + panel.h + 48);
}

void Ui::DrawHints(Canvas& c) {
    struct Hint {
        std::wstring button, text;
        int part = 0;
    };
    const bool pad = device_ == Device::Gamepad;
    std::vector<Hint> hints;
    const std::wstring back = Say(screen_ == Screen::Home ? Words{L"Quit", L"Beenden"} : Words{L"Back", L"Zurück"});
    if (screen_ == Screen::Settings) hints.push_back({pad ? L"L1  R1" : Say({L"Page Up  Down", L"Bild auf  ab"}), Say({L"Page", L"Seite"})});
    if (screen_ == Screen::Settings || screen_ == Screen::All) hints.push_back({L"\u25C0  \u25B6", Say({L"Change", L"Ändern"})});
    else if (screen_ == Screen::Credits) hints.push_back({L"\u25B2  \u25BC", Say({L"Scroll", L"Blättern"})});
    else hints.push_back({pad ? L"A" : Say({L"Enter", L"Enter"}), Say({L"Select", L"Wählen"})});
    hints.push_back({pad ? L"B" : L"Esc", back, 3});
    float x = Canvas::kWidth - 44;
    for (auto h = hints.rbegin(); h != hints.rend(); ++h) {
        const float right = x;
        x -= c.Text(FaceId::Label, 14, h->text, x, 748, kWhite, Align::Right) + 10;
        const float w = std::max(30.0f, c.TextWidth(FaceId::Text, 11, h->button) + 18);
        c.Fill({x - w, 741, w, 28}, {0xE2, 0xDC, 0xCB});
        c.Text(FaceId::Text, 11, h->button, x - w / 2, 749, {0x1B, 0x1B, 0x18}, Align::Center, false);
        if (h->part) hot_.push_back({{x - w - 6, 734, right - x + w + 12, 42}, 0, h->part});
        x -= w + 26;
    }
}

void Ui::Draw(Canvas& c) {
    hot_.clear();
    if (background_.px.empty()) c.Fill({-4000, -4000, 9000, 9000}, {10, 14, 22});
    else c.Background(background_, screen_ == Screen::Home ? 0.0f : 0.35f);
    switch (screen_) {
    case Screen::Home: DrawHome(c); break;
    case Screen::Settings:
    case Screen::All: DrawRows(c); break;
    case Screen::Credits: DrawCredits(c); break;
    case Screen::Message: DrawMessage(c); break;
    }
    DrawHints(c);
}

}  // namespace ddmod::launcher
