#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <tuple>
#include <vector>

// Our own drawing for RivellonRenewed.exe: pictures and texts in memory, so the program looks the
// same on Windows and under Proton. Coordinates are those of a 1280x800 layout; the canvas scales
// them to the window's pixels.
namespace ddmod::launcher {

struct Color {
    std::uint8_t r = 0, g = 0, b = 0, a = 255;
};

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    bool Has(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

// Pixels as 0xAARRGGBB, color multiplied by alpha.
struct Picture {
    int width = 0, height = 0;
    std::vector<std::uint32_t> px;
};

Picture DecodeJpeg(std::span<const std::uint8_t> data);
Picture Scale(const Picture& source, int width, int height);

enum class FaceId { Title, Label, Text };  // Uncial Antiqua, Marcellus SC, DejaVu Sans Condensed Bold
void SetFace(FaceId id, std::span<const std::uint8_t> file);

enum class Align { Left, Center, Right };

class Canvas {
public:
    static constexpr float kWidth = 1280, kHeight = 800;

    // Pixels of the window; the layout sits in the middle, the background fills everything.
    void Resize(int width, int height);
    int Width() const { return width_; }
    int Height() const { return height_; }
    const std::uint32_t* Pixels() const { return px_.data(); }
    void ToLayout(int px, int py, float& x, float& y) const;

    void Background(const Picture& picture, float dim);  // dim 0 = as it is, 1 = black
    void Fill(const Rect& r, Color c);
    void Frame(const Rect& r, float line, Color c);
    void Image(const Picture& picture, const Rect& r);  // scaled once per size; `picture` must stay where it is
    // Light added to what is there. Glow: soft ellipse. Rays: beams from a point, turned by `seed`.
    // Streak: a flat line of light as in a lens.
    void Glow(float x, float y, float rx, float ry, Color c, float strength);
    void Rays(float x, float y, float radius, Color c, float strength, float seed);
    void Streak(float x, float y, float half, float thick, Color c, float strength);
    void Moon(float x, float y, float radius);
    // Draws once with `draw` and afterwards copies the finished window as long as key and size stay.
    template <typename F>
    void Kept(int key, F draw) {
        if (keptKey_ != key || kept_.size() != px_.size()) {
            draw();
            kept_ = px_;
            keptKey_ = key;
        } else {
            px_ = kept_;
        }
    }
    // Draws outside `r` are cut off until ClipOff.
    void Clip(const Rect& r);
    void ClipOff();

    // Texts: `size` is the height of the capitals, `y` their top. Returns the width.
    float Text(FaceId face, float size, const std::wstring& text, float x, float y, Color c, Align align = Align::Left,
               bool shadow = true);
    float TextWidth(FaceId face, float size, const std::wstring& text);
    std::vector<std::wstring> Wrap(FaceId face, float size, const std::wstring& text, float width);
    // Carved letters with worn metal, like the entries of the game's main menu.
    float Metal(float size, const std::wstring& text, float x, float y, Color c, Align align = Align::Center);

private:
    struct Label {
        Picture picture;
        int left = 0, top = 0;  // from the pen and the capitals' top to the picture
        int advance = 0;
    };
    using Key = std::tuple<int, int, std::uint32_t, bool, std::wstring>;
    const Label& Make(FaceId face, float size, const std::wstring& text, Color c, bool metal);
    void Put(const Label& label, float x, float y, Align align);
    template <typename F>
    void Shine(float x, float y, float rx, float ry, Color c, F strength);

    int width_ = 0, height_ = 0;
    float scale_ = 1, left_ = 0, top_ = 0;
    int clip_[4] = {};
    std::vector<std::uint32_t> px_;
    Picture back_;  // the background at the window's size
    const Picture* backSource_ = nullptr;
    std::map<Key, Label> labels_;
    std::map<std::tuple<const Picture*, int, int>, Picture> images_;
    std::vector<std::uint32_t> kept_;
    int keptKey_ = -1;
};

}  // namespace ddmod::launcher
