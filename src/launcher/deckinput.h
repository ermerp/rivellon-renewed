#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>
#include <utility>

// Steam turns the Steam Deck's controls into keys and mouse, so a message does not say where it comes
// from. The Deck's own reports do: they are read here, only to know when a hand is on its controls.
namespace ddmod::launcher {

// `report`: 64 bytes of the Deck's controller. True while a button, a stick or a trackpad is used.
bool DeckControlsUsed(std::span<const std::uint8_t> report);

enum class DeckPart { None, Controls, Screen };
// `uevent`: the text of /sys/class/hidraw/hidraw<n>/device/uevent.
DeckPart DeckPartOf(std::string_view uevent);

class DeckInput {
public:
    // `root`: where the Linux side is, Proton shows it as drive Z:. `pause`: milliseconds between two tries.
    explicit DeckInput(std::filesystem::path root = L"Z:\\", unsigned pause = 2000) : root_(std::move(root)), pause_(pause) {}
    void Start();  // one thread per device and one that looks after them, until the program ends
    // Reports arrive, so `Used` can be trusted.
    bool Works() const { return works_; }
    // The Deck's own controls or its screen were used in the last `milliseconds`.
    bool Used(unsigned milliseconds) const;

private:
    void Open();
    void Read(int number, DeckPart part);
    void Watch();  // opens devices again whose reading ended, as after sleep
    std::filesystem::path root_;
    unsigned pause_;
    std::atomic<bool> busy_[16] = {};  // a thread has this device
    std::atomic<int> reading_ = 0, most_ = 0;
    std::atomic<bool> works_ = false;
    std::atomic<std::uint64_t> last_ = 0;
};

}  // namespace ddmod::launcher
