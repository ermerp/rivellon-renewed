#include "game/story.h"

#include <algorithm>
#include <bit>
#include <cstring>

namespace ddmod::game::story {
namespace {

constexpr std::uint8_t kMask = 0xAD;  // every text is stored xor this, its end too
constexpr std::uint8_t kMajor = 1, kMinor = 4;
constexpr std::size_t kVersionSize = 128;
constexpr int kMaxConditions = 64;

// Reads forward; after the first read beyond the end (or a Fail) everything gives 0.
class Reader {
public:
    explicit Reader(std::span<const std::uint8_t> data) : data_(data) {}

    std::uint32_t At() const { return static_cast<std::uint32_t>(at_); }
    bool Ok() const { return ok_; }
    bool AtEnd() const { return ok_ && at_ == data_.size(); }
    void Fail() { ok_ = false; }

    void Skip(std::size_t count) {
        if (!ok_ || count > data_.size() - at_) ok_ = false;
        else at_ += count;
    }
    std::uint8_t Byte() {
        const std::size_t at = at_;
        Skip(1);
        return ok_ ? data_[at] : std::uint8_t{0};
    }
    std::uint32_t Number() {
        const std::size_t at = at_;
        Skip(4);
        std::uint32_t value = 0;
        if (ok_) std::memcpy(&value, data_.data() + at, sizeof(value));
        return value;
    }
    // The count of a list whose entries take at least `size` bytes each.
    std::uint32_t Count(std::size_t size) {
        const std::uint32_t count = Number();
        if (ok_ && count > (data_.size() - at_) / size) ok_ = false;
        return ok_ ? count : 0;
    }
    // With the end mark.
    Range Text(std::uint8_t mark = kMask) {
        const std::uint32_t begin = At();
        if (!ok_) return {};
        const void* end = std::memchr(data_.data() + at_, mark, data_.size() - at_);
        if (!end) {
            ok_ = false;
            return {};
        }
        at_ = static_cast<std::size_t>(static_cast<const std::uint8_t*>(end) - data_.data()) + 1;
        return {begin, At()};
    }
    Connection Wire() {
        Connection wire;
        wire.node = Number();
        wire.side = Number();
        wire.goal = Number();
        return wire;
    }
    Range Value() {
        const std::uint32_t begin = At();
        const std::uint8_t form = Byte();
        const std::uint32_t type = Number();
        if (form == 0x31) {
            Skip(4);
        } else if (form != 0x30) {
            Fail();
        } else if (type == 1 || type == 2) {
            Skip(4);
        } else if (type == 3) {
            if (Byte() != 0) Text();
        } else if (type != 0) {
            Text();
        }
        return {begin, At()};
    }
    List Actions() {
        List list;
        list.count = At();
        const std::uint32_t count = Count(5);
        list.entries.reserve(count);
        for (std::uint32_t i = 0; i < count && ok_; ++i) {
            const std::uint32_t begin = At();
            const Range name = Text();
            if (name.end - name.begin > 1) {
                if (Byte() != 0) {
                    const int parameters = Byte();
                    for (int p = 0; p < parameters && ok_; ++p) {
                        const bool variable = Byte() == 1;
                        Value();
                        Skip(variable ? 6 : 3);
                    }
                }
                Skip(1);  // "not"
            }
            Skip(4);  // the goal it completes
            list.entries.push_back({begin, At()});
        }
        list.end = At();
        return list;
    }

private:
    std::span<const std::uint8_t> data_;
    std::size_t at_ = 0;
    bool ok_ = true;
};

}  // namespace

void Append(Blob& to, const Blob& bytes) { to.insert(to.end(), bytes.begin(), bytes.end()); }

Blob Number(std::uint32_t value) {
    Blob bytes(sizeof(value));
    std::memcpy(bytes.data(), &value, sizeof(value));
    return bytes;
}

Blob Name(std::string_view name) {
    Blob bytes;
    bytes.reserve(name.size() + 1);
    for (const char c : name) bytes.push_back(static_cast<std::uint8_t>(c) ^ kMask);
    bytes.push_back(kMask);
    return bytes;
}

Blob Object(std::uint32_t type, std::string_view name) {
    Blob bytes{0x30};
    Append(bytes, Number(type));
    Append(bytes, Name(name));
    return bytes;
}

Blob Integer(std::int32_t value) {
    Blob bytes{0x30};
    Append(bytes, Number(kInteger));
    Append(bytes, Number(static_cast<std::uint32_t>(value)));
    return bytes;
}

Blob Float(float value) {
    Blob bytes{0x30};
    Append(bytes, Number(kFloat));
    Append(bytes, Number(std::bit_cast<std::uint32_t>(value)));
    return bytes;
}

Blob String(std::string_view text) {
    Blob bytes{0x30};
    Append(bytes, Number(kString));
    bytes.push_back(1);
    Append(bytes, Name(text));
    return bytes;
}

Blob Action(std::string_view name, const std::vector<Blob>& parameters) {
    Blob bytes = Name(name);
    bytes.push_back(1);
    bytes.push_back(static_cast<std::uint8_t>(parameters.size()));
    for (const Blob& parameter : parameters) {
        bytes.push_back(0);
        Append(bytes, parameter);
        Append(bytes, {1, 0, 0});
    }
    bytes.push_back(0);
    Append(bytes, Number(0));
    return bytes;
}

Blob Not(Blob action) {
    action[action.size() - 5] = 1;  // before the number of the goal
    return action;
}

Blob GoalCompleted(std::uint32_t goal) {
    Blob bytes = Name("");
    Append(bytes, Number(goal));
    return bytes;
}

Blob Wire(const Connection& connection) {
    Blob bytes = Number(connection.node);
    Append(bytes, Number(connection.side));
    Append(bytes, Number(connection.goal));
    return bytes;
}

std::optional<Story> Story::Parse(std::span<const std::uint8_t> data) {
    Story story;
    story.data_ = data;
    Reader in(data);

    // Header: a byte, the description, the format, the story's version, flags.
    in.Skip(1);
    in.Text(0);
    if (in.Byte() != kMajor || in.Byte() != kMinor) return std::nullopt;
    in.Skip(2);
    in.Skip(kVersionSize);
    in.Skip(4);

    // Names of persons, objects, places.
    for (std::uint32_t i = in.Count(18); i > 0 && in.Ok(); --i) {
        in.Text();
        in.Skip(17);
    }

    for (std::uint32_t i = in.Count(39); i > 0 && in.Ok(); --i) {
        Function function;
        in.Skip(4);
        function.wires = in.At();
        in.Skip(4);
        function.calls = in.At();
        in.Skip(4);
        function.node = in.Number();
        in.Skip(17);
        function.name = in.Text();
        in.Skip(in.Number());
        function.arity = in.Byte();
        for (std::uint32_t value = 0; value < function.arity && in.Ok(); ++value) function.types.push_back(in.Number());
        story.functions_.push_back(std::move(function));
    }

    story.nodeCount_ = in.At();
    const std::uint32_t nodeCount = in.Count(10);
    story.nodes_.reserve(nodeCount);
    for (std::uint32_t number = 1; number <= nodeCount && in.Ok(); ++number) {
        Node node;
        node.bytes.begin = in.At();
        node.kind = in.Byte();
        if (in.Number() != number) in.Fail();
        in.Skip(4);
        node.name = in.Text();
        if (node.name.end - node.name.begin > 1) node.arity = in.Byte();
        const auto source = [&] {
            node.sourceAt = in.At();
            node.source = in.Number();
            node.sourceWire = in.Wire();
            node.sourceDepth = in.Byte();
        };
        switch (node.kind) {
            case kFact:
            case kEvent: {
                node.wireCount = in.At();
                const std::uint32_t wires = in.Count(12);
                node.wires.reserve(wires);
                for (std::uint32_t i = 0; i < wires; ++i) node.wires.push_back(in.Wire());
                node.wiresEnd = in.At();
                break;
            }
            case 3:
            case 8:
                break;
            case kAnd:
            case kAndNot:
                node.nextAt = in.At();
                node.next = in.Wire();
                node.leftAt = in.At();
                node.left = in.Number();
                node.right = in.Number();
                node.leftAdaptor = in.Number();
                node.rightAdaptor = in.Number();
                source();
                in.Skip(17);  // the same for the right input
                break;
            case kCompare:
                node.nextAt = in.At();
                node.next = in.Wire();
                node.leftAt = in.At();
                node.left = in.Number();
                node.leftAdaptor = in.Number();
                source();
                in.Skip(2);
                in.Value();
                in.Value();
                in.Skip(4);
                break;
            case kRule:
                in.Wire();
                node.leftAt = in.At();
                node.left = in.Number();
                node.leftAdaptor = in.Number();
                source();
                node.actions = in.Actions();
                node.variableCount = in.At();
                node.variables = in.Byte();
                for (int i = 0; i < node.variables && in.Ok(); ++i) {
                    in.Skip(1);
                    in.Value();
                    in.Skip(6);
                }
                node.variablesEnd = in.At();
                node.line = in.Number();
                break;
            default:
                in.Fail();
        }
        node.bytes.end = in.At();
        story.nodes_.push_back(std::move(node));
    }
    story.nodesEnd_ = in.At();

    story.adaptorCount_ = in.At();
    const std::uint32_t adaptorCount = in.Count(7);
    story.adaptors_.reserve(adaptorCount);
    for (std::uint32_t number = 1; number <= adaptorCount && in.Ok(); ++number) {
        Adaptor adaptor;
        if (in.Number() != number) in.Fail();
        adaptor.fixedCount = in.At();
        const int fixed = in.Byte();
        for (int i = 0; i < fixed && in.Ok(); ++i) {
            Adaptor::Fixed value;
            value.entry.begin = in.At();
            value.column = in.Byte();
            value.value = in.Value();
            value.entry.end = in.At();
            adaptor.fixed.push_back(value);
        }
        const std::uint32_t columns = in.Byte();
        adaptor.columns = {in.At(), in.At() + columns};
        in.Skip(columns);
        in.Skip(in.Byte() * std::size_t{2});
        story.adaptors_.push_back(std::move(adaptor));
    }
    story.adaptorsEnd_ = in.At();

    // Facts.
    for (std::uint32_t i = in.Count(9); i > 0 && in.Ok(); --i) {
        in.Skip(4);
        in.Skip(in.Byte() * std::size_t{4});
        for (std::uint32_t row = in.Count(1); row > 0 && in.Ok(); --row) {
            for (int value = in.Byte(); value > 0 && in.Ok(); --value) in.Value();
        }
    }

    for (std::uint32_t i = in.Count(23); i > 0 && in.Ok(); --i) {
        Goal goal;
        goal.id = in.Number();
        goal.name = in.Text();
        in.Skip(1);
        in.Skip(in.Count(4) * std::size_t{4});
        in.Skip(in.Count(4) * std::size_t{4});
        in.Skip(1);
        goal.init = in.Actions();
        goal.exit = in.Actions();
        story.goals_.push_back(std::move(goal));
    }
    in.Actions();
    if (!in.AtEnd()) return std::nullopt;

    // Every number must lead somewhere.
    const auto nodeOk = [&](std::uint32_t number) { return number >= 1 && number <= nodeCount; };
    const auto adaptorOk = [&](std::uint32_t number) { return number >= 1 && number <= adaptorCount; };
    for (const Function& function : story.functions_) {
        if (function.node > nodeCount) return std::nullopt;
    }
    story.ruleGoals_.assign(nodeCount, 0);
    const auto wireOk = [&](const Connection& wire) {
        if (!nodeOk(wire.node)) return false;
        if (story.NodeAt(wire.node).kind == kRule) story.ruleGoals_[wire.node - 1] = wire.goal;
        return true;
    };
    for (const Node& node : story.nodes_) {
        for (const Connection& wire : node.wires) {
            if (!wireOk(wire)) return std::nullopt;
        }
        const bool joins = node.kind == kAnd || node.kind == kAndNot;
        if (joins || node.kind == kCompare || node.kind == kRule) {
            if (!nodeOk(node.left) || !adaptorOk(node.leftAdaptor)) return std::nullopt;
        }
        if ((joins || node.kind == kCompare) && !wireOk(node.next)) return std::nullopt;
        if (joins && (!nodeOk(node.right) || !adaptorOk(node.rightAdaptor))) return std::nullopt;
    }
    return story;
}

bool Story::Is(const Range& range, const Blob& bytes) const {
    return range.end - range.begin == bytes.size() &&
           std::equal(bytes.begin(), bytes.end(), data_.begin() + range.begin);
}

const Function* Story::FindFunction(std::string_view name, std::uint32_t arity) const {
    const Blob wanted = Name(name);
    const Function* found = nullptr;
    for (const Function& function : functions_) {
        if (function.arity != arity || !Is(function.name, wanted)) continue;
        if (found) return nullptr;
        found = &function;
    }
    return found;
}

const Goal* Story::FindGoal(std::string_view name) const {
    const Blob wanted = Name(name);
    const Goal* found = nullptr;
    for (const Goal& goal : goals_) {
        if (!Is(goal.name, wanted)) continue;
        if (found) return nullptr;
        found = &goal;
    }
    return found;
}

std::vector<std::uint32_t> Story::RulesOf(const Goal& goal) const {
    std::vector<std::uint32_t> rules;
    for (std::uint32_t number = 1; number <= nodes_.size(); ++number) {
        if (ruleGoals_[number - 1] == goal.id) rules.push_back(number);
    }
    return rules;
}

int Story::Find(const List& actions, const Blob& action) const {
    int found = -1;
    for (std::size_t i = 0; i < actions.entries.size(); ++i) {
        if (!Is(actions.entries[i], action)) continue;
        if (found >= 0) return -1;
        found = static_cast<int>(i);
    }
    return found;
}

std::uint32_t Story::RuleWith(const Goal& goal, const Blob& action) const {
    std::uint32_t found = 0;
    for (const std::uint32_t rule : RulesOf(goal)) {
        const List& actions = NodeAt(rule).actions;
        const auto same = [&](const Range& entry) { return Is(entry, action); };
        if (std::none_of(actions.entries.begin(), actions.entries.end(), same)) continue;
        if (found) return 0;
        found = rule;
    }
    return found;
}

std::vector<Condition> Story::ConditionsOf(std::uint32_t rule) const {
    std::vector<Condition> conditions;
    std::uint32_t number = NodeAt(rule).left;
    std::uint32_t adaptor = NodeAt(rule).leftAdaptor;
    for (int depth = 0; depth < kMaxConditions; ++depth) {
        const Node& node = NodeAt(number);
        if (node.kind != kAnd && node.kind != kAndNot) {
            if (node.kind != kFact && node.kind != kEvent) return {};
            conditions.push_back({false, number, adaptor, 0});
            std::reverse(conditions.begin(), conditions.end());
            return conditions;
        }
        conditions.push_back({node.kind == kAndNot, node.right, node.rightAdaptor, number});
        number = node.left;
        adaptor = node.leftAdaptor;
    }
    return {};
}

bool Story::Matches(const Condition& condition, bool negated, std::string_view name,
                    const std::vector<Blob>& values) const {
    const Node& node = NodeAt(condition.node);
    if (condition.negated != negated || node.arity != values.size() || !Is(node.name, Name(name))) return false;
    const Adaptor& adaptor = AdaptorAt(condition.adaptor);
    if (adaptor.columns.end - adaptor.columns.begin < values.size()) return false;
    std::size_t wanted = 0;
    for (std::size_t column = 0; column < values.size(); ++column) {
        if (data_[adaptor.columns.begin + column] != 0xFF) return false;  // a variable
        if (values[column].empty()) continue;
        ++wanted;
        const auto fits = [&](const Adaptor::Fixed& fixed) {
            return fixed.column == column && Is(fixed.value, values[column]);
        };
        if (std::none_of(adaptor.fixed.begin(), adaptor.fixed.end(), fits)) return false;
    }
    return adaptor.fixed.size() == wanted;
}

std::optional<Blob> Apply(std::span<const std::uint8_t> data, std::vector<Change> changes) {
    std::stable_sort(changes.begin(), changes.end(), [](const Change& a, const Change& b) {
        return a.at != b.at ? a.at < b.at : a.remove == 0 && b.remove != 0;
    });
    Blob result;
    std::size_t size = data.size();
    for (const Change& change : changes) size += change.insert.size();
    result.reserve(size);
    std::size_t at = 0;
    for (const Change& change : changes) {
        if (change.at < at || change.at > data.size() || change.remove > data.size() - change.at) return std::nullopt;
        result.insert(result.end(), data.begin() + at, data.begin() + change.at);
        Append(result, change.insert);
        at = std::size_t{change.at} + change.remove;
    }
    result.insert(result.end(), data.begin() + at, data.end());
    return result;
}

}  // namespace ddmod::game::story
