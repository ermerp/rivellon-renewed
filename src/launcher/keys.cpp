#include "launcher/keys.h"

#include <windows.h>

#include <algorithm>

namespace ddmod::launcher {

namespace {

std::optional<Key> OfKeyboard(unsigned key) {
    switch (key) {
    case VK_UP: return Key::Up;
    case VK_DOWN: return Key::Down;
    case VK_LEFT: return Key::Left;
    case VK_RIGHT: return Key::Right;
    case VK_PRIOR: return Key::PreviousPage;
    case VK_NEXT: return Key::NextPage;
    case VK_RETURN:
    case VK_SPACE: return Key::Ok;
    case VK_ESCAPE:
    case VK_BACK: return Key::Back;
    case 'L': return Key::Language;
    default: return std::nullopt;
    }
}

std::optional<Key> OfDeck(unsigned key, bool trackpad) {
    switch (key) {
    case VK_SPACE: return Key::Ok;                 // A
    case 'C':                                      // B
    case 'E': return Key::Back;
    case 'Q':                                      // Y
    case 'F': return Key::Language;
    case VK_CONTROL: return Key::PreviousPage;     // L1
    case VK_MENU: return Key::NextPage;            // R1
    case 'M':                                      // directional pad, left trackpad, stick
    case '1':
    case 'W': return Key::Up;
    case 'B':
    case '3':
    case 'S': return Key::Down;
    case 'T':
    case '4': return Key::Left;
    case 'I':
    case '2':
    case 'D': return Key::Right;
    case 'A': return trackpad ? Key::Ok : Key::Left;  // a press on the trackpad, or the stick
    default: return std::nullopt;
    }
}

}  // namespace

std::optional<Press> KeyReader::Read(unsigned key, bool repeated, std::optional<bool> own) {
    Press press{Key::Ok, Device::Keyboard};
    const bool deck = deck_ && own.value_or(true);  // else a real keyboard or another controller
    // 'A' is the stick to the left in one layout and a press on the trackpad in the other. Until a key shows
    // which one it is, it must not choose anything: as the first input it would start the game.
    if (deck_ && (key == 'W' || key == 'S' || key == 'D')) trackpad_ = false, wasd_ = true;
    if (deck_ && !wasd_ && (key == 'M' || key == 'B' || key == 'T' || key == 'I')) trackpad_ = true;
    if (const std::optional<Key> button = deck ? OfDeck(key, trackpad_) : std::nullopt) {
        press = {*button, Device::Gamepad};
    } else if (const std::optional<Key> any = OfKeyboard(key)) {
        press = {*any, Mouse(own)};
    } else if (const std::optional<Key> other = deck_ ? OfDeck(key, trackpad_) : std::nullopt) {
        press = {*other, Device::Gamepad};  // no key of ours on a keyboard, but Steam sends it for a controller
    } else {
        return std::nullopt;
    }
    // A key kept down must not run through two pages.
    if (repeated && (press.key == Key::Ok || press.key == Key::Back || press.key == Key::Language)) return std::nullopt;
    return press;
}

bool KeyboardOrMousePlugged(std::string_view devices) {
    bool outside = false;
    while (!devices.empty()) {
        const std::size_t end = std::min(devices.find('\n'), devices.size());
        const std::string_view line = devices.substr(0, end);
        devices.remove_prefix(std::min(end + 1, devices.size()));
        if (line.starts_with("I:")) {
            // USB or Bluetooth, and not from Valve: the Deck's own controls sit on USB too.
            outside = (line.find("Bus=0003") != line.npos || line.find("Bus=0005") != line.npos) && line.find("Vendor=28de") == line.npos;
        } else if (outside && line.starts_with("H:")) {
            // "leds" only with real keyboards; headsets and controllers have "kbd" for a few keys.
            if (line.find("mouse") != line.npos || (line.find("kbd") != line.npos && line.find("leds") != line.npos)) return true;
        }
    }
    return false;
}

}  // namespace ddmod::launcher
