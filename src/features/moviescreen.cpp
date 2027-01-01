#include "features/moviescreen.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>

#include <emmintrin.h>

#include "core/config.h"
#include "core/hooks.h"
#include "core/imports.h"
#include "core/log.h"
#include "game/exe.h"
#include "overlay/backend.h"
#include "overlay/overlay.h"

namespace ddmod::features {
namespace {

constexpr int kWeightBits = 14;
constexpr int kRowBits = 6;   // fraction bits of a row at the target width
constexpr int kLineBits = 7;  // fraction bits of a finished row

// Cubic kernel after Mitchell and Netravali with B = 0, C = 1/2 (Catmull-Rom): sharp, keeps flat areas flat.
double Kernel(double x) {
    x = std::fabs(x);
    if (x < 1) return ((1.5 * x - 2.5) * x) * x + 1;
    if (x < 2) return ((-0.5 * x + 2.5) * x - 4) * x + 2;
    return 0;
}

// Thresholds 1-127 for the bits a 16-bit pixel cannot hold.
constexpr std::int16_t kDither[4][4] = {{4, 68, 20, 84}, {100, 36, 116, 52}, {28, 92, 12, 76}, {124, 60, 108, 44}};

void WriteLine(const std::int16_t* line, int count, int y, overlay::PixelFormat format, std::uint8_t* out) {
    const __m128i zero = _mm_setzero_si128();
    if (format == overlay::PixelFormat::Xrgb8888) {
        const __m128i half = _mm_set1_epi16(1 << (kLineBits - 1));
        int x = 0;
        for (; x + 2 <= count; x += 2, line += 8, out += 8) {
            const __m128i v = _mm_srai_epi16(_mm_adds_epi16(_mm_load_si128(reinterpret_cast<const __m128i*>(line)), half), kLineBits);
            _mm_storel_epi64(reinterpret_cast<__m128i*>(out), _mm_packus_epi16(v, v));
        }
        if (x < count) {
            for (int c = 0; c < 4; ++c) out[c] = static_cast<std::uint8_t>(std::clamp((line[c] + 64) >> kLineBits, 0, 255));
        }
        return;
    }
    // Each channel is brought to 0..31 or 0..63 with 7 fraction bits, the threshold added, the fraction cut off.
    const bool six = format == overlay::PixelFormat::Rgb565;
    const std::int16_t to5 = static_cast<std::int16_t>(65536 * 31 / 255 + 1), to6 = static_cast<std::int16_t>(65536 * 63 / 255 + 1);
    const std::int16_t green = six ? to6 : to5;
    const __m128i scale = _mm_setr_epi16(to5, green, to5, 0, to5, green, to5, 0);
    // Blue stays, green goes up by 5 bits, red by 11 (10): pmaddwd adds blue and green, red comes extra.
    const std::int16_t red = six ? 2048 : 1024;
    const __m128i place = _mm_setr_epi16(1, 32, red, 0, 1, 32, red, 0);
    const std::int16_t* thresholds = kDither[y & 3];
    const __m128i dither[2] = {
        _mm_setr_epi16(thresholds[0], thresholds[0], thresholds[0], 0, thresholds[1], thresholds[1], thresholds[1], 0),
        _mm_setr_epi16(thresholds[2], thresholds[2], thresholds[2], 0, thresholds[3], thresholds[3], thresholds[3], 0)};
    auto* pixels = reinterpret_cast<std::uint16_t*>(out);
    const auto two = [&](const std::int16_t* from, int pair) {
        __m128i v = _mm_max_epi16(_mm_load_si128(reinterpret_cast<const __m128i*>(from)), zero);
        v = _mm_min_epi16(v, _mm_set1_epi16(255 << kLineBits));
        v = _mm_srli_epi16(_mm_add_epi16(_mm_mulhi_epi16(v, scale), dither[pair]), kLineBits);
        v = _mm_madd_epi16(v, place);  // (blue + green), (red) for each of the two pixels
        return _mm_add_epi32(v, _mm_srli_epi64(v, 32));
    };
    for (int x = 0; x < count; x += 2) {
        const __m128i v = two(line + x * 4, (x >> 1) & 1);
        pixels[x] = static_cast<std::uint16_t>(_mm_cvtsi128_si32(v));
        if (x + 1 < count) pixels[x + 1] = static_cast<std::uint16_t>(_mm_extract_epi16(v, 4));
    }
}

BinkCopyToBufferFn g_copy = nullptr;
bool (*g_lock)(overlay::SurfaceView&) = nullptr;
void (*g_unlock)() = nullptr;
MovieScaler g_scaler;
std::vector<std::uint8_t> g_frame;

struct Times {
    int frames = 0;
    long long ticks = 0, longest = 0;
} g_times;

std::int32_t __stdcall CopyDetour(void* bink, void* dest, std::int32_t pitch, std::uint32_t destHeight, std::uint32_t x,
                                  std::uint32_t y, std::uint32_t flags) {
    // Bink's public header: a movie begins with its width and height.
    const auto* size = static_cast<const std::uint32_t*>(bink);
    const int width = static_cast<int>(size[0]), height = static_cast<int>(size[1]);
    overlay::SurfaceView view;
    if (width < 1 || height < 1 || width > 8192 || height > 8192 || !g_lock(view)) {
        // The game did not get the frame either (Alt+Tab): nowhere to write, so the frame counts as skipped.
        if (!dest) return 1;
        return g_copy(bink, dest, pitch, destHeight, x, y, flags);
    }
    g_frame.resize(static_cast<std::size_t>(width) * height * 4);
    const std::int32_t skipped =
        g_copy(bink, g_frame.data(), width * 4, static_cast<std::uint32_t>(height), 0, 0, kBinkCopyAll | kBinkSurface32);
    if (!skipped) {  // a skipped frame is not shown
        LARGE_INTEGER before{}, after{};
        QueryPerformanceCounter(&before);
        g_scaler.Draw(g_frame.data(), width * 4, width, height, view);
        QueryPerformanceCounter(&after);
        ++g_times.frames;
        g_times.ticks += after.QuadPart - before.QuadPart;
        g_times.longest = std::max(g_times.longest, after.QuadPart - before.QuadPart);
    }
    g_unlock();
    return skipped;
}

using MoviePlayerFn = int(__cdecl*)(const char* file, int maySwitch, int switchBack, int cannotSkip);
MoviePlayerFn g_moviePlayer = nullptr;
bool (*g_canDraw)() = nullptr;  // nullptr: hooked for g_begins only, the movies stay as in the original
bool (*g_begins)(const char* file) = nullptr;

// Hides the status line while a movie runs and keeps the game from switching the display mode for it,
// unless the mod cannot enlarge the movie.
int __cdecl MoviePlayerDetour(const char* file, int maySwitch, int switchBack, int cannotSkip) {
    if (g_begins && !g_begins(file)) return 0;  // the game ignores the result
    if (!g_canDraw) return g_moviePlayer(file, maySwitch, switchBack, cannotSkip);
    g_times = {};
    overlay::SetMoviePlaying(true);
    const bool enlarged = g_canDraw();
    const int result = g_moviePlayer(file, enlarged ? 0 : maySwitch, enlarged ? 0 : switchBack, cannotSkip);
    overlay::SetMoviePlaying(false);
    if (g_times.frames > 0) {
        LARGE_INTEGER frequency{};
        QueryPerformanceFrequency(&frequency);
        const double ms = 1000.0 / static_cast<double>(frequency.QuadPart);
        log::Debug("Movie {}: {} frames enlarged, {:.1f} ms each, longest {:.1f} ms", file ? file : "?", g_times.frames,
                   g_times.ticks * ms / g_times.frames, g_times.longest * ms);
    }
    return result;
}

// The renderer's frame, asked for at the first movie: the renderer is not loaded when the hooks go in.
std::unique_ptr<overlay::Backend> g_backend;
bool g_backendTried = false;

overlay::Backend* MovieBackend() {
    if (!g_backendTried) {
        g_backendTried = true;
        if (const HMODULE renderer = GetModuleHandleW(L"slash1.dll")) g_backend = overlay::CreateD3d6Backend(renderer, "Movies");
        if (!g_backend) log::Warn("Movies: no access to the renderer's frame - as in the original");
    }
    return g_backend.get();
}

bool CanDraw() {
    overlay::Backend* const backend = MovieBackend();
    return backend && backend->CanDraw();
}

bool LockFrame(overlay::SurfaceView& view) {
    overlay::Backend* const backend = MovieBackend();
    return backend && backend->BeginFrame(view);
}

void UnlockFrame() { g_backend->EndFrame(); }

std::uintptr_t FindMoviePlayer() {
    return game::Exe().edition == game::Edition::Russian ? game::Resolve({"MoviePlayer", kMoviePlayerPattern1061})
                                                         : game::Resolve({"MoviePlayer", kMoviePlayerPattern, 0, kMoviePlayerRva});
}

}  // namespace

MovieRect FitMovie(int movieWidth, int movieHeight, int frameWidth, int frameHeight) {
    MovieRect r{0, 0, frameWidth, frameHeight};
    const long long wide = static_cast<long long>(movieWidth) * frameHeight, tall = static_cast<long long>(movieHeight) * frameWidth;
    if (wide < tall) r.width = std::max(1, static_cast<int>((wide + movieHeight / 2) / movieHeight));
    if (wide > tall) r.height = std::max(1, static_cast<int>((tall + movieWidth / 2) / movieWidth));
    r.x = (frameWidth - r.width) / 2;
    r.y = (frameHeight - r.height) / 2;
    return r;
}

void MovieScaler::Axis::Prepare(int source, int target) {
    if (from == source && to == target) return;
    from = source;
    to = target;
    const double step = static_cast<double>(source) / target;
    const double wide = std::max(1.0, step);  // averages over more pixels when the picture gets smaller
    taps = 2 * static_cast<int>(std::ceil(2 * wide));
    first.resize(target);
    weights.resize(static_cast<std::size_t>(target) * taps);
    std::vector<double> exact(taps);
    for (int i = 0; i < target; ++i) {
        const double centre = (i + 0.5) * step - 0.5;
        first[i] = static_cast<int>(std::floor(centre)) - taps / 2 + 1;
        double sum = 0;
        for (int t = 0; t < taps; ++t) sum += exact[t] = Kernel((first[i] + t - centre) / wide);
        int rest = 1 << kWeightBits, largest = 0;
        for (int t = 0; t < taps; ++t) {
            const int w = static_cast<int>(std::lround(exact[t] / sum * (1 << kWeightBits)));
            weights[static_cast<std::size_t>(i) * taps + t] = static_cast<std::int16_t>(w);
            rest -= w;
            if (exact[t] > exact[largest]) largest = t;
        }
        weights[static_cast<std::size_t>(i) * taps + largest] += static_cast<std::int16_t>(rest);
    }
}

// Source row `y` (rows beyond the edge repeat the outermost one) at the target width, 6 fraction bits.
const std::int16_t* MovieScaler::Row(const std::uint8_t* source, int sourcePitch, int y) {
    y = std::clamp(y, 0, rows_.from - 1);
    const int places = static_cast<int>(ringRow_.size());
    const std::size_t stride = (static_cast<std::size_t>(columns_.to) * 4 + 7) & ~std::size_t{7};
    std::int16_t* const out = ring_.data() + stride * (y % places);
    if (ringRow_[y % places] == y) return out;
    ringRow_[y % places] = y;

    const int taps = columns_.taps, pad = taps;
    const std::uint8_t* row = source + static_cast<std::ptrdiff_t>(sourcePitch) * y;
    std::uint8_t* const inner = padded_.data() + pad * 4;
    std::memcpy(inner, row, static_cast<std::size_t>(columns_.from) * 4);
    for (int i = 1; i <= pad; ++i) {
        std::memcpy(inner - i * 4, row, 4);
        std::memcpy(inner + (columns_.from - 1 + i) * 4, row + (columns_.from - 1) * 4, 4);
    }
    const __m128i zero = _mm_setzero_si128();
    constexpr int kShift = kWeightBits - kRowBits;
    const __m128i half = _mm_set1_epi32(1 << (kShift - 1));
    for (int x = 0; x < columns_.to; ++x) {
        const std::uint8_t* from = inner + columns_.first[x] * 4;
        const std::int16_t* weights = columns_.weights.data() + static_cast<std::size_t>(x) * taps;
        __m128i sum = half;
        for (int t = 0; t < taps; t += 2) {
            const __m128i two = _mm_unpacklo_epi8(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(from + t * 4)), zero);
            const __m128i pairs = _mm_unpacklo_epi16(two, _mm_unpackhi_epi64(two, two));
            int both;
            std::memcpy(&both, weights + t, 4);
            sum = _mm_add_epi32(sum, _mm_madd_epi16(pairs, _mm_set1_epi32(both)));
        }
        const __m128i v = _mm_srai_epi32(sum, kShift);
        _mm_storel_epi64(reinterpret_cast<__m128i*>(out + x * 4), _mm_packs_epi32(v, v));
    }
    return out;
}

