#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>

#include <windows.h>

namespace ddmod::features {

// Movies follow the game's volume settings ([Fixes] MovieVolume). The game never tells Bink a volume, so
// movies play at full volume whatever the sliders say (docs/re/movies.md).

// Bink's scale: 32768 = as loud as the file.
inline constexpr int kFullMovieVolume = 32768;

// The volume for a movie, from the content of the game's sound.cfg: the loudest of the four sliders,
// because a movie has speech, music and effects in one track. nullopt: not such a file.
std::optional<int> MovieVolume(std::span<const std::uint8_t> soundConfig);

using BinkOpenFn = void*(__stdcall*)(const char* path, std::uint32_t flags);
using BinkSetVolumeFn = void(__stdcall*)(void* bink, std::uint32_t track, std::int32_t volume);
inline constexpr char kBinkOpen[] = "_BinkOpen@8";
inline constexpr char kBinkSetVolume[] = "_BinkSetVolume@12";

// Redirects the module's import `openName`. Exposed for the unit tests.
bool InstallMovieVolumeAt(HMODULE module, const char* openName, BinkSetVolumeFn setVolume,
                          const std::filesystem::path& soundConfig);

// Applies [Fixes] MovieVolume (1 = on, default).
bool InstallMovieVolume();

}  // namespace ddmod::features
