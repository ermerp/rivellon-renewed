#pragma once

#include <optional>
#include <string_view>

// What a pressed key, button or mouse means for the pages of RivellonRenewed.exe, and whose buttons
// the hints show afterwards: the last input decides.
namespace ddmod::launcher {

enum class Key { Up, Down, Left, Right, Ok, Back, PreviousPage, NextPage, Language };
enum class Device { Keyboard, Gamepad };

struct Press {
    Key key;
    Device device;
};

// The Steam Deck never shows a game its own buttons unless the player's layout says so: for a game
// without controller support they arrive as keys and mouse. Read are the keys of Valve's layout
// "Keyboard (WASD) and Mouse" and of a community layout for Divine Divinity (docs/credits.md).
class KeyReader {
public:
    explicit KeyReader(bool deck) : deck_(deck) {}
    // Whether a keyboard or mouse is plugged into the Deck; without one, all input is the Deck's own.
    void SetPlugged(bool plugged) { plugged_ = plugged; }
    bool OnDeck() const { return deck_; }
    Device Start() const { return deck_ ? Device::Gamepad : Device::Keyboard; }
    // `own`: whether the Deck's own controls or its screen are in use, if that is known.
    Device Mouse(std::optional<bool> own = {}) const { return deck_ && own.value_or(!plugged_) ? Device::Gamepad : Device::Keyboard; }
    std::optional<Press> Read(unsigned key, bool repeated, std::optional<bool> own = {});

private:
    bool deck_;
    bool plugged_ = false;
    bool wasd_ = false;      // the stick sends W, A, S, D
    bool trackpad_ = false;  // the community layout: a press on the trackpad sends A
};

// `devices`: the text of /proc/bus/input/devices. True if a keyboard or mouse hangs on USB or Bluetooth.
bool KeyboardOrMousePlugged(std::string_view devices);

}  // namespace ddmod::launcher
