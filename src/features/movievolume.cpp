#include "features/movievolume.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>

#include "core/config.h"
#include "core/imports.h"
#include "core/log.h"
#include "core/paths.h"

namespace ddmod::features {
namespace {

// sound.cfg: eight values of 4 bytes, the sliders as numbers from 0 to 1.
constexpr std::size_t kSoundConfigSize = 32;
constexpr std::size_t kSliders[] = {12, 16, 20, 28};  // effects, voices, music, surroundings

BinkOpenFn g_open = nullptr;
BinkSetVolumeFn g_setVolume = nullptr;
std::filesystem::path g_soundConfig;

// Read for every movie: the game writes the file when the player applies the sound options.
std::optional<int> CurrentVolume() {
    std::array<std::uint8_t, kSoundConfigSize> data{};
    std::ifstream file(g_soundConfig, std::ios::binary);
    file.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()));
    return MovieVolume(std::span(data).first(static_cast<std::size_t>(file.gcount())));
}

void* __stdcall OpenDetour(const char* path, std::uint32_t flags) {
    void* bink = g_open(path, flags);
    if (!bink) return bink;
    if (const auto volume = CurrentVolume()) {
        g_setVolume(bink, 0, *volume);  // the game's movies have one track, number 0
        log::Debug("Movie {}: volume {} %", path ? path : "?", *volume * 100 / kFullMovieVolume);
    } else {
        log::Debug("Movie {}: no volume settings (sound.cfg) - full volume", path ? path : "?");
    }
    return bink;
}

}  // namespace

std::optional<int> MovieVolume(std::span<const std::uint8_t> soundConfig) {
    if (soundConfig.size() < kSoundConfigSize) return std::nullopt;
    float loudest = 0;
    for (const std::size_t at : kSliders) {
        float slider = 0;
        std::memcpy(&slider, soundConfig.data() + at, sizeof(slider));
        if (!(slider >= 0.0f && slider <= 1.0f)) return std::nullopt;
        loudest = std::max(loudest, slider);
    }
    return static_cast<int>(std::lround(loudest * kFullMovieVolume));
}

bool InstallMovieVolumeAt(HMODULE module, const char* openName, BinkSetVolumeFn setVolume,
                          const std::filesystem::path& soundConfig) {
    if (!setVolume) return false;
    g_setVolume = setVolume;
    g_soundConfig = soundConfig;
    return imports::Redirect(module, openName, reinterpret_cast<void*>(&OpenDetour), reinterpret_cast<void**>(&g_open));
}

bool InstallMovieVolume() {
    if (!config::GetBool("Fixes", "MovieVolume", true)) {
        log::Info("Movies: always at full volume, as in the original ([Fixes] MovieVolume=0)");
        return false;
    }
    const HMODULE bink = GetModuleHandleW(L"binkw32.dll");
    const auto setVolume = bink ? reinterpret_cast<BinkSetVolumeFn>(GetProcAddress(bink, kBinkSetVolume)) : nullptr;
    if (!InstallMovieVolumeAt(GetModuleHandleW(nullptr), kBinkOpen, setVolume,
                              paths::ExePath().parent_path() / L"sound.cfg")) {
        log::Warn("Movies: Bink's volume function not found - full volume, as in the original");
        return false;
    }
    log::Info("Movies: follow the game's volume settings ([Fixes] MovieVolume=1)");
    return true;
}

}  // namespace ddmod::features
