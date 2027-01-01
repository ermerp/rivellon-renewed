#include "launcher/ui.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <exception>
#include <utility>

#include <windows.h>

#include "core/config.h"
#include "core/paths.h"
#include "core/update.h"
#include "features/savebackup.h"
#include "launcher/flags.h"
#include "launcher/resource.h"

namespace ddmod::launcher {

namespace fs = std::filesystem;
using setup::Outcome;

namespace {

constexpr Color kMetal{0xD6, 0xCC, 0xA6}, kMetalOn{0xF2, 0xCB, 0x4E};
constexpr Color kWhite{0xE8, 0xE6, 0xDA}, kSoft{0xB4, 0xBA, 0xB8}, kOn{0xFF, 0xDE, 0x5A}, kGold{0xD8, 0xB4, 0x5A};
constexpr Color kLine{0x8A, 0x81, 0x54, 200}, kPanel{4, 7, 12, 188};
constexpr Rect kPanelRect{40, 158, 1200, 562};
constexpr Rect kDetail{684, 178, 532, 526};  // pictures and explanation of the chosen row
constexpr float kRowsTop = 174, kRowsHeight = 530, kRowsLeft = 72, kRowsRight = 640;
constexpr Color kDim{0x7C, 0x78, 0x66};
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

// Steam starts the game, and from it this program, with the launch options the mod needs.
bool LoaderAllowed() {
    std::wstring value(1024, L'\0');
    value.resize(std::min<std::size_t>(GetEnvironmentVariableW(L"WINEDLLOVERRIDES", value.data(), static_cast<DWORD>(value.size())), value.size()));
    return value.find(L"winmm=n") != std::wstring::npos;
}

}  // namespace

Ui::Ui(Host host, fs::path program, setup::Package package, fs::path game, bool wine, Device device)
    : host_(std::move(host)), program_(std::move(program)), game_(std::move(game)), package_(std::move(package)), wine_(wine), device_(device) {
    Refresh();
}

void Ui::ChooseLanguage(const std::string& code, int system) {
    const std::string wanted = code.empty() ? setup::IniValue(entries_, "General", "ProgramLanguage", "auto") : code;
    Language language = Language::English;
    bool named = false;
    for (std::size_t i = 0; i < Languages().size(); ++i) {
        if (wanted == Languages()[i].code) {
            language = static_cast<Language>(i);
            named = true;
        } else if (!named && system == Languages()[i].system) {
            language = static_cast<Language>(i);
        }
    }
    SetLanguage(language);
    Refresh();
}

void Ui::PickLanguage(int index) {
    languageOpen_ = false;
    languageChoice_ = Languages()[index].code;
    SetLanguage(static_cast<Language>(index));
    Moved();
    if (status_.installed) SetValue({{"General", "ProgramLanguage"}}, languageChoice_);
    const int focus = focus_;
    Refresh();
    focus_ = std::clamp(focus, 0, std::max(0, Count() - 1));
}

bool Ui::LookForGame() {
    const bool runs = !game_.empty() && setup::GameRuns(game_);
    const bool changed = runs != gameRuns_;
    gameRuns_ = runs;
    // Opened from the game's menu, the program is up before the game has ended and written its own changes
    // (fog, shadows) into the settings file.
    if (changed && !runs && (screen_ == Screen::Settings || screen_ == Screen::All)) {
        const int focus = focus_;
        Refresh();
        focus_ = std::clamp(focus, 0, std::max(0, Count() - 1));
    }
    return changed;
}

void Ui::Refresh() {
    status_ = {};
    ini_.clear();
    packageDiffers_ = false;
    if (!game_.empty()) {
        status_ = setup::Inspect(game_);
        setup::ReadIni(game_ / (std::wstring(paths::kFileStem) + L".ini"), ini_);
        std::string theirs;
        const std::wstring asi = std::wstring(paths::kFileStem) + L".asi";
        const std::string* ours = package_.Find(asi);
        if (ours && setup::ReadFile(game_ / asi, theirs)) packageDiffers_ = *ours != theirs;
    }
    entries_ = setup::ParseIni(ini_);
    std::string untouched;
    if (!game_.empty()) setup::ReadFile(game_ / paths::kFileStem / (std::wstring(paths::kFileStem) + L".default.ini"), untouched);
    defaults_ = setup::ParseIni(untouched);
    BuildLines();

    menu_.clear();
    hot_.clear();
    const auto add = [&](Act act, const Words& name) { menu_.push_back({act, Say(name)}); };
    // A new version comes first, whoever opens a new package wants it. Never offers to go back to an older one.
    if (!release_.tag.empty()) menu_.push_back({Act::Release, Say({L"New version %1", L"Neue Version %1", L"Nouvelle version %1"}, Wide(release_.tag))});
    const Words folder{L"Other folder", L"Anderer Ordner", L"Autre dossier"};
    if (game_.empty()) {
        add(Act::Folder, {L"Choose folder", L"Ordner wählen", L"Choisir le dossier"});
    } else if (!status_.installed) {
        add(Act::Install, {L"Install", L"Installieren", L"Installer"});
        add(Act::Folder, folder);
    } else {
        if (packageDiffers_) {
            if (!update::Newer(status_.version, DDMOD_VERSION)) menu_.push_back({Act::Install, Say({L"Update to v%1", L"Update auf v%1", L"Mise à jour v%1"}, Wide(DDMOD_VERSION))});
        } else if (!wine_ && (!status_.dgVoodoo || status_.dgVoodooOld)) {
            add(Act::Install, {L"Install", L"Installieren", L"Installer"});  // the zip was unpacked here
        }
        add(Act::Play, {L"Play", L"Spielen", L"Jouer"});
        add(Act::Settings, {L"Settings", L"Einstellungen", L"Réglages"});
        add(Act::Remove, {L"Uninstall", L"Deinstallieren", L"Désinstaller"});
        // There may be a second copy of the game; the program in a game folder belongs to that one.
        if (!setup::IsGameFolder(program_.parent_path())) add(Act::Folder, folder);
    }
    add(Act::Credits, {L"Credits", L"Credits", L"Remerciements"});
    add(Act::Quit, {L"Quit", L"Beenden", L"Quitter"});
}

bool Ui::WantsUpdateCheck() const { return update::kOnline && config::ParseBool(setup::IniValue(entries_, "General", "UpdateCheck")).value_or(true); }

void Ui::OnUpdateFound(const update::Release& newest) {
    if (!update::Newer(newest.tag, DDMOD_VERSION)) return;
    release_ = newest;
    if (busy_) return;  // files are being replaced: the home page looks again when it opens
    if (std::exchange(releaseWanted_, false) && screen_ == Screen::Home) {
        Refresh();
        Do(Act::Release);
        return;
    }
    const Act act = screen_ == Screen::Home && focus_ < static_cast<int>(menu_.size()) ? menu_[focus_].act : Act::Play;
    Refresh();
    if (screen_ != Screen::Home) return;
    Moved();
    focus_ = 0;
    for (int i = 0; i < static_cast<int>(menu_.size()); ++i) {
        if (menu_[i].act == act) focus_ = i;
    }
}

fs::path Ui::DownloadFile() const { return game_ / paths::kFileStem / L"update" / (std::wstring(paths::kFileStem) + L"-update.exe"); }

bool Ui::ClearDownloads() const {
    std::error_code ec;
    const fs::path folder = DownloadFile().parent_path();
    if (game_.empty() || downloading_ || busy_ || !fs::exists(folder, ec) || fs::equivalent(folder, program_.parent_path(), ec)) return true;
    // A second window of this program may just have finished a download.
    const auto written = fs::last_write_time(DownloadFile(), ec);
    if (!ec && fs::file_time_type::clock::now() - written < std::chrono::minutes(1)) return false;
    ec.clear();
    fs::remove_all(folder, ec);
    return !ec;
}

std::wstring Ui::Progress(std::uint64_t bytes) const {
    const auto mb = [](std::uint64_t n) {
        const std::uint64_t tenths = (n * 10 + (1 << 19)) >> 20;
        return std::to_wstring(tenths / 10) + (CurrentLanguage() == Language::English ? L"." : L",") + std::to_wstring(tenths % 10);
    };
    return Say({L"Downloading from GitHub: %1 MB", L"Wird von GitHub geladen: %1 MB", L"Téléchargement depuis GitHub : %1 Mo"},
               mb(bytes) + L" / " + mb(release_.size));
}

void Ui::OnDownloadProgress(std::uint64_t bytes) {
    if (downloading_) messageText_ = Progress(bytes);
}

void Ui::OnDownloadEnd(bool complete) {
    if (!downloading_) return;
    downloading_ = false;
    if (complete && host_.updateWith) {
        // The first start of a new file can take seconds: antivirus programs look at it first.
        Tell(messageTitle_, Say({L"Downloaded. The new version is starting.", L"Geladen. Die neue Version startet.", L"Téléchargée. La nouvelle version démarre."}), {});
        bool started = false;
        Work([&] { started = host_.updateWith(DownloadFile(), game_); });
        if (started) {
            host_.quit();
            return;
        }
    }
    Tell(Say({L"That did not work", L"Das ging nicht", L"Échec"}),
         complete ? Say({L"The new version was downloaded but does not start. Perhaps an antivirus program holds it. Nothing was changed.",
                         L"Die neue Version wurde geladen, startet aber nicht. Vielleicht hält ein Virenscanner sie fest. Es wurde nichts geändert.",
                         L"La nouvelle version a été téléchargée mais ne démarre pas. Un antivirus la bloque peut-être. Rien n’a été modifié."})
                  : Say({L"The new version could not be downloaded completely. Nothing was changed. Is there an internet connection and free space?",
                         L"Die neue Version ließ sich nicht vollständig laden. Es wurde nichts geändert. Besteht eine Internetverbindung, und ist noch Platz frei?",
                         L"La nouvelle version n’a pas pu être téléchargée entièrement. Rien n’a été modifié. Y a-t-il une connexion Internet et de la place ?"}),
         {{Act::Update, Say({L"Try again", L"Noch einmal", L"Réessayer"})},
          {Act::ReleasePage, Say({L"Open the web page", L"Webseite öffnen", L"Ouvrir la page web"})},
          {Act::Home, Say({L"Back", L"Zurück", L"Retour"})}});
}

bool Ui::Work(const std::function<void()>& task) {
    bool done = false;
    const auto guarded = [&] {
        try {
            task();
            done = true;
        } catch (const std::exception&) {  // out of memory, a drive that went away
        }
    };
    busy_ = true;
    if (host_.work) host_.work(guarded);
    else guarded();
    busy_ = false;
    return done;
}

bool Ui::CopySaves() {
    if (!config::ParseBool(setup::IniValue(entries_, "General", "SaveBackup")).value_or(true)) return true;
    const std::uint64_t limit = features::ParseSaveBackupLimit(setup::IniValue(entries_, "General", "SaveBackupMaxMB", "")).value_or(features::kDefaultMaxMB << 20);
    Tell(Say({L"Copying your saves", L"Spielstände werden gesichert", L"Copie des sauvegardes"}),
         Say({L"One moment, your saves are being copied before anything changes.", L"Einen Moment, deine Spielstände werden kopiert, bevor sich etwas ändert.", L"Un instant, vos sauvegardes sont copiées avant toute modification."}), {});
    features::SaveBackupResult result;
    if (!Work([&] { result = features::BackUpChangedSaves(game_, Wide(DDMOD_VERSION), limit); })) result.outcome = features::SaveBackupResult::Outcome::Failed;
    if (result.outcome != features::SaveBackupResult::Outcome::Failed) return true;
    using Reason = features::SaveBackupResult::Reason;
    const std::wstring leftover = result.target.filename().native() + L"-incomplete";
    const Words why = result.reason == Reason::NoSpace    ? Words{L"There is not enough free space.", L"Es ist nicht genug Platz frei.", L"Il n’y a pas assez d’espace libre."}
                      : result.reason == Reason::NoAccess ? Words{L"The game folder cannot be written to.", L"In den Spielordner lässt sich nicht schreiben.", L"Impossible d’écrire dans le dossier du jeu."}
                      : result.reason == Reason::InUse || result.reason == Reason::Changed
                          ? Words{L"Another program is using a save.", L"Ein anderes Programm benutzt gerade einen Spielstand.", L"Un autre programme utilise une sauvegarde."}
                      : result.reason == Reason::Leftover
                          ? Words{L"The folder “%1” from an earlier try holds other files. Move them away.",
                                  L"Der Ordner „%1“ von einem früheren Versuch enthält fremde Dateien. Verschiebe sie.",
                                  L"Le dossier « %1 » d’un essai précédent contient d’autres fichiers. Déplacez-les."}
                          : Words{L"The folder “savegames” could not be read completely.", L"Der Ordner „savegames“ ließ sich nicht vollständig lesen.", L"Le dossier « savegames » n’a pas pu être lu entièrement."};
    Tell(Say({L"Saves not copied", L"Nicht gesichert", L"Copie impossible"}),
         Say(why, leftover) + L"\n" + Say({L"Your saves are unharmed, and nothing was installed yet. You can copy the folder “savegames” yourself and then go on.",
                                 L"Deine Spielstände sind unversehrt, installiert wurde noch nichts. Du kannst den Ordner „savegames“ selbst kopieren und dann fortfahren.",
                                 L"Vos sauvegardes sont intactes et rien n’a encore été installé. Vous pouvez copier vous-même le dossier « savegames », puis continuer."}),
         {{Act::Install, Say({L"Try again", L"Noch einmal", L"Réessayer"})},
          {Act::InstallAnyway, Say({L"Install without a copy", L"Ohne Kopie installieren", L"Installer sans copie"})},
          {Act::Home, Say({L"Back", L"Zurück", L"Retour"})}});
    return false;
}

void Ui::Install(Act from) {
    Tell(Say({L"Installing", L"Installation", L"Installation"}), Say({L"One moment, the files are being checked and copied.", L"Einen Moment, die Dateien werden geprüft und kopiert.", L"Un instant, les fichiers sont vérifiés et copiés."}), {});
    setup::Result result;
    bool goesOn = false;
    if (!Work([&] { result = setup::Install({package_, game_, DDMOD_VERSION, !wine_, program_}); })) result = {Outcome::Partly, std::wstring(paths::kFileStem) + L".asi"};
    if (result.outcome == Outcome::Ok) {
        Refresh();
        if (!languageChoice_.empty()) SetValue({{"General", "ProgramLanguage"}}, languageChoice_);
        // From here on the program in the game folder; the downloaded file is no longer needed.
        const fs::path installed = game_ / (std::wstring(paths::kFileStem) + L".exe");
        std::error_code ec;
        if (!result.dgVoodooSkipped && !fs::equivalent(installed, program_, ec) && host_.goOnIn) Work([&] { goesOn = host_.goOnIn(installed, L"installed"); });
    }
    if (goesOn) host_.quit();
    else TellResult(result, false, from);
}

void Ui::Uninstall() {
    Tell(Say({L"Uninstalling", L"Deinstallation", L"Désinstallation"}), Say({L"One moment, the files of the mod are being removed.", L"Einen Moment, die Dateien der Mod werden entfernt.", L"Un instant, les fichiers du mod sont supprimés."}), {});
    setup::Result result;
    if (!Work([&] { result = setup::Uninstall(game_, program_); })) result = {Outcome::Partly, paths::kFileStem};
    TellResult(result, true, Act::RemoveNow);
}

void Ui::BuildLines() {
    hot_.clear();
    lines_.clear();
    for (int g = 0; g < static_cast<int>(std::size(kGroups)); ++g) {
        lines_.push_back({g, -1});
        if (!open_.contains(g)) continue;
        for (int e = 0; e < static_cast<int>(entries_.size()); ++e) {
            if constexpr (!update::kOnline) {
                if (entries_[e].key == "UpdateCheck") continue;
            }
            if (GroupOf(entries_[e].section, entries_[e].key) == g) lines_.push_back({g, e});
        }
    }
}

void Ui::Moved() {
    hot_.clear();
    moved_ = GetTickCount();
}

void Ui::TurnPage(int page) {
    page_ = page;
    focus_ = first_ = 0;
    hot_.clear();
}

void Ui::Go(Screen screen) {
    Moved();
    if (screen != Screen::Message && std::exchange(downloading_, false) && host_.stopDownload) host_.stopDownload();
    const Screen before = screen_;
    screen_ = screen;
    focus_ = first_ = 0;
    scroll_ = wheel_ = 0;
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

void Ui::TellResult(const setup::Result& r, bool removed, std::optional<Act> again) {
    const std::wstring back = Say({L"Back", L"Zurück", L"Retour"});
    if (r.outcome == Outcome::Ok) {
        std::wstring text;
        if (removed) {
            text = Say({L"The mod is gone, the game runs as the original again. Your saves are untouched.",
                        L"Die Mod ist entfernt, das Spiel läuft wieder im Original. Deine Spielstände sind unverändert.",
                        L"Le mod est supprimé, le jeu est de nouveau l’original. Vos sauvegardes sont intactes."});
            if (!r.saveCopies.empty()) {
                text += L"\n";
                text += Say({L"The copies of your saves stay in the game folder (savegames-backup).", L"Die Kopien deiner Spielstände bleiben im Spielordner (savegames-backup).", L"Les copies de vos sauvegardes restent dans le dossier du jeu (savegames-backup)."});
            }
            if (r.programStays) {
                text += L"\n";
                text += Say({L"This program cannot delete itself. You can delete %1 from the game folder now.",
                             L"Dieses Programm kann sich nicht selbst löschen. Du kannst %1 jetzt aus dem Spielordner löschen.",
                             L"Ce programme ne peut pas se supprimer lui-même. Vous pouvez maintenant supprimer %1 du dossier du jeu."},
                            program_.lexically_relative(game_).begin()->native());
            }
            Tell(Say({L"Uninstalled", L"Deinstalliert", L"Désinstallé"}), text, {{Act::Home, back}, {Act::Quit, Say({L"Quit", L"Beenden", L"Quitter"})}});
            return;
        }
        text = Say({L"The mod is ready. Start the game as usual, through Steam, GOG or here.",
                    L"Die Mod ist bereit. Starte das Spiel wie gewohnt über Steam, GOG oder hier.",
                    L"Le mod est prêt. Lancez le jeu comme d’habitude, par Steam, GOG ou ici."});
        if (const fs::path copy = features::NewestSaveCopy(game_, Wide(DDMOD_VERSION)); !copy.empty() && features::HoldsSaves(copy)) {
            text += L"\n";
            text += Say({L"A copy of your saves is in the game folder: %1", L"Eine Kopie deiner Spielstände liegt im Spielordner: %1", L"Une copie de vos sauvegardes se trouve dans le dossier du jeu : %1"}, copy.filename().native());
            std::error_code ec;
            if (fs::exists(copy / L"not-copied.txt", ec)) {
                text += Say({L" (only the newest, up to the size limit in the settings)", L" (nur die neuesten, bis zur Größengrenze in den Einstellungen)", L" (seulement les plus récentes, dans la limite de taille des réglages)"});
            }
        }
        if (r.dgVoodooSkipped) {
            text += L"\n";
            text += Say({L"The game folder already holds DirectX files of another program or version (DDraw.dll). They stay, so dgVoodoo2 was not installed.",
                         L"Im Spielordner liegen schon DirectX-Dateien eines anderen Programms oder einer anderen Version (DDraw.dll). Sie bleiben, dgVoodoo2 wurde deshalb nicht installiert.",
                         L"Le dossier du jeu contient déjà des fichiers DirectX d’un autre programme ou d’une autre version (DDraw.dll). Ils restent, dgVoodoo2 n’a donc pas été installé."});
        }
        if (wine_ && !LoaderAllowed()) {
            text += L"\n";
            text += Say({L"Steam Deck: the game needs this line in its launch options in Steam: WINEDLLOVERRIDES=\"winmm=n,b\" %command%",
                         L"Steam Deck: Das Spiel braucht in Steam diese Zeile in den Startoptionen: WINEDLLOVERRIDES=\"winmm=n,b\" %command%",
                         L"Steam Deck : le jeu a besoin de cette ligne dans ses options de lancement sur Steam : WINEDLLOVERRIDES=\"winmm=n,b\" %command%"});
        }
        Tell(Say({L"Installed", L"Installiert", L"Installé"}), text,
             {{Act::Play, Say({L"Play", L"Spielen", L"Jouer"})}, {Act::Settings, Say({L"Settings", L"Einstellungen", L"Réglages"})}, {Act::Home, back}});
        return;
    }
    std::wstring text;
    const auto because = [&] {
        switch (r.reason) {
        case setup::Reason::NoSpace: return std::wstring(Say({L"There is not enough free space.", L"Es ist nicht genug Platz frei.", L"Il n’y a pas assez d’espace libre."}));
        case setup::Reason::NoAccess:
            return std::wstring(Say({L"Windows does not let you write to this folder. Start this program as administrator.",
                                     L"Windows lässt dich nicht in diesen Ordner schreiben. Starte dieses Programm als Administrator.",
                                     L"Windows ne vous laisse pas écrire dans ce dossier. Lancez ce programme en tant qu’administrateur."}));
        case setup::Reason::InUse:
            return std::wstring(Say({L"Another program is using the file, perhaps a second window of this one, an editor or an antivirus program. Close it and try again.",
                                     L"Ein anderes Programm benutzt die Datei gerade, vielleicht ein zweites Fenster von diesem hier, ein Editor oder ein Virenscanner. Schließe es und versuche es noch einmal.",
                                     L"Un autre programme utilise le fichier, peut-être une deuxième fenêtre de celui-ci, un éditeur ou un antivirus. Fermez-le et réessayez."}));
        default: break;
        }
        std::wstring open = Say({L"Is there free space, and may you write to this folder?", L"Ist noch Platz frei, und darfst du in diesen Ordner schreiben?", L"Reste-t-il de la place, et avez-vous le droit d’écrire dans ce dossier ?"});
        if (r.error) open += Say({L" (Windows error %1)", L" (Windows-Fehler %1)", L" (erreur Windows %1)"}, std::to_wstring(r.error));
        return open;
    };
    switch (r.outcome) {
    case Outcome::NoGame:
        text = Say({L"There is no div.exe in this folder.", L"In diesem Ordner liegt keine div.exe.", L"Il n’y a pas de div.exe dans ce dossier."});
        break;
    case Outcome::GameRunning:
        text = Say({L"Divine Divinity is running. Quit the game first.", L"Divine Divinity läuft noch. Beende zuerst das Spiel.", L"Divine Divinity est en cours d’exécution. Quittez d’abord le jeu."});
        break;
    case Outcome::PackageBroken:
        text = Say({L"%1 is missing or damaged. Nothing was changed. Download the mod again. If the file vanishes again, look into the history of your antivirus program.",
                    L"%1 fehlt oder ist beschädigt. Es wurde nichts geändert. Lade die Mod noch einmal herunter. Verschwindet die Datei wieder, sieh im Verlauf deines Virenscanners nach.",
                    L"%1 manque ou est endommagé. Rien n’a été modifié. Téléchargez le mod à nouveau. Si le fichier disparaît encore, regardez dans l’historique de votre antivirus."},
                   r.detail);
        break;
    case Outcome::ForeignLoader:
        text = Say({L"The game folder already holds a %1 of another program or mod. Nothing was changed. Remove or rename it if you want to use Rivellon Renewed.",
                    L"Im Spielordner liegt schon eine %1 eines anderen Programms oder einer anderen Mod. Es wurde nichts geändert. Entferne sie oder benenne sie um, wenn du Rivellon Renewed nutzen willst.",
                    L"Le dossier du jeu contient déjà un fichier %1 d’un autre programme ou d’un autre mod. Rien n’a été modifié. Supprimez-le ou renommez-le si vous voulez utiliser Rivellon Renewed."},
                   r.detail);
        break;
    case Outcome::CannotWrite:
        text = Say({L"%1 cannot be written to the game folder. Nothing was changed.",
                    L"%1 lässt sich nicht in den Spielordner schreiben. Es wurde nichts geändert.",
                    L"Impossible d’écrire %1 dans le dossier du jeu. Rien n’a été modifié."},
                   r.detail) +
               L"\n" + because();
        break;
    case Outcome::IniUnreadable:
        text = Say({L"%1 cannot be read, so your settings would be lost. Nothing was changed. Close the program that has the file open, or save it in an editor as UTF-8. If you do not need your settings, delete the file.",
                    L"%1 lässt sich nicht lesen, deine Einstellungen würden verloren gehen. Es wurde nichts geändert. Schließe das Programm, das die Datei offen hat, oder speichere sie in einem Editor als UTF-8. Brauchst du deine Einstellungen nicht, lösche die Datei.",
                    L"Impossible de lire %1, vos réglages seraient perdus. Rien n’a été modifié. Fermez le programme qui a ouvert le fichier, ou enregistrez-le en UTF-8 dans un éditeur. Si vous n’avez pas besoin de vos réglages, supprimez le fichier."},
                   r.detail);
        break;
    default:
        text = (removed ? Say({L"%1 could not be removed, the rest is done.", L"%1 ließ sich nicht entfernen, der Rest ist erledigt.", L"%1 n’a pas pu être supprimé, le reste est fait."}, r.detail)
                        : Say({L"The installation stopped halfway, %1 is not as it was. Your settings and saves are still there. The mod may not run until the installation succeeds.",
                               L"Die Installation blieb auf halbem Weg stehen, %1 ist nicht mehr wie vorher. Deine Einstellungen und Spielstände sind noch da. Die Mod läuft vielleicht erst wieder, wenn die Installation gelingt.",
                               L"L’installation s’est arrêtée à mi-chemin, %1 n’est plus comme avant. Vos réglages et vos sauvegardes sont toujours là. Le mod ne fonctionnera peut-être pas tant que l’installation n’aura pas réussi."},
                              r.detail)) +
               L"\n" + because();
        break;
    }
    std::vector<Item> items{{Act::Home, back}};
    if (again && r.outcome != Outcome::NoGame && r.outcome != Outcome::PackageBroken) items.insert(items.begin(), {*again, Say({L"Try again", L"Noch einmal", L"Réessayer"})});
    Tell(Say({L"That did not work", L"Das ging nicht", L"Échec"}), text, std::move(items));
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
        if (LookForGame(); gameRuns_) {
            Tell(Say({L"Play", L"Spielen", L"Jouer"}), Say({L"Divine Divinity is running already.", L"Divine Divinity läuft schon.", L"Divine Divinity est déjà en cours d’exécution."}), {{Act::Home, Say({L"Back", L"Zurück", L"Retour"})}});
        } else if (setup::Play(game_)) {
            host_.quit();
        } else {
            Tell(Say({L"That did not work", L"Das ging nicht", L"Échec"}),
                 Say({L"The game does not start from here. Start it through Steam or GOG, or with div.exe in the game folder.",
                      L"Das Spiel startet von hier aus nicht. Starte es über Steam oder GOG oder mit div.exe im Spielordner.",
                      L"Le jeu ne démarre pas d’ici. Lancez-le par Steam ou GOG, ou avec div.exe dans le dossier du jeu."}),
                 {{Act::Play, Say({L"Try again", L"Noch einmal", L"Réessayer"})}, {Act::Home, Say({L"Back", L"Zurück", L"Retour"})}});
        }
        break;
    case Act::Install:
        // Nothing is copied for an installation that cannot happen.
        if (!setup::IsGameFolder(game_)) TellResult({Outcome::NoGame}, false);
        else if (LookForGame(); gameRuns_) TellResult({Outcome::GameRunning}, false, act);
        else if (const std::wstring ini = std::wstring(paths::kFileStem) + L".ini"; setup::ReadIni(game_ / ini, ini_) == setup::IniRead::Unreadable) TellResult({Outcome::IniUnreadable, ini}, false, act);
        else if (CopySaves()) Install(act);
        break;
    case Act::InstallAnyway:
        Install(act);
        break;
    case Act::Settings:
        Refresh();
        Go(Screen::Settings);
        break;
    case Act::Release:
        if (game_.empty() || release_.url.empty() || !host_.download) {
            host_.openUrl(Wide(kReleases));
            break;
        }
        Tell(Say({L"New version %1", L"Neue Version %1", L"Nouvelle version %1"}, Wide(release_.tag)),
             Say({L"Downloads the new version from GitHub, checks it and installs it. Your settings and saves stay.",
                  L"Lädt die neue Version von GitHub, prüft und installiert sie. Deine Einstellungen und Spielstände bleiben.",
                  L"Télécharge la nouvelle version depuis GitHub, la vérifie et l’installe. Vos réglages et vos sauvegardes restent."}),
             {{Act::Update, Say({L"Update", L"Aktualisieren", L"Mettre à jour"})},
              {Act::ReleasePage, Say({L"What is new", L"Was ist neu", L"Nouveautés"})},
              {Act::Home, Say({L"Back", L"Zurück", L"Retour"})}});
        break;
    case Act::Update:
        if (LookForGame(); gameRuns_) {
            TellResult({Outcome::GameRunning}, false, act);
            break;
        }
        // Told before the download, not after it.
        if (const setup::Result put = setup::Put(DownloadFile(), ""); put.outcome != Outcome::Ok) {
            TellResult(put, false, act);
            break;
        }
        Tell(Say({L"New version %1", L"Neue Version %1", L"Nouvelle version %1"}, Wide(release_.tag)), Progress(0), {{Act::Home, Say({L"Cancel", L"Abbrechen", L"Annuler"})}});
        downloading_ = true;
        host_.download(release_, DownloadFile());
        break;
    case Act::ReleasePage:
        host_.openUrl(Wide(kReleases));
        break;
    case Act::Remove:
        // A downloaded program still in RivellonRenewed\update is in its own way: the installed one goes on.
        if (std::error_code ec; fs::equivalent(program_.parent_path(), DownloadFile().parent_path(), ec) && host_.goOnIn) {
            bool goesOn = false;
            Work([&] { goesOn = host_.goOnIn(game_ / (std::wstring(paths::kFileStem) + L".exe"), L"remove"); });
            if (goesOn) {
                host_.quit();
                break;
            }
        }
        Tell(Say({L"Uninstall?", L"Deinstallieren?", L"Désinstaller ?"}),
             Say({L"Removes the mod, its settings and logs from the game folder. Your saves stay.",
                  L"Entfernt die Mod mit ihren Einstellungen und Protokollen aus dem Spielordner. Deine Spielstände bleiben.",
                  L"Supprime le mod, ses réglages et ses journaux du dossier du jeu. Vos sauvegardes restent."}),
             {{Act::Home, Say({L"Back", L"Zurück", L"Retour"})}, {Act::RemoveNow, Say({L"Uninstall", L"Deinstallieren", L"Désinstaller"})}});
        break;
    case Act::RemoveNow:
        Uninstall();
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
    const setup::IniRead read = setup::ReadIni(file, text);
    if (read == setup::IniRead::Unreadable) TellResult({Outcome::IniUnreadable, file.filename().native()}, false);
    if (read != setup::IniRead::Ok) return;
    for (const SettingKey& k : keys) text = setup::SetIniValue(text, k.section, k.key, value);
    if (const setup::Result put = setup::Put(file, text); put.outcome != Outcome::Ok) {
        TellResult(put, false);
        return;
    }
    ini_ = std::move(text);
    entries_ = setup::ParseIni(ini_);
    BuildLines();
}

void Ui::Explain(Row& row, const setup::SettingText& text) {
    row.name = In(text.name);
    row.before = In(text.before);
    row.after = In(text.after);
    row.about = In(text.about);
}

void Ui::AddChoices(Row& row, const setup::SettingText& text, const std::string& section, const std::string& key, const std::string& value) const {
    row.id = L"[" + Wide(section) + L"]  " + Wide(key) + L" = " + Wide(value);
    const std::string untouched = setup::IniValue(defaults_, section, key, value);
    if (untouched != value) row.id += Say({L"      default: ", L"      Standard: ", L"      par défaut : "}) + Wide(untouched);
    const auto choices = ChoicesOf(text, section, Chosen(text, value));
    if (choices.size() < 3) return;
    for (const auto& c : choices) row.choices.push_back(In(c.name));
}

std::vector<Ui::Row> Ui::Rows() const {
    std::vector<Row> rows;
    const auto valueName = [](const setup::SettingText& text, const std::string& section, const std::string& value) {
        for (const auto& c : ChoicesOf(text, section, value)) {
            if (value == c.value) return In(c.name);
        }
        return Wide(value);
    };
    const auto state = [](const setup::SettingText& text, const std::string& value) {
        const bool offered = text.choices.empty() || std::any_of(text.choices.begin(), text.choices.end(), [&](const auto& c) { return c.value == value; });
        const bool number = !value.empty() && value.front() >= '0' && value.front() <= '9';
        if (value == "keep" || (!offered && !number)) return State::Neither;  // also a word the mod does not know
        return IsOriginal(text, value) ? State::Original : State::Mod;
    };
    if (screen_ == Screen::All) {
        for (const Line& line : lines_) {
            if (line.entry < 0) {
                int count = 0, changed = 0;
                for (const setup::IniEntry& e : entries_) {
                    if (GroupOf(e.section, e.key) != line.group) continue;
                    ++count;
                    const setup::SettingText* text = TextOf(e.section, e.key);
                    const auto meant = [&](const std::string& value) { return text ? Chosen(*text, value) : value; };
                    if (!defaults_.empty() && meant(setup::IniValue(defaults_, e.section, e.key, e.value)) != meant(e.value)) ++changed;
                }
                Row row;
                row.value = std::to_wstring(count);
                if (changed) row.value = Say({L"%1 changed", L"%1 geändert", L"%1 modifié(s)"}, std::to_wstring(changed)) + L"  ·  " + row.value;
                if (const setup::SettingText* text = TextOf("#Group", kGroups[line.group])) Explain(row, *text);
                row.changeable = false;
                row.header = true;
                row.open = open_.contains(line.group);
                rows.push_back(std::move(row));
                continue;
            }
            const setup::IniEntry& e = entries_[line.entry];
            Row row;
            row.name = row.value = Wide(e.key);
            row.id = L"[" + Wide(e.section) + L"]  " + Wide(e.key) + L" = " + Wide(e.value);
            if (const setup::SettingText* text = TextOf(e.section, e.key)) {
                Explain(row, *text);
                if (const std::size_t at = row.name.find(L"%1"); at != std::wstring::npos) {
                    const setup::SettingText* family = TextOf(e.section, "Enabled");
                    row.name.replace(at, 2, family ? In(family->name) : Wide(e.section));
                }
                const std::string value = Chosen(*text, e.value);
                row.value = valueName(*text, e.section, value);
                row.changeable = !ChoicesOf(*text, e.section, value).empty();
                row.now = state(*text, value);
                AddChoices(row, *text, e.section, e.key, e.value);
            }
            if (row.value.empty()) row.value = Say({L"not set", L"nicht belegt", L"non définie"});
            // The name of a font without its file.
            if (const std::size_t at = row.value.find(L" @"); at != std::wstring::npos) row.value.resize(at);
            if (row.value.size() > 24) row.value = row.value.substr(0, 22) + L"…";
            row.pictures = PairOf(e.section, e.key);
            rows.push_back(std::move(row));
        }
        return rows;
    }
    for (const Setting& s : Pages()[page_].settings) {
        Row row;
        if (s.special != Special::None) {
            row.name = Say(s.name);
            row.about = Say(s.note);
            row.value = Say({L"Open", L"Öffnen", L"Ouvrir"});
            row.changeable = false;
        } else if (const setup::SettingText* text = s.together ? TextOf("#Together", s.together) : TextOf(s.keys[0].section, s.keys[0].key)) {
            Explain(row, *text);
            const auto value = [&](const SettingKey& k) { return Chosen(*text, setup::IniValue(entries_, k.section, k.key, "1")); };
            const std::string first = value(s.keys[0]);
            row.value = valueName(*text, s.keys[0].section, first);
            row.now = state(*text, first);
            if (std::any_of(s.keys.begin(), s.keys.end(), [&](const SettingKey& k) { return value(k) != first; })) {
                row.value = Say({L"Mixed", L"Gemischt", L"Mixte"});
                row.now = State::Neither;
            }
            if (s.keys.size() == 1) AddChoices(row, *text, s.keys[0].section, s.keys[0].key, setup::IniValue(entries_, s.keys[0].section, s.keys[0].key, "1"));
            else row.id = Say({L"%1 settings together. Each on its own: Mod, All settings.", L"%1 Einstellungen zusammen. Einzeln: Mod, Alle Einstellungen.", L"%1 réglages ensemble. Un par un : Mod, Tous les réglages."}, std::to_wstring(s.keys.size()));
        }
        row.pictures = s.pair;
        rows.push_back(std::move(row));
    }
    return rows;
}

void Ui::Change(int row, int direction) {
    // From the present value to the next; a value of the player's own or mixed ones go to the first choice.
    const auto turn = [&](const std::vector<SettingKey>& keys, const setup::SettingText* text) {
        if (!text) return;
        const auto value = [&](const SettingKey& k) { return Chosen(*text, setup::IniValue(entries_, k.section, k.key, "1")); };
        const std::string first = value(keys[0]);
        const auto choices = ChoicesOf(*text, keys[0].section, first);
        if (choices.empty()) return;
        const bool same = std::all_of(keys.begin(), keys.end(), [&](const SettingKey& k) { return value(k) == first; });
        const int count = static_cast<int>(choices.size());
        int next = 0;
        for (int c = 0; same && c < count; ++c) {
            if (first == choices[c].value) next = (c + direction + count) % count;
        }
        SetValue(keys, choices[next].value);
    };
    if (screen_ == Screen::All) {
        if (row < 0 || row >= static_cast<int>(lines_.size())) return;
        const Line line = lines_[row];
        if (line.entry < 0) {
            const bool open = open_.contains(line.group);
            if (open) open_.erase(line.group);
            else open_.insert(line.group);
            BuildLines();
            return;
        }
        const setup::IniEntry e = entries_[line.entry];
        turn({{e.section.c_str(), e.key.c_str()}}, TextOf(e.section, e.key));
        return;
    }
    const Setting* s = SettingAt(page_, row);
    if (!s) return;
    if (s->special == Special::AllSettings) Go(Screen::All);
    else if (s->special == Special::ChooseFolder) ChooseFolder();
    else turn(s->keys, s->together ? TextOf("#Together", s->together) : TextOf(s->keys[0].section, s->keys[0].key));
}

int Ui::Count() const {
    switch (screen_) {
    case Screen::Home: return static_cast<int>(menu_.size());
    case Screen::Message: return static_cast<int>(messageItems_.size());
    case Screen::Settings: return static_cast<int>(Pages()[page_].settings.size());
    case Screen::All: return static_cast<int>(lines_.size());
    default: return 0;
    }
}

int Ui::VisibleRows() const { return std::min(static_cast<int>(kRowsHeight / RowHeight()), Count()); }

void Ui::KeepVisible() {
    if (screen_ != Screen::All && screen_ != Screen::Settings) return;
    first_ = std::clamp(first_, focus_ - VisibleRows() + 1, focus_);
    first_ = std::clamp(first_, 0, std::max(0, Count() - VisibleRows()));
}

void Ui::OnKey(Key key, Device device) {
    device_ = device;
    const int languages = static_cast<int>(Languages().size());
    if (languageOpen_) {
        if (key == Key::Up) languageFocus_ = (languageFocus_ + languages - 1) % languages;
        if (key == Key::Down) languageFocus_ = (languageFocus_ + 1) % languages;
        if (key == Key::Ok) PickLanguage(languageFocus_);
        if (key == Key::Back || key == Key::Language) {
            languageOpen_ = false;
            Moved();
        }
        return;
    }
    if (key == Key::Language) {
        languageOpen_ = screen_ != Screen::Message;  // a message is written in one language
        languageFocus_ = static_cast<int>(CurrentLanguage());
        Moved();
        return;
    }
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
        if (key == Key::Up) Scroll(1);
        if (key == Key::Down) Scroll(-1);
        if (key == Key::PreviousPage) Scroll(6);
        if (key == Key::NextPage) Scroll(-6);
        if (key == Key::Ok) Go(Screen::Home);
        return;
    }
    const int count = Count();
    if (count == 0) return;
    focus_ = std::clamp(focus_, 0, count - 1);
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
            TurnPage((page_ + step + pages) % pages);
        } else if (screen_ == Screen::All) {
            focus_ = std::clamp(focus_ + step * VisibleRows(), 0, count - 1);
        }
        break;
    }
    default: break;
    }
    KeepVisible();
}

