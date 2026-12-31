#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace ddmod::game::story {

// Reader for the game's story files (story.000, Osiris 1.4; docs/re/story-fixes.md). It keeps the
// places of the parts a rule consists of, so that a fix can replace exactly those bytes; everything
// else of the file stays as it is. Names and values are compared in the form they have in the file.

using Blob = std::vector<std::uint8_t>;

struct Range {
    std::uint32_t begin = 0;
    std::uint32_t end = 0;
};

// Types of values.
inline constexpr std::uint32_t kInteger = 1;
inline constexpr std::uint32_t kFloat = 2;
inline constexpr std::uint32_t kString = 3;
inline constexpr std::uint32_t kNpc = 4;
inline constexpr std::uint32_t kObject = 5;
inline constexpr std::uint32_t kDialog = 6;
inline constexpr std::uint32_t kRegion = 7;
inline constexpr std::uint32_t kLocation = 8;
inline constexpr std::uint32_t kObjectClass = 10;
inline constexpr std::uint32_t kDialogEvent = 11;
inline constexpr std::uint32_t kEngine = 12;

// Kinds of nodes.
inline constexpr std::uint8_t kFact = 1;
inline constexpr std::uint8_t kEvent = 2;
inline constexpr std::uint8_t kAnd = 4;
inline constexpr std::uint8_t kAndNot = 5;
inline constexpr std::uint8_t kCompare = 6;
inline constexpr std::uint8_t kRule = 7;

// The file's form of a number, a name, a value, an action and "this goal is completed".
Blob Number(std::uint32_t value);
Blob Name(std::string_view name);
Blob Object(std::uint32_t type, std::string_view name);
Blob Integer(std::int32_t value);
Blob Float(float value);
Blob String(std::string_view text);
Blob Action(std::string_view name, const std::vector<Blob>& parameters);
Blob Not(Blob action);  // takes the fact away
Blob GoalCompleted(std::uint32_t goal);
void Append(Blob& to, const Blob& bytes);

// A wire from a node to the next one: node, input (0 rule, 1 left, 2 right), goal of the rule.
struct Connection {
    std::uint32_t node = 0;
    std::uint32_t side = 0;
    std::uint32_t goal = 0;
    bool operator==(const Connection&) const = default;
};
Blob Wire(const Connection& connection);

// A list in the file: where its count stands, and its entries.
struct List {
    std::uint32_t count = 0;  // place of the count
    std::vector<Range> entries;
    std::uint32_t end = 0;
};

struct Function {
    Range name;
    std::uint32_t arity = 0;
    std::vector<std::uint32_t> types;  // of its values
    std::uint32_t wires = 0;  // place: number of conditions that use it
    std::uint32_t calls = 0;  // place: number of actions that use it
    std::uint32_t node = 0;
};

struct Node {
    std::uint8_t kind = 0;
    Range name;
    std::uint8_t arity = 0;
    // Facts and events: wires to the conditions and rules.
    std::uint32_t wireCount = 0;  // place of the count
    std::vector<Connection> wires;
    std::uint32_t wiresEnd = 0;
    // Conditions and rules.
    std::uint32_t nextAt = 0;  // place of the wire (conditions)
    Connection next;
    std::uint32_t leftAt = 0;  // place
    std::uint32_t left = 0;
    std::uint32_t right = 0;
    std::uint32_t leftAdaptor = 0;
    std::uint32_t rightAdaptor = 0;
    std::uint32_t sourceAt = 0;  // place: fact that feeds the left input, its wire, one more byte
    std::uint32_t source = 0;
    Connection sourceWire;
    std::uint8_t sourceDepth = 0;
    // Rules.
    List actions;
    std::uint32_t variableCount = 0;  // place of the count (one byte)
    std::uint8_t variables = 0;
    std::uint32_t variablesEnd = 0;
    std::uint32_t line = 0;
    Range bytes;
};

// What a condition demands of the values: fixed values by column, and which columns it looks at.
struct Adaptor {
    struct Fixed {
        std::uint8_t column = 0;
        Range entry;  // column and value
        Range value;
    };
    std::uint32_t fixedCount = 0;  // place of the count (one byte)
    std::vector<Fixed> fixed;
    Range columns;  // per column the variable, 0xFF = none; may be longer than the condition
};

struct Goal {
    std::uint32_t id = 0;
    Range name;
    List init;
    List exit;
};

// One condition of a rule, in the order of the rule.
struct Condition {
    bool negated = false;
    std::uint32_t node = 0;     // the fact or event
    std::uint32_t adaptor = 0;
    std::uint32_t join = 0;     // the condition node it enters, 0 = the first one
};

class Story {
public:
    // The data must outlive the result. nullopt: not a story of this version, or anything unexpected in it.
    static std::optional<Story> Parse(std::span<const std::uint8_t> data);

    std::span<const std::uint8_t> Data() const { return data_; }
    bool Is(const Range& range, const Blob& bytes) const;

    const std::vector<Function>& Functions() const { return functions_; }
    // Index = number - 1.
    const std::vector<Node>& Nodes() const { return nodes_; }
    const std::vector<Adaptor>& Adaptors() const { return adaptors_; }
    const Node& NodeAt(std::uint32_t number) const { return nodes_[number - 1]; }
    const Adaptor& AdaptorAt(std::uint32_t number) const { return adaptors_[number - 1]; }
    std::uint32_t NodeCountAt() const { return nodeCount_; }
    std::uint32_t NodesEnd() const { return nodesEnd_; }
    std::uint32_t AdaptorCountAt() const { return adaptorCount_; }
    std::uint32_t AdaptorsEnd() const { return adaptorsEnd_; }

    // nullptr if there is none or more than one.
    const Function* FindFunction(std::string_view name, std::uint32_t arity) const;
    const Goal* FindGoal(std::string_view name) const;

    // The rules of a goal, as node numbers.
    std::vector<std::uint32_t> RulesOf(const Goal& goal) const;
    // The only rule of a goal that contains this action; 0 if there is none or more than one.
    std::uint32_t RuleWith(const Goal& goal, const Blob& action) const;
    // Position of an action in a list, -1 if it is not there exactly once.
    int Find(const List& actions, const Blob& action) const;
    // Empty if the rule also compares numbers.
    std::vector<Condition> ConditionsOf(std::uint32_t rule) const;

    // Whether a condition is the named fact or event with these values; an empty value = any.
    bool Matches(const Condition& condition, bool negated, std::string_view name,
                 const std::vector<Blob>& values) const;

private:
    std::span<const std::uint8_t> data_;
    std::vector<Function> functions_;
    std::vector<Node> nodes_;
    std::vector<Adaptor> adaptors_;
    std::vector<Goal> goals_;
    std::vector<std::uint32_t> ruleGoals_;  // by node, 0 = no rule
    std::uint32_t nodeCount_ = 0;
    std::uint32_t nodesEnd_ = 0;
    std::uint32_t adaptorCount_ = 0;
    std::uint32_t adaptorsEnd_ = 0;
};

// Changes to a file: at `at`, `remove` bytes are replaced. What is only put in at a place comes before a
// replacement at the same place, in the order of the list.
struct Change {
    std::uint32_t at = 0;
    std::uint32_t remove = 0;
    Blob insert;
};
// nullopt if two changes overlap or one lies outside.
std::optional<Blob> Apply(std::span<const std::uint8_t> data, std::vector<Change> changes);

}  // namespace ddmod::game::story