void MovieScaler::Draw(const std::uint8_t* source, int sourcePitch, int width, int height, const overlay::SurfaceView& view) {
    if (width < 1 || height < 1 || view.width < 1 || view.height < 1) return;
    const MovieRect r = FitMovie(width, height, view.width, view.height);
    columns_.Prepare(width, r.width);
    rows_.Prepare(height, r.height);
    const std::size_t stride = (static_cast<std::size_t>(r.width) * 4 + 7) & ~std::size_t{7};
    ringRow_.assign(rows_.taps + 1, -1);
    ring_.resize(stride * ringRow_.size());
    // Ten more numbers: room to begin at an address the 16-byte loads need.
    line_.resize(stride + 10);
    std::int16_t* const line = line_.data() + ((16 - (reinterpret_cast<std::uintptr_t>(line_.data()) & 15)) & 15) / 2;
    padded_.resize((static_cast<std::size_t>(width) + 2 * columns_.taps + 2) * 4);

    const int bytes = view.format == overlay::PixelFormat::Xrgb8888 ? 4 : 2;
    constexpr int kShift = kWeightBits + kRowBits - kLineBits;
    const __m128i half = _mm_set1_epi32(1 << (kShift - 1));
    std::vector<const std::int16_t*> from(rows_.taps);
    for (int y = 0; y < view.height; ++y) {
        std::uint8_t* const out = view.pixels + static_cast<std::ptrdiff_t>(view.pitch) * y;
        const int row = y - r.y;
        if (row < 0 || row >= r.height) {
            std::memset(out, 0, static_cast<std::size_t>(view.width) * bytes);
            continue;
        }
        for (int t = 0; t < rows_.taps; ++t) from[t] = Row(source, sourcePitch, rows_.first[row] + t);
        const std::int16_t* weights = rows_.weights.data() + static_cast<std::size_t>(row) * rows_.taps;
        for (std::size_t i = 0; i < stride; i += 8) {
            __m128i low = half, high = half;
            for (int t = 0; t < rows_.taps; t += 2) {
                const __m128i a = _mm_loadu_si128(reinterpret_cast<const __m128i*>(from[t] + i));
                const __m128i b = _mm_loadu_si128(reinterpret_cast<const __m128i*>(from[t + 1] + i));
                int both;
                std::memcpy(&both, weights + t, 4);
                const __m128i w = _mm_set1_epi32(both);
                low = _mm_add_epi32(low, _mm_madd_epi16(_mm_unpacklo_epi16(a, b), w));
                high = _mm_add_epi32(high, _mm_madd_epi16(_mm_unpackhi_epi16(a, b), w));
            }
            _mm_store_si128(reinterpret_cast<__m128i*>(line + i),
                            _mm_packs_epi32(_mm_srai_epi32(low, kShift), _mm_srai_epi32(high, kShift)));
        }
        std::memset(out, 0, static_cast<std::size_t>(r.x) * bytes);
        WriteLine(line, r.width, y, view.format, out + r.x * bytes);
        std::memset(out + (r.x + r.width) * bytes, 0, static_cast<std::size_t>(view.width - r.x - r.width) * bytes);
    }
}