void Ui::OnMouseMove(float x, float y, Device device) {
    device_ = device;
    for (const Hot& h : hot_) {
        if (h.part == 5 && h.rect.Has(x, y)) languageFocus_ = h.index;
        if (languageOpen_) continue;
        if (h.part >= -1 && h.part <= 1 && h.rect.Has(x, y)) focus_ = h.index;
    }
}

void Ui::OnClick(float x, float y, Device device, unsigned long time) {
    device_ = device;
    // Made before the change, while the program was busy, counts as well; the clock starts again after 49 days.
    if (moved_ && (time - *moved_ < GetDoubleClickTime() || *moved_ - time < 60000)) return;
    // The arrows lie on top of their row and are listed after it.
    for (auto h = hot_.rbegin(); h != hot_.rend(); ++h) {
        if (!h->rect.Has(x, y)) continue;
        const Hot hit = *h;
        if (hit.part == 5) {
            PickLanguage(hit.index);
        } else if (languageOpen_ || hit.part == 4) {
            OnKey(Key::Language, device_);
        } else if (hit.part == 3) {
            OnKey(Key::Back, device_);
        } else if (hit.part == 2) {
            TurnPage(hit.index);
        } else {
            focus_ = hit.index;
            if (screen_ == Screen::Home || screen_ == Screen::Message) OnKey(Key::Ok, device_);
            else Change(hit.index, hit.part < 0 ? -1 : 1);
        }
        KeepVisible();
        return;
    }
    if (std::exchange(languageOpen_, false)) Moved();
}

