#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

#include <windows.h>

#include "overlay/surface.h"

namespace ddmod::features {

// Movies as large as the screen ([Display] FullScreenMovies, docs/re/movies.md). The game copies each
// 640x480 frame 1:1 into the middle of its own frame, after switching the screen to 640x480 for some
// movies. The mod takes Bink's copy function in the program's import table, lets Bink write the frame
// into a buffer of its own in 32 bits and draws it enlarged into the locked frame: as large as fits,
// proportions kept, black borders. The display mode stays as it is.

// Bink's functions as the game uses them (stdcall); the names in the import table.
inline constexpr const char* kBinkCopyToBuffer = "_BinkCopyToBuffer@28";
using BinkCopyToBufferFn = std::int32_t(__stdcall*)(void* bink, void* dest, std::int32_t pitch, std::uint32_t destHeight,
                                                    std::uint32_t x, std::uint32_t y, std::uint32_t flags);
// Flags: the lowest bits are the pixel format, the highest one asks for the whole frame.
inline constexpr std::uint32_t kBinkSurface32 = 3;  // blue, green, red, unused
inline constexpr std::uint32_t kBinkCopyAll = 0x80000000;

// Start of the video player in div.exe (__cdecl: movie file, "may switch to 640x480", "switch back
// afterwards", "cannot be skipped").
inline constexpr std::string_view kMoviePlayerPattern =
    "6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 81 EC 9C 00 00 00 53 55 56 57 A1 ?? ?? ?? ?? 33 C4 50 "
    "8D 84 24 B0 00 00 00 64 A3 00 00 00 00 33 C0 33 DB 39 9C 24 CC 00 00 00 0F 95 C0";
inline constexpr std::uint32_t kMoviePlayerRva = 0xD1D0;
// The same function in the Russian edition 1.0061: another compile, same arguments.
inline constexpr std::string_view kMoviePlayerPattern1061 =
    "64 A1 00 00 00 00 6A FF 68 ?? ?? ?? ?? 50 64 89 25 00 00 00 00 81 EC A0 00 00 00 53 33 C0 33 DB "
    "39 9C 24 C0 00 00 00 55 0F 95 C0 56 57 A3";
inline constexpr std::uint32_t kMoviePlayerRva1061 = 0x25B0;

struct MovieRect {
    int x = 0, y = 0, width = 0, height = 0;
    friend bool operator==(const MovieRect&, const MovieRect&) = default;
};
// The largest place for a movie in a frame with the movie's proportions, in the middle.
MovieRect FitMovie(int movieWidth, int movieHeight, int frameWidth, int frameHeight);

// Resamples a picture (bicubic; averages when it gets smaller, so a movie may also be larger than the
// frame). Keeps its tables between frames of the same sizes.
class MovieScaler {
public:
    // `source`: rows of blue, green, red, unused bytes. Writes every pixel of `view`: the picture where
    // FitMovie puts it, black around it. 16-bit formats are dithered with a fixed pattern.
    void Draw(const std::uint8_t* source, int sourcePitch, int width, int height, const overlay::SurfaceView& view);

private:
    // For every target pixel the first source pixel and `taps` weights (even number, sum 1 << 14).
    struct Axis {
        int from = 0, to = 0, taps = 0;
        std::vector<int> first;
        std::vector<std::int16_t> weights;
        void Prepare(int source, int target);
    };
    const std::int16_t* Row(const std::uint8_t* source, int sourcePitch, int y);

    Axis columns_, rows_;
    std::vector<std::uint8_t> padded_;    // one source row with its edge pixels repeated
    std::vector<std::int16_t> ring_;      // source rows already brought to the target width
    std::vector<int> ringRow_;            // which source row a ring place holds, -1 = none
    std::vector<std::int16_t> line_;      // one finished row, 7 fraction bits
};

// Puts the mod in place of the imported function `copyName` of `module`; `lock` gives the frame the game
// has locked (false = not available: the movie is drawn as in the original). Exposed for the unit tests.
bool InstallMovieScreenAt(HMODULE module, const char* copyName, bool (*lock)(overlay::SurfaceView&), void (*unlock)());

// Hooks the video player; hooks::Init must have succeeded. `canDraw`: the mod can draw into the frame;
// false = the player gets its own arguments, so the screen is switched as in the original. Exposed for
// the unit tests.
bool InstallMoviePlayerAt(void* player, bool (*canDraw)());

// Calls `begins` with the file name before each movie; false = the movie does not play. Hooks the player if
// InstallMovieScreen has not (FullScreenMovies=0), so call it afterwards. False: player not found.
bool WatchMovies(bool (*begins)(const char* file));

// Applies [Display] FullScreenMovies. Call while only the loading thread runs, after hooks::Init.
bool InstallMovieScreen();

}  // namespace ddmod::features
