#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "launcher/canvas.h"
#include "launcher/texts.h"
#include "setup/inifile.h"
#include "setup/setup.h"

namespace ddmod::launcher {

enum class Key { Up, Down, Left, Right, Ok, Back, PreviousPage, NextPage };
enum class Device { Keyboard, Gamepad };

// What the pages need from the window around them.
struct Host {
    std::function<std::filesystem::path()> pickFolder;  // empty = cancelled
    std::function<void(const std::wstring&)> openUrl;
    std::function<void()> quit;
    std::function<void()> checkForUpdate;
};

// The pages of RivellonRenewed.exe: state, input and drawing, without a window of their own.
class Ui {
public:
    Ui(Host host, std::filesystem::path program, std::filesystem::path game, bool wine);

    void SetBackground(Picture picture) { background_ = std::move(picture); }
    void OnKey(Key key, Device device);
    void OnMouseMove(float x, float y);
    void OnClick(float x, float y);
    void OnWheel(float lines);
    void OnUpdateFound(const std::string& version);  // the newest release
    bool WantsUpdateCheck() const;
    void Draw(Canvas& canvas);

    // For pictures of a page without input: "home", "settings<n>", "all", "credits", "remove".
    void Show(const std::string& page);

private:
    enum class Screen { Home, Settings, All, Credits, Message };
    enum class Act { Play, Install, Settings, Release, Remove, RemoveNow, Credits, Folder, Quit, Home };
    struct Item {
        Act act;
        std::wstring name;
    };
    struct Row {
        std::wstring name, value, note;
        bool changeable = true;
    };

    void Refresh();  // looks at the game folder again and builds the home menu
    void Go(Screen screen);
    void Do(Act act);
    void Tell(std::wstring title, std::wstring text, std::vector<Item> items);
    void TellResult(const setup::Result& result, bool removed);
    void ChooseFolder();
    void Change(int row, int direction);
    void SetValue(const std::vector<SettingKey>& keys, const std::string& value);  // one write for all
    std::vector<Row> Rows() const;
    int Count() const;
    int VisibleRows() const;
    void KeepVisible();

    void DrawMenu(Canvas& c, float top);
    void DrawHome(Canvas& c);
    void DrawRows(Canvas& c);
    void DrawCredits(Canvas& c);
    void DrawMessage(Canvas& c);
    void DrawHints(Canvas& c);
    void Panel(Canvas& c, const Rect& r);

    Host host_;
    std::filesystem::path program_, package_, game_;
    bool wine_ = false;
    Picture background_;
    setup::Status status_;
    bool packageDiffers_ = false;  // the download next to this program is not what is installed
    std::string ini_;              // text of the game folder's RivellonRenewed.ini
    std::vector<setup::IniEntry> entries_;
    std::string release_;  // a newer release than this program, else empty

    Screen screen_ = Screen::Home;
    std::vector<Item> menu_, messageItems_;
    std::wstring messageTitle_, messageText_;
    int focus_ = 0, page_ = 0, first_ = 0;
    float scroll_ = 0, creditsHeight_ = 0;
    Device device_ = Device::Keyboard;

    struct Hot {
        Rect rect;
        int index = 0;  // item, row or page
        int part = 0;   // 0 item or row, -1/+1 its arrows, 2 page name, 3 back
    };
    std::vector<Hot> hot_;
};

}  // namespace ddmod::launcher