void Ui::OnWheel(float lines, Device device) {
    device_ = device;
    // Valve's layout turns L1 into the wheel downwards and R1 into the wheel upwards.
    if (device == Device::Gamepad && screen_ == Screen::Settings) OnKey(lines > 0 ? Key::NextPage : Key::PreviousPage, device);
    else Scroll(lines);
}

void Ui::Scroll(float lines) {
    if (screen_ == Screen::Credits) {
        scroll_ = std::clamp(scroll_ - lines * 48, 0.0f, std::max(0.0f, creditsHeight_ - (kPanelRect.h - 40)));
    } else if (screen_ == Screen::All) {
        wheel_ += lines * 3;  // a fine wheel and a touchpad send small parts of a line
        const int rows = static_cast<int>(wheel_);
        wheel_ -= static_cast<float>(rows);
        first_ = std::clamp(first_ - rows, 0, std::max(0, Count() - VisibleRows()));
        focus_ = std::clamp(focus_, first_, first_ + VisibleRows() - 1);
    }
}

void Ui::Show(const std::string& page) {
    if (page.starts_with("settings")) {
        Go(Screen::Settings);
        if (page.size() > 8) page_ = std::clamp(page[8] - '1', 0, static_cast<int>(Pages().size()) - 1);
        if (page.size() > 10) focus_ = std::clamp(page[10] - '1', 0, Count() - 1);  // settings<n>:<line>
    } else if (page == "update") {  // as soon as GitHub has answered
        releaseWanted_ = true;
    } else if (page == "all") {
        Go(Screen::All);
    } else if (page.starts_with("all-open")) {  // all-open:<line>
        for (int g = 0; g < static_cast<int>(std::size(kGroups)); ++g) open_.insert(g);
        Go(Screen::All);
        BuildLines();
        focus_ = page.size() > 9 ? std::clamp(std::atoi(page.c_str() + 9), 0, Count() - 1) : 1;
        KeepVisible();
    } else if (page == "language") {
        languageOpen_ = true;
        languageFocus_ = static_cast<int>(CurrentLanguage());
    } else if (page == "running") {
        gameRuns_ = true;
    } else if (page == "credits") {
        Go(Screen::Credits);
    } else if (page == "remove") {
        Do(Act::Remove);
    } else if (page == "installed") {
        TellResult({}, false);
    } else if (page == "failed") {
        TellResult({Outcome::PackageBroken, L"RivellonRenewed.asi"}, false);
    } else if (page == "blocked") {
        setup::Result result{Outcome::CannotWrite, L"RivellonRenewed.exe"};
        result.reason = setup::Reason::InUse;
        TellResult(result, false, Act::Install);
    } else if (page == "unreadable") {
        TellResult({Outcome::IniUnreadable, L"RivellonRenewed.ini"}, false, Act::Install);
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
        const Act act = items[i].act;
        const bool blocked = gameRuns_ && screen_ == Screen::Home && (act == Act::Play || act == Act::Install || act == Act::Remove);
        const float width = c.Metal(31, Upper(items[i].name), Canvas::kWidth / 2, y, blocked ? kDim : i == focus_ ? kMetalOn : kMetal);
        hot_.push_back({{Canvas::kWidth / 2 - width / 2 - 24, y - 12, width + 48, step}, i, 0});
    }
}

