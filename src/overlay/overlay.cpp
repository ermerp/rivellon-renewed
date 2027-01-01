#include "overlay/overlay.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <format>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <windows.h>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/paths.h"
#include "fonts/fontchain.h"
#include "game/window.h"
#include "overlay/backend.h"
#include "overlay/banner.h"
#include "overlay/glyphs.h"
#include "text/ttface.h"

namespace ddmod::overlay {
namespace {

using EndFrameFn = int(__cdecl*)();

// Where the banner's first pen position and its baseline lie (top left, beside the game's 4:3
// picture on a 16:9 screen; the game draws its fonts at fixed pixel sizes, so does the banner).
constexpr int kBannerX = 18;
constexpr int kBannerBaseline = 38;
// Top of the start notice, just below the banner; it stays there when the banner goes.
constexpr int kStartNoticeTop = 56;
constexpr int kStartNoticePad = 6;

struct Settings {
    StatusMode status = StatusMode::Banner;
    int bannerSeconds = 5;
    bool gameLook = true;  // [Overlay] BannerLook=game (else plain)
    std::filesystem::path fontFile;  // from the font chain ([Fonts] Chain); empty = none available
    int fontSize = 0;  // 0 = from the frame height
};

// An image as DrawColorMask takes it.
struct Picture {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> mask;
    std::vector<Rgb> colors;
};

struct State {
    Settings settings;
    std::unique_ptr<Backend> backend;
    std::unique_ptr<GlyphCache> glyphs;
    int glyphsForHeight = 0;
    std::wstring status;
    // The banner in the game's look, rendered on first use (empty if that failed).
    bool bannerTried = false;
    BannerImage banner;
    Picture bannerPicture;
    // The lines below it in the same look, rendered on first use (empty if that failed).
    std::map<std::wstring, Picture> noticeLines;
    LARGE_INTEGER frequency{};
    LARGE_INTEGER firstFrame{};
    LARGE_INTEGER bannerStart{};  // the banner time counts from the first frame outside a movie
    StartNoticeClock startNoticeClock;
    // FPS, measured over half-second windows.
    LARGE_INTEGER windowStart{};
    int framesInWindow = 0;
    int fps = 0;
};

State g_state;
EndFrameFn g_originalEndFrame = nullptr;
// Written by the hotkey handler, read at the end of each frame.
std::atomic<bool> g_showFps{false};
std::atomic<bool> g_moviePlaying{false};
std::atomic<const int*> g_movieFlag{nullptr};
// ShowNotice: text and the tick count when it disappears.
std::mutex g_noticeMutex;
std::wstring g_notice;
ULONGLONG g_noticeUntil = 0;
// ShowStartNotice.
struct StartNotice {
    std::vector<std::wstring> lines;
    int seconds = 0;
    bool important = false;
};
StartNotice g_startNotice;
// ShowUntilClick, under the same mutex.
std::vector<std::wstring> g_clickNotice;
int g_clickNoticeSeconds = 0;
UntilClick g_untilClick;
void (*g_onNoticeClick)() = nullptr;
RECT g_noticeRect{};  // in the picture, empty while the lines are not drawn
int g_pictureWidth = 0, g_pictureHeight = 0;

bool MovieRuns() {
    const int* const flag = g_movieFlag.load(std::memory_order_relaxed);
    return g_moviePlaying.load(std::memory_order_relaxed) || (flag && *flag != 0);
}

double Seconds() { return static_cast<double>(GetTickCount64()) / 1000; }

std::wstring CurrentNotice() {
    std::lock_guard lock(g_noticeMutex);
    if (g_notice.empty() || GetTickCount64() >= g_noticeUntil) return {};
    return g_notice;
}

std::vector<std::wstring> CurrentStartNotice(StatusMode mode, StartNoticeClock& clock, double nowSeconds, bool movie) {
    std::lock_guard lock(g_noticeMutex);
    if (g_startNotice.lines.empty() || (mode == StatusMode::Off && !g_startNotice.important)) return {};
    if (!clock.Shown(nowSeconds, movie, g_startNotice.seconds)) return {};
    return g_startNotice.lines;
}

std::vector<std::wstring> CurrentClickNotice(StatusMode mode, bool movie) {
    std::lock_guard lock(g_noticeMutex);
    // Asked in every frame: the clock runs before there is anything to show.
    if (g_clickNotice.empty()) {
        g_untilClick.Shown(Seconds(), movie, 0);
        return {};
    }
    if (!g_untilClick.Shown(Seconds(), movie, g_clickNoticeSeconds) || mode == StatusMode::Off) return {};
    return g_clickNotice;
}

std::wstring Widen(const std::string& text) {
    if (text.empty()) return {};
    const int len = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring wide(static_cast<std::size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), len);
    return wide;
}

Settings ReadSettings() {
    Settings s;
    const std::string status = config::GetString("Overlay", "Status", "banner");
    if (!ParseStatusMode(status, s.status)) {
        log::Warn("[Overlay] Status=\"{}\" is not banner, always or off - using banner", status);
    }
    s.bannerSeconds = std::clamp(config::GetInt("Overlay", "BannerSeconds", 5), 1, 60);
    const std::string look = config::GetString("Overlay", "BannerLook", "game");
    if (!ParseBannerLook(look, s.gameLook)) {
        log::Warn("[Overlay] BannerLook=\"{}\" is not game or plain - using game", look);
        s.gameLook = true;
    }
    const auto& font = fonts::Configured();
    if (font) s.fontFile = font->file;
    s.fontSize = std::clamp(config::GetInt("Overlay", "FontSize", 0), 0, 96);
    return s;
}

void CountFrame(State& st, LARGE_INTEGER now) {
    if (st.framesInWindow++ == 0 && st.windowStart.QuadPart == 0) st.windowStart = now;
    const long long elapsed = now.QuadPart - st.windowStart.QuadPart;
    if (elapsed >= st.frequency.QuadPart / 2) {
        st.fps = static_cast<int>((st.framesInWindow * st.frequency.QuadPart + elapsed / 2) / elapsed);
        st.framesInWindow = 0;
        st.windowStart = now;
    }
}

// The font follows the frame height (a resolution change recreates the cache).
GlyphCache* GlyphsFor(State& st, int frameHeight) {
    if (st.glyphs && st.glyphsForHeight == frameHeight) return st.glyphs->LineHeight() > 0 ? st.glyphs.get() : nullptr;
    // The size is the em (character height without leading), drawn by our own rasterizer.
    const int em = st.settings.fontSize > 0 ? st.settings.fontSize : std::clamp(frameHeight / 60, 12, 48);
    std::unique_ptr<GlyphSource> source;
    if (const int cell = text::CellHeightForEm(st.settings.fontFile, em); cell > 0) {
        source = CreateFaceGlyphSource(std::make_unique<text::TtFace>(st.settings.fontFile, cell, FW_BOLD));
    }
    if (source) {
        log::Info("Overlay font: {} {} px (line height {}), own rasterizer", paths::ToUtf8(st.settings.fontFile.filename()), em,
                  source->LineHeight());
    } else {
        log::Error("Overlay font: no readable font file from the font chain - no status line");
    }
    st.glyphs = std::make_unique<GlyphCache>(std::move(source));
    st.glyphsForHeight = frameHeight;
    return st.glyphs->LineHeight() > 0 ? st.glyphs.get() : nullptr;
}

Picture ToPicture(const text::Image& image) {
    Picture out{image.width, image.height, {}, image.color};
    out.mask.resize(image.alpha.size());
    for (std::size_t i = 0; i < image.alpha.size(); ++i) {
        out.mask[i] = static_cast<std::uint8_t>(std::clamp(image.alpha[i], 0.0f, 1.0f) * 255.0f + 0.5f);
    }
    return out;
}

void DrawPicture(const SurfaceView& view, int x, int y, const Picture& picture) {
    DrawColorMask(view, x, y, picture.mask.data(), picture.colors.data(), picture.width, picture.height, picture.width, 255);
}

std::filesystem::path GameFonts() { return paths::ExePath().parent_path() / L"fonts"; }

// The banner in the game's look; false if it cannot be drawn (the plain line is used then).
bool BannerReady(State& st) {
    if (!st.settings.gameLook) return false;
    if (!st.bannerTried) {
        st.bannerTried = true;
        st.banner = RenderBanner(GameFonts(),
                                 DefaultBanner(Widen(DDMOD_NAME), L"v" + Widen(DDMOD_VERSION), L"active"));
        const text::Image& img = st.banner.image;
        st.bannerPicture = ToPicture(img);
        if (img.width > 0) {
            log::Info("Overlay: banner in the game's look ({}x{} px)", img.width, img.height);
        } else {
            log::Warn("Overlay: banner in the game's look not available - plain status line");
        }
    }
    return st.banner.image.width > 0;
}

// Where a click on the notice that waits for it counts: only on its own rows.
void RememberNoticePlace(const SurfaceView& view, int left, int right, Rows rows) {
    std::lock_guard lock(g_noticeMutex);
    g_noticeRect = {left, rows.top, right, rows.bottom};
    g_pictureWidth = view.width;
    g_pictureHeight = view.height;
}

// The start notice in the banner's look on a dark ground; its bottom row, or 0 if it cannot be drawn. The
// last `clickable` lines are the ones of ShowUntilClick.
int DrawStartNotice(State& st, const SurfaceView& view, const std::vector<std::wstring>& lines, std::size_t clickable) {
    if (!st.settings.gameLook) return 0;
    std::vector<const Picture*> pictures;
    std::vector<int> heights;
    int width = 0, height = 0;
    for (const std::wstring& line : lines) {
        auto it = st.noticeLines.find(line);
        if (it == st.noticeLines.end()) {
            it = st.noticeLines.emplace(line, ToPicture(RenderBanner(GameFonts(), {NoticeLine(line)}).image)).first;
        }
        const Picture& picture = it->second;
        if (picture.width == 0) return 0;
        pictures.push_back(&picture);
        heights.push_back(picture.height);
        width = std::max(width, picture.width);
        height += picture.height;
    }
    const int left = kBannerX - kStartNoticePad;
    const int bottom = kStartNoticeTop + height + 2 * kStartNoticePad;
    RememberNoticePlace(view, left, left + width + 2 * kStartNoticePad,
                        LastLines(kStartNoticeTop + kStartNoticePad, heights, clickable));
    FillRect(view, left, kStartNoticeTop, width + 2 * kStartNoticePad, bottom - kStartNoticeTop, Rgb{0, 0, 0}, 140);
    int y = kStartNoticeTop + kStartNoticePad;
    for (const Picture* picture : pictures) {
        DrawPicture(view, kBannerX, y, *picture);
        y += picture->height;
    }
    return bottom;
}

void Draw(State& st, const SurfaceView& view, bool showStatus, bool showFps, const std::wstring& notice,
          const std::vector<std::wstring>& startNotice, std::size_t clickable) {
    int top = 0;  // the plain panel starts below the banner
    if (showStatus && BannerReady(st)) {
        const int y = kBannerBaseline - st.banner.baseline;
        DrawPicture(view, kBannerX - st.banner.left, y, st.bannerPicture);
        top = y + st.bannerPicture.height;
        showStatus = false;
    }
    struct Line {
        std::wstring text;
        Rgb color;
    };
    std::vector<Line> plain;
    std::size_t noticeEnd = 0;  // behind the start notice's lines in `plain`, 0 = not there
    if (showStatus) plain.push_back({st.status, Rgb{255, 255, 255}});
    if (!startNotice.empty()) {
        if (const int bottom = DrawStartNotice(st, view, startNotice, clickable); bottom > 0) {
            top = bottom;
        } else {
            for (const std::wstring& text : startNotice) plain.push_back({text, Rgb{255, 255, 255}});
            noticeEnd = plain.size();
        }
    }
    if (showFps) plain.push_back({std::format(L"{} FPS", st.fps), Rgb{255, 214, 96}});
    if (!notice.empty()) plain.push_back({notice, Rgb{255, 255, 255}});
    if (plain.empty()) return;
    GlyphCache* glyphs = GlyphsFor(st, view.height);
    if (!glyphs) return;
    const int line = glyphs->LineHeight();
    const int pad = std::max(2, line / 4);
    const int margin = pad * 2;
    int width = 0;
    for (const Line& entry : plain) width = std::max(width, MeasureString(*glyphs, entry.text));
    FillRect(view, margin, top + margin, width + 2 * pad, static_cast<int>(plain.size()) * line + 2 * pad, Rgb{0, 0, 0}, 140);
    int y = top + margin + pad;
    if (noticeEnd > 0) {
        RememberNoticePlace(view, margin, margin + width + 2 * pad, LastLines(y, std::vector<int>(noticeEnd, line), clickable));
    }
    for (const Line& entry : plain) {
        DrawString(view, *glyphs, margin + pad, y, entry.text, entry.color, true);
        y += line;
    }
}

int __cdecl EndFrameDetour() {
    State& st = g_state;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (st.firstFrame.QuadPart == 0) {
        st.firstFrame = now;
        log::Info("Overlay: first frame");
    }
    CountFrame(st, now);
    // A movie fills the screen (features/moviescreen.h): no status line over it, the banner waits.
    const bool movie = g_moviePlaying.load(std::memory_order_relaxed);
    if (!movie && st.bannerStart.QuadPart == 0) st.bannerStart = now;
    const double elapsed = static_cast<double>(now.QuadPart - st.bannerStart.QuadPart) / st.frequency.QuadPart;
    const bool showFps = g_showFps.load(std::memory_order_relaxed);
    const std::wstring notice = CurrentNotice();
    const bool anyMovie = MovieRuns();
    std::vector<std::wstring> startNotice = CurrentStartNotice(
        st.settings.status, st.startNoticeClock,
        static_cast<double>(now.QuadPart - st.firstFrame.QuadPart) / st.frequency.QuadPart,
        anyMovie);
    const std::vector<std::wstring> clickNotice = CurrentClickNotice(st.settings.status, anyMovie);
    startNotice.insert(startNotice.end(), clickNotice.begin(), clickNotice.end());
    const bool showStatus = !movie && (StatusShown(st.settings.status, elapsed, st.settings.bannerSeconds) || !clickNotice.empty());
    // Nothing to show: the frame is not even locked.
    SurfaceView view;
    if ((showStatus || showFps || !notice.empty() || !startNotice.empty()) && st.backend->BeginFrame(view)) {
        Draw(st, view, showStatus, showFps, notice, startNotice, clickNotice.size());
        st.backend->EndFrame();
    }
    return g_originalEndFrame();
}

// The renderer plugin div.exe loaded (slashN.dll / xslashN.dll, docs/re/renderer-d3d6.md).
HMODULE FindRenderer(std::wstring& name) {
    for (const wchar_t* prefix : {L"slash", L"xslash"}) {
        for (int id = 1; id <= 4; ++id) {
            name = std::format(L"{}{}.dll", prefix, id);
            if (const HMODULE module = GetModuleHandleW(name.c_str())) return module;
        }
    }
    name.clear();
    return nullptr;
}

}  // namespace

