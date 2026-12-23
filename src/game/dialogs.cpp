#include "game/dialogs.h"

#include <cstring>

namespace ddmod::game::dialogs {
namespace {

// Limits far above the game's numbers, against reading nonsense.
constexpr std::uint32_t kMaxDialogs = 10000;
constexpr std::uint32_t kMaxNodes = 100000;
constexpr std::uint32_t kMaxEntries = 10000;
constexpr std::uint32_t kMaxName = 1024;
constexpr std::uint32_t kStateVersion = 1;

class Reader {
public:
    explicit Reader(std::span<const std::uint8_t> data) : data_(data) {}
    bool Good() const { return good_; }
    bool AtEnd() const { return good_ && at_ == data_.size(); }
    std::uint32_t At() const { return static_cast<std::uint32_t>(at_); }
    void Skip(std::size_t bytes) {
        if (good_ && bytes <= data_.size() - at_) at_ += bytes;
        else good_ = false;
    }
    std::uint32_t U32() {
        std::uint32_t value = 0;
        const std::size_t from = at_;
        Skip(sizeof(value));
        if (good_) std::memcpy(&value, data_.data() + from, sizeof(value));
        return value;
    }
    std::uint8_t U8() {
        const std::size_t from = at_;
        Skip(1);
        return good_ ? data_[from] : std::uint8_t{0};
    }
    std::uint32_t Count(std::uint32_t limit) {
        const std::uint32_t count = U32();
        if (count > limit) good_ = false;
        return good_ ? count : 0;
    }

private:
    std::span<const std::uint8_t> data_;
    std::size_t at_ = 0;
    bool good_ = true;
};

void Read(Reader& in, std::uint32_t& value) { value = in.U32(); }
void Read(Reader& in, Link& link) {
    link.type = in.U32();
    link.node = in.U32();
}
template <typename T>
void Read(Reader& in, List<T>& list) {
    list.at = in.At();
    const std::uint32_t count = in.Count(kMaxEntries);
    for (std::uint32_t i = 0; i < count && in.Good(); ++i) Read(in, list.entries.emplace_back());
    list.end = in.At();
}

}  // namespace

std::optional<std::vector<Node>> ParseDialogs(std::span<const std::uint8_t> data) {
    Reader in(data);
    std::vector<Node> nodes;
    in.Skip(3 * sizeof(std::uint32_t));
    const std::uint32_t dialogs = in.Count(kMaxDialogs);
    for (std::uint32_t d = 0; d < dialogs && in.Good(); ++d) {
        const std::uint32_t dialog = in.U32();
        const std::uint32_t count = in.Count(kMaxNodes);
        for (std::uint32_t i = 0; i < count && in.Good(); ++i) {
            Node node;
            node.id = in.U32();
            if (node.id >> 16 != dialog) return std::nullopt;
            in.U32();  // text
            node.greeting = in.U32() != 0;
            in.Skip(in.Count(kMaxName));  // voice file
            in.Skip(2 * sizeof(std::uint32_t));
            for (auto* list : {&node.show, &node.hide, &node.set, &node.clear}) Read(in, *list);
            node.endsTalk = in.U32() != 0;
            in.Skip(3 * sizeof(std::uint32_t));  // once only, priority, order
            node.enabled = in.U32() != 0;
            Read(in, node.links);
            nodes.push_back(std::move(node));
        }
    }
    if (!in.AtEnd() || nodes.empty()) return std::nullopt;
    return nodes;
}

const Node* Find(const std::vector<Node>& nodes, std::uint32_t id) {
    const Node* found = nullptr;
    for (const Node& node : nodes) {
        if (node.id != id) continue;
        if (found) return nullptr;
        found = &node;
    }
    return found;
}

bool State::Set(std::uint32_t event) const {
    for (const Event& e : events) {
        if (e.id == event) return e.set;
    }
    return false;
}

const State::Line* State::Find(std::uint32_t id) const {
    for (const Line& line : lines) {
        if (line.id == id) return &line;
    }
    return nullptr;
}

std::optional<State> ParseState(std::span<const std::uint8_t> data) {
    Reader in(data);
    State state;
    if (in.U32() != kStateVersion) return std::nullopt;
    const std::uint32_t events = in.Count(kMaxNodes);
    for (std::uint32_t i = 0; i < events && in.Good(); ++i) {
        const std::uint32_t id = in.U32();
        state.events.push_back({id, in.U8() != 0});
    }
    const std::uint32_t lines = in.Count(kMaxNodes);
    for (std::uint32_t i = 0; i < lines && in.Good(); ++i) {
        const std::uint32_t id = in.U32();
        in.Skip(2);  // greeting, seen
        const std::uint32_t at = in.At();
        state.lines.push_back({id, at, in.U8() != 0});
    }
    if (!in.AtEnd()) return std::nullopt;
    return state;
}

}  // namespace ddmod::game::dialogs
