// RivellonRenewed.exe: installs and removes the mod and changes its settings, in the look of the
// game's main menu. The game does not need it to run.
//
//   RivellonRenewed.exe [--game <folder>] [--lang en|de|fr]
//   ... --shot <file.bmp> <page> <width> <height>    draws one page into a file, without a window
//                                                    (home, settings1-5, all, credits, remove, ...)
//   ... --deck                                     input and hints as on a Steam Deck
//   ... --update <process id>                      waits for the older program to end, then installs
//   ... --page <page>                              opens the window on that page

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <xinput.h>

#include "launcher/canvas.h"
#include "launcher/deckinput.h"
#include "launcher/resource.h"
#include "launcher/texts.h"
#include "launcher/ui.h"
#include "core/update.h"
#include "setup/setup.h"

namespace fs = std::filesystem;
using namespace ddmod;
using namespace ddmod::launcher;

namespace {

constexpr UINT kUpdateFound = WM_APP + 1, kDownloadProgress = WM_APP + 2, kDownloadEnd = WM_APP + 3;
constexpr UINT_PTR kPadTimer = 1, kGameTimer = 2;

std::span<const std::uint8_t> Resource(int id) {
    const HRSRC found = FindResourceW(nullptr, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));  // RT_RCDATA
    const HGLOBAL loaded = found ? LoadResource(nullptr, found) : nullptr;
    if (!loaded) return {};
    return {static_cast<const std::uint8_t*>(LockResource(loaded)), SizeofResource(nullptr, found)};
}

fs::path ProgramFile() {
    std::wstring path(32768, L'\0');
    path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
    return path;
}

// Controllers through XInput, loaded only if the system has it. Buttons and the left stick repeat
// while they are held, like keys.
class Gamepad {
public:
    Gamepad() {
        for (const wchar_t* name : {L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll"}) {
            if (const HMODULE dll = LoadLibraryExW(name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) {
                get_ = reinterpret_cast<Get>(reinterpret_cast<void*>(GetProcAddress(dll, "XInputGetState")));
                if (get_) break;
            }
        }
    }
    template <typename F>
    void Poll(bool active, F send) {
        if (!get_) return;
        const ULONGLONG now = GetTickCount64();
        XINPUT_STATE state{};
        if (!connected_ && now < nextSearch_) return;  // asking for absent controllers is slow
        connected_ = false;
        for (DWORD i = 0; i < XUSER_MAX_COUNT && !connected_; ++i) connected_ = get_(i, &state) == ERROR_SUCCESS;
        if (!connected_) {
            nextSearch_ = now + 3000;
            return;
        }
        const XINPUT_GAMEPAD& pad = state.Gamepad;
        const auto pressed = [&](WORD button) { return (pad.wButtons & button) != 0; };
        constexpr int kStick = 16000;
        const bool held[] = {pressed(XINPUT_GAMEPAD_DPAD_UP) || pad.sThumbLY > kStick, pressed(XINPUT_GAMEPAD_DPAD_DOWN) || pad.sThumbLY < -kStick,
                             pressed(XINPUT_GAMEPAD_DPAD_LEFT) || pad.sThumbLX < -kStick, pressed(XINPUT_GAMEPAD_DPAD_RIGHT) || pad.sThumbLX > kStick,
                             pressed(XINPUT_GAMEPAD_A), pressed(XINPUT_GAMEPAD_B), pressed(XINPUT_GAMEPAD_LEFT_SHOULDER), pressed(XINPUT_GAMEPAD_RIGHT_SHOULDER), pressed(XINPUT_GAMEPAD_Y)};
        constexpr Key kKeys[] = {Key::Up, Key::Down, Key::Left, Key::Right, Key::Ok, Key::Back, Key::PreviousPage, Key::NextPage, Key::Language};
        for (int i = 0; i < 9; ++i) {
            if (!held[i]) {
                next_[i] = 0;
            } else if (next_[i] == 0) {
                next_[i] = now + 400;
                if (active) send(kKeys[i]);
            } else if (i < 4 && now >= next_[i]) {
                next_[i] = now + 110;
                if (active) send(kKeys[i]);
            }
        }
    }

private:
    using Get = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
    Get get_ = nullptr;
    bool connected_ = false;
    ULONGLONG nextSearch_ = 0;
    ULONGLONG next_[9] = {};
};

bool OnDeck() {
    wchar_t value[2]{};
    return setup::OnWine() && GetEnvironmentVariableW(L"SteamDeck", value, 2) == 1 && value[0] == L'1';
}

// Proton shows the Linux side as drive Z:.
bool PluggedIntoDeck() {
    std::ifstream file(L"Z:\\proc\\bus\\input\\devices", std::ios::binary);
    return KeyboardOrMousePlugged(std::string(std::istreambuf_iterator<char>(file), {}));
}

struct Program {
    HWND window = nullptr;
    Canvas canvas;
    Ui* ui = nullptr;
    Gamepad pad;
    KeyReader keys{OnDeck()};
    DeckInput deck;
    // Trackpads let the pointer roll on after the finger is gone, so the mouse gets a longer memory.
    std::optional<bool> Own(unsigned milliseconds) const { return deck.Works() ? std::optional(deck.Used(milliseconds)) : std::nullopt; }
    Device Mouse() const { return keys.Mouse(Own(1500)); }
    static constexpr LPARAM kNowhere = -1;
    std::atomic<WPARAM> download = 0;  // number of the running download; another number stops it
    LPARAM pointer = kNowhere;  // where the mouse was last
    WINDOWPLACEMENT placement{sizeof(WINDOWPLACEMENT)};

    // With the buttons of a controller there is no pointer.
    void ShowPointer() const { SetCursor(ui->Shown() == Device::Gamepad ? nullptr : LoadCursorW(nullptr, IDC_ARROW)); }
    void Redraw() const {
        InvalidateRect(window, nullptr, FALSE);
        POINT at;
        if (window && GetCursorPos(&at) && WindowFromPoint(at) == window) ShowPointer();
    }
};
Program* g_program = nullptr;

fs::path PickFolder() {
    fs::path chosen;
    IFileOpenDialog* dialog = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) return chosen;
    dialog->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    dialog->SetTitle(Say({L"The folder of Divine Divinity (with div.exe)", L"Der Ordner von Divine Divinity (mit div.exe)", L"Le dossier de Divine Divinity (avec div.exe)"}));
    IShellItem* item = nullptr;
    if (SUCCEEDED(dialog->Show(g_program->window)) && SUCCEEDED(dialog->GetResult(&item))) {
        PWSTR path = nullptr;
        if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
            chosen = path;
            CoTaskMemFree(path);
        }
        item->Release();
    }
    dialog->Release();
    return chosen;
}