// RIVELLON / RENEWED in moonlight that falls through the trees, between two golden lines.
void Ui::DrawTitle(Canvas& c) {
    const float x = Canvas::kWidth / 2;
    c.Glow(x + 90, 60, 620, 260, {150, 178, 235}, 0.6f);
    c.Rays(x + 130, -60, 560, {214, 224, 246}, 0.34f, 1.7f);
    constexpr float kFrom = 176, kLength = 244, kY = 190;
    constexpr int kParts = 40;  // each a little fainter than the one before
    for (const float side : {-1.0f, 1.0f}) {
        for (int i = 0; i < kParts; ++i) {
            const float at = kFrom + kLength * i / kParts, w = kLength / kParts;
            const auto alpha = static_cast<std::uint8_t>(210 * (kParts - i) / kParts);
            c.Fill({side > 0 ? x + at : x - at - w, kY, w + 0.5f, 2}, {kGold.r, kGold.g, kGold.b, alpha});
        }
        c.Text(FaceId::Text, 12, L"\u25C6", x + side * kFrom, kY - 5, kGold, Align::Center);
    }
    c.Metal(66, L"RIVELLON", x, 78, kMetal);
    c.Metal(38, L"RENEWED", x, 172, kMetal);
}

void Ui::DrawHome(Canvas& c) {
    DrawMenu(c, menu_.size() > 6 ? 296.0f : 316.0f);
    // As far from the left and from below as the hints and the language are from below and above.
    constexpr float kLeft = 30, kStep = 26;
    float y = 733;
    if (gameRuns_) c.Text(FaceId::Label, 14, Say({L"Divine Divinity is running.", L"Divine Divinity läuft gerade.", L"Divine Divinity est en cours d’exécution."}), kLeft, y - kStep, kOn);
    const auto line = [&](const std::wstring& text) {
        c.Text(FaceId::Label, 14, text, kLeft, y, kSoft);
        y += kStep;
    };
    if (game_.empty()) {
        line(Say({L"Divine Divinity was not found.", L"Divine Divinity wurde nicht gefunden.", L"Divine Divinity est introuvable."}));
        line(Say({L"Choose the folder with div.exe.", L"Wähle den Ordner mit der Datei div.exe.", L"Choisissez le dossier qui contient div.exe."}));
        return;
    }
    const std::wstring version = status_.version.empty() ? L"" : L" v" + Wide(status_.version);
    line(status_.installed ? Say({L"Mod%1 installed", L"Mod%1 installiert", L"Mod%1 installé"}, version) : std::wstring(Say({L"Mod not installed", L"Mod nicht installiert", L"Mod non installé"})));
    std::wstring where = game_.native();
    while (where.size() > 8 && c.TextWidth(FaceId::Text, 11, where) > 560) where = L"…" + where.substr(std::min<std::size_t>(where.size(), 6));
    c.Text(FaceId::Text, 11, where, kLeft, y, kSoft);
}

