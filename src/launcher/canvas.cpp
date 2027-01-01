#include "launcher/canvas.h"

#include <string_view>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <system_error>
#include <thread>

#pragma warning(push, 0)
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#include "stb_image.h"
#pragma warning(pop)

#include "text/style.h"
#include "text/ttface.h"

namespace ddmod::launcher {

namespace {

constexpr std::array<const wchar_t*, 3> kFaceNames{L"launcher:title", L"launcher:label", L"launcher:text"};
constexpr std::array<int, 3> kWeights{400, 600, 700};

// Runs part(from, to) for pieces of [0, count) on all processors. `work`: pixels altogether; a little is done
// at once. Every line is computed on its own, so the picture is the same as in one piece.
template <typename F>
void InParts(int count, std::size_t work, F part) {
    const int parts = work < 40000 ? 1 : std::clamp(static_cast<int>(std::thread::hardware_concurrency()), 1, std::min(16, std::max(1, count)));
    std::vector<std::thread> threads;
    int done = 0;
    for (int i = 1; i < parts; ++i) {
        const int next = static_cast<int>(static_cast<long long>(count) * i / parts);
        try {
            threads.emplace_back(part, done, next);
        } catch (const std::system_error&) {  // no further thread: the rest is done here
            break;
        }
        done = next;
    }
    part(done, count);
    for (std::thread& t : threads) t.join();
}

std::uint32_t Premultiplied(float r, float g, float b, float a) {
    const auto byte = [](float v) { return static_cast<std::uint32_t>(std::clamp(v, 0.0f, 255.0f) + 0.5f); };
    return byte(a * 255) << 24 | byte(r * a) << 16 | byte(g * a) << 8 | byte(b * a);
}

void Over(std::uint32_t& to, std::uint32_t from) {
    const std::uint32_t keep = 255 - (from >> 24);
    const auto part = [&](int shift) {
        return std::min(255u, (from >> shift & 255) + ((to >> shift & 255) * keep + 127) / 255) << shift;
    };
    to = part(24) | part(16) | part(8) | part(0);
}

// Squared distance of every pixel to the nearest one with f = 0, one dimension at a time
// (lower envelope of parabolas, Felzenszwalb and Huttenlocher).
void Distance1(const std::vector<float>& f, std::vector<float>& d, int n) {
    std::vector<int> v(n);
    std::vector<float> z(n + 1);
    int k = 0;
    v[0] = 0;
    z[0] = -1e20f;
    z[1] = 1e20f;
    for (int q = 1; q < n; ++q) {
        const auto cross = [&] {
            return ((f[q] + static_cast<float>(q) * q) - (f[v[k]] + static_cast<float>(v[k]) * v[k])) / (2.0f * (q - v[k]));
        };
        float s = cross();
        while (k > 0 && s <= z[k]) {
            --k;
            s = cross();
        }
        ++k;
        v[k] = q;
        z[k] = s;
        z[k + 1] = 1e20f;
    }
    k = 0;
    for (int q = 0; q < n; ++q) {
        while (z[k + 1] < q) ++k;
        d[q] = static_cast<float>(q - v[k]) * (q - v[k]) + f[v[k]];
    }
}

std::vector<float> Distances(const std::vector<float>& zero, int w, int h) {
    std::vector<float> out(zero);
    InParts(w, out.size(), [&](int from, int to) {
        std::vector<float> line(h), result(h);
        for (int x = from; x < to; ++x) {
            for (int y = 0; y < h; ++y) line[y] = out[y * w + x];
            Distance1(line, result, h);
            for (int y = 0; y < h; ++y) out[y * w + x] = result[y];
        }
    });
    InParts(h, out.size(), [&](int from, int to) {
        std::vector<float> line(w), result(w);
        for (int y = from; y < to; ++y) {
            std::copy_n(out.begin() + y * w, w, line.begin());
            Distance1(line, result, w);
            for (int x = 0; x < w; ++x) out[y * w + x] = std::sqrt(result[x]);
        }
    });
    return out;
}

// Noise with soft transitions, cells of `cell` pixels.
float Soft(float x, float y, float cell) {
    x = x / cell + 100;
    y = y / cell + 100;
    const int ix = static_cast<int>(x), iy = static_cast<int>(y);
    float fx = x - ix, fy = y - iy;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    const auto n = [](int a, int b) { return text::ValueNoise(a, b, 1); };
    return (n(ix, iy) * (1 - fx) + n(ix + 1, iy) * fx) * (1 - fy) + (n(ix, iy + 1) * (1 - fx) + n(ix + 1, iy + 1) * fx) * fy;
}

float Step(float from, float to, float v) {
    const float t = std::clamp((v - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

// The letters of `mask` as worn metal: every stroke rounded by its distance to the edge and lit from
// above, one light over the whole height, stains that run on across the strokes, a dark rim and a
// soft shadow. No step depends on where a stroke meets another, so there are no seams.
Picture PaintMetal(const text::Image& mask, int capTop, int capHeight, Color c) {
    const int w = mask.width, h = mask.height;
    std::vector<float> inside(mask.alpha.size()), outside(mask.alpha.size());
    for (std::size_t i = 0; i < inside.size(); ++i) {
        inside[i] = mask.alpha[i] >= 0.5f ? 1e12f : 0.0f;
        outside[i] = mask.alpha[i] >= 0.5f ? 0.0f : 1e12f;
    }
    inside = Distances(inside, w, h);
    outside = Distances(outside, w, h);
    const float unit = capHeight / 36.0f;  // the menu's letters are 36 pixels high
    const float round = std::max(1.5f, capHeight * 0.085f), rim = std::max(1.0f, 1.3f * unit), shadow = 4.0f * unit;
    Picture out{w, h, std::vector<std::uint32_t>(mask.alpha.size())};
    const auto bump = [&](int x, int y) {
        x = std::clamp(x, 0, w - 1);
        y = std::clamp(y, 0, h - 1);
        const float t = std::min(1.0f, inside[y * w + x] / round);
        return std::sqrt(std::max(0.0f, t * (2 - t))) * round;
    };
    const int reach = std::max(1, static_cast<int>(unit));
    InParts(h, out.px.size(), [&](int from, int to) {
        for (int y = from; y < to; ++y) {
            for (int x = 0; x < w; ++x) {
                const std::size_t i = static_cast<std::size_t>(y) * w + x;
                const float a = mask.alpha[i];
                const float dark = outside[i] <= 0 ? 1.0f : std::max(Step(rim + 1, rim - 0.5f, outside[i]), 0.55f * Step(rim + shadow, 0, outside[i]));
                if (a <= 0 && dark <= 0) continue;
                const float slopeX = (bump(x + reach, y) - bump(x - reach, y)) / (2 * reach);
                const float slopeY = (bump(x, y + reach) - bump(x, y - reach)) / (2 * reach);
                const float level = static_cast<float>(y - capTop) / std::max(1, capHeight);
                float k = 1.0f + 0.16f * slopeX + 0.24f * slopeY;             // light from the upper left
                k *= 1.12f - 0.34f * std::abs(level - 0.38f);                  // brightest above the middle
                k *= 0.80f + 0.20f * std::min(1.0f, inside[i] / (0.6f * round));
                const float fx = static_cast<float>(x), fy = static_cast<float>(y);
                const float stain = 0.6f * Soft(fx, fy, 9 * unit) + 0.4f * Soft(fx + 531, fy, 4 * unit);
                k *= 1.0f + 0.15f * stain + 0.10f * Soft(fx, fy + 217, std::max(1.6f, 1.7f * unit));
                // Small worn spots, more of them toward the edges.
                const float wear = Soft(fx + 77, fy + 99, std::max(1.8f, 2.4f * unit)) + 0.35f * stain - 0.25f * std::min(1.0f, inside[i] / round);
                k *= 1.0f - 0.30f * Step(0.42f, 0.80f, wear);
                const float alpha = std::max(a, dark);
                const float share = alpha > 0 ? a / alpha : 0;
                out.px[i] = Premultiplied(std::min(255.0f, c.r * k) * share, std::min(255.0f, c.g * k) * share,
                                          std::min(255.0f, c.b * k) * share, alpha * c.a / 255.0f);
            }
        }
    });
    return out;
}

}  // namespace

Picture DecodeJpeg(std::span<const std::uint8_t> data) {
    Picture out;
    int channels = 0;
    const std::unique_ptr<stbi_uc, void (*)(void*)> px(
        stbi_load_from_memory(data.data(), static_cast<int>(data.size()), &out.width, &out.height, &channels, 3), &stbi_image_free);
    if (!px) return {};
    out.px.resize(static_cast<std::size_t>(out.width) * out.height);
    for (std::size_t i = 0; i < out.px.size(); ++i) {
        const stbi_uc* p = px.get() + 3 * i;
        out.px[i] = 0xFF000000u | static_cast<std::uint32_t>(p[0]) << 16 | static_cast<std::uint32_t>(p[1]) << 8 | p[2];
    }
    return out;
}

Picture Scale(const Picture& source, int width, int height) {
    Picture out{width, height, std::vector<std::uint32_t>(static_cast<std::size_t>(width) * height)};
    if (source.px.empty() || width <= 0 || height <= 0) return out;
    // A triangle filter as wide as a target pixel when shrinking, bilinear when enlarging.
    struct Weights {
        int first = 0;
        std::vector<float> w;
    };
    const auto weights = [](int from, int to) {
        std::vector<Weights> all(to);
        const float step = static_cast<float>(from) / to, radius = std::max(1.0f, step);
        for (int i = 0; i < to; ++i) {
            const float center = (i + 0.5f) * step - 0.5f;
            const int first = std::max(0, static_cast<int>(std::ceil(center - radius)));
            const int last = std::min(from - 1, static_cast<int>(std::floor(center + radius)));
            all[i].first = first;
            float sum = 0;
            for (int k = first; k <= last; ++k) {
                all[i].w.push_back(std::max(0.0f, 1 - std::abs(k - center) / radius));
                sum += all[i].w.back();
            }
            if (sum <= 0) all[i] = {std::clamp(static_cast<int>(center + 0.5f), 0, from - 1), {1.0f}};
            else for (float& v : all[i].w) v /= sum;
        }
        return all;
    };
    const std::vector<Weights> across = weights(source.width, width), down = weights(source.height, height);
    // Line by line: the source lines a target line needs, scaled across, stay until the next one is done.
    InParts(height, std::max(source.px.size(), out.px.size()), [&](int from, int to) {
        const std::size_t length = static_cast<std::size_t>(width) * 3;
        struct Row {
            int y = -1;
            std::vector<float> c;
        };
        std::vector<Row> kept;
        for (const Weights& w : down) kept.resize(std::max(kept.size(), w.w.size()));
        const auto row = [&](int y) -> const float* {
            Row& r = kept[static_cast<std::size_t>(y) % kept.size()];
            if (r.y == y) return r.c.data();
            r.y = y;
            r.c.resize(length);
            const std::uint32_t* px = &source.px[static_cast<std::size_t>(y) * source.width];
            for (int x = 0; x < width; ++x) {
                float c[3] = {};
                const std::uint32_t* p = px + across[x].first;
                for (const float w : across[x].w) {
                    for (int i = 0; i < 3; ++i) c[i] += w * (*p >> (16 - 8 * i) & 255);
                    ++p;
                }
                std::copy_n(c, 3, r.c.begin() + static_cast<std::ptrdiff_t>(x) * 3);
            }
            return r.c.data();
        };
        std::vector<float> sum(length);
        for (int y = from; y < to; ++y) {
            std::fill(sum.begin(), sum.end(), 0.0f);
            for (std::size_t k = 0; k < down[y].w.size(); ++k) {
                const float* p = row(down[y].first + static_cast<int>(k));
                const float w = down[y].w[k];
                float* const line = sum.data();
                for (std::size_t x = 0; x < length; ++x) line[x] += w * p[x];
            }
            std::uint32_t* px = &out.px[static_cast<std::size_t>(y) * width];
            for (int x = 0; x < width; ++x) px[x] = Premultiplied(sum[3 * x], sum[3 * x + 1], sum[3 * x + 2], 1);
        }
    });
    return out;
}

void SetFace(FaceId id, std::span<const std::uint8_t> file) {
    text::AddFontData(kFaceNames[static_cast<int>(id)], {file.begin(), file.end()});
}

void Canvas::Resize(int width, int height) {
    width = std::max(1, width);
    height = std::max(1, height);
    if (width == width_ && height == height_) return;
    width_ = width;
    height_ = height;
    scale_ = std::min(width / kWidth, height / kHeight);
    left_ = std::floor((width - kWidth * scale_) / 2);
    top_ = std::floor((height - kHeight * scale_) / 2);
    px_.assign(static_cast<std::size_t>(width) * height, 0xFF000000u);
    labels_.clear();
    images_.clear();
    keptKey_ = -1;
    back_ = {};
    ClipOff();
}

void Canvas::ToLayout(int px, int py, float& x, float& y) const {
    x = (px - left_) / scale_;
    y = (py - top_) / scale_;
}

void Canvas::Background(const Picture& picture, float dim) {
    if (back_.px.empty() || backSource_ != &picture) {
        // The whole window is covered; what does not fit is cut off at both sides.
        const float s = std::max(static_cast<float>(width_) / picture.width, static_cast<float>(height_) / picture.height);
        const Picture scaled = Scale(picture, std::max(width_, static_cast<int>(std::ceil(picture.width * s))),
                                     std::max(height_, static_cast<int>(std::ceil(picture.height * s))));
        back_ = {width_, height_, std::vector<std::uint32_t>(px_.size())};
        const int x0 = (scaled.width - width_) / 2, y0 = (scaled.height - height_) / 2;
        for (int y = 0; y < height_; ++y) {
            std::copy_n(scaled.px.begin() + static_cast<std::ptrdiff_t>(y + y0) * scaled.width + x0, width_, back_.px.begin() + static_cast<std::ptrdiff_t>(y) * width_);
        }
        backSource_ = &picture;
    }
    const std::uint32_t keep = static_cast<std::uint32_t>((1 - std::clamp(dim, 0.0f, 1.0f)) * 256);
    for (std::size_t i = 0; i < px_.size(); ++i) {
        const std::uint32_t p = back_.px[i];
        px_[i] = 0xFF000000u | (((p & 0xFF00FF) * keep >> 8) & 0xFF00FF) | (((p & 0x00FF00) * keep >> 8) & 0x00FF00);
    }
}

void Canvas::Fill(const Rect& r, Color c) {
    const std::uint32_t color = Premultiplied(c.r, c.g, c.b, c.a / 255.0f);
    const int x0 = std::max(clip_[0], static_cast<int>(std::lround(left_ + r.x * scale_)));
    const int y0 = std::max(clip_[1], static_cast<int>(std::lround(top_ + r.y * scale_)));
    const int x1 = std::min(clip_[2], static_cast<int>(std::lround(left_ + (r.x + r.w) * scale_)));
    const int y1 = std::min(clip_[3], static_cast<int>(std::lround(top_ + (r.y + r.h) * scale_)));
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) Over(px_[static_cast<std::size_t>(y) * width_ + x], color);
    }
}

void Canvas::Frame(const Rect& r, float line, Color c) {
    line = std::max(line, 1 / scale_);
    Fill({r.x, r.y, r.w, line}, c);
    Fill({r.x, r.y + r.h - line, r.w, line}, c);
    Fill({r.x, r.y + line, line, r.h - 2 * line}, c);
    Fill({r.x + r.w - line, r.y + line, line, r.h - 2 * line}, c);
}

void Canvas::Round(const Rect& r, float radius, Color c) {
    const float w = r.w * scale_ / 2, h = r.h * scale_ / 2, mx = left_ + r.x * scale_ + w, my = top_ + r.y * scale_ + h;
    const float round = std::min({radius * scale_, w, h});
    const int x0 = std::max(clip_[0], static_cast<int>(mx - w)), x1 = std::min(clip_[2], static_cast<int>(mx + w) + 1);
    const int y0 = std::max(clip_[1], static_cast<int>(my - h)), y1 = std::min(clip_[3], static_cast<int>(my + h) + 1);
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            // Distance from the pixel's middle to the outline, negative inside.
            const float dx = std::abs(x + 0.5f - mx) - w + round, dy = std::abs(y + 0.5f - my) - h + round;
            const float off = std::hypot(std::max(dx, 0.0f), std::max(dy, 0.0f)) + std::min(std::max(dx, dy), 0.0f) - round;
            const float part = std::clamp(0.5f - off, 0.0f, 1.0f);
            if (part > 0) Over(px_[static_cast<std::size_t>(y) * width_ + x], Premultiplied(c.r, c.g, c.b, c.a / 255.0f * part));
        }
    }
}