void ToggleFullScreen(Program& p) {
    const LONG style = GetWindowLongW(p.window, GWL_STYLE);
    if (style & WS_OVERLAPPEDWINDOW) {
        MONITORINFO monitor{sizeof(monitor)};
        GetWindowPlacement(p.window, &p.placement);
        GetMonitorInfoW(MonitorFromWindow(p.window, MONITOR_DEFAULTTONEAREST), &monitor);
        const RECT& r = monitor.rcMonitor;
        SetWindowLongW(p.window, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
        SetWindowPos(p.window, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_FRAMECHANGED);
    } else {
        SetWindowLongW(p.window, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(p.window, &p.placement);
        SetWindowPos(p.window, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    }
}

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM w, LPARAM l) {
    Program& p = *g_program;
    if (!p.ui || (p.window && window != p.window)) return DefWindowProcW(window, message, w, l);
    float x = 0, y = 0;
    switch (message) {
    case WM_PAINT: {
        PAINTSTRUCT paint;
        const HDC dc = BeginPaint(window, &paint);
        RECT r;
        GetClientRect(window, &r);
        if (r.right > 0 && r.bottom > 0) {
            p.canvas.Resize(r.right, r.bottom);
            p.ui->Draw(p.canvas);
            BITMAPINFO info{};
            info.bmiHeader = {sizeof(BITMAPINFOHEADER), r.right, -r.bottom, 1, 32, BI_RGB};
            SetDIBitsToDevice(dc, 0, 0, r.right, r.bottom, 0, 0, 0, r.bottom, p.canvas.Pixels(), &info, DIB_RGB_COLORS);
        }
        EndPaint(window, &paint);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_SIZE:
        p.Redraw();
        return 0;
    case WM_GETMINMAXINFO:
        reinterpret_cast<MINMAXINFO*>(l)->ptMinTrackSize = {720, 480};
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(l) != HTCLIENT) return DefWindowProcW(window, message, w, l);
        p.ShowPointer();
        return TRUE;
    case WM_MOUSEMOVE:
        // Windows sends this also when only the page below a resting pointer changed.
        if (l == p.pointer) return 0;
        if (std::exchange(p.pointer, l) == Program::kNowhere) return 0;
        p.canvas.ToLayout(GET_X_LPARAM(l), GET_Y_LPARAM(l), x, y);
        p.ui->OnMouseMove(x, y, p.Mouse());
        p.ShowPointer();
        p.Redraw();
        return 0;
    case WM_LBUTTONDOWN:
        p.canvas.ToLayout(GET_X_LPARAM(l), GET_Y_LPARAM(l), x, y);
        p.ui->OnClick(x, y, p.Mouse(), static_cast<unsigned long>(GetMessageTime()));
        p.Redraw();
        return 0;
    case WM_MOUSEWHEEL:
        p.ui->OnWheel(static_cast<float>(GET_WHEEL_DELTA_WPARAM(w)) / WHEEL_DELTA, p.Mouse());
        p.Redraw();
        return 0;
    case WM_KEYDOWN: {
        const bool repeated = (l & 1 << 30) != 0;
        if (w == VK_F11 && !repeated) ToggleFullScreen(p);
        if (const auto press = p.keys.Read(static_cast<unsigned>(w), repeated, p.Own(300))) {
            p.ui->OnKey(press->key, press->device);
            p.Redraw();
        }
        return 0;
    }
    // Alt alone is a button of the Deck; elsewhere it belongs to the system.
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP:
        if (w != VK_MENU || !p.keys.OnDeck()) return DefWindowProcW(window, message, w, l);
        if (message == WM_SYSKEYDOWN) SendMessageW(window, WM_KEYDOWN, w, l);
        return 0;
    case WM_TIMER:
        if (p.ui->Busy()) return 0;  // from Windows' own loop while the title bar is held
        if (w == kGameTimer) {
            if (p.keys.OnDeck()) p.keys.SetPlugged(PluggedIntoDeck());
            if (p.ui->LookForGame()) p.Redraw();
            p.ui->ClearDownloads();
            return 0;
        }
        p.pad.Poll(GetForegroundWindow() == window, [&](Key key) {
            p.ui->OnKey(key, Device::Gamepad);
            p.Redraw();
        });
        return 0;
    case kUpdateFound: {
        const std::unique_ptr<update::Release> newest(reinterpret_cast<update::Release*>(l));
        p.ui->OnUpdateFound(*newest);
        p.Redraw();
        return 0;
    }
    // w: which download; one that was stopped may still have messages on the way.
    case kDownloadProgress:
    case kDownloadEnd:
        if (w != p.download) return 0;
        if (message == kDownloadProgress) p.ui->OnDownloadProgress(static_cast<std::uint64_t>(l));
        else p.ui->OnDownloadEnd(l != 0);
        p.Redraw();
        return 0;
    case WM_CLOSE:
        if (p.ui->Busy()) return 0;
        return DefWindowProcW(window, message, w, l);
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(window, message, w, l);
    }
}

bool SaveBmp(const fs::path& file, const Canvas& c) {
    BITMAPINFOHEADER info{sizeof(BITMAPINFOHEADER), c.Width(), -c.Height(), 1, 32, BI_RGB};
    const DWORD bytes = static_cast<DWORD>(c.Width()) * c.Height() * 4;
    BITMAPFILEHEADER head{0x4D42, static_cast<DWORD>(sizeof(BITMAPFILEHEADER) + sizeof(info)) + bytes, 0, 0, sizeof(BITMAPFILEHEADER) + sizeof(info)};
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char*>(&head), sizeof(head));
    out.write(reinterpret_cast<const char*>(&info), sizeof(info));
    out.write(reinterpret_cast<const char*>(c.Pixels()), bytes);
    return out.good();
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    int count = 0;
    const PWSTR* list = CommandLineToArgvW(GetCommandLineW(), &count);
    const std::vector<std::wstring> args(list, list + count);
    const auto after = [&](const wchar_t* name, std::size_t n) {
        const auto it = std::find(args.begin(), args.end(), name);
        return static_cast<std::size_t>(args.end() - it) > n ? *(it + static_cast<std::ptrdiff_t>(n)) : std::wstring();
    };

    // Real pixels at every display scaling; older systems keep the scaled window.
    if (const HMODULE user = GetModuleHandleW(L"user32.dll")) {
        using Set = BOOL(WINAPI*)(HANDLE);
        if (const auto set = reinterpret_cast<Set>(reinterpret_cast<void*>(GetProcAddress(user, "SetProcessDpiAwarenessContext")))) {
            set(reinterpret_cast<HANDLE>(-4));  // per monitor, version 2
        }
    }
    const auto narrow = [](const std::wstring& s) {
        std::string out;
        for (const wchar_t c : s) out += static_cast<char>(c);
        return out;
    };

    SetFace(FaceId::Title, Resource(IDR_FACE_TITLE));
    SetFace(FaceId::Label, Resource(IDR_FACE_LABEL));
    SetFace(FaceId::Text, Resource(IDR_FACE_TEXT));
    const std::span<const std::uint8_t> texts = Resource(IDR_SETTINGS);
    SetSettingTexts(setup::ParseSettingTexts({reinterpret_cast<const char*>(texts.data()), texts.size()}));

    // The game: named on the command line, else around this program, else what the stores know.
    const fs::path program = ProgramFile();
    fs::path game = after(L"--game", 1);
    if (game.empty() && setup::IsGameFolder(program.parent_path())) game = program.parent_path();
    if (game.empty()) {
        const std::vector<setup::Game> games = setup::FindGames();
        if (!games.empty()) game = games.front().dir;
    }
    if (!setup::IsGameFolder(game)) game.clear();
    game.make_preferred();
    if (!game.has_filename() && game.has_relative_path()) game = game.parent_path();  // no backslash at the end

    // Never deleted: threads that wait for the network or the Deck's controls use it until the process ends.
    Program& state = *new Program;
    if (std::find(args.begin(), args.end(), L"--deck") != args.end()) state.keys = KeyReader(true);
    g_program = &state;
    Host host;
    host.pickFolder = &PickFolder;
    host.openUrl = [](const std::wstring& url) { ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL); };
    host.quit = [&] {
        if (state.window) DestroyWindow(state.window);
    };
    const bool wine = setup::OnWine();
    // The window goes on drawing meanwhile, but takes no input.
    host.work = [&](const std::function<void()>& task) {
        state.Redraw();  // the page that says what is going on
        std::thread worker(task);
        const HANDLE done = worker.native_handle();
        while (MsgWaitForMultipleObjects(1, &done, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 + 1) {
            MSG message;
            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
                const UINT m = message.message;
                if (m == WM_QUIT || (m >= WM_KEYFIRST && m <= WM_KEYLAST) || (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) || m == WM_TIMER) continue;
                DispatchMessageW(&message);
            }
        }
        worker.join();
    };
    host.picture = [](int id) { return DecodeJpeg(Resource(id)); };
    const auto goOn = [&](const fs::path& next, const std::wstring& arguments) {
        std::wstring command = L"\"" + next.native() + L"\" " + arguments;
        STARTUPINFOW startup{sizeof(startup)};
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(next.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, next.parent_path().c_str(), &startup, &process)) return false;
        AllowSetForegroundWindow(process.dwProcessId);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        return true;
    };
    host.goOnIn = [&](const fs::path& installed, const std::wstring& page) { return goOn(installed, L"--page " + page); };
    host.updateWith = [&](const fs::path& next, const fs::path& into) {
        std::wstring folder = into.native();
        if (folder.ends_with(L'\\')) folder += L'\\';  // else it would take the quotation mark behind it along
        return goOn(next, L"--game \"" + folder + L"\" --update " + std::to_wstring(GetCurrentProcessId()));
    };
    host.download = [&](const update::Release& release, const fs::path& file) {
        std::thread([&state, release, file, number = ++state.download] {
            ULONGLONG shown = 0;
            const std::string data = update::Download(release, [&](std::uint64_t bytes) {
                if (const ULONGLONG now = GetTickCount64(); now - shown >= 100) {
                    shown = now;
                    PostMessageW(state.window, kDownloadProgress, number, static_cast<LPARAM>(bytes));
                }
                return state.download == number;
            });
            const bool complete = !data.empty() && state.download == number && setup::WriteFile(file, data);
            PostMessageW(state.window, kDownloadEnd, number, complete);
        }).detach();
    };
    host.stopDownload = [&] { ++state.download; };
    // The one-file download carries the mod in itself, the zip has it beside the program.
    setup::Package package = setup::Package::FromBytes(Resource(IDR_PACKAGE));
    if (package.files.empty()) package = setup::Package(program.parent_path());
    Ui ui(host, program, std::move(package), game, wine, state.keys.Start());
    ui.ChooseLanguage(narrow(after(L"--lang", 1)), PRIMARYLANGID(GetUserDefaultUILanguage()));
    ui.SetBackground(DecodeJpeg(Resource(IDR_FOREST)));

    if (const std::wstring shot = after(L"--shot", 1); !shot.empty()) {
        const std::wstring page = after(L"--shot", 2);
        state.canvas.Resize(_wtoi(after(L"--shot", 3).c_str()), _wtoi(after(L"--shot", 4).c_str()));
        ui.Show(narrow(page));
        ui.Draw(state.canvas);
        return SaveBmp(shot, state.canvas) ? 0 : 1;
    }

    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))) return 1;
    state.ui = &ui;
    if (setup::OnWine() && state.keys.OnDeck()) {
        state.keys.SetPlugged(PluggedIntoDeck());
        state.deck.Start();
    }
    ui.LookForGame();
    if (const std::wstring page = after(L"--page", 1); !page.empty()) ui.Show(narrow(page));
    WNDCLASSEXW type{sizeof(type)};
    type.lpfnWndProc = &WindowProc;
    type.hInstance = instance;
    type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    type.lpszClassName = L"" DDMOD_FILE_STEM;
    const auto icon = [&](int width, int height) {
        return static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(IDI_PROGRAM), IMAGE_ICON, GetSystemMetrics(width), GetSystemMetrics(height), 0));
    };
    type.hIcon = icon(SM_CXICON, SM_CYICON);
    type.hIconSm = icon(SM_CXSMICON, SM_CYSMICON);
    RegisterClassExW(&type);

    // 1280x800, larger on large screens in steps of a quarter, never larger than the free space.
    POINT cursor{};
    GetCursorPos(&cursor);
    MONITORINFO monitor{sizeof(monitor)};
    GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTOPRIMARY), &monitor);
    const int freeW = monitor.rcWork.right - monitor.rcWork.left, freeH = monitor.rcWork.bottom - monitor.rcWork.top;
    float scale = std::floor(std::min(freeW / 1280.0f, freeH / 800.0f) * 0.8f * 4) / 4;
    scale = std::clamp(scale, 0.75f, 2.5f);
    RECT r{0, 0, static_cast<LONG>(1280 * scale), static_cast<LONG>(800 * scale)};
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    const int width = std::min<int>(r.right - r.left, freeW), height = std::min<int>(r.bottom - r.top, freeH);
    state.window = CreateWindowExW(0, type.lpszClassName, L"" DDMOD_NAME, WS_OVERLAPPEDWINDOW, monitor.rcWork.left + (freeW - width) / 2,
                                   monitor.rcWork.top + (freeH - height) / 2, width, height, nullptr, nullptr, instance, nullptr);
    if (!state.window) return 1;
    if (wine) ToggleFullScreen(state);  // a handheld's screen is no larger than the page
    ShowWindow(state.window, show);
    SetTimer(state.window, kPadTimer, 30, nullptr);
    SetTimer(state.window, kGameTimer, 2000, nullptr);
    if (ui.WantsUpdateCheck()) {
        std::thread([window = state.window] {
            auto newest = std::make_unique<update::Release>(update::NewestRelease());
            if (!newest->tag.empty() && PostMessageW(window, kUpdateFound, 0, reinterpret_cast<LPARAM>(newest.get()))) newest.release();
        }).detach();
    }
    // Downloaded by the program of the older version, which still runs in the game folder for a moment.
    if (const std::wstring older = after(L"--update", 1); !older.empty()) {
        if (const HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, wcstoul(older.c_str(), nullptr, 10))) {
            WaitForSingleObject(process, 10000);
            CloseHandle(process);
        }
        ui.InstallNow();
        state.Redraw();
    }
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return 0;
}