void Ui::DrawRows(Canvas& c) {
    const bool all = screen_ == Screen::All;
    c.Metal(34, Upper(Say(all ? Words{L"All settings", L"Alle Einstellungen", L"Tous les réglages"} : Words{L"Settings", L"Einstellungen", L"Réglages"})), Canvas::kWidth / 2, 40, kMetal);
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
    c.Fill({kDetail.x - 22, kRowsTop + 4, 1, kRowsHeight - 8}, {0x8A, 0x81, 0x54, 90});
    const std::vector<Row> rows = Rows();
    const float height = RowHeight(), size = all ? 16.0f : 18.0f;
    for (int i = first_; i < std::min(first_ + VisibleRows(), static_cast<int>(rows.size())); ++i) {
        const Row& row = rows[i];
        const float y = kRowsTop + (i - first_) * height;
        const bool on = i == focus_;
        const Rect line{kRowsLeft - 14, y, kRowsRight - kRowsLeft + 26, height - 2};
        if (on) c.Fill(line, {0xFF, 0xD8, 0x50, 34});
        c.Fill({line.x, y + height - 2, line.w, 1}, {0x8A, 0x81, 0x54, 70});
        hot_.push_back({line, i, 0});
        const float ty = y + (height - size) / 2 - 1;
        const Color plain = row.header ? kGold : kWhite;
        float left = kRowsLeft;
        if (row.header) c.Text(FaceId::Text, 11, row.open ? L"\u25BC" : L"\u25B6", left, ty + 3, on ? kOn : kGold);
        if (all) left += 26;
        float right = kRowsRight;
        if (row.changeable) {
            c.Text(FaceId::Text, 13, L"\u25B6", right, ty + 2, on ? kOn : kSoft, Align::Right);
            hot_.push_back({{right - 26, y, 38, height}, i, 1});
            right -= 30;
        }
        const float w = c.Text(FaceId::Label, row.header ? 14.0f : size, row.value, right, ty + (row.header ? 1 : 0), on ? kOn : row.header ? kSoft : kWhite, Align::Right);
        if (row.changeable) {
            c.Text(FaceId::Text, 13, L"\u25C0", right - w - 14, ty + 2, on ? kOn : kSoft, Align::Right);
            hot_.push_back({{right - w - 48, y, 40, height}, i, -1});
        }
        std::wstring name = row.name;
        float small = size;  // a long name is drawn smaller before it is cut
        const auto wide = [&] { return left + c.TextWidth(FaceId::Label, small, name) > right - w - 30; };
        while (small > size * 0.75f && wide()) small -= 0.5f;
        while (name.size() > 6 && wide()) name = name.substr(0, name.size() - 2) + L"…";
        c.Text(FaceId::Label, small, name, left, ty + (size - small) / 2, on ? kOn : plain);
    }
    if (static_cast<int>(rows.size()) > VisibleRows()) {
        const float h = height * VisibleRows(), part = h * VisibleRows() / rows.size();
        const float at = (h - part) * first_ / (rows.size() - VisibleRows());
        c.Fill({kDetail.x - 24, kRowsTop + at, 4, part}, kLine);
    }
    if (focus_ < static_cast<int>(rows.size())) DrawDetail(c, rows[focus_]);
}

