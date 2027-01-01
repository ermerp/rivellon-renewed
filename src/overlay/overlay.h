#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ddmod::overlay {

// Minimal overlay (status line "Rivellon Renewed <version> active" + optional FPS) drawn at the
// end of every frame (docs/re/overlay.md). Hooks DllSlashedEndFrame of the loaded renderer plugin;
// only slash1.dll (Direct3D) has a backend so far. Reads [Overlay] from RivellonRenewed.ini. Call
// from the deferred start, after hooks::Init. Returns false if the overlay could not be installed
// (logged).
bool Install();

// Switches the FPS line on or off (hotkey [Keys] ToggleFps). Safe to call from any thread, also
// before Install.
void ToggleFps();

// While a movie plays the status line is hidden and the banner time does not start (the movie
// fills the screen, features/moviescreen.h). Safe to call from any thread.
void SetMoviePlaying(bool playing);

// Shows `text` as an extra line for `seconds` (e.g. the value a test hotkey just set); a new
// notice replaces the old one. Safe to call from any thread.
void ShowNotice(std::wstring text, int seconds);

// The game's own "a movie is playing" flag (features/exploits.h), for the start notice: unlike
// SetMoviePlaying it is there whatever [Display] FullScreenMovies says. nullptr = unknown.
void SetMovieFlag(const int* playing);

// Lines under the start banner in the banner's look, for `seconds` after the last startup movie
// (StartNoticeClock). An `important` one is also shown with Status=off. No lines: nothing.
void ShowStartNotice(std::vector<std::wstring> lines, int seconds, bool important);

// Lines below the banner that stay, together with the banner, until the player's first click in the menu
// (UntilClick); `seconds` > 0: only that long, for when no clicks are reported. Not with Status=off.
// If the first click is over already, nothing is shown.
// `onClick` (may be null) runs on the game thread if that first click is on the lines themselves.
void ShowUntilClick(std::vector<std::wstring> lines, int seconds, void (*onClick)());
void OnLeftButton(int x, int y);  // every press of the left mouse button, screen coordinates
void OnEnter();                   // every press of Enter, which chooses a menu entry like a click

// Where the game's pointer is when the mouse is at that point of the window's client area. The game takes
// the point as it is and only keeps it inside its picture, also where dgVoodoo2 enlarges the picture to a
// bigger window (docs/re/input.md).
struct PicturePoint {
    int x = 0, y = 0;
};
PicturePoint GamePointer(int x, int y, int width, int height);
// Rows of the picture from `top` to above `bottom`.
struct Rows {
    int top = 0, bottom = 0;
};
// The rows of the last `count` lines of a block that begins at `top`; `heights`: of all its lines.
Rows LastLines(int top, const std::vector<int>& heights, std::size_t count);
bool StatusOff();     // [Overlay] Status=off

// [Overlay] Status: banner = the status line for the first BannerSeconds after the first frame,
// always = all the time, off = never.
enum class StatusMode { Banner, Always, Off };

// Case-insensitive; false for unknown text.
bool ParseStatusMode(std::string_view text, StatusMode& mode);

// [Overlay] BannerLook: game = the banner in the game's fonts and colors (banner.h), plain = the
// status line in the font chain's face. Case-insensitive; false for unknown text.
bool ParseBannerLook(std::string_view text, bool& gameLook);
// When the start notice is on screen: hidden while a movie plays, and its time starts again after each
// movie, so it is there in full once the last one is over. Shown to the end once, it does not come back.
class StartNoticeClock {
public:
    bool Shown(double nowSeconds, bool movie, int seconds);

private:
    std::optional<double> start_;
    bool done_ = false;
};
// When something that waits for the first click is on screen: hidden while a movie plays; a click counts
// once the picture has been free of movies for a second, so skipping movies does not end it. `movie`: one
// plays at the click itself, maybe before its first frame.
class UntilClick {
public:
    bool Shown(double nowSeconds, bool movie, int seconds);
    void Click(double nowSeconds, bool movie);
    bool Done() const { return done_; }

private:
    std::optional<double> start_;
    bool done_ = false;
};
// Whether the status line is shown `elapsedSeconds` after the overlay's first frame.
bool StatusShown(StatusMode mode, double elapsedSeconds, int bannerSeconds);

}  // namespace ddmod::overlay