void ToggleFps() {
    const bool on = !g_showFps.load();
    g_showFps.store(on);
    log::Info("Overlay: FPS display {}", on ? "on" : "off");
}

void SetMoviePlaying(bool playing) { g_moviePlaying.store(playing); }

void SetMovieFlag(const int* playing) { g_movieFlag.store(playing); }

void ShowNotice(std::wstring text, int seconds) {
    std::lock_guard lock(g_noticeMutex);
    g_notice = std::move(text);
    g_noticeUntil = GetTickCount64() + static_cast<ULONGLONG>(std::max(seconds, 0)) * 1000;
}

void ShowStartNotice(std::vector<std::wstring> lines, int seconds, bool important) {
    std::lock_guard lock(g_noticeMutex);
    g_startNotice = {std::move(lines), seconds, important};
}

void ShowUntilClick(std::vector<std::wstring> lines, int seconds, void (*onClick)()) {
    std::lock_guard lock(g_noticeMutex);
    g_clickNotice = std::move(lines);
    g_clickNoticeSeconds = seconds;
    g_onNoticeClick = onClick;
}

void OnLeftButton(int x, int y) {
    void (*action)() = nullptr;
    {
        std::lock_guard lock(g_noticeMutex);
        const bool before = !g_untilClick.Done();
        g_untilClick.Click(Seconds(), MovieRuns());
        const HWND window = game::FindMainWindow();
        POINT at{x, y};
        if (before && g_untilClick.Done() && g_onNoticeClick && !IsRectEmpty(&g_noticeRect) && window && ScreenToClient(window, &at)) {
            const PicturePoint p = GamePointer(at.x, at.y, g_pictureWidth, g_pictureHeight);
            if (PtInRect(&g_noticeRect, {p.x, p.y})) action = g_onNoticeClick;
        }
    }
    if (action) action();
}

