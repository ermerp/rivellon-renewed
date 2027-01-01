#pragma once

#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "launcher/canvas.h"
#include "launcher/keys.h"
#include "launcher/texts.h"
#include "core/update.h"
#include "setup/inifile.h"
#include "setup/setup.h"

namespace ddmod::launcher {

// What the pages need from the window around them.
struct Host {
    std::function<std::filesystem::path()> pickFolder;  // empty = cancelled
    std::function<void(const std::wstring&)> openUrl;
    std::function<void()> quit;
    // Something that takes seconds: runs on a thread of its own, returns when it is done.
    std::function<void(const std::function<void()>&)> work;
    std::function<Picture(int)> picture;  // a before/after picture by its resource number
    // Goes on in the installed program on that page, after which this one quits; false if that failed.
    std::function<bool(const std::filesystem::path&, const std::wstring& page)> goOnIn;
    // Fetches the program of a release in the background, reported by OnDownload; and stops that.
    std::function<void(const update::Release&, const std::filesystem::path& file)> download;
    std::function<void()> stopDownload;
    // Leaves the rest to the program just downloaded: it installs itself into this game folder.
    std::function<bool(const std::filesystem::path& program, const std::filesystem::path& game)> updateWith;
};

// The pages of RivellonRenewed.exe: state, input and drawing, without a window of their own.
class Ui {
public:
    // `package`: what Install puts into the game folder.
    Ui(Host host, std::filesystem::path program, setup::Package package, std::filesystem::path game, bool wine, Device device);
    // The language by its code; else the one in the INI, else that of the system.
    void ChooseLanguage(const std::string& code, int system);

    void SetBackground(Picture picture) { background_ = std::move(picture); }
    void OnKey(Key key, Device device);
    void OnMouseMove(float x, float y, Device device);
    // `time`: when the click was made (GetMessageTime). Right after the page changed it does nothing: it is the
    // second half of a double click, and something else lies under the pointer now.
    void OnClick(float x, float y, Device device, unsigned long time);
    void OnWheel(float lines, Device device);
    void OnUpdateFound(const update::Release& newest);
    void OnDownloadProgress(std::uint64_t bytes);
    void OnDownloadEnd(bool complete);
    void InstallNow() { Do(Act::Install); }
    // Where a new version is put before it installs itself; false if that is this program or it stays.
    bool ClearDownloads() const;
    bool WantsUpdateCheck() const;
    Device Shown() const { return device_; }  // whose buttons the hints show
    bool Busy() const { return busy_; }
    bool LookForGame();  // whether the game runs now; true if that changed
    void Draw(Canvas& canvas);

    // For pictures of a page without input: "home", "settings<n>:<line>", "all", "all-open:<line>", "credits", "remove", "language".
    void Show(const std::string& page);

private:
    enum class Screen { Home, Settings, All, Credits, Message };
    enum class Act { Play, Install, Settings, InstallAnyway, Release, Update, ReleasePage, Remove, RemoveNow, Credits, Folder, Quit, Home };
    struct Item {
        Act act;
        std::wstring name;
    };
    enum class State { Neither, Original, Mod };
    struct Row {
        std::wstring name, value;
        std::wstring before, after, about;  // what the detail panel says
        std::wstring id;                    // the line of the INI
        std::vector<std::wstring> choices;  // if there are more than two
        bool changeable = true;
        Pair pictures = Pair::None;
        State now = State::Neither;
        bool header = false, open = false;
    };
    // A line of the list of all settings: a section (entry < 0) or one of its keys.
    struct Line {
        int group = 0, entry = -1;
    };

    void Refresh();  // looks at the game folder again and builds the home menu
    void Go(Screen screen);
    void Moved();  // something else lies under the pointer from now on
    void TurnPage(int page);
    void Do(Act act);
    void Tell(std::wstring title, std::wstring text, std::vector<Item> items);
    void TellResult(const setup::Result& result, bool removed, std::optional<Act> again = {});  // `again`: what "Try again" does
    void ChooseFolder();
    std::filesystem::path DownloadFile() const;
    bool Work(const std::function<void()>& task);  // false if it threw
    bool CopySaves();  // before an installation; false if that failed and the player has to decide
    void Install(Act from);
    void Uninstall();
    std::wstring Progress(std::uint64_t bytes) const;
    void Change(int row, int direction);
    void SetValue(const std::vector<SettingKey>& keys, const std::string& value);  // one write for all
    std::vector<Row> Rows() const;
    static void Explain(Row& row, const setup::SettingText& text);
    void AddChoices(Row& row, const setup::SettingText& text, const std::string& section, const std::string& key, const std::string& value) const;
    int Count() const;
    int VisibleRows() const;
    float RowHeight() const { return screen_ == Screen::All ? 43.0f : 58.0f; }
    void KeepVisible();
    void BuildLines();
    void PickLanguage(int index);

    void DrawMenu(Canvas& c, float top);
    void DrawHome(Canvas& c);
    void DrawTitle(Canvas& c);
    void DrawDetail(Canvas& c, const Row& row);
    void DrawLanguage(Canvas& c);
    void DrawFlag(Canvas& c, int language, float x, float y);
    void DrawRows(Canvas& c);
    void DrawCredits(Canvas& c);
    void DrawMessage(Canvas& c);
    void DrawHints(Canvas& c);
    enum class Button { Ok, Back, Language, Pages, LeftRight, UpDown };
    float DrawButton(Canvas& c, Button button, float right, float middle);  // returns the width
    void Scroll(float lines);
    void Panel(Canvas& c, const Rect& r);

    Host host_;
    std::filesystem::path program_, game_;
    setup::Package package_;
    bool wine_ = false;
    Picture background_;
    setup::Status status_;
    bool packageDiffers_ = false;  // the download next to this program is not what is installed
    std::string ini_;              // text of the game folder's RivellonRenewed.ini
    std::vector<setup::IniEntry> entries_, defaults_;
    std::vector<Line> lines_;
    std::set<int> open_;  // sections unfolded in the list of all settings
    std::map<int, Picture> pictures_;
    std::vector<Picture> flags_;  // of Languages()
    bool gameRuns_ = false;
    std::string languageChoice_;  // what the player chose here, for the INI of a new installation
    bool languageOpen_ = false;
    int languageFocus_ = 0;
    bool releaseWanted_ = false;  // opened for the new version: its page comes up by itself
    update::Release release_;  // a newer release than this program, else empty
    bool downloading_ = false, busy_ = false;

    Screen screen_ = Screen::Home;
    std::vector<Item> menu_, messageItems_;
    std::wstring messageTitle_, messageText_;
    int focus_ = 0, page_ = 0, first_ = 0;
    float scroll_ = 0, creditsHeight_ = 0;
    float wheel_ = 0;  // what fine steps of a wheel have added up to, less than a row
    std::optional<unsigned long> moved_;  // when Moved was called
    Device device_ = Device::Keyboard;

    struct Hot {
        Rect rect;
        int index = 0;  // item, row or page
        int part = 0;   // 0 item or row, -1/+1 its arrows, 2 page name, 3 back, 4 language, 5 its choices
    };
    std::vector<Hot> hot_;
};

}  // namespace ddmod::launcher