void Canvas::Image(const Picture& picture, const Rect& r) {
    if (picture.px.empty()) return;
    const int x0 = static_cast<int>(std::lround(left_ + r.x * scale_)), y0 = static_cast<int>(std::lround(top_ + r.y * scale_));
    const int w = static_cast<int>(std::lround(r.w * scale_)), h = static_cast<int>(std::lround(r.h * scale_));
    Picture& scaled = images_[{&picture, w, h}];
    if (scaled.px.empty()) scaled = Scale(picture, w, h);
    for (int y = std::max(0, clip_[1] - y0); y < std::min(h, clip_[3] - y0); ++y) {
        for (int x = std::max(0, clip_[0] - x0); x < std::min(w, clip_[2] - x0); ++x) {
            px_[static_cast<std::size_t>(y0 + y) * width_ + x0 + x] = scaled.px[static_cast<std::size_t>(y) * w + x];
        }
    }
}

template <typename F>
void Canvas::Shine(float x, float y, float rx, float ry, Color c, F strength) {
    const float mx = left_ + x * scale_, my = top_ + y * scale_, prx = rx * scale_, pry = ry * scale_;
    const int top = std::max(clip_[1], static_cast<int>(my - pry)), rows = std::max(0, std::min(clip_[3], static_cast<int>(my + pry) + 1) - top);
    InParts(rows, static_cast<std::size_t>(rows) * width_, [&](int from, int to) {
        for (int iy = top + from; iy < top + to; ++iy) {
            for (int ix = std::max(clip_[0], static_cast<int>(mx - prx)); ix < std::min(clip_[2], static_cast<int>(mx + prx) + 1); ++ix) {
                const float s = strength((ix - mx) / prx, (iy - my) / pry);
                if (s <= 0) continue;
                std::uint32_t& px = px_[static_cast<std::size_t>(iy) * width_ + ix];
                // A little noise hides the steps of a soft light on a dark picture.
                const float grain = (text::ValueNoise(ix, iy, 1)) * 0.5f;
                const auto part = [&](int shift, std::uint8_t light) {
                    const float have = static_cast<float>(px >> shift & 255), add = std::min(255.0f, light * s);
                    return static_cast<std::uint32_t>(std::clamp(have + add * (1 - have / 255) + grain, 0.0f, 255.0f) + 0.5f) << shift;
                };
                px = 0xFF000000u | part(16, c.r) | part(8, c.g) | part(0, c.b);
            }
        }
    });
}