void OnEnter() {
    std::lock_guard lock(g_noticeMutex);
    g_untilClick.Click(Seconds(), MovieRuns());
}

PicturePoint GamePointer(int x, int y, int width, int height) {
    if (width <= 0 || height <= 0) return {-1, -1};
    return {std::clamp(x, 0, width - 1), std::clamp(y, 0, height - 1)};
}

Rows LastLines(int top, const std::vector<int>& heights, std::size_t count) {
    Rows rows{top, top};
    for (std::size_t i = 0; i < heights.size(); ++i) {
        rows.bottom += heights[i];
        if (i + count < heights.size()) rows.top = rows.bottom;
    }
    return rows;
}

bool StatusOff() { return ReadSettings().status == StatusMode::Off; }

bool ParseStatusMode(std::string_view text, StatusMode& mode) {
    const auto is = [text](std::string_view word) {
        return std::ranges::equal(text, word, [](char a, char b) { return (a | 0x20) == b; });
    };
    if (is("banner")) mode = StatusMode::Banner;
    else if (is("always")) mode = StatusMode::Always;
    else if (is("off")) mode = StatusMode::Off;
    else return false;
    return true;
}

bool ParseBannerLook(std::string_view text, bool& gameLook) {
    const auto is = [text](std::string_view word) {
        return std::ranges::equal(text, word, [](char a, char b) { return (a | 0x20) == b; });
    };
    if (is("game")) gameLook = true;
    else if (is("plain")) gameLook = false;
    else return false;
    return true;
}

