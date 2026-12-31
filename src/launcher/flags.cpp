#include "launcher/flags.h"

#include <cmath>

namespace ddmod::launcher {

namespace {

// (x, y) from the middle of the flag, which is 60 wide and 30 high as in the law; ours is a little narrower.
Color UnionJack(float x, float y) {
    constexpr Color kRed{0xC8, 0x10, 0x2E}, kWhite{0xFF, 0xFF, 0xFF}, kBlue{0x01, 0x21, 0x69};
    if (std::abs(x) < 3 || std::abs(y) < 3) return kRed;
    if (std::abs(x) < 5 || std::abs(y) < 5) return kWhite;
    // Distance to the diagonal of this quarter; the red one lies on the side the hand of a clock comes to first.
    const float length = std::sqrt(30.0f * 30 + 15 * 15);
    const float off = (std::abs(x) * 15 - std::abs(y) * 30) / length;
    const bool upperLeftOrLowerRight = (x < 0) == (y < 0);
    const float red = upperLeftOrLowerRight ? -off : off;
    if (red > 0 && red < 2) return kRed;
    return std::abs(off) < 3 ? kWhite : kBlue;
}

Color At(Language language, float x, float y) {  // 0..1
    switch (language) {
    case Language::German: return y < 1 / 3.0f ? Color{0, 0, 0} : y < 2 / 3.0f ? Color{0xDD, 0x00, 0x00} : Color{0xFF, 0xCE, 0x00};
    case Language::French: return x < 1 / 3.0f ? Color{0x00, 0x23, 0x95} : x < 2 / 3.0f ? Color{0xFF, 0xFF, 0xFF} : Color{0xED, 0x29, 0x39};
    default: return UnionJack((x - 0.5f) * 60, (y - 0.5f) * 30);
    }
}

}  // namespace

Picture Flag(Language language) {
    constexpr int kWidth = 162, kHeight = 108, kSub = 3;  // six times the size on the page
    Picture out{kWidth, kHeight, std::vector<std::uint32_t>(static_cast<std::size_t>(kWidth) * kHeight)};
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            unsigned r = 0, g = 0, b = 0;
            for (int i = 0; i < kSub * kSub; ++i) {
                const Color c = At(language, (x + (i % kSub + 0.5f) / kSub) / kWidth, (y + (i / kSub + 0.5f) / kSub) / kHeight);
                r += c.r, g += c.g, b += c.b;
            }
            constexpr unsigned n = kSub * kSub;
            out.px[static_cast<std::size_t>(y) * kWidth + x] = 0xFF000000u | r / n << 16 | g / n << 8 | b / n;
        }
    }
    return out;
}

}  // namespace ddmod::launcher