void Canvas::Glow(float x, float y, float rx, float ry, Color c, float strength) {
    Shine(x, y, rx, ry, c, [&](float u, float v) {
        const float left = std::max(0.0f, 1 - (u * u + v * v));
        return strength * left * left * left;
    });
}

void Canvas::Rays(float x, float y, float radius, Color c, float strength, float seed) {
    // With a the angle of a pixel: 0.5 + 0.5 sin(11 a + seed) sin(7 a - 2 seed) + 0.3 sin(23 a + 3 seed). The sines of
    // the multiples come from multiplying, which is several times faster for the million pixels of a large window.
    struct Turn {
        double c, s;
        Turn operator*(const Turn& o) const { return {c * o.c - s * o.s, s * o.c + c * o.s}; }
    };
    const auto by = [](double a) { return Turn{std::cos(a), std::sin(a)}; };
    const Turn by11 = by(seed), by7 = by(-2.0 * seed), by23 = by(3.0 * seed);
    Shine(x, y, radius, radius, c, [&](float u, float v) {
        const float d = std::sqrt(u * u + v * v);
        if (d >= 1) return 0.0f;
        const Turn a1 = d > 0 ? Turn{u / static_cast<double>(d), v / static_cast<double>(d)} : Turn{1, 0};
        const Turn a2 = a1 * a1, a4 = a2 * a2, a7 = a4 * a2 * a1, a11 = a7 * a4, a23 = a11 * a11 * a1;
        const float beam = static_cast<float>(0.5 + 0.5 * (a11 * by11).s * (a7 * by7).s + 0.3 * (a23 * by23).s);
        return strength * std::max(0.0f, beam) * (1 - d) * (1 - d) * std::min(1.0f, d * 6);
    });
}

