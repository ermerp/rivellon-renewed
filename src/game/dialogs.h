#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "game/story.h"

namespace ddmod::game::dialogs {

// Reader for the game's dialogs (dialogs.div) and the state of a game in them (dialogs.000);
// docs/re/dialogs.md. It keeps the places of the parts, so that a fix can replace exactly those bytes.

using story::Change;
using story::Number;

// What choosing or saying a line does to other lines of its dialog.
enum LinkType : std::uint32_t {
    kTakeOff = 1,   // no longer offered in this talk
    kOffer = 2,     // offered in this talk
    kAnswer = 3,    // said next
    kGreeting = 4,  // said at the start of the next talk
    kEnable = 5,    // may be offered from now on, and is offered
    kDisable = 6,   // never offered again
};
struct Link {
    std::uint32_t type = 0;
    std::uint32_t node = 0;  // full id
    bool operator==(const Link&) const = default;
};
constexpr std::uint32_t NodeId(std::uint32_t dialog, std::uint32_t node) { return dialog << 16 | node; }

// A list of numbers or links: its count stands at `at`, the entries follow.
template <typename T>
struct List {
    std::uint32_t at = 0;
    std::uint32_t end = 0;
    std::vector<T> entries;
};

struct Node {
    std::uint32_t id = 0;
    bool greeting = false;
    List<std::uint32_t> show, hide;  // events that must be set / must not be set
    List<std::uint32_t> set, clear;  // events the line sets and clears
    bool endsTalk = false;
    bool enabled = false;  // may be offered at the start of the game
    List<Link> links;
};

// Every line of every dialog. nullopt: anything unexpected in the file.
std::optional<std::vector<Node>> ParseDialogs(std::span<const std::uint8_t> data);
// nullptr if there is none or more than one.
const Node* Find(const std::vector<Node>& nodes, std::uint32_t id);

struct State {
    struct Event {
        std::uint32_t id = 0;
        bool set = false;
    };
    struct Line {
        std::uint32_t id = 0;
        std::uint32_t enabledAt = 0;  // place (one byte)
        bool enabled = false;
    };
    std::vector<Event> events;
    std::vector<Line> lines;

    // An event the game has not met yet is not in the file.
    bool Set(std::uint32_t event) const;
    const Line* Find(std::uint32_t id) const;
};
std::optional<State> ParseState(std::span<const std::uint8_t> data);

}  // namespace ddmod::game::dialogs