bool StartNoticeClock::Shown(double nowSeconds, bool movie, int seconds) {
    if (done_) return false;
    if (movie) {
        start_.reset();
        return false;
    }
    if (!start_) start_ = nowSeconds;
    done_ = nowSeconds - *start_ >= seconds;
    return !done_;
}

bool UntilClick::Shown(double nowSeconds, bool movie, int seconds) {
    if (done_) return false;
    if (movie) {
        start_.reset();
        return false;
    }
    if (!start_) start_ = nowSeconds;
    done_ = seconds > 0 && nowSeconds - *start_ >= seconds;
    return !done_;
}

void UntilClick::Click(double nowSeconds, bool movie) {
    if (!movie && start_ && nowSeconds - *start_ >= 1) done_ = true;
}

bool StatusShown(StatusMode mode, double elapsedSeconds, int bannerSeconds) {
    switch (mode) {
        case StatusMode::Always: return true;
        case StatusMode::Banner: return elapsedSeconds < bannerSeconds;
        case StatusMode::Off: break;
    }
    return false;
}

bool Install() {
    State& st = g_state;
    st.settings = ReadSettings();
    g_showFps.store(config::GetBool("Overlay", "ShowFps", false));
    st.status = Widen(std::format("{} v{} active", DDMOD_NAME, DDMOD_VERSION));
    QueryPerformanceFrequency(&st.frequency);

    std::wstring name;
    const HMODULE renderer = FindRenderer(name);
    if (!renderer) {
        log::Warn("Overlay: no renderer plugin (slash*.dll) loaded - overlay disabled");
        return false;
    }
    if (name != L"slash1.dll") {
        log::Warn("Overlay: renderer {} has no overlay backend yet (only slash1.dll, Direct3D) - overlay disabled",
                  paths::ToUtf8(name));
        return false;
    }
    st.backend = CreateD3d6Backend(renderer);
    if (!st.backend) return false;

    auto* endFrame = reinterpret_cast<EndFrameFn>(GetProcAddress(renderer, "DllSlashedEndFrame"));
    if (!endFrame) {
        log::Error("Overlay: {} has no DllSlashedEndFrame export", paths::ToUtf8(name));
        return false;
    }
    if (!hooks::Create("DllSlashedEndFrame", endFrame, &EndFrameDetour, &g_originalEndFrame)) return false;
    if (!hooks::Enable("DllSlashedEndFrame")) return false;
    log::Info("Overlay: backend {}", st.backend->Name());
    static constexpr const char* kModes[] = {"banner", "always", "off"};
    log::Info("Overlay: status {}{} ({} look), FPS {}", kModes[static_cast<int>(st.settings.status)],
              st.settings.status == StatusMode::Banner ? std::format(" ({} s)", st.settings.bannerSeconds) : "",
              st.settings.gameLook ? "game" : "plain", g_showFps.load() ? "on" : "off");
    return true;
}

}  // namespace ddmod::overlay