void Canvas::Clip(const Rect& r) {
    clip_[0] = std::clamp(static_cast<int>(std::lround(left_ + r.x * scale_)), 0, width_);
    clip_[1] = std::clamp(static_cast<int>(std::lround(top_ + r.y * scale_)), 0, height_);
    clip_[2] = std::clamp(static_cast<int>(std::lround(left_ + (r.x + r.w) * scale_)), 0, width_);
    clip_[3] = std::clamp(static_cast<int>(std::lround(top_ + (r.y + r.h) * scale_)), 0, height_);
}

void Canvas::ClipOff() {
    clip_[0] = clip_[1] = 0;
    clip_[2] = width_;
    clip_[3] = height_;
}

const Canvas::Label& Canvas::Make(FaceId id, float size, const std::wstring& words, Color c, bool metal) {
    const int cap = std::max(4, static_cast<int>(std::lround(size * scale_)));
    const int index = static_cast<int>(id);
    const std::uint32_t color = static_cast<std::uint32_t>(c.a) << 24 | c.r << 16 | c.g << 8 | c.b;
    const Key key{index, cap, color, metal, words};
    if (const auto it = labels_.find(key); it != labels_.end()) return it->second;
    if (labels_.size() > 600) labels_.clear();

    // The face height that gives capitals of `cap` pixels, found once per face and size.
    static std::map<std::pair<int, int>, std::shared_ptr<text::TtFace>> faces;
    std::shared_ptr<text::TtFace>& face = faces[{index, cap}];
    if (!face) {
        const auto open = [&](int height) { return std::make_shared<text::TtFace>(kFaceNames[index], height, kWeights[index]); };
        int height = std::max(6, cap * 3 / 2);
        face = open(height);
        for (int i = 0; i < 40; ++i) {
            const int have = face->Capitals(text::CapReference::Median).height;
            if (have == cap || (i > 0 && have > cap)) break;
            height += have < cap ? 1 : -std::max(1, (have - cap));
            face = open(std::max(6, height));
        }
    }
    const text::CapMetrics caps = face->Capitals(text::CapReference::Median);
    const int pad = metal ? 2 + cap / 4 : 1;
    const text::Image mask = text::LineMask(*face, words, pad);
    Label label;
    label.left = pad;
    label.top = pad + caps.top;
    label.advance = std::max(0, mask.width - 2 * pad);
    if (metal) {
        label.picture = PaintMetal(mask, pad + caps.top, caps.height, c);
    } else {
        label.picture = {mask.width, mask.height, std::vector<std::uint32_t>(mask.alpha.size())};
        for (std::size_t i = 0; i < mask.alpha.size(); ++i) {
            if (mask.alpha[i] > 0) label.picture.px[i] = Premultiplied(c.r, c.g, c.b, mask.alpha[i] * c.a / 255.0f);
        }
    }
    return labels_[key] = std::move(label);
}