// What the chosen row does: the original and the game with the mod, each in its own box, with pictures
// where there are some; the golden box is what the setting gives at the moment.
void Ui::DrawDetail(Canvas& c, const Row& row) {
    constexpr float kText = 13, kStep = 21, kPad = 14;
    float y = kDetail.y + 4;
    for (const std::wstring& l : c.Wrap(FaceId::Label, 20, row.name, kDetail.w)) {
        c.Text(FaceId::Label, 20, l, kDetail.x, y, kGold);
        y += 30;
    }
    y += 10;
    const float bottom = kDetail.y + kDetail.h - 22;
    if (!row.id.empty()) {
        std::wstring id = row.id;
        while (id.size() > 8 && c.TextWidth(FaceId::Text, 9, id) > kDetail.w) id = id.substr(0, id.size() - 2) + L"…";
        c.Text(FaceId::Text, 9, id, kDetail.x, bottom + 10, kDim);
    }
    for (const std::wstring& l : c.Wrap(FaceId::Text, kText, row.about, kDetail.w)) {
        c.Text(FaceId::Text, kText, l, kDetail.x, y, kWhite);
        y += 24;
    }
    // What there is to choose from, below everything else that is said.
    const auto choices = [&] {
        float x = kDetail.x;
        y += 8;
        for (const std::wstring& name : row.choices) {
            const float w = c.TextWidth(FaceId::Label, 13, name) + 20;
            if (x > kDetail.x && x + w > kDetail.x + kDetail.w) {
                x = kDetail.x;
                y += 36;
            }
            if (y + 28 > bottom) return;
            const bool now = name == row.value;
            const Rect box{x, y, w, 28};
            c.Fill(box, now ? Color{0xFF, 0xD8, 0x50, 34} : Color{0, 0, 0, 60});
            c.Frame(box, 1, now ? kGold : kLine);
            c.Text(FaceId::Label, 13, name, x + 10, y + 8, now ? kOn : kSoft);
            x += w + 8;
        }
    };
    if (row.before.empty()) return choices();

    const std::vector<std::wstring> said[2] = {c.Wrap(FaceId::Text, kText, row.before, kDetail.w - 2 * kPad), c.Wrap(FaceId::Text, kText, row.after, kDetail.w - 2 * kPad)};
    const bool pictures = row.pictures != Pair::None && host_.picture;
    const float texts = (said[0].size() + said[1].size()) * kStep + 4 * kPad;
    const float height = std::min(172.0f, (bottom - y - 12 - texts) / 2);  // of a picture; leaves room for the name beside it
    const Words names[2] = {{L"Original", L"Original", L"Original"}, {L"With the mod", L"Mit der Mod", L"Avec le mod"}};
    for (int i = 0; i < 2; ++i) {
        const bool now = row.now == (i == 0 ? State::Original : State::Mod);
        const float text = said[i].size() * kStep + 2 * kPad - 6;
        const Rect box{kDetail.x, y, kDetail.w, text + (pictures ? height : 28)};
        c.Fill(box, now ? Color{0xFF, 0xD8, 0x50, 20} : Color{0, 0, 0, 60});
        const std::wstring name = Say(names[i]);
        const std::wstring active = Say({L"active now", L"jetzt aktiv", L"actif"});
        float line = y + kPad;
        if (pictures) {
            const int id = IDR_PAIRS + 2 * static_cast<int>(row.pictures) + i;
            auto it = pictures_.find(id);
            if (it == pictures_.end()) it = pictures_.emplace(id, host_.picture(id)).first;
            const Picture& picture = it->second;
            const float width = picture.height ? height * picture.width / picture.height : 0;
            c.Image(picture, {box.x, y, width, height});
            float size = 14;  // smaller beside a wide picture, both names alike
            while (size > 10 && std::max(c.TextWidth(FaceId::Label, size, Say(names[0])), c.TextWidth(FaceId::Label, size, Say(names[1]))) > box.w - width - 20) size -= 0.5f;
            c.Text(FaceId::Label, size, name, box.x + width + 12, line, now ? kOn : kSoft);
            if (now) c.Text(FaceId::Text, 10, active, box.x + width + 12, line + 24, kGold);
            line = y + height + kPad - 3;
        } else {
            c.Text(FaceId::Label, 15, name, box.x + kPad, line, now ? kOn : kSoft);
            if (now) c.Text(FaceId::Text, 10, active, box.x + box.w - kPad, line + 3, kGold, Align::Right);
            line += 30;
        }
        for (const std::wstring& l : said[i]) {
            c.Text(FaceId::Text, kText, l, box.x + kPad, line, now ? kWhite : kSoft);
            line += kStep;
        }
        c.Frame(box, now ? 2.0f : 1.0f, now ? kGold : kLine);
        y += box.h + 12;
    }
    if (!pictures) choices();
}

