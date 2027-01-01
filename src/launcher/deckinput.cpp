#include "launcher/deckinput.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>

#include <windows.h>

namespace ddmod::launcher {

bool DeckControlsUsed(std::span<const std::uint8_t> report) {
    if (report.size() < 56 || report[0] != 1 || report[1] != 0 || report[2] != 9) return false;
    // 64 buttons from byte 8, among them "finger on the trackpad". A thumb resting on a stick is no input.
    constexpr int kStickTouched[] = {46, 47};
    std::uint64_t buttons = 0;
    for (int i = 7; i >= 0; --i) buttons = buttons << 8 | report[8 + i];
    for (const int bit : kStickTouched) buttons &= ~(1ull << bit);
    if (buttons != 0) return true;
    for (int at = 48; at < 56; at += 2) {
        if (std::abs(static_cast<std::int16_t>(report[at] | report[at + 1] << 8)) > 8000) return true;
    }
    return false;
}

DeckPart DeckPartOf(std::string_view uevent) {
    if (uevent.find("HID_ID=0003:000028DE:00001205") != uevent.npos) return DeckPart::Controls;
    if (uevent.find("HID_ID=0018:") != uevent.npos) return DeckPart::Screen;  // the only device on that bus
    return DeckPart::None;
}

bool DeckInput::Used(unsigned milliseconds) const {
    const std::uint64_t last = last_;
    return last != 0 && GetTickCount64() - last <= milliseconds;
}

void DeckInput::Start() {
    Open();
    std::thread(&DeckInput::Watch, this).detach();
}

void DeckInput::Open() {
    for (int n = 0; n < 16; ++n) {
        if (busy_[n]) continue;
        std::ifstream file(root_ / L"sys/class/hidraw" / (L"hidraw" + std::to_wstring(n)) / L"device/uevent", std::ios::binary);
        const DeckPart part = DeckPartOf(std::string(std::istreambuf_iterator<char>(file), {}));
        if (part == DeckPart::None) continue;
        busy_[n] = true;
        std::thread(&DeckInput::Read, this, n, part).detach();
    }
}

void DeckInput::Watch() {
    for (;;) {
        Sleep(pause_);
        if (reading_ < most_) Open();  // the number of a device can be another one now
    }
}

void DeckInput::Read(int number, DeckPart part) {
    const std::filesystem::path name = root_ / L"dev" / (L"hidraw" + std::to_wstring(number));
    const HANDLE device = CreateFileW(name.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (device == INVALID_HANDLE_VALUE) {
        busy_[number] = false;
        return;
    }
    const int now = ++reading_;
    for (int most = most_; now > most && !most_.compare_exchange_weak(most, now);) {}
    std::uint8_t report[64];
    DWORD got = 0;
    while (ReadFile(device, report, sizeof(report), &got, nullptr) && got > 0) {
        if (part == DeckPart::Controls && report[0] == 1 && report[2] == 9) works_ = true;
        if (part == DeckPart::Screen || DeckControlsUsed({report, got})) last_ = GetTickCount64();
    }
    CloseHandle(device);
    // Without its reports nobody knows whose hand it is: `Own` in main.cpp goes by what is plugged in then.
    if (part == DeckPart::Controls) works_ = false;
    --reading_;
    busy_[number] = false;
}

}  // namespace ddmod::launcher