void Canvas::Put(const Label& label, float x, float y, Align align) {
    int px = static_cast<int>(std::lround(left_ + x * scale_));
    const int py = static_cast<int>(std::lround(top_ + y * scale_)) - label.top;
    if (align == Align::Center) px -= label.advance / 2;
    if (align == Align::Right) px -= label.advance;
    px -= label.left;
    const Picture& p = label.picture;
    for (int iy = std::max(0, clip_[1] - py); iy < std::min(p.height, clip_[3] - py); ++iy) {
        for (int ix = std::max(0, clip_[0] - px); ix < std::min(p.width, clip_[2] - px); ++ix) {
            const std::uint32_t v = p.px[static_cast<std::size_t>(iy) * p.width + ix];
            if (v) Over(px_[static_cast<std::size_t>(py + iy) * width_ + px + ix], v);
        }
    }
}

float Canvas::Text(FaceId face, float size, const std::wstring& words, float x, float y, Color c, Align align, bool shadow) {
    if (words.empty()) return 0;
    // A soft dark copy below keeps the letters readable on the picture.
    const Color below{0, 0, 0, static_cast<std::uint8_t>(c.a * 3 / 4)};
    if (shadow) Put(Make(face, size, words, below, false), x + 1.2f, y + 1.6f, align);
    const Label& label = Make(face, size, words, c, false);
    Put(label, x, y, align);
    return label.advance / scale_;
}