// The flag says which language it is even to somebody who cannot read its name.
void Ui::DrawFlag(Canvas& c, int language, float x, float y) {
    while (flags_.size() < Languages().size()) flags_.push_back(Flag(static_cast<Language>(flags_.size())));
    const Rect r{x, y, 27, 18};
    c.Image(flags_[static_cast<std::size_t>(language)], r);
    c.Frame(r, 1, {0, 0, 0, 150});
}

// The language at the top right, with its list when it is open.
void Ui::DrawLanguage(Canvas& c) {
    if (screen_ == Screen::Message) return;
    const float right = Canvas::kWidth - 44, y = 30;
    c.Text(FaceId::Text, 10, L"\u25BC", right, y + 3, languageOpen_ ? kOn : kSoft, Align::Right);
    const std::wstring name = Languages()[static_cast<std::size_t>(CurrentLanguage())].name;
    const float w = c.Text(FaceId::Label, 15, name, right - 20, y, languageOpen_ ? kOn : kWhite, Align::Right);
    float left = right - 20 - w - 37;
    DrawFlag(c, static_cast<int>(CurrentLanguage()), left, y - 2);
    left -= 12;
    left -= DrawButton(c, Button::Language, left, y + 7);
    hot_.push_back({{left - 8, y - 14, right - left + 20, 44}, 0, 4});
    if (!languageOpen_) return;
    constexpr float kHeight = 42;
    const Rect box{right - 210, y + 34, 222, kHeight * Languages().size() + 16};
    c.Fill(box, {6, 9, 15, 244});
    c.Frame(box, 1, kLine);
    for (int i = 0; i < static_cast<int>(Languages().size()); ++i) {
        const Rect row{box.x + 8, box.y + 8 + i * kHeight, box.w - 16, kHeight};
        if (i == languageFocus_) c.Fill(row, {0xFF, 0xD8, 0x50, 40});
        DrawFlag(c, i, row.x + 12, row.y + 12);
        c.Text(FaceId::Label, 16, Languages()[i].name, row.x + 52, row.y + 13, i == languageFocus_ ? kOn : kWhite);
        hot_.push_back({row, i, 5});
    }
}