bool InstallMovieScreenAt(HMODULE module, const char* copyName, bool (*lock)(overlay::SurfaceView&), void (*unlock)()) {
    g_lock = lock;
    g_unlock = unlock;
    return imports::Redirect(module, copyName, reinterpret_cast<void*>(&CopyDetour), reinterpret_cast<void**>(&g_copy));
}

bool InstallMoviePlayerAt(void* player, bool (*canDraw)()) {
    g_canDraw = canDraw;
    return hooks::CreateRaw("MoviePlayer", player, reinterpret_cast<void*>(&MoviePlayerDetour),
                            reinterpret_cast<void**>(&g_moviePlayer)) &&
           hooks::Enable("MoviePlayer");
}

bool WatchMovies(bool (*begins)(const char* file)) {
    if (!g_moviePlayer) {
        const std::uintptr_t player = FindMoviePlayer();
        if (!player || !InstallMoviePlayerAt(reinterpret_cast<void*>(player), nullptr)) return false;
    }
    g_begins = begins;
    return true;
}

bool InstallMovieScreen() {
    if (!config::GetBool("Display", "FullScreenMovies", true)) {
        log::Info("Movies: as in the original ([Display] FullScreenMovies=0)");
        return false;
    }
    if (!InstallMovieScreenAt(GetModuleHandleW(nullptr), kBinkCopyToBuffer, &LockFrame, &UnlockFrame)) {
        log::Warn("Movies: Bink's copy function not found - as in the original");
        return false;
    }
    const std::uintptr_t player = FindMoviePlayer();
    if (!player || !InstallMoviePlayerAt(reinterpret_cast<void*>(player), &CanDraw)) {
        log::Warn("Movies: as large as the screen, but the video player was not found - for some movies the game "
                  "still switches the screen to 640x480, and the banner stays visible");
        return true;
    }
    log::Info("Movies: as large as the screen ([Display] FullScreenMovies=1)");
    return true;
}

}  // namespace ddmod::features