float Canvas::TextWidth(FaceId face, float size, const std::wstring& words) {
    return words.empty() ? 0 : Make(face, size, words, {255, 255, 255, 255}, false).advance / scale_;
}

std::vector<std::wstring> Canvas::Wrap(FaceId face, float size, const std::wstring& words, float width) {
    std::vector<std::wstring> lines;
    std::wstring line;
    std::size_t at = 0;
    while (at < words.size()) {
        // Not before a sign that stands alone in French ("mod : font", "« so »", "10 %"), nor after its opening quote.
        const auto stays = [&](std::size_t space) {
            return (space > 0 && words[space - 1] == L'«') || (space + 1 < words.size() && std::wstring_view(L":;!?»%").find(words[space + 1]) != std::wstring_view::npos);
        };
        std::size_t end = words.find(L' ', at);
        while (end != std::wstring::npos && stays(end)) end = words.find(L' ', end + 1);
        end = std::min(end, words.size());
        const std::wstring word = words.substr(at, end - at);
        const std::wstring longer = line.empty() ? word : line + L' ' + word;
        if (!line.empty() && TextWidth(face, size, longer) > width) {
            lines.push_back(line);
            line = word;
        } else {
            line = longer;
        }
        at = end + 1;
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

float Canvas::Metal(float size, const std::wstring& words, float x, float y, Color c, Align align) {
    const Label& label = Make(FaceId::Title, size, words, c, true);
    Put(label, x, y, align);
    return label.advance / scale_;
}

}  // namespace ddmod::launcher