void Ui::DrawCredits(Canvas& c) {
    c.Metal(34, Upper(Say({L"Credits", L"Credits", L"Remerciements"})), Canvas::kWidth / 2, 40, kMetal);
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

// A controller's buttons look like those of the Steam Deck (round, dark, light letters), keys like
// the caps of a keyboard.
float Ui::DrawButton(Canvas& c, Button button, float right, float middle) {
    constexpr Color kRim{0x9A, 0xA0, 0xA8}, kBody{0x20, 0x23, 0x29}, kSign{0xF4, 0xF2, 0xEC};
    if (device_ == Device::Keyboard) {
        const auto cap = [&](const std::wstring& name, float at) {
            const float w = std::max(28.0f, c.TextWidth(FaceId::Text, 11, name) + 16);
            c.Round({at - w, middle - 14, w, 28}, 5, {0x86, 0x80, 0x70});
            c.Round({at - w + 1, middle - 14, w - 2, 25}, 4, {0xE8, 0xE2, 0xD2});
            c.Text(FaceId::Text, 11, name, at - w / 2, middle - 7, {0x1B, 0x1B, 0x18}, Align::Center, false);
            return w;
        };
        std::wstring first, second;
        switch (button) {
        case Button::Ok: second = Say({L"Enter", L"Enter", L"Entrée"}); break;
        case Button::Back: second = Say({L"Esc", L"Esc", L"Échap"}); break;
        case Button::Language: second = L"L"; break;
        case Button::Pages:
            first = Say({L"Page Up", L"Bild auf", L"Page préc."});
            second = Say({L"Page Down", L"Bild ab", L"Page suiv."});
            break;
        case Button::LeftRight: first = L"\u25C0", second = L"\u25B6"; break;
        case Button::UpDown: first = L"\u25B2", second = L"\u25BC"; break;
        }
        const float w = cap(second, right);
        return first.empty() ? w : w + 4 + cap(first, right - w - 4);
    }
    if (button == Button::Pages) {
        float at = right;
        for (const wchar_t* name : {L"R1", L"L1"}) {
            c.Round({at - 38, middle - 12, 38, 24}, 9, kRim);
            c.Round({at - 36.5f, middle - 10.5f, 35, 21}, 7.5f, kBody);
            c.Text(FaceId::Text, 11, name, at - 19, middle - 5.5f, kSign, Align::Center, false);
            at -= 42;
        }
        return 80;
    }
    if (button == Button::LeftRight || button == Button::UpDown) {
        // The directional pad, the two directions that count lit up.
        const float x = right - 15;
        for (const bool rim : {true, false}) {
            const float arm = rim ? 15 : 13.5f, half = rim ? 6 : 4.5f;
            c.Round({x - arm, middle - half, 2 * arm, 2 * half}, 2.5f, rim ? kRim : kBody);
            if (rim) c.Round({x - half, middle - arm, 2 * half, 2 * arm}, 2.5f, kRim);
            else c.Round({x - half, middle - arm, 2 * half, 2 * arm}, 2.5f, kBody);
        }
        for (const float side : {-1.0f, 1.0f}) {
            const float at = side * 8.5f;
            if (button == Button::LeftRight) c.Round({x + at - 3.5f, middle - 2.5f, 7, 5}, 1.5f, kSign);
            else c.Round({x - 2.5f, middle + at - 3.5f, 5, 7}, 1.5f, kSign);
        }
        return 30;
    }
    c.Round({right - 30, middle - 15, 30, 30}, 15, kRim);
    c.Round({right - 28.5f, middle - 13.5f, 27, 27}, 13.5f, kBody);
    c.Text(FaceId::Text, 12, button == Button::Ok ? L"A" : button == Button::Back ? L"B" : L"Y", right - 15, middle - 6, kSign, Align::Center, false);
    return 30;
}

void Ui::DrawHints(Canvas& c) {
    struct Hint {
        Button button;
        std::wstring text;
        int part = 0;
    };
    std::vector<Hint> hints;
    const std::wstring back = Say(screen_ == Screen::Home ? Words{L"Quit", L"Beenden", L"Quitter"} : Words{L"Back", L"Zurück", L"Retour"});
    if (screen_ == Screen::Message && messageItems_.empty()) return;
    if (screen_ == Screen::Settings) hints.push_back({Button::Pages, Say({L"Page", L"Seite", L"Page"})});
    if (screen_ == Screen::Settings || screen_ == Screen::All) hints.push_back({Button::LeftRight, Say({L"Change", L"Ändern", L"Modifier"})});
    else if (screen_ == Screen::Credits) hints.push_back({Button::UpDown, Say({L"Scroll", L"Blättern", L"Défiler"})});
    else hints.push_back({Button::Ok, Say({L"Select", L"Wählen", L"Choisir"})});
    hints.push_back({Button::Back, back, 3});
    float x = Canvas::kWidth - 44;
    for (auto h = hints.rbegin(); h != hints.rend(); ++h) {
        const float right = x;
        x -= c.Text(FaceId::Label, 14, h->text, x, 748, kWhite, Align::Right) + 10;
        const float w = DrawButton(c, h->button, x, 755);
        if (h->part) hot_.push_back({{x - w - 6, 734, right - x + w + 12, 42}, 0, h->part});
        x -= w + 26;
    }
}

void Ui::Draw(Canvas& c) {
    hot_.clear();
    c.Kept(screen_ == Screen::Home ? 0 : 1, [&] {
        if (background_.px.empty()) c.Fill({-4000, -4000, 9000, 9000}, {10, 14, 22});
        else c.Background(background_, screen_ == Screen::Home ? 0.0f : 0.35f);
        if (screen_ == Screen::Home) DrawTitle(c);
    });
    switch (screen_) {
    case Screen::Home: DrawHome(c); break;
    case Screen::Settings:
    case Screen::All: DrawRows(c); break;
    case Screen::Credits: DrawCredits(c); break;
    case Screen::Message: DrawMessage(c); break;
    }
    if (gameRuns_ && (screen_ == Screen::Settings || screen_ == Screen::All)) {
        c.Text(FaceId::Label, 14, Say({L"The game is running. Changes apply at its next start.", L"Das Spiel läuft. Änderungen gelten ab dem nächsten Start.", L"Le jeu est en cours d’exécution. Les changements prendront effet au prochain lancement."}), 44, 748, kOn);
    }
    DrawHints(c);
    DrawLanguage(c);
}

}  // namespace ddmod::launcher
