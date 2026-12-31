#include "features/storyfixes.h"

#include <algorithm>
#include <chrono>
#include <exception>
#include <map>
#include <optional>
#include <string>
#include <utility>

#include <windows.h>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/tempcopy.h"
#include "game/story.h"

namespace ddmod::features {
namespace {

using namespace game::story;

enum class State {
    Unknown,  // not what is expected
    Needed,   // the faulty rule; the changes have been added
    Present,  // right already
};
const Blob kAny;  // no fixed value

constexpr std::int32_t kDisappearsWhenUsed = 9;  // property of an object
constexpr std::int32_t kMapVerdistis = 1;

Blob Npc(std::string_view name) { return Object(kNpc, name); }
Blob Dialog(std::string_view name) { return Object(kDialog, name); }
Blob Event(std::string_view name) { return Object(kDialogEvent, name); }
Blob Engine() { return Object(kEngine, "ENGINE_GAME"); }

struct Expected {
    bool negated;
    std::string_view name;
    std::vector<Blob> values;
};

bool ConditionsAre(const Story& story, const std::vector<Condition>& conditions, const std::vector<Expected>& expected) {
    if (conditions.size() != expected.size()) return false;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        if (!story.Matches(conditions[i], expected[i].negated, expected[i].name, expected[i].values)) return false;
    }
    return true;
}

std::uint32_t ValueAt(const Story& story, std::uint32_t at) {
    std::uint32_t value = 0;
    if (at + sizeof(value) <= story.Data().size()) memcpy(&value, story.Data().data() + at, sizeof(value));
    return value;
}

// What the fixes change in a story. Several fixes may add nodes and count up the same number.
class Changes {
public:
    explicit Changes(const Story& story) : story_(&story) {}

    void Edit(std::uint32_t at, std::uint32_t remove, const Blob& bytes) { edits_.push_back({at, remove, bytes}); }
    void Replace(std::uint32_t at, const Blob& bytes) { Edit(at, static_cast<std::uint32_t>(bytes.size()), bytes); }
    void Insert(std::uint32_t at, const Blob& bytes) { Edit(at, 0, bytes); }
    void Increase(std::uint32_t at) { ++increases_[at]; }
    void Decrease(std::uint32_t at) { --increases_[at]; }

    // The number of the node or adaptor that is added next.
    std::uint32_t NewNode() { return static_cast<std::uint32_t>(story_->Nodes().size()) + ++nodeCount_; }
    std::uint32_t NewAdaptor() { return static_cast<std::uint32_t>(story_->Adaptors().size()) + ++adaptorCount_; }
    void AddNodes(const Blob& bytes) { Append(nodes_, bytes); }
    void AddAdaptors(const Blob& bytes) { Append(adaptors_, bytes); }
    std::uint32_t NodesAdded() const { return nodeCount_; }
    std::uint32_t AdaptorsAdded() const { return adaptorCount_; }

    std::vector<Change> List() const {
        std::vector<Change> all = edits_;
        auto increases = increases_;
        if (nodeCount_) {
            increases[story_->NodeCountAt()] += nodeCount_;
            all.push_back({story_->NodesEnd(), 0, nodes_});
        }
        if (adaptorCount_) {
            increases[story_->AdaptorCountAt()] += adaptorCount_;
            all.push_back({story_->AdaptorsEnd(), 0, adaptors_});
        }
        for (const auto& [at, by] : increases) all.push_back({at, 4, Number(ValueAt(*story_, at) + by)});
        return all;
    }

private:
    const Story* story_;
    std::vector<Change> edits_;
    std::map<std::uint32_t, std::uint32_t> increases_;  // place of a number, how much more (wraps for less)
    Blob nodes_, adaptors_;
    std::uint32_t nodeCount_ = 0, adaptorCount_ = 0;
};

// Puts an action into a list before entry `position` (the number of entries = at the end).
void AddAction(Changes& changes, const List& list, std::size_t position, const Blob& action) {
    changes.Increase(list.count);
    changes.Insert(position < list.entries.size() ? list.entries[position].begin : list.end, action);
}

// What the story compiler notes in a rule for each value that may be anything.
Blob UnusedVariable(std::uint32_t type, std::uint8_t index = 0) {
    Blob bytes{1, 0x30};
    Append(bytes, Number(type));
    if (type == kInteger || type == kFloat) Append(bytes, Number(0));
    else if (type == kString) bytes.push_back(0);
    else Append(bytes, Name(""));
    Append(bytes, {0, 0, 1, index, 1, 0});
    return bytes;
}

// An adaptor for a condition with these values (empty = any); without a condition for what is handed on.
std::uint32_t AddAdaptor(Changes& changes, const std::vector<Blob>& values) {
    const std::uint32_t number = changes.NewAdaptor();
    Blob fixed;
    std::uint8_t count = 0;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (values[i].empty()) continue;
        fixed.push_back(static_cast<std::uint8_t>(i));
        Append(fixed, values[i]);
        ++count;
    }
    Blob bytes = Number(number);
    bytes.push_back(count);
    Append(bytes, fixed);
    bytes.push_back(static_cast<std::uint8_t>(values.size()));
    bytes.insert(bytes.end(), values.size(), 0xFF);
    bytes.push_back(0);
    changes.AddAdaptors(bytes);
    return number;
}

// The fact that feeds an input. With several, the compiler names the nearest one, of equals the left one.
// A rule that starts with an event has none on the left side.
struct Source {
    std::uint32_t node = 0;
    Connection wire;
    std::uint8_t depth = 0;
};
Blob Bytes(const Source& source) {
    Blob bytes = Number(source.node);
    Append(bytes, Wire(source.wire));
    bytes.push_back(source.depth);
    return bytes;
}

// The head of a node without a name.
Blob NodeHead(std::uint8_t kind, std::uint32_t number) {
    Blob bytes{kind};
    Append(bytes, Number(number));
    Append(bytes, Number(0));
    Append(bytes, Name(""));
    return bytes;
}

// Wires a fact or event to a node that is added.
void AddWire(const Story& story, Changes& changes, const Function& function, const Connection& wire) {
    const Node& node = story.NodeAt(function.node);
    changes.Increase(node.wireCount);
    changes.Insert(node.wiresEnd, Wire(wire));
    changes.Increase(function.wires);
}

struct NewCondition {
    bool negated;
    const Function* function;
    std::vector<Blob> values;  // empty = any
};
struct NewAction {
    const Function* function;  // nullptr: moved here from another rule
    Blob bytes;
};

bool Usable(const Story& story, const Function* function) {
    if (!function || !function->node) return false;
    const std::uint8_t kind = story.NodeAt(function->node).kind;
    return kind == kFact || kind == kEvent;
}

// Adds a rule to a goal, laid out like the compiler's. The first condition (not negated) starts it, the
// others are facts; no value is handed on. `like`: a rule whose place in the source text is noted.
void AddRule(const Story& story, Changes& changes, const Goal& goal, const std::vector<NewCondition>& conditions,
             const std::vector<NewAction>& actions, std::uint32_t like) {
    const std::size_t joins = conditions.size() - 1;
    std::vector<std::uint32_t> numbers;
    for (std::size_t i = 0; i <= joins; ++i) numbers.push_back(changes.NewNode());
    const auto wireTo = [&](std::size_t i) { return Connection{numbers[i], i < joins ? 1u : 0u, goal.id}; };

    const Function& first = *conditions[0].function;
    std::uint32_t left = first.node, leftAdaptor = AddAdaptor(changes, conditions[0].values);
    Source source;
    if (story.NodeAt(first.node).kind == kFact) source = {first.node, wireTo(0), 1};
    AddWire(story, changes, first, wireTo(0));
    for (std::size_t i = 0; i < joins; ++i) {
        const NewCondition& condition = conditions[i + 1];
        const std::uint32_t right = condition.function->node;
        const std::uint32_t rightAdaptor = AddAdaptor(changes, condition.values);
        const Source fact{right, {numbers[i], 2, goal.id}, 1};
        Blob join = NodeHead(condition.negated ? kAndNot : kAnd, numbers[i]);
        Append(join, Wire(wireTo(i + 1)));
        for (const std::uint32_t value : {left, right, leftAdaptor, rightAdaptor}) Append(join, Number(value));
        Append(join, Bytes(source));
        Append(join, Bytes(fact));
        changes.AddNodes(join);
        AddWire(story, changes, *condition.function, fact.wire);
        if (source.node && source.depth > fact.depth) source = fact;
        if (source.node) ++source.depth;
        left = numbers[i];
        leftAdaptor = AddAdaptor(changes, {});
    }

    Blob rule = NodeHead(kRule, numbers[joins]);
    Append(rule, Wire({}));
    Append(rule, Number(left));
    Append(rule, Number(leftAdaptor));
    Append(rule, Bytes(source));
    Append(rule, Number(static_cast<std::uint32_t>(actions.size())));
    for (const NewAction& action : actions) {
        Append(rule, action.bytes);
        if (action.function) changes.Increase(action.function->calls);
    }
    Blob variables;
    std::uint8_t count = 0;
    for (const NewCondition& condition : conditions) {
        for (std::size_t i = 0; i < condition.values.size(); ++i) {
            if (condition.values[i].empty()) Append(variables, UnusedVariable(condition.function->types[i], count++));
        }
    }
    rule.push_back(count);
    Append(rule, variables);
    Append(rule, Number(story.NodeAt(like).line));
    changes.AddNodes(rule);
}

// Adds conditions, all of them facts, to the end of a rule that starts with an event. False: the rule is wired
// differently. Only once per rule.
bool AddConditions(const Story& story, Changes& changes, const Goal& goal, std::uint32_t rule,
                   const std::vector<NewCondition>& conditions) {
    const Node& node = story.NodeAt(rule);
    const Node& last = story.NodeAt(node.left);
    const Connection toRule{rule, 0, goal.id};
    if (node.source != 0 || conditions.empty()) return false;
    std::uint32_t wireAt = last.nextAt;
    if (last.kind == kEvent) {  // the event alone
        const auto wire = std::find(last.wires.begin(), last.wires.end(), toRule);
        if (wire == last.wires.end()) return false;
        wireAt = last.wireCount + 4 + 12 * static_cast<std::uint32_t>(wire - last.wires.begin());
    } else if ((last.kind != kAnd && last.kind != kAndNot) || last.next != toRule) {
        return false;
    }
    std::vector<std::uint32_t> numbers;
    for (const NewCondition& condition : conditions) {
        if (story.NodeAt(condition.function->node).kind != kFact) return false;
        numbers.push_back(changes.NewNode());
    }
    changes.Replace(wireAt, Wire({numbers[0], 1, goal.id}));
    std::uint32_t left = node.left;
    for (std::size_t i = 0; i < conditions.size(); ++i) {
        const Function& fact = *conditions[i].function;
        const Connection wire{numbers[i], 2, goal.id};
        // What the event has to look like stands in the rule, if there was no condition after it.
        const bool filters = i == 0 && last.kind == kEvent;
        const std::uint32_t leftAdaptor = filters ? node.leftAdaptor : AddAdaptor(changes, {});
        Blob added = NodeHead(conditions[i].negated ? kAndNot : kAnd, numbers[i]);
        Append(added, Wire(i + 1 < numbers.size() ? Connection{numbers[i + 1], 1, goal.id} : toRule));
        Append(added, Number(left));
        Append(added, Number(fact.node));
        Append(added, Number(leftAdaptor));
        Append(added, Number(AddAdaptor(changes, conditions[i].values)));
        Append(added, Bytes(Source{}));
        Append(added, Bytes(Source{fact.node, wire, 1}));
        changes.AddNodes(added);
        AddWire(story, changes, fact, wire);
        left = numbers[i];
    }
    changes.Replace(node.leftAt, Number(left));
    if (last.kind == kEvent) changes.Replace(node.leftAt + 4, Number(AddAdaptor(changes, {})));
    return true;
}

bool AddLastCondition(const Story& story, Changes& changes, const Goal& goal, std::uint32_t rule, bool negated,
                      const Function& fact, const std::vector<Blob>& values) {
    return AddConditions(story, changes, goal, rule, {{negated, &fact, values}});
}

// Pedro's scene starts on one clue of the caravan quest, but his dialog needs another. Without that one
// he has nothing to say, attacks, and the quest cannot be solved any more.
State BrokenWheel(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Pedro_Sewers");
    const std::uint32_t rule =
        goal ? story.RuleWith(*goal, Action("SetAndStartDialog", {Npc("NPC_Pedro"), Dialog("DIALOG_Pedro")})) : 0;
    if (!rule) return State::Unknown;
    const auto conditions = story.ConditionsOf(rule);
    const Blob wrong = Event("DIALOG_EVENT_caravan_player_knows_fate_of_caravan_members");
    const Blob right = Event("DIALOG_EVENT_caravan_has_clue2");
    const auto with = [&](const Blob& clue) {
        return ConditionsAre(story, conditions,
                             {{false, "NpcSees", {Npc("NPC_Hero"), Npc("NPC_Pedro")}},
                              {true, "DialogConditionTrue", {Event("DIALOG_EVENT_caravan_quest_end")}},
                              {false, "DialogConditionTrue", {clue}},
                              {true, "Triggered", {String("Hero spoke to Pedro")}},
                              {true, "Triggered", {String("Pedro talked once check")}}});
    };
    if (with(right)) return State::Present;
    if (!with(wrong)) return State::Unknown;
    const Range& value = story.AdaptorAt(conditions[2].adaptor).fixed[0].value;
    changes.Edit(value.begin, value.end - value.begin, right);
    return State::Needed;
}

// The storm around the talking tree stops when the hero leaves the region. The death of the tree ends
// the goal while he is inside, and its rules with it.
State Weather(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Talking Tree");
    const Blob stop = Action("StopStoryWeather", {Engine(), Integer(1)});
    const Function* function = story.FindFunction("StopStoryWeather", 2);
    if (!goal || !function || !story.RuleWith(*goal, stop)) return State::Unknown;
    if (story.Find(goal->exit, stop) >= 0) return State::Present;
    if (!goal->exit.entries.empty()) return State::Unknown;
    AddAction(changes, goal->exit, 0, stop);
    changes.Increase(function->calls);
    return State::Needed;
}

// The town crier's goal stays open after its scene, and leaving Glenborus starts it all over.
State TownCrier(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Dwarven_Towncrier");
    const std::uint32_t rule = goal ? story.RuleWith(*goal, Action("EndScene", {Integer(95)})) : 0;
    if (!rule ||
        !ConditionsAre(story, story.ConditionsOf(rule),
                       {{false, "CameraEvent", {Engine(), String("Dwarf Towncrier: End")}}})) {
        return State::Unknown;
    }
    const List& actions = story.NodeAt(rule).actions;
    const Blob completed = GoalCompleted(goal->id);
    if (story.Find(actions, completed) >= 0) return State::Present;
    if (!story.Is(actions.entries.back(), Action("ShiftToNpc", {Npc("NPC_Hero")}))) return State::Unknown;
    AddAction(changes, actions, actions.entries.size(), completed);
    return State::Needed;
}

// Ralph's second scene in his private room ends without giving camera and controls back to the hero.
State RalphCamera(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Ralph");
    const Blob end = Action("EndScene", {Integer(135)});
    const std::uint32_t rule = goal ? story.RuleWith(*goal, end) : 0;
    const Function* function = story.FindFunction("ShiftToNpc", 1);
    if (!rule || !function) return State::Unknown;
    const List& actions = story.NodeAt(rule).actions;
    const Blob shift = Action("ShiftToNpc", {Npc("NPC_Hero")});
    const int at = story.Find(actions, end);
    if (at < 0) return State::Unknown;
    if (story.Find(actions, shift) > at) return State::Present;
    const std::size_t next = static_cast<std::size_t>(at) + 1;
    if (next >= actions.entries.size() ||
        !story.Is(actions.entries[next],
                  Action("OverrideGuardDialog", {Dialog("DIALOG_Called_Guard_Disturb_peace")}))) {
        return State::Unknown;
    }
    AddAction(changes, actions, next, shift);
    changes.Increase(function->calls);
    return State::Needed;
}

// Joining the Merchants Guild for 10000 gold. The rule that checks the hero's gold before the talk with
// Malcolm waits for an event with one value, the game sends it with two. With that mended the fee would be
// taken at every further talk, so the rule that takes it also gets the condition "not paid yet". Both
// follow patch 1.34, down to the name of the mark.
State MerchantsGuild(const Story& story, Changes& changes) {
    const Goal* malcolm = story.FindGoal("Malcolm");
    const Goal* guild = story.FindGoal("Merchants_Guild");
    const Function* one = story.FindFunction("PreStartDialog", 1);
    const Function* two = story.FindFunction("PreStartDialog", 2);
    const Function* check = story.FindFunction("CheckMoneySetsDialogEvent", 1);
    const Function* triggered = story.FindFunction("Triggered", 1);
    if (!malcolm || !guild || !one || !two || !check || !triggered || !one->node || !two->node || !triggered->node) {
        return State::Unknown;
    }

    const Blob checkMoney = Action("CheckMoneySetsDialogEvent", {Dialog("DIALOG_Malcolm")});
    std::uint32_t oldCheck = 0;
    bool checks = false;
    for (const std::uint32_t rule : story.RulesOf(*malcolm)) {
        if (story.Find(story.NodeAt(rule).actions, checkMoney) < 0) continue;
        const auto conditions = story.ConditionsOf(rule);
        if (ConditionsAre(story, conditions, {{false, "PreStartDialog", {Npc("NPC_Malcolm"), kAny}}})) checks = true;
        else if (ConditionsAre(story, conditions, {{false, "PreStartDialog", {Npc("NPC_Malcolm")}}})) oldCheck = rule;
        else return State::Unknown;
    }

    const Blob pay = Action("RemoveFromInventory", {Npc("NPC_Hero"), Object(kObjectClass, "OBJECT_CLASS_Pile_of_gold"),
                                                    Integer(10000)});
    const Blob paidName = String("Player paid to enter thieves guild");
    const Blob paid = Action("Triggered", {paidName});
    const std::uint32_t rule = story.RuleWith(*guild, pay);
    if (!rule) return State::Unknown;
    const auto conditions = story.ConditionsOf(rule);
    std::vector<Expected> expected{
        {false, "DialogConditionTrue", {Event("DIALOG_EVENT_merchants_guild_player_is_member_of")}},
        {false, "DialogRunning", {Dialog("DIALOG_Malcolm"), kAny, kAny}},
        {true, "DialogConditionTrue", {Event("DIALOG_EVENT_maria_is_killed")}}};
    const Node& node = story.NodeAt(rule);
    const bool paysAlways = ConditionsAre(story, conditions, expected) && node.actions.entries.size() == 1;
    expected.push_back({true, "Triggered", {paidName}});
    const bool paysOnce = ConditionsAre(story, conditions, expected) && node.actions.entries.size() == 2 &&
                          story.Find(node.actions, paid) == 0;
    if (checks && paysOnce) return State::Present;
    if (checks || !oldCheck || !paysAlways) return State::Unknown;

    const std::uint32_t last = conditions[2].join;  // the last condition, leads to the rule
    const Node& join = story.NodeAt(last);
    if (join.next != Connection{rule, 0, guild->id} || node.sourceWire != Connection{last, 2, guild->id} ||
        !Usable(story, two) || !Usable(story, triggered)) {
        return State::Unknown;
    }

    // "Not paid yet" goes between the last condition and the rule.
    const std::uint32_t condition = changes.NewNode();
    changes.Replace(join.nextAt, Wire({condition, 1, guild->id}));
    Blob added = NodeHead(kAndNot, condition);
    Append(added, Wire({rule, 0, guild->id}));
    Append(added, Number(last));
    Append(added, Number(triggered->node));
    Append(added, Number(AddAdaptor(changes, {})));
    Append(added, Number(AddAdaptor(changes, {paidName})));
    Append(added, Bytes({node.source, node.sourceWire, node.sourceDepth}));
    Append(added, Bytes({triggered->node, {condition, 2, guild->id}, 1}));
    changes.AddNodes(added);
    changes.Replace(node.leftAt, Number(condition));
    changes.Replace(node.sourceAt, Number(triggered->node));
    changes.Replace(node.sourceAt + 4, Wire({condition, 2, guild->id}));
    AddAction(changes, node.actions, 0, paid);
    AddWire(story, changes, *triggered, {condition, 2, guild->id});
    changes.Increase(triggered->calls);

    // The check of the gold, on the event with two values.
    AddRule(story, changes, *malcolm, {{false, two, {Npc("NPC_Malcolm"), kAny}}}, {{check, checkMoney}}, oldCheck);
    return State::Needed;
}

// The cellar where Zombie Jake holds Elora: the scene stays open after its first part, from the entrance
// until the hero has found Jake, and nothing can be saved in between. As in patch 1.34 it ends after the
// first part and starts again for the second, which must not be saved in the middle either.
State ZombieJake(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Zombie Jake Poor Graveyard Cellar");
    const Function* started = story.FindFunction("DoStartScene", 1);
    const Function* triggered = story.FindFunction("Triggered", 1);
    const Function* start = story.FindFunction("StartScene", 1);
    const Function* end = story.FindFunction("EndScene", 1);
    if (!goal || !Usable(story, started) || !Usable(story, triggered) || !start || !end) return State::Unknown;

    const Blob scene = Integer(54), hero = Npc("NPC_Hero");
    const Blob found = String("Hero sees Zombie Jake");
    const Blob startScene = Action("StartScene", {scene}), endScene = Action("EndScene", {scene});
    const Blob camera = Action("MoveCameraToNpc", {Npc("NPC_Zombie_Jake"),
                                                   String("Cam to Zombie Jake poor graveyard cellar"), Integer(10)});
    const std::uint32_t first = story.RuleWith(
        *goal, Action("StartMonologue", {Engine(), String("MONO_Zombie Jake captured poor gravedigger")}));
    const std::uint32_t second = story.RuleWith(*goal, camera);
    const std::uint32_t arrival = story.RuleWith(*goal, Action("Triggered", {found}));
    std::uint32_t firstEnd = 0;
    for (const std::uint32_t rule : story.RulesOf(*goal)) {
        if (ConditionsAre(story, story.ConditionsOf(rule),
                          {{false, "MonologueEvent",
                            {Engine(), String("MONO_Zombie Jake captured poor gravedigger Ends")}}})) {
            if (firstEnd) return State::Unknown;
            firstEnd = rule;
        }
    }
    if (!first || !second || !arrival || !firstEnd ||
        !ConditionsAre(story, story.ConditionsOf(arrival),
                       {{false, "NpcEntersRegion", {hero, Object(kRegion, "REGION_poor_graveyard_cellar_abduction")}},
                        {true, "Triggered", {found}}})) {
        return State::Unknown;
    }
    const Node& firstNode = story.NodeAt(first);
    const List& firstEndActions = story.NodeAt(firstEnd).actions;
    const List& arrivalActions = story.NodeAt(arrival).actions;
    const auto firstWhen = story.ConditionsOf(first), secondWhen = story.ConditionsOf(second);
    if (second != arrival) {
        const bool right =
            ConditionsAre(story, firstWhen, {{false, "DoStartScene", {scene}}, {true, "Triggered", {found}}}) &&
            ConditionsAre(story, secondWhen, {{false, "DoStartScene", {scene}}, {false, "Triggered", {found}}}) &&
            story.Find(firstEndActions, endScene) >= 0 && story.Find(arrivalActions, startScene) >= 0;
        return right ? State::Present : State::Unknown;
    }
    if (!ConditionsAre(story, firstWhen, {{false, "DoStartScene", {scene}}}) || firstNode.source != 0 ||
        firstEndActions.entries.size() != 1 || arrivalActions.entries.size() != 2 ||
        story.Find(arrivalActions, camera) != 1) {
        return State::Unknown;
    }
    const Node& event = story.NodeAt(started->node);
    const auto wire = std::find(event.wires.begin(), event.wires.end(), Connection{first, 0, goal->id});
    if (wire == event.wires.end()) return State::Unknown;

    // The first part only while Jake has not been found: a condition between the event and the rule.
    const std::uint32_t condition = changes.NewNode();
    changes.Replace(event.wireCount + 4 + 12 * static_cast<std::uint32_t>(wire - event.wires.begin()),
                    Wire({condition, 1, goal->id}));
    Blob added = NodeHead(kAndNot, condition);
    Append(added, Wire({first, 0, goal->id}));
    Append(added, Number(started->node));
    Append(added, Number(triggered->node));
    Append(added, Number(firstNode.leftAdaptor));
    Append(added, Number(AddAdaptor(changes, {found})));
    Append(added, Bytes({}));
    Append(added, Bytes({triggered->node, {condition, 2, goal->id}, 1}));
    changes.AddNodes(added);
    AddWire(story, changes, *triggered, {condition, 2, goal->id});
    changes.Replace(firstNode.leftAt, Number(condition));
    changes.Replace(firstNode.leftAt + 4, Number(AddAdaptor(changes, {})));

    AddAction(changes, firstEndActions, 1, endScene);
    changes.Increase(end->calls);

    // When the hero comes to Jake the scene starts again, and the camera moves with it.
    const Range& moved = arrivalActions.entries[1];
    changes.Edit(moved.begin, moved.end - moved.begin, startScene);
    changes.Increase(start->calls);
    AddRule(story, changes, *goal, {{false, started, {scene}}, {false, triggered, {found}}}, {{nullptr, camera}}, arrival);
    return State::Needed;
}

// Joram is no story person, so the hero can attack and kill him. Patch 1.34 makes him one at the start of
// a new game; running games have that behind them, so it is done after a load (the game sends StoryStarts
// after each). Not if the story has made him the hero's enemy: that takes the protection from everyone.
State Joram(const Story& story, Changes& changes) {
    const Goal* joram = story.FindGoal("Joram");
    const Goal* persons = story.FindGoal("Story Npcs");
    const Function* loaded = story.FindFunction("StoryStarts", 2);
    const Function* dead = story.FindFunction("Dead", 1);
    const Function* isStory = story.FindFunction("IsStoryNpc", 1);
    const Function* enemy = story.FindFunction("NoReputationEffects", 1);
    const Function* set = story.FindFunction("SetStoryNpc", 2);
    if (!joram || !persons || !set || !Usable(story, loaded) || !Usable(story, dead) || !Usable(story, isStory) ||
        !Usable(story, enemy)) {
        return State::Unknown;
    }
    const Blob person = Npc("NPC_Joram");
    if (story.Find(joram->init, Action("SetStoryNpc", {person})) >= 0) return State::Present;
    const Blob protect = Action("SetStoryNpc", {person, Integer(1)});
    if (const std::uint32_t rule = story.RuleWith(*persons, protect)) {
        const bool right = ConditionsAre(story, story.ConditionsOf(rule),
                                         {{false, "StoryStarts", {Engine(), kAny}},
                                          {true, "IsStoryNpc", {person}},
                                          {true, "Dead", {person}},
                                          {true, "NoReputationEffects", {person}}});
        return right ? State::Present : State::Unknown;
    }
    const auto rules = story.RulesOf(*persons);
    if (rules.empty()) return State::Unknown;
    AddRule(story, changes, *persons,
            {{false, loaded, {Engine(), kAny}},
             {true, isStory, {person}},
             {true, dead, {person}},
             {true, enemy, {person}}},
            {{set, protect}}, rules.front());
    return State::Needed;
}

// Tipsix gets his key only when the hero hears of the poisoned harvest, and only while his goal is open.
// Exposed or dead before that, he never has it. Whether the key has been in anybody's hands is noted in
// ObjectState; the rules note it themselves at once, because the game reports it only later. They start
// with events only: the note is taken away and set anew whenever the key changes hands, and a rule that
// starts with a fact would run again at that moment.
State TipsixKey(const Story& story, Changes& changes) {
    const Goal* tipsix = story.FindGoal("Tipsix");
    const Goal* always = story.FindGoal("AAA_FirstGoal");  // never ends
    const Function* flag = story.FindFunction("DialogConditionTrue", 1);
    const Function* dead = story.FindFunction("Dead", 1);
    const Function* loaded = story.FindFunction("StoryStarts", 2);
    const Function* talked = story.FindFunction("DialogEnds", 3);
    const Function* killed = story.FindFunction("NpcKilled", 1);
    const Function* state = story.FindFunction("ObjectState", 2);
    const Function* put = story.FindFunction("PutObjectInInventory", 2);
    if (!tipsix || !always || !put || !Usable(story, flag) || !Usable(story, dead) || !Usable(story, loaded) ||
        !Usable(story, talked) || !Usable(story, killed) || !Usable(story, state)) {
        return State::Unknown;
    }
    const Blob orc = Npc("NPC_Tipsix"), hero = Npc("NPC_Hero"), key = Object(kObject, "OBJECT_key_bbinn_cellar");
    const Blob toOrc = Action("PutObjectInInventory", {orc, key});
    const Blob toHero = Action("PutObjectInInventory", {hero, key});
    const std::uint32_t rule = story.RuleWith(*tipsix, toOrc);
    if (!rule || !ConditionsAre(story, story.ConditionsOf(rule),
                                {{false, "DialogConditionTrue",
                                  {Event("DIALOG_EVENT_tipsix_player_finds_out_about_poisoned_harvest")}}})) {
        return State::Unknown;
    }
    const Blob exposed = Event("DIALOG_EVENT_tipsix_exposed");
    const Expected never{true, "ObjectState", {key, kAny}};
    const Expected talk{false, "DialogEnds", {kAny, hero, orc}}, exposure{false, "DialogConditionTrue", {exposed}};
    const Expected kill{false, "NpcKilled", {orc}};
    const Expected load{false, "StoryStarts", {Engine(), kAny}}, death{false, "Dead", {orc}};
    int found = 0, wrong = 0;
    for (const std::uint32_t number : story.RulesOf(*always)) {
        const List& actions = story.NodeAt(number).actions;
        const bool gives = story.Find(actions, toHero) >= 0;
        if (!gives && story.Find(actions, toOrc) < 0) continue;
        const auto when = story.ConditionsOf(number);
        const bool right =
            gives ? ConditionsAre(story, when, {kill, never}) || ConditionsAre(story, when, {load, death, never})
                  : ConditionsAre(story, when, {talk, exposure, never});
        ++(right ? found : wrong);
    }
    if (found || wrong) return found == 3 && !wrong ? State::Present : State::Unknown;

    const auto rules = story.RulesOf(*always);
    if (rules.empty()) return State::Unknown;
    const NewAction noted{state, Action("ObjectState", {key, String("in npc backpack")})};
    const NewCondition isNew{true, state, {key, kAny}};
    // Exposed: he fights, and has it with him.
    AddRule(story, changes, *always, {{false, talked, {kAny, hero, orc}}, {false, flag, {exposed}}, isNew},
            {noted, {put, toOrc}}, rules.front());
    // Dead without having been exposed: the hero has it from his body.
    AddRule(story, changes, *always, {{false, killed, {orc}}, isNew}, {noted, {put, toHero}}, rules.front());
    // Dead already in a running game: after the load.
    AddRule(story, changes, *always, {{false, loaded, {Engine(), kAny}}, {false, dead, {orc}}, isNew},
            {noted, {put, toHero}}, rules.front());
    return State::Needed;
}

// A key to Dr. Elrath's house lies outside it from the start of the game. A key is used up when it opens a
// door, and the house is locked again after the doctor has thrown the hero out: whoever found the key
// before that has none left for the second time. Patch 1.34 hides it at the start of a new game and shows
// it after that scene. Here it is hidden after every load (which includes a new game) until the scene,
// unless somebody has had it in his hands. An object that does not lie in the world cannot be hidden.
State ElrathKey(const Story& story, Changes& changes) {
    const Goal* elrath = story.FindGoal("Elrath");
    const Goal* start = story.FindGoal("INIT Main Map");
    const Function* loaded = story.FindFunction("StoryStarts", 2);
    const Function* state = story.FindFunction("ObjectState", 2);
    const Function* visible = story.FindFunction("SetObjectVisibility", 2);
    if (!elrath || !start || !visible || !Usable(story, loaded) || !Usable(story, state)) return State::Unknown;
    const Blob key = Object(kObject, "OBJECT_Z_Elrath_Frontdoor_Key"), doctor = Npc("NPC_Dr_Elrath");
    const Blob hide = Action("SetObjectVisibility", {key, Integer(0)});
    const Blob show = Action("SetObjectVisibility", {key, Integer(1)});
    const std::uint32_t thrownOut = story.RuleWith(*elrath, Action("EndScene", {Integer(72)}));
    if (!thrownOut || !ConditionsAre(story, story.ConditionsOf(thrownOut),
                                     {{false, "NpcScriptFrameFinished", {doctor, String("elrath kickout player")}}})) {
        return State::Unknown;
    }
    const List& actions = story.NodeAt(thrownOut).actions;
    if (story.Find(actions, GoalCompleted(elrath->id)) < 0) return State::Unknown;
    const std::uint32_t hides = story.RuleWith(*elrath, hide);
    const bool hidden =
        story.RuleWith(*start, hide) != 0 ||
        (hides && ConditionsAre(story, story.ConditionsOf(hides),
                                {{false, "StoryStarts", {Engine(), kAny}}, {true, "ObjectState", {key, kAny}}}));
    const bool shown = story.Find(actions, show) >= 0;
    if (hidden || shown || hides) return hidden && shown ? State::Present : State::Unknown;

    const int at = story.Find(actions, Action("SetStoryNpc", {Npc("NPC_Hero"), Integer(0)}));
    if (at < 0) return State::Unknown;
    AddAction(changes, actions, static_cast<std::size_t>(at) + 1, show);
    changes.Increase(visible->calls);
    AddRule(story, changes, *elrath, {{false, loaded, {Engine(), kAny}}, {true, state, {key, kAny}}}, {{visible, hide}},
            thrownOut);
    return State::Needed;
}

// The bottle of Rob's second test vanishes when it is used, and with it the test. Patch 1.34 takes that
// property away in the scene that prepares Verdistis; running games have it behind them. The engine changes
// only objects that lie on the hero's map, so it is done after a load and on arrival in Verdistis.
State RobBottle(const Story& story, Changes& changes) {
    const Goal* verdistis = story.FindGoal("INIT Verdistis");
    const Goal* always = story.FindGoal("AAA_FirstGoal");  // never ends
    const Function* loaded = story.FindFunction("StoryStarts", 2);
    const Function* arrived = story.FindFunction("MapChanged", 2);
    const Function* set = story.FindFunction("SetObjectBitProperty", 3);
    if (!verdistis || !always || !set || !Usable(story, loaded) || !Usable(story, arrived)) return State::Unknown;
    const Blob bottle = Object(kObject, "OBJECT_rob_test2_bottle");
    const Blob stays = Action("SetObjectBitProperty", {bottle, Integer(kDisappearsWhenUsed), Integer(0)});
    const std::uint32_t scene = story.RuleWith(*verdistis, Action("SetObjectVisibility", {bottle, Integer(0)}));
    if (!scene) return State::Unknown;
    if (story.Find(story.NodeAt(scene).actions, stays) >= 0) return State::Present;

    int found = 0, wrong = 0;
    for (const std::uint32_t rule : story.RulesOf(*always)) {
        if (story.Find(story.NodeAt(rule).actions, stays) < 0) continue;
        const auto when = story.ConditionsOf(rule);
        const bool right = ConditionsAre(story, when, {{false, "StoryStarts", {Engine(), kAny}}}) ||
                           ConditionsAre(story, when, {{false, "MapChanged", {Engine(), Integer(kMapVerdistis)}}});
        ++(right ? found : wrong);
    }
    if (found || wrong) return found == 2 && !wrong ? State::Present : State::Unknown;

    const auto rules = story.RulesOf(*always);
    if (rules.empty()) return State::Unknown;
    AddRule(story, changes, *always, {{false, loaded, {Engine(), kAny}}}, {{set, stays}}, rules.front());
    AddRule(story, changes, *always, {{false, arrived, {Engine(), Integer(kMapVerdistis)}}}, {{set, stays}},
            rules.front());
    return State::Needed;
}

// Victor and Antoinette walk away, and a timer takes both out of the world. Whoever is still walking then
// goes on from there, arrives at the end of the way and stands there for good. As in patch 1.34 each of
// them is taken away when their own way is over; the timer only gives the hero back to the player. The goal
// ends when all three are through.
State Victor(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Victor");
    const Function* arrived = story.FindFunction("NpcScriptFrameFinished", 2);
    const Function* triggered = story.FindFunction("Triggered", 1);
    if (!goal || !Usable(story, arrived) || !Usable(story, triggered)) return State::Unknown;
    const Blob end = Action("EndScene", {Integer(215)});
    const std::uint32_t timer = story.RuleWith(*goal, end);
    if (!timer || !ConditionsAre(story, story.ConditionsOf(timer),
                                 {{false, "TimerFinished", {Engine(), String("Victor leaves timer")}}})) {
        return State::Unknown;
    }
    struct Person {
        Blob npc, way, notStory, remove, gone;
        Person(std::string_view name, std::string_view path, std::string_view mark)
            : npc(Npc(name)), way(String(path)), notStory(Action("SetStoryNpc", {npc, Integer(0)})),
              remove(Action("DoRemoveNpc", {npc, Integer(0)})), gone(String(mark)) {}
    };
    const Person persons[] = {{"NPC_Victor", "Victor leave", "Victor removed"},
                              {"NPC_Antoinette", "Antoinette leave", "Antoinette removed"}};
    const Blob over = String("Victor scene completed");
    const Blob heroBack = Action("SetStoryNpc", {Npc("NPC_Hero"), Integer(0)});
    const Blob interfaceBack = Action("InterfaceDisabled", {Engine(), Integer(0)});
    const auto actionsAre = [&](std::uint32_t rule, const std::vector<Blob>& expected) {
        const auto& entries = story.NodeAt(rule).actions.entries;
        if (entries.size() != expected.size()) return false;
        for (std::size_t i = 0; i < expected.size(); ++i) {
            if (!story.Is(entries[i], expected[i])) return false;
        }
        return true;
    };

    if (actionsAre(timer, {heroBack, interfaceBack, end, Action("Triggered", {over})})) {
        for (const Person& person : persons) {
            const std::uint32_t rule = story.RuleWith(*goal, person.remove);
            if (!rule || !actionsAre(rule, {person.notStory, person.remove, Action("Triggered", {person.gone})}) ||
                !ConditionsAre(story, story.ConditionsOf(rule),
                               {{false, "NpcScriptFrameFinished", {person.npc, person.way}}})) {
                return State::Unknown;
            }
        }
        for (const std::uint32_t rule : story.RulesOf(*goal)) {
            if (actionsAre(rule, {GoalCompleted(goal->id)}) &&
                ConditionsAre(story, story.ConditionsOf(rule),
                              {{false, "Triggered", {persons[0].gone}},
                               {false, "Triggered", {persons[1].gone}},
                               {false, "Triggered", {over}}})) {
                return State::Present;
            }
        }
        return State::Unknown;
    }
    if (!actionsAre(timer, {heroBack, interfaceBack, persons[1].notStory, persons[0].notStory, end, persons[0].remove,
                            persons[1].remove, GoalCompleted(goal->id)})) {
        return State::Unknown;
    }

    const List& actions = story.NodeAt(timer).actions;
    for (const std::size_t moved : {2, 3, 5, 6}) {
        const Range& entry = actions.entries[moved];
        changes.Edit(entry.begin, entry.end - entry.begin, {});
    }
    const Range& completes = actions.entries[7];
    changes.Edit(completes.begin, completes.end - completes.begin, Action("Triggered", {over}));
    changes.Increase(triggered->calls);
    changes.Replace(actions.count, Number(4));
    for (const Person& person : persons) {
        AddRule(story, changes, *goal, {{false, arrived, {person.npc, person.way}}},
                {{nullptr, person.notStory}, {nullptr, person.remove}, {triggered, Action("Triggered", {person.gone})}},
                timer);
    }
    AddRule(story, changes, *goal,
            {{false, triggered, {persons[0].gone}}, {false, triggered, {persons[1].gone}}, {false, triggered, {over}}},
            {{nullptr, GoalCompleted(goal->id)}}, timer);
    return State::Needed;
}

// Garth is set up as a trader twice, first with his own goods and terms, later like any other person who
// trades. The second time adds common goods, which replace his own at every restock, and lets him trade with a
// hero he can hardly stand. Patch 1.34 drops it, here it is taken back after a load - only as long as both
// values are still the ones from there. It changes what the hero can buy and from when; on by default all the same (docs/decisions-tech.md).
State GarthTrade(const Story& story, Changes& changes) {
    const Goal* garth = story.FindGoal("Finnigan");
    const Goal* traders = story.FindGoal("Npc Traders");
    const Goal* always = story.FindGoal("AAA_FirstGoal");  // never ends
    const Function* loaded = story.FindFunction("StoryStarts", 2);
    const Function* stats = story.FindFunction("TradeStats", 8);
    const Function* goods = story.FindFunction("RegenerateTradeItems", 3);
    const Function* set = story.FindFunction("SetTradeStats", 8);
    if (!garth || !traders || !always || !set || !Usable(story, loaded) || !Usable(story, stats) ||
        !Usable(story, goods)) {
        return State::Unknown;
    }
    // The last value: the lowest attitude at which he trades. The story raises the -99 to -75
    // when it first goes through all persons of a new game.
    const auto terms = [](std::int32_t lowest) {
        return std::vector<Blob>{Npc("NPC_Garth"), Float(3), Float(2), Float(1.5f), Float(0.5f), Float(0.9f), Float(1),
                                 Integer(lowest)};
    };
    const Blob own = Action("SetTradeStats", terms(-25)), common = Action("SetTradeStats", terms(-99));
    const std::vector<Blob> commonGoods{Npc("NPC_Garth"), Integer(48), String("npc_trader")};
    const Blob addsGoods = Action("RegenerateTradeItems", commonGoods);
    if (story.Find(garth->init, own) < 0) return State::Unknown;
    const bool termsAgain = story.Find(traders->init, common) >= 0, goodsAgain = story.Find(traders->init, addsGoods) >= 0;
    if (!termsAgain && !goodsAgain) return State::Present;
    if (!termsAgain || !goodsAgain) return State::Unknown;
    int found = 0, wrong = 0;
    for (const std::uint32_t rule : story.RulesOf(*always)) {
        if (story.Find(story.NodeAt(rule).actions, own) < 0) continue;
        const auto when = story.ConditionsOf(rule);
        const auto from = [&](std::int32_t lowest) {
            return ConditionsAre(story, when, {{false, "StoryStarts", {Engine(), kAny}},
                                               {false, "TradeStats", terms(lowest)},
                                               {false, "RegenerateTradeItems", commonGoods}});
        };
        ++(from(-99) || from(-75) ? found : wrong);
    }
    if (found || wrong) return found == 2 && !wrong ? State::Present : State::Unknown;

    const auto rules = story.RulesOf(*always);
    if (rules.empty()) return State::Unknown;
    for (const std::int32_t lowest : {-99, -75}) {
        AddRule(story, changes, *always,
                {{false, loaded, {Engine(), kAny}}, {false, stats, terms(lowest)}, {false, goods, commonGoods}},
                {{goods, Not(addsGoods)}, {set, own}}, rules.front());
    }
    return State::Needed;
}

// Smiruk tries the wrong axe in a scene (50). If the hero answers with an attack, a rule should end it, but
// asks the fact "a scene is running" for the number of the scene, where only 1 ever stands. The goal ends at
// the same moment, so nothing else ends the scene either: no saving, no other scene for the rest of the game.
// Ending a scene that is not running does nothing, so 1 is safe here also while another one runs.
State Slasher(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Slasher");
    if (!goal) return State::Unknown;
    std::uint32_t found = 0;
    bool right = false;
    for (const std::uint32_t rule : story.RulesOf(*goal)) {
        const List& actions = story.NodeAt(rule).actions;
        if (actions.entries.size() != 1 || !story.Is(actions.entries[0], Action("EndScene", {Integer(50)}))) continue;
        const auto conditions = story.ConditionsOf(rule);
        const auto with = [&](std::int32_t running) {
            return ConditionsAre(story, conditions,
                                 {{false, "SmirukTeamAttack", {Integer(1)}}, {false, "SceneRunning", {Integer(running)}}});
        };
        if (found || (!with(1) && !with(50))) return State::Unknown;
        found = rule;
        right = with(1);
    }
    if (!found) return State::Unknown;
    if (right) return State::Present;
    const Range& value = story.AdaptorAt(story.ConditionsOf(found)[1].adaptor).fixed[0].value;
    changes.Edit(value.begin, value.end - value.begin, Integer(1));
    return State::Needed;
}

// Corinna takes the wine at the end of one talk and tastes it in the next. Before every talk the mark "the hero
// has the right wine" is cleared if it is not in his inventory, so she always tastes a bad one. The mark now
// stays once she has been given the wine.
State CorinnaWine(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Corinna");
    const Function* triggered = story.FindFunction("Triggered", 1);
    if (!goal || !Usable(story, triggered)) return State::Unknown;
    const Blob wine = Object(kObject, "OBJECT_Z_Summoner_Wine"), hero = Npc("NPC_Hero");
    const Blob given = String("summoner gets true wine");
    const std::uint32_t gives = story.RuleWith(
        *goal, Action("TransferBetweenInventories", {hero, wine, Npc("NPC_Corinna_AlMeara")}));
    const std::uint32_t clears = story.RuleWith(
        *goal, Action("SetAndRememberDialogEvent", {Event("DIALOG_EVENT_summoner_hero_has_true_wine"), Integer(0)}));
    if (!gives || !clears || story.Find(story.NodeAt(gives).actions, Action("Triggered", {given})) < 0 ||
        story.NodeAt(clears).actions.entries.size() != 1) {
        return State::Unknown;
    }
    std::vector<Expected> expected{{false, "PreStartDialog", {kAny, Dialog("DIALOG_Corinna_Al_Meara")}},
                                   {false, "ObjectInInventory", {hero, wine, Integer(0)}}};
    const auto conditions = story.ConditionsOf(clears);
    const bool always = ConditionsAre(story, conditions, expected);
    expected.push_back({true, "Triggered", {given}});
    if (ConditionsAre(story, conditions, expected)) return State::Present;
    if (!always || !AddLastCondition(story, changes, *goal, clears, true, *triggered, {given})) return State::Unknown;
    return State::Needed;
}

// The hero gives the vampire his blood and is left with 1 % health. Both lose their immortality at that
// moment, although the scene goes on for a while: poison or a creature could kill one of them in it, and the
// vampire's death ends the goal with the scene open. Now they lose it when the scene ends, and also
// when the goal ends, so that nobody can keep it whatever happens to the vampire.
State Vampire(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Vampire_Cave");
    const Function* immortal = story.FindFunction("SetImmortal", 2);
    if (!goal || !immortal) return State::Unknown;
    const Blob hero = Npc("NPC_Hero"), vampire = Npc("NPC_Vampire");
    const Blob heroMortal = Action("SetImmortal", {hero, Integer(0)});
    const Blob vampireMortal = Action("SetImmortal", {vampire, Integer(0)});
    const std::uint32_t drains = story.RuleWith(*goal, Action("EndFight", {vampire, hero}));
    std::uint32_t ends = 0;
    for (const std::uint32_t rule : story.RulesOf(*goal)) {
        if (!ConditionsAre(story, story.ConditionsOf(rule),
                           {{false, "MonologueEvent", {Engine(), String("MONO_Vampire_drained_Hero Ends")}}})) {
            continue;
        }
        if (ends) return State::Unknown;
        ends = rule;
    }
    if (!drains || !ends ||
        !ConditionsAre(story, story.ConditionsOf(drains),
                       {{false, "TimerFinished", {Engine(), String("Vampire timer 0")}}})) {
        return State::Unknown;
    }
    const List& early = story.NodeAt(drains).actions;
    const List& late = story.NodeAt(ends).actions;
    if (story.Find(late, Action("EndScene", {Integer(97)})) < 0) return State::Unknown;
    const int heroEarly = story.Find(early, heroMortal), vampireEarly = story.Find(early, vampireMortal);
    const bool heroLate = story.Find(late, heroMortal) >= 0, vampireLate = story.Find(late, vampireMortal) >= 0;
    if (heroEarly < 0 && vampireEarly < 0) {
        const bool atExit = story.Find(goal->exit, heroMortal) >= 0 && story.Find(goal->exit, vampireMortal) >= 0;
        return heroLate && vampireLate && atExit ? State::Present : State::Unknown;
    }
    if (heroEarly < 0 || vampireEarly < 0 || heroLate || vampireLate || !goal->exit.entries.empty()) {
        return State::Unknown;
    }
    for (const int at : {heroEarly, vampireEarly}) {
        const Range& entry = early.entries[static_cast<std::size_t>(at)];
        changes.Edit(entry.begin, entry.end - entry.begin, {});
    }
    changes.Replace(early.count, Number(static_cast<std::uint32_t>(early.entries.size() - 2)));
    for (const Blob& mortal : {heroMortal, vampireMortal}) {
        AddAction(changes, late, 0, mortal);
        AddAction(changes, goal->exit, 0, mortal);
        changes.Increase(immortal->calls);
    }
    return State::Needed;
}

// Sir Markham speaks to the hero 100 ticks after the last troll is dead. If all of them die within moments of
// the opening scene (94), he does so in the middle of it, and its end disturbs the talk. Now he looks again
// after another 50 ticks while the scene is open.
State Markham(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Ambush_Paladin");
    const Function* timer = story.FindFunction("TimerFinished", 2);
    const Function* scene = story.FindFunction("SceneStarted", 1);
    const Function* launch = story.FindFunction("LaunchTimer", 3);
    if (!goal || !launch || !Usable(story, timer) || !Usable(story, scene)) return State::Unknown;
    const Blob name = String("Paladin Heal timer 2"), number = Integer(94);
    const Blob again = Action("LaunchTimer", {Engine(), name, Integer(50)});
    const std::uint32_t talks = story.RuleWith(
        *goal, Action("SetAndStartDialog", {Npc("NPC_Sir_Markham"), Dialog("DIALOG_Sir_Markham")}));
    if (!talks || !story.RuleWith(*goal, Action("EndScene", {number}))) return State::Unknown;
    std::vector<Expected> expected{
        {false, "TimerFinished", {Engine(), name}},
        {false, "InRegion", {Npc("NPC_Hero"), Object(kRegion, "REGION_Paladin_Ambush")}}};
    const auto conditions = story.ConditionsOf(talks);
    const bool atOnce = ConditionsAre(story, conditions, expected);
    expected.push_back({true, "SceneStarted", {number}});
    const bool waits = ConditionsAre(story, conditions, expected);
    int starts = 0, repeats = 0;
    for (const std::uint32_t rule : story.RulesOf(*goal)) {
        if (story.Find(story.NodeAt(rule).actions, again) < 0) continue;
        ++(ConditionsAre(story, story.ConditionsOf(rule),
                         {{false, "TimerFinished", {Engine(), name}}, {false, "SceneStarted", {number}}})
               ? repeats
               : starts);
    }
    if (starts != 1) return State::Unknown;
    if (waits && repeats == 1) return State::Present;
    if (!atOnce || repeats || !AddLastCondition(story, changes, *goal, talks, true, *scene, {number})) return State::Unknown;
    AddRule(story, changes, *goal, {{false, timer, {Engine(), name}}, {false, scene, {number}}}, {{launch, again}}, talks);
    return State::Needed;
}

// The guards at the bridge fight two trolls as soon as the hero sets foot in a region whose west end lies about
// 650 px away from them, out of sight. The guards win by themselves and call a hero a coward who never saw the
// fight. Now it starts when he is in the region and sees one of the trolls, whichever comes last: the rule for
// entering asks for the sight of the first troll too, and for each troll a new rule waits for both facts.
State BridgeTrolls(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Bridge Guard");
    const Function* sees = story.FindFunction("Sees", 2);
    const Function* inRegion = story.FindFunction("InRegion", 2);
    const Function* triggered = story.FindFunction("Triggered", 1);
    const Function* attackable = story.FindFunction("MakeAttackable", 1);
    if (!goal || !attackable || !Usable(story, sees) || !Usable(story, inRegion) || !Usable(story, triggered)) {
        return State::Unknown;
    }
    const Blob hero = Npc("NPC_Hero"), bridge = Object(kRegion, "REGION_bridge_troll_hatch");
    const Blob trolls[] = {Npc("NPC_bridge_troll1"), Npc("NPC_bridge_troll2")};
    const Blob begun = String("Bridge trolls are enemies");
    const Blob begin = Action("Triggered", {begun});
    const Blob frees[] = {Action("MakeAttackable", {trolls[0]}), Action("MakeAttackable", {trolls[1]})};

    std::uint32_t enters = 0;
    bool asks = false;
    int waits[] = {0, 0};
    for (const std::uint32_t rule : story.RulesOf(*goal)) {
        const List& actions = story.NodeAt(rule).actions;
        if (story.Find(actions, begin) < 0) continue;
        if (actions.entries.size() != 3 || story.Find(actions, frees[0]) < 0 || story.Find(actions, frees[1]) < 0) {
            return State::Unknown;
        }
        const auto conditions = story.ConditionsOf(rule);
        int waitsFor = -1;
        for (int i = 0; i < 2; ++i) {
            if (ConditionsAre(story, conditions,
                              {{false, "Sees", {hero, trolls[i]}}, {false, "InRegion", {hero, bridge}}, {true, "Triggered", {begun}}})) {
                waitsFor = i;
            }
        }
        if (waitsFor >= 0) {
            ++waits[waitsFor];
            continue;
        }
        std::vector<Expected> expected{{false, "NpcEntersRegion", {hero, bridge}}, {true, "Triggered", {begun}}};
        const bool atOnce = ConditionsAre(story, conditions, expected);
        expected.push_back({false, "Sees", {hero, trolls[0]}});
        asks = ConditionsAre(story, conditions, expected);
        if (enters || (!atOnce && !asks)) return State::Unknown;
        enters = rule;
    }
    if (!enters) return State::Unknown;
    if (asks && waits[0] == 1 && waits[1] == 1) return State::Present;
    if (asks || waits[0] || waits[1] || !AddLastCondition(story, changes, *goal, enters, false, *sees, {hero, trolls[0]})) {
        return State::Unknown;
    }
    for (const Blob& troll : trolls) {
        AddRule(story, changes, *goal, {{false, sees, {hero, troll}}, {false, inRegion, {hero, bridge}}, {true, triggered, {begun}}},
                {{triggered, begin}, {attackable, frees[0]}, {attackable, frees[1]}}, enters);
    }
    return State::Needed;
}

// Finnigan wants his lock picks back from Kratus' desk. The scene that prepares Verdistis hides them, then
// puts them into the desk; when the hero takes the job they are to be shown again, but the engine changes only
// objects that lie on the map. So they keep the mark: seen in a desk or a bag, invisible and out of reach
// once dropped, and the quest cannot be finished. Patch 1.34 never hides them. Here they are shown as soon as
// they lie on the ground, and after a load or on another map for a hero who has lost them already - until they
// are handed over, when the story hides them on purpose.
State Finnigan(const Story& story, Changes& changes) {
    const Goal* finnigan = story.FindGoal("Finnigan");
    const Goal* verdistis = story.FindGoal("INIT Verdistis");
    const Goal* always = story.FindGoal("AAA_FirstGoal");  // never ends
    const Function* dropped = story.FindFunction("ObjectDropped", 1);
    const Function* loaded = story.FindFunction("StoryStarts", 2);
    const Function* arrived = story.FindFunction("MapChanged", 2);
    const Function* flag = story.FindFunction("DialogConditionTrue", 1);
    const Function* triggered = story.FindFunction("Triggered", 1);
    const Function* visible = story.FindFunction("SetObjectVisibility", 2);
    if (!finnigan || !verdistis || !always || !visible || !Usable(story, dropped) || !Usable(story, loaded) ||
        !Usable(story, arrived) || !Usable(story, flag) || !Usable(story, triggered)) {
        return State::Unknown;
    }
    const Blob picks = Object(kObject, "OBJECT_Z_Finnigan_Lockpicks"), dummy = Npc("NPC_Verdistis_Dummy");
    const Blob accepted = Event("DIALOG_EVENT_finnigan_player_accepts_mission"), handedOver = String("Finnigan Reward");
    const Blob hide = Action("SetObjectVisibility", {picks, Integer(0)});
    const Blob show = Action("SetObjectVisibility", {picks, Integer(1)});
    const bool hidden = story.RuleWith(*verdistis, hide) != 0;
    const std::uint32_t job = story.RuleWith(*finnigan, show);
    if (!hidden && !job && story.RuleWith(*finnigan, Action("PutObjectInInventory", {dummy, picks}))) return State::Present;
    if (!hidden || !job || !ConditionsAre(story, story.ConditionsOf(job), {{false, "DialogConditionTrue", {accepted}}}) ||
        !story.RuleWith(*finnigan, Action("Drop", {Npc("NPC_Hero"), picks}))) {
        return State::Unknown;
    }

    int found = 0, wrong = 0;
    for (const std::uint32_t rule : story.RulesOf(*always)) {
        if (story.Find(story.NodeAt(rule).actions, show) < 0) continue;
        const auto when = story.ConditionsOf(rule);
        const auto lost = [&](std::string_view event) {
            return ConditionsAre(story, when, {{false, event, {Engine(), kAny}},
                                               {false, "DialogConditionTrue", {accepted}},
                                               {true, "Triggered", {handedOver}}});
        };
        const bool right =
            ConditionsAre(story, when, {{false, "ObjectDropped", {picks}}, {true, "Triggered", {handedOver}}}) ||
            lost("StoryStarts") || lost("MapChanged");
        ++(right ? found : wrong);
    }
    if (found || wrong) return found == 3 && !wrong ? State::Present : State::Unknown;

    const auto rules = story.RulesOf(*always);
    if (rules.empty()) return State::Unknown;
    const NewCondition notYet{true, triggered, {handedOver}};
    AddRule(story, changes, *always, {{false, dropped, {picks}}, notYet}, {{visible, show}}, rules.front());
    for (const Function* event : {loaded, arrived}) {
        AddRule(story, changes, *always, {{false, event, {Engine(), kAny}}, {false, flag, {accepted}}, notYet},
                {{visible, show}}, rules.front());
    }
    return State::Needed;
}

// The statue in the crypt takes the three holy weapons only if no tomb there was ever opened: the rule for a hero
// with all three asks for the marks "mummy in crypt", which stay for good. Its seven neighbours, for a hero who
// lacks one, ask whether a mummy is still alive. Now each mark goes with its mummy, and after a load for a hero
// who has killed them already. A dead mummy does not come back without the mark, its tomb asks for that too.
State HolyWeapons(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Ancient_Crypt");
    const Function* loaded = story.FindFunction("StoryStarts", 2);
    const Function* dead = story.FindFunction("Dead", 1);
    const Function* triggered = story.FindFunction("Triggered", 1);
    if (!goal || !Usable(story, loaded) || !Usable(story, dead) || !Usable(story, triggered)) return State::Unknown;
    const Blob ready = Action("Triggered", {String("Holy Weapon ready")});
    const std::uint32_t accepts = story.RuleWith(*goal, ready);
    if (!accepts) return State::Unknown;
    const auto asked = story.ConditionsOf(accepts);
    const auto rules = story.RulesOf(*goal);

    constexpr std::string_view kMummies[] = {"NPC_Mummy1", "NPC_Mummy2", "NPC_Mummy3", "NPC_Greater_Mummy"};
    int right = 0, faulty = 0;
    for (int i = 0; i < 4; ++i) {
        const Blob mummy = Npc(kMummies[i]), mark = String("Mummy in Crypt" + std::to_string(i + 1));
        const Blob opened = Action("Triggered", {mark}), forget = Not(opened);
        const auto asksMark = [&](const Condition& c) { return story.Matches(c, true, "Triggered", {mark}); };
        if (std::count_if(asked.begin(), asked.end(), asksMark) != 1) return State::Unknown;
        const std::uint32_t opens = story.RuleWith(*goal, opened);  // a killed mummy must not rise again
        if (!opens) return State::Unknown;
        const auto when = story.ConditionsOf(opens);
        const auto asksDead = [&](const Condition& c) { return story.Matches(c, true, "Dead", {mummy}); };
        if (std::none_of(when.begin(), when.end(), asksDead)) return State::Unknown;

        std::uint32_t dies = 0;
        int afterLoad = 0;
        for (const std::uint32_t rule : rules) {
            const auto conditions = story.ConditionsOf(rule);
            if (ConditionsAre(story, conditions, {{false, "Dead", {mummy}}})) {
                if (dies) return State::Unknown;
                dies = rule;
            } else if (story.Find(story.NodeAt(rule).actions, forget) >= 0) {
                if (!ConditionsAre(story, conditions, {{false, "StoryStarts", {Engine(), kAny}},
                                                       {false, "Dead", {mummy}},
                                                       {false, "Triggered", {mark}}})) {
                    return State::Unknown;
                }
                ++afterLoad;
            }
        }
        if (!dies) return State::Unknown;
        const List& actions = story.NodeAt(dies).actions;
        const bool forgets = story.Find(actions, forget) >= 0;
        if (forgets && afterLoad == 1) {
            ++right;
            continue;
        }
        if (forgets || afterLoad) return State::Unknown;
        ++faulty;
        AddAction(changes, actions, actions.entries.size(), forget);
        changes.Increase(triggered->calls);
        AddRule(story, changes, *goal,
                {{false, loaded, {Engine(), kAny}}, {false, dead, {mummy}}, {false, triggered, {mark}}},
                {{triggered, forget}}, dies);
    }
    if (right == 4) return State::Present;
    return faulty == 4 ? State::Needed : State::Unknown;
}

// After the fight with Cybu, Ralph and his two guards walk out of the house. The scene gives the controls back once
// all three have left, but a guard can die in the fight, and a dead one never arrives. Now a dead guard counts as
// gone: one who is dead when they set out, and one who dies on the way. The goal's end reads "has left" once.
State CybuGuards(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Cybu Meeting with Ralph II");
    const Function* speech = story.FindFunction("MonologueEvent", 2);
    const Function* dead = story.FindFunction("Dead", 1);
    const Function* left = story.FindFunction("LeftAbandonedHouse", 1);
    if (!goal || !Usable(story, speech) || !Usable(story, dead) || !Usable(story, left)) return State::Unknown;
    const Blob ralph = Npc("NPC_Cmdr_Ralph"), setsOut = String("MONO_ralph leaves Cybu Meeting Ends");
    const Blob guards[] = {Npc("NPC_Guard_Arrest_Cybu_1"), Npc("NPC_Guard_Arrest_Cybu_2")};
    const std::uint32_t ends = story.RuleWith(*goal, Action("EndScene", {Integer(69)}));
    if (!ends || !ConditionsAre(story, story.ConditionsOf(ends),
                                {{false, "LeftAbandonedHouse", {ralph}},
                                 {false, "LeftAbandonedHouse", {guards[0]}},
                                 {false, "LeftAbandonedHouse", {guards[1]}}})) {
        return State::Unknown;
    }

    int right = 0, faulty = 0;
    for (int i = 0; i < 2; ++i) {
        const Blob gone = Action("LeftAbandonedHouse", {guards[i]});
        const Blob walk = String("Guard Arrest Cybu " + std::to_string(i + 1) + " leave Cybu Meeting");
        std::uint32_t arrives = 0;
        int deadBefore = 0, diesOnTheWay = 0;
        for (const std::uint32_t rule : story.RulesOf(*goal)) {
            const List& actions = story.NodeAt(rule).actions;
            if (story.Find(actions, gone) < 0) continue;
            const auto conditions = story.ConditionsOf(rule);
            if (actions.entries.size() != 1) return State::Unknown;
            if (ConditionsAre(story, conditions, {{false, "NpcScriptFrameFinished", {guards[i], walk}}})) {
                if (arrives) return State::Unknown;
                arrives = rule;
            } else if (ConditionsAre(story, conditions,
                                     {{false, "MonologueEvent", {Engine(), setsOut}}, {false, "Dead", {guards[i]}}})) {
                ++deadBefore;
            } else if (ConditionsAre(story, conditions, {{false, "Dead", {guards[i]}}})) {
                ++diesOnTheWay;
            } else {
                return State::Unknown;
            }
        }
        if (!arrives) return State::Unknown;
        if (deadBefore == 1 && diesOnTheWay == 1) {
            ++right;
            continue;
        }
        if (deadBefore || diesOnTheWay) return State::Unknown;
        ++faulty;
        AddRule(story, changes, *goal, {{false, speech, {Engine(), setsOut}}, {false, dead, {guards[i]}}}, {{left, gone}}, arrives);
        AddRule(story, changes, *goal, {{false, dead, {guards[i]}}}, {{left, gone}}, arrives);
    }
    if (right == 2) return State::Present;
    return faulty == 2 ? State::Needed : State::Unknown;
}

// The riddles of Nemris' statue make the hero a story person for as long as they last. Every way out takes that
// back, only breaking off does not: he could not be attacked until some later scene did it. Now breaking off does
// it too, and so does a load for a hero who was left like that. No game is saved inside a scene, so a hero who is a
// story person right after a load never has to be one.
State NemrisStatue(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Mad_Philo_Statue");
    const Function* loaded = story.FindFunction("StoryStarts", 2);
    const Function* marked = story.FindFunction("IsStoryNpc", 1);
    const Function* said = story.FindFunction("DialogConditionTrue", 1);
    const Function* set = story.FindFunction("SetStoryNpc", 2);
    if (!goal || !set || !Usable(story, loaded) || !Usable(story, marked) || !Usable(story, said)) return State::Unknown;
    const Blob hero = Npc("NPC_Hero"), brokenOff = Event("DIALOG_EVENT_Mad_Philo_Statue_Abort");
    const Blob frees = Action("SetStoryNpc", {hero, Integer(0)}), over = Action("EndScene", {Integer(260)});
    const std::uint32_t rule = story.RuleWith(*goal, Not(Action("Triggered", {String("Mad Philo Riddles")})));
    if (!rule || !ConditionsAre(story, story.ConditionsOf(rule),
                                {{false, "DialogEnds", {Dialog("DIALOG_Mad_Philo_Statue")}},
                                 {false, "DialogConditionTrue", {brokenOff}}})) {
        return State::Unknown;
    }
    int afterLoad = 0;
    for (const std::uint32_t other : story.RulesOf(*goal)) {
        afterLoad += story.Find(story.NodeAt(other).actions, frees) >= 0 &&
                     ConditionsAre(story, story.ConditionsOf(other),
                                   {{false, "StoryStarts", {Engine(), kAny}},
                                    {false, "IsStoryNpc", {hero}},
                                    {false, "DialogConditionTrue", {brokenOff}}});
    }
    const List& actions = story.NodeAt(rule).actions;
    const int end = story.Find(actions, over);
    if (end < 0) return State::Unknown;
    const bool freed = story.Find(actions, frees) >= 0;
    if (freed && afterLoad == 1) return State::Present;
    if (freed || afterLoad) return State::Unknown;
    AddAction(changes, actions, static_cast<std::size_t>(end), frees);
    changes.Increase(set->calls);
    AddRule(story, changes, *goal,
            {{false, loaded, {Engine(), kAny}}, {false, marked, {hero}}, {false, said, {brokenOff}}}, {{set, frees}}, rule);
    return State::Needed;
}

// The branch and the herb of two quests appear at the talking tree when a hero who has the quest comes near, but only
// while the tree is alive, and its death ends the goal. Whoever killed it first could never get them. Now they also
// appear at the dead tree.
State TalkingTree(const Story& story, Changes& changes) {
    const Goal* tree = story.FindGoal("Talking Tree");
    const Goal* always = story.FindGoal("AAA_FirstGoal");  // never ends
    const Function* enters = story.FindFunction("NpcEntersRegion", 2);
    const Function* said = story.FindFunction("DialogConditionTrue", 1);
    const Function* triggered = story.FindFunction("Triggered", 1);
    const Function* visible = story.FindFunction("SetObjectVisibility", 2);
    if (!tree || !always || !visible || !Usable(story, enters) || !Usable(story, said) || !Usable(story, triggered)) {
        return State::Unknown;
    }
    const auto rules = story.RulesOf(*always);
    if (rules.empty()) return State::Unknown;
    const Blob hero = Npc("NPC_Hero"), region = Object(kRegion, "REGION_Talking_Tree");
    const Blob dies = Event("DIALOG_EVENT_talking_tree_dies");
    struct Find {
        std::string_view quest, mark, object;
    };
    constexpr Find kFinds[] = {
        {"DIALOG_EVENT_summoner_hero_accepts_quest", "Talking Tree Stick becomes visible", "OBJECT_Z_Summoner_Stick_True2"},
        {"DIALOG_EVENT_alchemy_hero_learns", "Talking Tree Plant becomes visible", "OBJECT_Z_Alchemy_Plant7"}};
    int right = 0;
    for (const Find& find : kFinds) {
        const Blob quest = Event(find.quest), mark = String(find.mark);
        const Blob show = Action("SetObjectVisibility", {Object(kObject, find.object), Integer(1)});
        const auto when = [&](bool dead) {
            return std::vector<Expected>{{false, "NpcEntersRegion", {hero, region}},
                                         {false, "DialogConditionTrue", {quest}},
                                         {!dead, "DialogConditionTrue", {dies}},
                                         {true, "Triggered", {mark}}};
        };
        const std::uint32_t alive = story.RuleWith(*tree, show);
        if (!alive || !ConditionsAre(story, story.ConditionsOf(alive), when(false))) return State::Unknown;
        int found = 0, wrong = 0;
        for (const std::uint32_t rule : rules) {
            if (story.Find(story.NodeAt(rule).actions, show) < 0) continue;
            ++(ConditionsAre(story, story.ConditionsOf(rule), when(true)) ? found : wrong);
        }
        if (wrong || found > 1) return State::Unknown;
        right += found;
        if (found) continue;
        AddRule(story, changes, *always,
                {{false, enters, {hero, region}}, {false, said, {quest}}, {false, said, {dies}}, {true, triggered, {mark}}},
                {{triggered, Action("Triggered", {mark})}, {visible, show}}, rules.front());
    }
    if (right == 2) return State::Present;
    return right == 0 ? State::Needed : State::Unknown;
}

// Starts a talk like others of the game that must reach a certain line: with the close button locked. Only for talks in
// which every way comes to that line. The game frees the button by itself when a line has no answers.
State LockedTalk(const Story& story, Changes& changes, const Goal& goal, std::string_view npc, std::string_view dialog,
                 const std::vector<Expected>& when) {
    const Function* open = story.FindFunction("SetAndStartDialog", 2);
    const Function* choice = story.FindFunction("SetAndStartDialog", 3);
    if (!open || !choice) return State::Unknown;
    const Blob closable = Action("SetAndStartDialog", {Npc(npc), Dialog(dialog)});
    const Blob locked = Action("SetAndStartDialog", {Npc(npc), Dialog(dialog), Integer(0)});
    std::uint32_t start = 0;
    for (const std::uint32_t rule : story.RulesOf(goal)) {
        if (!ConditionsAre(story, story.ConditionsOf(rule), when)) continue;
        if (start) return State::Unknown;
        start = rule;
    }
    if (!start) return State::Unknown;
    const List& actions = story.NodeAt(start).actions;
    const int at = story.Find(actions, closable), done = story.Find(actions, locked);
    if (at < 0) return done >= 0 ? State::Present : State::Unknown;
    if (done >= 0) return State::Unknown;
    const Range& entry = actions.entries[static_cast<std::size_t>(at)];
    changes.Edit(entry.begin, entry.end - entry.begin, locked);
    changes.Decrease(open->calls);
    changes.Increase(choice->calls);
    return State::Needed;
}

// In the bees' garden the hero takes the side of Lysandra or Ragon and fights the other one, and his friend comes
// afterwards. That asked for the hero as the killer: after a last blow by a creature of his nobody came, and without
// Lysandra there is no key to the way out. Now the death is enough, whoever caused it, and in a running game
// a step into the region at the exit. The game reports a death twice, first with the killer, then without; the hero's
// own kill has set the mark by the second time. Besides, the scene at the exit started a second time for a hero who
// killed one of the insects only after it, though the persons in it were gone or dead. And after Ragon's death Lysandra
// gives the key and her reward only with the last line of a talk that could be closed early; then she left with the key
// for good. Now the close button is locked there: the only answer leads to that line. In a running game in which she has
// left, the hero gets both after a load. The story itself counts the reward only once.
State BeesGarden(const Story& story, Changes& changes) {
    const Function* killed = story.FindFunction("NpcKilled", 1);
    const Function* enters = story.FindFunction("NpcEntersRegion", 2);
    const Function* said = story.FindFunction("DialogConditionTrue", 1);
    const Function* triggered = story.FindFunction("Triggered", 1);
    const Function* dead = story.FindFunction("Dead", 1);
    const Function* disabled = story.FindFunction("InterfaceDisabled", 2);
    const Function* set = story.FindFunction("SetStoryNpc", 2);
    const Function* scene = story.FindFunction("StartScene", 1);
    const Function* loaded = story.FindFunction("StoryStarts", 2);
    const Function* has = story.FindFunction("NpcHasObject", 2);
    const Function* transfer = story.FindFunction("TransferBetweenInventories", 3);
    const Function* note = story.FindFunction("SetAndRememberDialogEvent", 2);
    const Goal* goal = story.FindGoal("Arakand");
    if (!note || !goal || !disabled || !set || !scene || !transfer || !Usable(story, killed) || !Usable(story, enters) ||
        !Usable(story, said) || !Usable(story, triggered) || !Usable(story, dead) || !Usable(story, loaded) ||
        !Usable(story, has)) {
        return State::Unknown;
    }
    const Blob hero = Npc("NPC_Hero"), exit = Object(kRegion, "REGION_PU_Exit");
    const Blob start = Action("StartScene", {Integer(262)});
    const Blob over = String("Pocket Universe neutral"), begun = String("Pocket Universe killed");
    struct Side {
        std::string_view victim, friendly, event, fight, mark;
    };
    constexpr Side kSides[] = {{"NPC_Ragon", "NPC_Lysandra", "DIALOG_EVENT_Pocket_universe_pro_Lysandra",
                                "Ragon talk2 ends_3", "Ragon is dead_3"},
                               {"NPC_Lysandra", "NPC_Ragon", "DIALOG_EVENT_Pocket_universe_pro_Ragon",
                                "Lysandra talk3 ends_1", "Lysandra is dead_1"}};
    const auto rules = story.RulesOf(*goal);
    int right = 0, faulty = 0;
    for (const Side& side : kSides) {
        const Blob victim = Npc(side.victim), friendly = Npc(side.friendly), event = Event(side.event);
        const Blob fight = String(side.fight), mark = String(side.mark);
        const auto is = [&](std::uint32_t rule, std::vector<Expected> first, bool ours) {
            first.insert(first.end(), {{false, "DialogConditionTrue", {event}},
                                       {true, "Triggered", {mark}},
                                       {false, "Triggered", {fight}}});
            if (ours) first.push_back({true, "Dead", {friendly}});
            return ConditionsAre(story, story.ConditionsOf(rule), first);
        };
        const std::vector<NewAction> actions{{disabled, Action("InterfaceDisabled", {Engine(), Integer(1)})},
                                             {set, Action("SetStoryNpc", {hero, Integer(1)})},
                                             {set, Action("SetStoryNpc", {friendly, Integer(1)})},
                                             {scene, start}};
        std::uint32_t byHero = 0;
        int byAnybody = 0, later = 0;
        for (const std::uint32_t rule : rules) {
            const auto& entries = story.NodeAt(rule).actions.entries;
            if (story.Find(story.NodeAt(rule).actions, start) < 0) continue;
            const bool hers = is(rule, {{false, "NpcKilledBy", {victim, hero}}}, false);
            const bool anybody = is(rule, {{false, "NpcKilled", {victim}}}, true);
            const bool after = is(rule, {{false, "NpcEntersRegion", {hero, exit}}, {false, "Dead", {victim}}}, true);
            if (!hers && !anybody && !after) continue;
            if (entries.size() != actions.size()) return State::Unknown;
            for (std::size_t i = 0; i < entries.size(); ++i) {
                if (!story.Is(entries[i], actions[i].bytes)) return State::Unknown;
            }
            if (hers && byHero) return State::Unknown;
            if (hers) byHero = rule;
            byAnybody += anybody;
            later += after;
        }
        if (!byHero || byAnybody != later || later > 1) return State::Unknown;
        ++(later ? right : faulty);
        if (later) continue;
        const NewCondition sided{false, said, {event}}, isNew{true, triggered, {mark}}, fought{false, triggered, {fight}};
        const NewCondition canCome{true, dead, {friendly}};  // the scene waits for the friend's walk
        AddRule(story, changes, *goal, {{false, killed, {victim}}, sided, isNew, fought, canCome}, actions, byHero);
        AddRule(story, changes, *goal,
                {{false, enters, {hero, exit}}, {false, dead, {victim}}, sided, isNew, fought, canCome}, actions, byHero);
    }

    for (const std::string_view insects : {"DIALOG_EVENT_Pocket_universe_killed_bees", "DIALOG_EVENT_Pocket_universe_killed_wasps"}) {
        std::vector<Expected> expected{{false, "NpcEntersRegion", {hero, exit}},
                                       {false, "DialogConditionTrue", {Event(insects)}},
                                       {true, "Triggered", {begun}}};
        std::vector<Expected> corrected = expected;
        corrected.push_back({true, "Triggered", {over}});
        std::uint32_t twice = 0, once = 0;
        for (const std::uint32_t rule : rules) {
            const auto conditions = story.ConditionsOf(rule);
            const bool isTwice = ConditionsAre(story, conditions, expected), isOnce = ConditionsAre(story, conditions, corrected);
            if (!isTwice && !isOnce) continue;
            if (twice || once || story.Find(story.NodeAt(rule).actions, start) < 0) return State::Unknown;
            (isTwice ? twice : once) = rule;
        }
        if (!twice && !once) return State::Unknown;
        ++(once ? right : faulty);
        if (twice && !AddLastCondition(story, changes, *goal, twice, true, *triggered, {over})) return State::Unknown;
    }

    const Blob lysandra = Npc("NPC_Lysandra"), key = Object(kObject, "OBJECT_Z_Pocket_Universe_Key178");
    const Blob talk = Dialog("DIALOG_Lysandra1"), sided = Event("DIALOG_EVENT_Pocket_universe_pro_Lysandra");
    const Blob given = String("Lysandra gives key"), talks = String("Lysandra talks2_3"), leaves = String("Lysandra talk2 ends_3");
    const Blob reward = Event("DIALOG_EVENT_Pocket_universe_Lysandra_reward");
    const std::vector<NewAction> repairs{{triggered, Action("Triggered", {given})},
                                         {transfer, Action("TransferBetweenInventories", {lysandra, key, hero})},
                                         {note, Action("SetAndRememberDialogEvent", {reward, Integer(1)})}};
    std::uint32_t lastLine = 0;
    int atEnd = 0, keyOnly = 0, afterLoad = 0;  // the first two: test builds of v0.04
    for (const std::uint32_t rule : rules) {
        const auto& entries = story.NodeAt(rule).actions.entries;
        if (story.Find(story.NodeAt(rule).actions, repairs[1].bytes) < 0) continue;
        if (entries.size() < 2 || entries.size() > 3) return State::Unknown;
        for (std::size_t i = 0; i < entries.size(); ++i) {
            if (!story.Is(entries[i], repairs[i].bytes)) return State::Unknown;
        }
        const auto when = story.ConditionsOf(rule);
        const bool rewards = entries.size() == 3;
        if (!rewards && !lastLine && ConditionsAre(story, when, {{false, "DialogEnds", {talk}},
                                                                 {false, "DialogConditionTrue", {Event("DIALOG_EVENT_lysandra_gives_key")}},
                                                                 {true, "Triggered", {given}}})) {
            lastLine = rule;
        } else if (!rewards && ConditionsAre(story, when, {{false, "DialogEnds", {talk}},
                                                           {false, "DialogConditionTrue", {sided}},
                                                           {false, "Triggered", {talks}},
                                                           {true, "Triggered", {given}},
                                                           {false, "NpcHasObject", {lysandra, key}}})) {
            ++atEnd;
        } else if (ConditionsAre(story, when, {{false, "StoryStarts", {Engine(), kAny}},
                                               {false, "DialogConditionTrue", {sided}},
                                               {false, "Triggered", {leaves}},
                                               {true, "Triggered", {given}},
                                               {false, "NpcHasObject", {lysandra, key}},
                                               {true, "Dead", {lysandra}}})) {
            ++(rewards ? afterLoad : keyOnly);
        } else {
            return State::Unknown;
        }
    }
    if (!lastLine || atEnd != keyOnly || atEnd + afterLoad > 1) return State::Unknown;
    const State lock = LockedTalk(story, changes, *goal, "NPC_Lysandra", "DIALOG_Lysandra1",
                                  {{false, "NpcScriptFrameFinished", {lysandra, String("Lysandra move")}},
                                   {false, "DialogConditionTrue", {sided}},
                                   {false, "Triggered", {String("Ragon is dead_3")}},
                                   {true, "Triggered", {talks}}});
    if (lock == State::Unknown || (right && faulty)) return State::Unknown;
    if (lock == State::Present) return right && (atEnd || afterLoad) ? State::Present : State::Unknown;
    if (afterLoad) return State::Unknown;
    if (!atEnd) {
        AddRule(story, changes, *goal,
                {{false, loaded, {Engine(), kAny}}, {false, said, {sided}}, {false, triggered, {leaves}},
                 {true, triggered, {given}}, {false, has, {lysandra, key}}, {true, dead, {lysandra}}},
                repairs, lastLine);
    }
    return State::Needed;
}

// The wine for Corinna and the arrest of Anthrabert, the merchant who has it. The arrest put the bottle into his room,
// also when the hero had it already. The quest log noted the wine only while the goal of the merchant was open,
// which ends after the arrest. If he had attacked the hero before, the door of his room stayed locked for good. And
// the bottle is an ordinary drink. Now the arrest leaves a bottle alone that he does not have, the log always follows,
// the door is open after the arrest, and the bottle stays when it is used, like Rob's.
State WineMerchant(const Story& story, Changes& changes) {
    const Goal* merchant = story.FindGoal("Anthrabert");
    const Goal* cart = story.FindGoal("Verdistis Exploding Cart");
    const Goal* always = story.FindGoal("AAA_FirstGoal");  // never ends
    const Function* gets = story.FindFunction("NpcGetsObject", 2);
    const Function* has = story.FindFunction("NpcHasObject", 2);
    const Function* loaded = story.FindFunction("StoryStarts", 2);
    const Function* arrived = story.FindFunction("MapChanged", 2);
    const Function* enters = story.FindFunction("NpcEntersRegion", 2);
    const Function* said = story.FindFunction("DialogConditionTrue", 1);
    const Function* triggered = story.FindFunction("Triggered", 1);
    const Function* note = story.FindFunction("SetAndRememberDialogEvent", 2);
    const Function* unlock = story.FindFunction("Unlock", 1);
    const Function* property = story.FindFunction("SetObjectBitProperty", 3);
    if (!merchant || !cart || !always || !note || !unlock || !property || !Usable(story, gets) || !Usable(story, has) ||
        !Usable(story, loaded) || !Usable(story, arrived) || !Usable(story, enters) || !Usable(story, said) ||
        !Usable(story, triggered)) {
        return State::Unknown;
    }
    const Blob hero = Npc("NPC_Hero"), anthrabert = Npc("NPC_Anthrabert"), wine = Object(kObject, "OBJECT_Z_Summoner_Wine");
    const Blob door = Object(kObject, "OBJECT_Anthrabert_Room_Door"), inn = Object(kRegion, "REGION_Verdistis_Duchal_Inn_Room");
    const Blob arrested = String("Anthrabert arrested"), given = String("summoner gets true wine");
    const Blob solved = Event("DIALOG_EVENT_pierce_wine_quest_solved");
    const Blob notes = Action("SetAndRememberDialogEvent", {solved, Integer(1)});
    const Blob opens = Action("Unlock", {door});
    const Blob stays = Action("SetObjectBitProperty", {wine, Integer(kDisappearsWhenUsed), Integer(0)});
    const Blob drop = Action("Drop", {anthrabert, wine});
    const Blob move = Action("MoveObjectToLocation", {wine, Object(kLocation, "LOCATION_Anthrabert_Wine_Pos")});

    const std::uint32_t noted = story.RuleWith(*merchant, notes);
    if (!noted || !ConditionsAre(story, story.ConditionsOf(noted), {{false, "NpcGetsObject", {hero, wine}}}) ||
        !story.RuleWith(*merchant, Action("Lock_Direct", {door}))) {
        return State::Unknown;
    }
    const std::uint32_t arrest = story.RuleWith(*cart, Action("Triggered", {arrested}));
    const std::uint32_t moves = story.RuleWith(*cart, move);
    if (!arrest || !moves ||
        !ConditionsAre(story, story.ConditionsOf(arrest),
                       {{false, "DialogEnds", {Dialog("DIALOG_Captain_Perrewis")}},
                        {false, "DialogConditionTrue", {Event("DIALOG_EVENT_anthrabert_arrested")}},
                        {true, "Triggered", {arrested}}})) {
        return State::Unknown;
    }
    const List& actions = story.NodeAt(moves).actions;
    const int dropAt = story.Find(actions, drop), moveAt = story.Find(actions, move);
    if (dropAt < 0 || moveAt != dropAt + 1) return State::Unknown;
    const bool apart = moves != arrest;
    if (apart && (actions.entries.size() != 2 ||
                  !ConditionsAre(story, story.ConditionsOf(moves),
                                 {{false, "Triggered", {arrested}},
                                  {false, "NpcHasObject", {anthrabert, wine}},
                                  {true, "NpcHasObject", {hero, wine}}}))) {
        return State::Unknown;
    }
    if (!apart && story.Find(actions, Action("Triggered", {arrested})) != 0) return State::Unknown;

    const auto rules = story.RulesOf(*always);
    if (rules.empty()) return State::Unknown;
    int found = 0, wrong = 0;
    for (const std::uint32_t rule : rules) {
        const List& own = story.NodeAt(rule).actions;
        const auto when = story.ConditionsOf(rule);
        const Expected load{false, "StoryStarts", {Engine(), kAny}}, open{true, "DialogConditionTrue", {solved}};
        bool right = false;
        if (story.Find(own, notes) >= 0) {
            right = ConditionsAre(story, when, {{false, "NpcGetsObject", {hero, wine}}, open}) ||
                    ConditionsAre(story, when, {load, {false, "NpcHasObject", {hero, wine}}, open}) ||
                    ConditionsAre(story, when, {load, {false, "Triggered", {given}}, open});
        } else if (story.Find(own, opens) >= 0) {
            right = ConditionsAre(story, when, {{false, "NpcEntersRegion", {hero, inn}}, {false, "Triggered", {arrested}}});
        } else if (story.Find(own, stays) >= 0) {
            right = ConditionsAre(story, when, {load}) ||
                    ConditionsAre(story, when, {{false, "MapChanged", {Engine(), Integer(kMapVerdistis)}}});
        } else {
            continue;
        }
        ++(right ? found : wrong);
    }
    if (apart || found || wrong) return apart && found == 6 && !wrong ? State::Present : State::Unknown;

    // The mark is the arrest's first action, so this runs before the merchant is taken away. A dead person keeps the
    // fact that he has an object after it was taken from him, so the hero is asked too.
    const Range &first = actions.entries[static_cast<std::size_t>(dropAt)], &last = actions.entries[static_cast<std::size_t>(moveAt)];
    changes.Edit(first.begin, last.end - first.begin, {});
    changes.Replace(actions.count, Number(static_cast<std::uint32_t>(actions.entries.size() - 2)));
    AddRule(story, changes, *cart, {{false, triggered, {arrested}}, {false, has, {anthrabert, wine}}, {true, has, {hero, wine}}},
            {{nullptr, drop}, {nullptr, move}}, arrest);

    const NewCondition load{false, loaded, {Engine(), kAny}}, open{true, said, {solved}};
    const std::uint32_t like = rules.front();
    AddRule(story, changes, *always, {{false, gets, {hero, wine}}, open}, {{note, notes}}, like);
    AddRule(story, changes, *always, {load, {false, has, {hero, wine}}, open}, {{note, notes}}, like);
    AddRule(story, changes, *always, {load, {false, triggered, {given}}, open}, {{note, notes}}, like);
    AddRule(story, changes, *always, {{false, enters, {hero, inn}}, {false, triggered, {arrested}}}, {{unlock, opens}}, like);
    AddRule(story, changes, *always, {load}, {{property, stays}}, like);
    AddRule(story, changes, *always, {{false, arrived, {Engine(), Integer(kMapVerdistis)}}}, {{property, stays}}, like);
    return State::Needed;
}

// Commander Ralph walks into his private room to throw the hero out, and the door is locked behind the hero with Ralph
// inside. Starting a walk switches a person's daily routine off, and nothing switches Ralph's on again, so he stays
// in there and nobody can report to him. Now he gets it back when the hero is out, and after a load; he then walks
// through his rooms as before, the lock does not hold him. Not while he is away for the meeting with Cybu, nor after a
// load while he is the hero's enemy: a fight switches the routine off too.
State RalphRoom(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Ralph");
    const Function* walked = story.FindFunction("NpcScriptFrameFinished", 2);
    const Function* loaded = story.FindFunction("StoryStarts", 2);
    const Function* said = story.FindFunction("DialogConditionTrue", 1);
    const Function* triggered = story.FindFunction("Triggered", 1);
    const Function* idle = story.FindFunction("NoDefaultBehavior", 1);
    const Function* hostile = story.FindFunction("IsHostile", 1);
    const Function* enable = story.FindFunction("EnableDefaultBehavior", 2);
    if (!goal || !enable || !Usable(story, walked) || !Usable(story, loaded) || !Usable(story, said) ||
        !Usable(story, triggered) || !Usable(story, idle) || !Usable(story, hostile)) {
        return State::Unknown;
    }
    const Blob hero = Npc("NPC_Hero"), ralph = Npc("NPC_Cmdr_Ralph"), out = String("Hero out of ralph private room");
    const Blob entered = String("Hero entered Ralph's private room");
    const Blob meets = Event("DIALOG_EVENT_ralph_player_tells_him_about_cybu_meeting"), met = Event("DIALOG_EVENT_cybu_quest_end");
    const Blob routine = Action("EnableDefaultBehavior", {ralph, Integer(1)});
    const std::uint32_t ends = story.RuleWith(*goal, Action("EndScene", {Integer(134)}));
    if (!ends || !ConditionsAre(story, story.ConditionsOf(ends),
                                {{false, "NpcScriptFrameFinished", {hero, out}},
                                 {true, "Triggered", {String("Hero entered Ralph's private room again")}}}) ||
        story.Find(story.NodeAt(ends).actions, Action("Lock_Direct", {Object(kObject, "OBJECT_ralph_private_room_door")})) < 0) {
        return State::Unknown;
    }
    const auto away = [&](bool over) {
        return over ? Expected{false, "DialogConditionTrue", {met}} : Expected{true, "DialogConditionTrue", {meets}};
    };
    const Expected walk{false, "NpcScriptFrameFinished", {hero, out}}, load{false, "StoryStarts", {Engine(), kAny}};
    const Expected inside{false, "Triggered", {entered}}, still{false, "NoDefaultBehavior", {ralph}};
    const Expected peaceful{true, "IsHostile", {ralph}};
    int found = 0, wrong = 0;
    for (const std::uint32_t rule : story.RulesOf(*goal)) {
        if (story.Find(story.NodeAt(rule).actions, routine) < 0) continue;
        const auto when = story.ConditionsOf(rule);
        bool right = false;
        for (const bool over : {false, true}) {
            right = right || ConditionsAre(story, when, {walk, away(over)}) ||
                    ConditionsAre(story, when, {load, still, inside, peaceful, away(over)});
        }
        ++(right ? found : wrong);
    }
    if (found || wrong) return found == 4 && !wrong ? State::Present : State::Unknown;
    for (const bool over : {false, true}) {
        const NewCondition here = over ? NewCondition{false, said, {met}} : NewCondition{true, said, {meets}};
        AddRule(story, changes, *goal, {{false, walked, {hero, out}}, here}, {{enable, routine}}, ends);
        AddRule(story, changes, *goal,
                {{false, loaded, {Engine(), kAny}}, {false, idle, {ralph}}, {false, triggered, {entered}}, {true, hostile, {ralph}}, here},
                {{enable, routine}}, ends);
    }
    return State::Needed;
}

// Captain Mitox gives the poison for the orcs' well once. Lost, sold or drunk, it never came back, and the well
// asks for it. Now he gives it again at the end of a talk to a hero who has not got it and still needs it.
State MitoxPoison(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Mitox");
    const Function* talked = story.FindFunction("DialogEnds", 3);
    const Function* said = story.FindFunction("DialogConditionTrue", 1);
    const Function* triggered = story.FindFunction("Triggered", 1);
    const Function* has = story.FindFunction("NpcHasObject", 2);
    const Function* put = story.FindFunction("PutObjectInInventory", 2);
    if (!goal || !put || !Usable(story, talked) || !Usable(story, said) || !Usable(story, triggered) || !Usable(story, has)) {
        return State::Unknown;
    }
    const Blob hero = Npc("NPC_Hero"), poison = Object(kObject, "OBJECT_mitox_poison_orc_well");
    const Blob captain = Dialog("DIALOG_Captain_Mitox"), done = String("Hero poisons orc well");
    const Blob order = Event("DIALOG_EVENT_mitox_instructs_to_poison_orc_water_supply");
    const Blob give = Action("PutObjectInInventory", {hero, poison});
    std::uint32_t first = 0;
    int again = 0;
    for (const std::uint32_t rule : story.RulesOf(*goal)) {
        if (story.Find(story.NodeAt(rule).actions, give) < 0) continue;
        const auto when = story.ConditionsOf(rule);
        if (ConditionsAre(story, when, {{false, "DialogConditionTrue", {order}}})) {
            if (first) return State::Unknown;
            first = rule;
        } else if (ConditionsAre(story, when, {{false, "DialogEnds", {captain, kAny, kAny}},
                                               {false, "DialogConditionTrue", {order}},
                                               {true, "Triggered", {done}},
                                               {true, "NpcHasObject", {hero, poison}}})) {
            ++again;
        } else {
            return State::Unknown;
        }
    }
    if (!first || again > 1) return State::Unknown;
    if (again) return State::Present;
    AddRule(story, changes, *goal,
            {{false, talked, {captain, kAny, kAny}}, {false, said, {order}}, {true, triggered, {done}}, {true, has, {hero, poison}}},
            {{put, give}}, first);
    return State::Needed;
}

// Pedro gets his note and his sword only when a talk with him begins, and his death ends the goal. Whoever killed
// him from a distance or before the scene never found the note the caravan quest needs. StoryBrokenWheel makes that
// likelier, the scene waits for a clue there. Now he has both as soon as the hero sees him. Only once: what the hero
// has stolen from him stays stolen.
State PedroNote(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Pedro_Sewers");
    const Function* sees = story.FindFunction("NpcSees", 2);
    const Function* triggered = story.FindFunction("Triggered", 1);
    const Function* has = story.FindFunction("NpcHasObject", 2);
    const Function* put = story.FindFunction("PutObjectInInventory", 2);
    if (!goal || !put || !Usable(story, sees) || !Usable(story, triggered) || !Usable(story, has)) return State::Unknown;
    const Blob pedro = Npc("NPC_Pedro"), hero = Npc("NPC_Hero");
    const Blob paper = Object(kObject, "OBJECT_Z_Broken_Wheel_Scroll124");
    const Blob gives[] = {Action("PutObjectInInventory", {pedro, paper}),
                          Action("PutObjectInInventory", {pedro, Object(kObject, "OBJECT_Z_The_Singing_Blade")})};
    const Blob met = String("Hero spoke to Pedro"), talked = String("Pedro talked once check");
    std::uint32_t atTalk = 0;
    int atSight = 0;
    for (const std::uint32_t rule : story.RulesOf(*goal)) {
        const List& actions = story.NodeAt(rule).actions;
        const bool note = story.Find(actions, gives[0]) >= 0, sword = story.Find(actions, gives[1]) >= 0;
        if (!note && !sword) continue;
        if (!note || !sword || actions.entries.size() != 2) return State::Unknown;
        const auto when = story.ConditionsOf(rule);
        if (ConditionsAre(story, when, {{false, "PreStartDialog", {pedro, Dialog("DIALOG_Pedro")}}})) {
            if (atTalk) return State::Unknown;
            atTalk = rule;
        } else if (ConditionsAre(story, when, {{false, "NpcSees", {hero, pedro}},
                                               {true, "Triggered", {met}},
                                               {true, "Triggered", {talked}},
                                               {true, "NpcHasObject", {pedro, paper}},
                                               {true, "NpcHasObject", {hero, paper}}})) {
            ++atSight;
        } else {
            return State::Unknown;
        }
    }
    if (!atTalk || atSight > 1) return State::Unknown;
    if (atSight) return State::Present;
    AddRule(story, changes, *goal,
            {{false, sees, {hero, pedro}},
             {true, triggered, {met}},
             {true, triggered, {talked}},
             {true, has, {pedro, paper}},
             {true, has, {hero, paper}}},
            {{put, gives[0]}, {put, gives[1]}}, atTalk);
    return State::Needed;
}

// Three scenes wait for the walk of a person who can be dead by then, a fourth for a blow somebody else can strike;
// the controls never came back, and an open scene cannot be saved. Each part finds its scene, or finds it corrected.

// Boratus' wolves thank the hero when their door is opened after his death. The scene waits for the first wolf. The
// wolves fight Boratus, so he can be dead, or gone with the others after their other scene (266), which asks for both.
State WolvesScene(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Boratus Cellar");
    const Function* dead = story.FindFunction("Dead", 1);
    const Function* triggered = story.FindFunction("Triggered", 1);
    if (!goal || !Usable(story, dead) || !Usable(story, triggered)) return State::Unknown;
    const Blob wolf = Npc("NPC_Wolf1"), left = String("Wolf1 leave");
    const std::uint32_t starts = story.RuleWith(*goal, Action("StartScene", {Integer(264)}));
    if (!starts || !story.RuleWith(*goal, Action("Triggered", {left}))) return State::Unknown;
    std::vector<Expected> expected{{false, "ObjectOpened", {Object(kObject, "OBJECT_Z_Boratus_Door2")}},
                                   {false, "Dead", {Npc("NPC_Boratus")}},
                                   {true, "Triggered", {String("Wolves gone1")}}};
    const auto conditions = story.ConditionsOf(starts);
    const bool always = ConditionsAre(story, conditions, expected);
    expected.insert(expected.end(), {{true, "Dead", {wolf}}, {true, "Triggered", {left}}});
    if (ConditionsAre(story, conditions, expected)) return State::Present;
    if (!always || !AddConditions(story, changes, *goal, starts, {{true, dead, {wolf}}, {true, triggered, {left}}})) {
        return State::Unknown;
    }
    return State::Needed;
}

// Elora thanks the hero for her rescue from Zombie Jake. If she died before he took her away, the scene is left out:
// its monsters go all the same, and the quest to save her has failed.
State EloraScene(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Zombie Jake Poor Graveyard Cellar");
    const Function* killed = story.FindFunction("NpcKilled", 1);
    const Function* running = story.FindFunction("Running", 1);
    const Function* dead = story.FindFunction("Dead", 1);
    const Function* clear = story.FindFunction("KillMonstersInRegion", 1);
    const Function* fail = story.FindFunction("SetQuestFailed", 1);
    if (!goal || !clear || !fail || !Usable(story, killed) || !Usable(story, running) || !Usable(story, dead)) {
        return State::Unknown;
    }
    const Blob jake = Npc("NPC_Zombie_Jake"), elora = Npc("NPC_Elora"), fight = String("Zombie Jake poor graveyard");
    const Blob over = Not(Action("Running", {fight})), failed = Action("SetQuestFailed", {Integer(190)});
    const Blob above = Action("KillMonstersInRegion", {Object(kRegion, "REGION_poor_graveyard")});
    const Blob below = Action("KillMonstersInRegion", {Object(kRegion, "REGION_poor_graveyard_cellar")});
    const std::uint32_t starts = story.RuleWith(*goal, Action("StartScene", {Integer(107)}));
    const std::uint32_t walks = story.RuleWith(*goal, Action("StartScriptFrame", {elora, String("Elora to Hero")}));
    const std::uint32_t without = story.RuleWith(*goal, failed);
    if (!starts || !walks || !ConditionsAre(story, story.ConditionsOf(walks), {{false, "DoStartScene", {Integer(107)}}}) ||
        story.Find(story.NodeAt(walks).actions, above) < 0 || story.Find(story.NodeAt(walks).actions, below) < 0 ||
        story.NodeAt(starts).actions.entries.size() != 2 || story.Find(story.NodeAt(starts).actions, over) != 0) {
        return State::Unknown;
    }
    const auto when = [&](std::vector<Expected> more) {
        more.insert(more.begin(), {{false, "NpcKilled", {jake}}, {false, "Running", {fight}}});
        return more;
    };
    const auto conditions = story.ConditionsOf(starts);
    if (without) {
        const bool right = ConditionsAre(story, conditions, when({{true, "Dead", {elora}}})) &&
                           ConditionsAre(story, story.ConditionsOf(without), when({{false, "Dead", {elora}}}));
        return right ? State::Present : State::Unknown;
    }
    if (!ConditionsAre(story, conditions, when({})) ||
        !AddConditions(story, changes, *goal, starts, {{true, dead, {elora}}})) {
        return State::Unknown;
    }
    AddRule(story, changes, *goal, {{false, killed, {jake}}, {false, running, {fight}}, {false, dead, {elora}}},
            {{running, over}, {clear, above}, {clear, below}, {fail, failed}}, starts);
    return State::Needed;
}

// Theus calls the hero to the merchants' meeting, part of the main quest. Without him the goal ends at once, and its
// end does what his message would have led to: the quest, the merchants on their way. If he dies on his way to the
// hero, the scene ends as after the talk.
State TheusScene(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Merchant meeting 0");
    const Function* leaves = story.FindFunction("NpcLeavesRegion", 2);
    const Function* dead = story.FindFunction("Dead", 1);
    const Function* killed = story.FindFunction("NpcKilled", 1);
    const Function* started = story.FindFunction("SceneStarted", 1);
    const Function* shift = story.FindFunction("ShiftToNpc", 1);
    const Function* endScene = story.FindFunction("EndScene", 1);
    if (!goal || !shift || !endScene || !Usable(story, leaves) || !Usable(story, dead) || !Usable(story, killed) ||
        !Usable(story, started)) {
        return State::Unknown;
    }
    const Blob hero = Npc("NPC_Hero"), theus = Npc("NPC_Theus"), scene = Integer(9), done = GoalCompleted(goal->id);
    const Blob room = Object(kRegion, "REGION_stormfist_castle_lela_room");
    const std::uint32_t starts = story.RuleWith(*goal, Action("StartScene", {scene}));
    const std::uint32_t walks = story.RuleWith(*goal, Action("StartScriptFrame", {theus, String("Theus to Hero")}));
    if (!starts || !walks || !ConditionsAre(story, story.ConditionsOf(walks), {{false, "DoStartScene", {scene}}}) ||
        story.Find(goal->exit, Action("SetQuestAccepted", {Integer(40)})) < 0) {
        return State::Unknown;
    }
    const Expected leaving{false, "NpcLeavesRegion", {hero, room}};
    const std::vector<NewAction> ending{{shift, Action("ShiftToNpc", {hero})}, {endScene, Action("EndScene", {scene})}, {nullptr, done}};
    int without = 0, onTheWay = 0;
    for (const std::uint32_t rule : story.RulesOf(*goal)) {
        const List& own = story.NodeAt(rule).actions;
        if (ConditionsAre(story, story.ConditionsOf(rule), {{false, "NpcKilled", {theus}}, {false, "SceneStarted", {scene}}})) {
            if (own.entries.size() != ending.size()) return State::Unknown;
            for (std::size_t i = 0; i < ending.size(); ++i) {
                if (!story.Is(own.entries[i], ending[i].bytes)) return State::Unknown;
            }
            ++onTheWay;
        }
        without += story.NodeAt(rule).actions.entries.size() == 1 && story.Find(story.NodeAt(rule).actions, done) == 0 &&
                   ConditionsAre(story, story.ConditionsOf(rule), {leaving, {false, "Dead", {theus}}});
    }
    const auto conditions = story.ConditionsOf(starts);
    if (ConditionsAre(story, conditions, {leaving, {true, "Dead", {theus}}})) {
        return without == 1 && onTheWay == 1 ? State::Present : State::Unknown;
    }
    if (without || onTheWay || !ConditionsAre(story, conditions, {leaving}) ||
        !AddConditions(story, changes, *goal, starts, {{true, dead, {theus}}})) {
        return State::Unknown;
    }
    AddRule(story, changes, *goal, {{false, leaves, {hero, room}}, {false, dead, {theus}}}, {{nullptr, done}}, starts);
    AddRule(story, changes, *goal, {{false, killed, {theus}}, {false, started, {scene}}}, ending, starts);
    return State::Needed;
}

// Smiruk tries the right axe on Vradnir, who has one hit point left. Only a death by Smiruk's hand gave the controls
// back. The game reports a death twice, first with the killer: a mark keeps the second report from starting the
// talk again. The goal has another way out, the orcs' attack on the hero: the quest has failed then, and the scene
// has to end there too.
State SmirukScene(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Slasher");
    const Function* killed = story.FindFunction("NpcKilled", 1);
    const Function* triggered = story.FindFunction("Triggered", 1);
    const Function* walk = story.FindFunction("StartScriptFrame", 2);
    const Function* disabled = story.FindFunction("InterfaceDisabled", 2);
    const Function* shift = story.FindFunction("ShiftToNpc", 1);
    const Function* talk = story.FindFunction("SetAndStartDialog", 2);
    const Function* endScene = story.FindFunction("EndScene", 1);
    if (!goal || !endScene || !walk || !disabled || !shift || !talk || !Usable(story, killed) || !Usable(story, triggered)) {
        return State::Unknown;
    }
    const Blob smiruk = Npc("NPC_Smiruk"), vradnir = Npc("NPC_Vradnir");
    const Blob axe = String("Player gives real axe to Smiruk"), tried = String("Smiruk has tried the real axe");
    const Blob mark = Action("Triggered", {tried});
    const std::vector<NewAction> actions{{triggered, mark},
                                         {walk, Action("StartScriptFrame", {smiruk, String("Smiruk idle")})},
                                         {disabled, Action("InterfaceDisabled", {Engine(), Integer(0)})},
                                         {shift, Action("ShiftToNpc", {Npc("NPC_Hero")})},
                                         {talk, Action("SetAndStartDialog", {smiruk, Dialog("DIALOG_Smiruk_Happy")})}};
    const std::uint32_t scene = story.RuleWith(*goal, Action("Triggered", {axe}));
    if (!scene || !ConditionsAre(story, story.ConditionsOf(scene), {{false, "DoStartScene", {Integer(104)}}})) {
        return State::Unknown;
    }
    const Blob over = Action("EndScene", {Integer(104)});
    const std::uint32_t attack = story.RuleWith(*goal, Action("SetQuestFailed", {Integer(12)}));
    if (!attack || !ConditionsAre(story, story.ConditionsOf(attack), {{false, "SmirukTeamAttack", {Integer(1)}}})) {
        return State::Unknown;
    }
    const int ends = story.Find(story.NodeAt(attack).actions, over);
    std::uint32_t bySmiruk = 0;
    bool marks = false;
    int byAnybody = 0;
    for (const std::uint32_t rule : story.RulesOf(*goal)) {
        const List& own = story.NodeAt(rule).actions;
        if (story.Find(own, actions.back().bytes) < 0) continue;
        const std::size_t skipped = own.entries.size() == actions.size() ? 0 : 1;  // without the mark
        if (own.entries.size() + skipped != actions.size()) return State::Unknown;
        for (std::size_t i = 0; i < own.entries.size(); ++i) {
            if (!story.Is(own.entries[i], actions[i + skipped].bytes)) return State::Unknown;
        }
        const auto when = story.ConditionsOf(rule);
        if (!bySmiruk && ConditionsAre(story, when, {{false, "NpcKilledBy", {vradnir, smiruk}}})) {
            bySmiruk = rule;
            marks = !skipped;
        } else if (!skipped && ConditionsAre(story, when, {{false, "NpcKilled", {vradnir}},
                                                           {false, "Triggered", {axe}},
                                                           {true, "Triggered", {tried}}})) {
            ++byAnybody;
        } else {
            return State::Unknown;
        }
    }
    if (!bySmiruk) return State::Unknown;
    if (marks && byAnybody == 1 && ends == 0) return State::Present;
    if (marks || byAnybody || ends >= 0) return State::Unknown;
    AddAction(changes, story.NodeAt(bySmiruk).actions, 0, mark);
    changes.Increase(triggered->calls);
    AddAction(changes, story.NodeAt(attack).actions, 0, over);
    changes.Increase(endScene->calls);
    AddRule(story, changes, *goal,
            {{false, killed, {vradnir}}, {false, triggered, {axe}}, {true, triggered, {tried}}}, actions, bySmiruk);
    return State::Needed;
}

// Two talks run while a scene holds the controls, and only certain lines lead out of the scene. Closed before such a
// line, the controls stayed locked and the game could not be saved any more. Every way through both talks comes to such
// a line, so the close button is locked.
//
// Yarun, caught in the assassins' guild, offers a meeting with Cybu (main quest).
State YarunTalk(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Yarun");
    const Blob hero = Npc("NPC_Hero"), yarun = Npc("NPC_Yarun");
    const std::uint32_t out = goal ? story.RuleWith(*goal, Action("StartScriptFrame", {yarun, String("Yarun remove")})) : 0;
    const std::uint32_t over = goal ? story.RuleWith(*goal, Action("EndScene", {Integer(106)})) : 0;
    if (!out || !over ||
        !ConditionsAre(story, story.ConditionsOf(out),
                       {{false, "DialogEnds", {Dialog("DIALOG_Yarun_Surrenders"), hero, yarun}},
                        {false, "DialogConditionTrue", {Event("DIALOG_EVENT_yarun_arranges_meeting")}}}) ||
        !ConditionsAre(story, story.ConditionsOf(over), {{false, "NpcScriptFrameFinished", {yarun, String("Yarun remove")}}})) {
        return State::Unknown;
    }
    return LockedTalk(story, changes, *goal, "NPC_Yarun", "DIALOG_Yarun_Surrenders",
                      {{false, "NpcScriptFrameFinished", {hero, String("Hero to Yarun")}}});
}

// Penumbra, when the hero comes to her for the first time: she is freed, or fights him.
State PenumbraTalk(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Penumbra");
    const Blob hero = Npc("NPC_Hero"), talk = Dialog("DIALOG_Penumbra");
    const Blob follows = String("Hero help Penumbra escape"), fights = String("Hero fights Penumbra");
    const std::uint32_t freed = goal ? story.RuleWith(*goal, Action("Triggered", {follows})) : 0;
    const std::uint32_t fight = goal ? story.RuleWith(*goal, Action("Triggered", {fights})) : 0;
    if (!freed || !fight ||
        !ConditionsAre(story, story.ConditionsOf(freed),
                       {{false, "DialogEnds", {talk}},
                        {false, "DialogConditionTrue", {Event("DIALOG_EVENT_penumbra_freed")}},
                        {true, "Triggered", {follows}}}) ||
        !ConditionsAre(story, story.ConditionsOf(fight),
                       {{false, "DialogEnds", {talk}},
                        {false, "DialogConditionTrue", {Event("DIALOG_EVENT_fight_penumbra")}},
                        {true, "Triggered", {fights}}}) ||
        story.Find(story.NodeAt(freed).actions, Action("StartScriptFrame", {Npc("NPC_Penumbra"), String("Penumbra moves")})) < 0 ||
        story.Find(story.NodeAt(fight).actions, Action("InterfaceDisabled", {Engine(), Integer(0)})) < 0 ||
        story.Find(story.NodeAt(fight).actions, Action("EndScene", {Integer(257)})) < 0) {
        return State::Unknown;
    }
    return LockedTalk(story, changes, *goal, "NPC_Penumbra", "DIALOG_Penumbra",
                      {{false, "DoStartScene", {Integer(257)}},
                       {false, "Triggered", {String("Hero approaches Penumbra")}},
                       {true, "Triggered", {String("Hero Penumbra exchange")}},
                       {true, "Triggered", {String("Hero Penumbra enter treatment room")}},
                       {true, "Triggered", {fights}}});
}

// All parts or none.
template <typename... Parts>
State Together(const Story& story, Changes& changes, Parts... parts) {
    int needed = 0, present = 0;
    for (const auto part : {parts...}) {
        const State state = part(story, changes);
        if (state == State::Unknown) return state;
        ++(state == State::Needed ? needed : present);
    }
    if (needed && present) return State::Unknown;
    return needed ? State::Needed : State::Present;
}

State SceneDeaths(const Story& story, Changes& changes) {
    return Together(story, changes, &WolvesScene, &EloraScene, &TheusScene, &SmirukScene);
}

State SceneTalks(const Story& story, Changes& changes) {
    return Together(story, changes, &YarunTalk, &PenumbraTalk);
}

// Varlat, healed in Aleroth, meets the hero again in Verdistis and gives him a ring. The talk comes once, and he leaves
// for good whether he has given the ring or not. Every way through the talk comes to that line, so the close button is
// locked.
State VarlatRing(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Varlat_Verdistis");
    const Blob varlat = Npc("NPC_Varlat"), talk = Dialog("DIALOG_Varlat_Verdistis"), ring = Event("DIALOG_EVENT_varlat_gives_ring");
    const Blob spoken = String("Hero speaks to Varlat"), leaves = Action("StartScriptFrame", {varlat, String("Varlat leaves")});
    if (!goal) return State::Unknown;
    int gives = 0, refuses = 0;
    for (const std::uint32_t rule : story.RulesOf(*goal)) {
        const List& actions = story.NodeAt(rule).actions;
        if (story.Find(actions, leaves) < 0) continue;
        const bool gift = story.Find(actions, Action("PutObjectInInventory", {Npc("NPC_Hero"), Object(kObject, "OBJECT_Varlat_Reward")})) >= 0;
        if (!ConditionsAre(story, story.ConditionsOf(rule), {{false, "DialogEnds", {talk}}, {!gift, "DialogConditionTrue", {ring}}})) {
            return State::Unknown;
        }
        ++(gift ? gives : refuses);
    }
    if (gives != 1 || refuses != 1) return State::Unknown;
    return LockedTalk(story, changes, *goal, "NPC_Varlat", "DIALOG_Varlat_Verdistis",
                      {{false, "NpcScriptFrameFinished", {varlat, String("Varlat moves")}},
                       {false, "Triggered", {String("Hero sees Varlat in Verdistis")}},
                       {true, "Triggered", {spoken}}});
}

// The guard above the prison of Stormfist Castle refuses the way down and has the hero walk out of the room. He dies in
// the orcs' attack on the merchants' meeting (main quest), but nothing asks for that. From the moment the hero is no
// longer Lord Protector, right after the attack, the talk does not start any more. Not from the guard's death on: during
// the attack the hero can walk about, and behind the locked door below the stairs a way leads out of the castle and past
// the end of that scene (docs/re/quest-order.md).
State CellarGuard(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("Castle Cellar no entry");
    const Function* event = story.FindFunction("DialogConditionTrue", 1);
    if (!goal || !Usable(story, event)) return State::Unknown;
    const Blob hero = Npc("NPC_Hero"), guard = Npc("NPC_Cellar_Guard_1"), dialog = Dialog("DIALOG_Castle_Cellar_no_entry");
    const Blob walk = String("Hero leave castle cellar entrance"), over = Event("DIALOG_EVENT_protector_player_ends_to_be");
    const Blob talk = Action("SetAndStartDialog", {guard, dialog});
    const std::uint32_t out = story.RuleWith(*goal, Action("StartScriptFrame", {hero, walk}));
    if (!out || !ConditionsAre(story, story.ConditionsOf(out), {{false, "DialogEnds", {dialog, hero, guard}}})) {
        return State::Unknown;
    }
    std::uint32_t starts = 0;
    for (const std::uint32_t rule : story.RulesOf(*goal)) {
        if (story.Find(story.NodeAt(rule).actions, talk) < 0) continue;
        if (starts) return State::Unknown;
        starts = rule;
    }
    if (!starts) return State::Unknown;
    std::vector<Expected> expected{{false, "NpcEntersRegion", {hero, Object(kRegion, "REGION_stormfist_castle_cellar_entrance")}},
                                   {true, "PlayerInPrison", {Integer(1)}}};
    const auto conditions = story.ConditionsOf(starts);
    const bool always = ConditionsAre(story, conditions, expected);
    expected.push_back({true, "DialogConditionTrue", {over}});
    if (ConditionsAre(story, conditions, expected)) return State::Present;
    return always && AddLastCondition(story, changes, *goal, starts, true, *event, {over}) ? State::Needed : State::Unknown;
}

struct Fix {
    StoryFix id;
    const char* key;
    const char* what;
    State (*plan)(const Story&, Changes&);
};
constexpr Fix kFixes[] = {
    {kStoryBrokenWheel, "StoryBrokenWheel", "Broken wheel", &BrokenWheel},
    {kStoryWeather, "StoryWeather", "talking tree's storm", &Weather},
    {kStoryTownCrier, "StoryTownCrier", "town crier", &TownCrier},
    {kStoryRalphCamera, "StoryRalphCamera", "Ralph's camera", &RalphCamera},
    {kStoryMerchantsGuild, "StoryMerchantsGuild", "Merchants Guild for gold", &MerchantsGuild},
    {kStoryZombieJake, "StoryZombieJake", "Zombie Jake's cellar", &ZombieJake},
    {kStoryJoram, "StoryJoram", "Joram", &Joram},
    {kStoryTipsixKey, "StoryTipsixKey", "Tipsix' key", &TipsixKey},
    {kStoryElrathKey, "StoryElrathKey", "Dr. Elrath's key", &ElrathKey},
    {kStoryRobBottle, "StoryRobBottle", "Rob's bottle", &RobBottle},
    {kStoryVictor, "StoryVictor", "Victor and Antoinette", &Victor},
    {kStoryGarthTrade, "StoryGarthTrade", "Garth's trade", &GarthTrade},
    {kStorySlasher, "StorySlasher", "Smiruk's scene", &Slasher},
    {kStoryCorinnaWine, "StoryCorinnaWine", "Corinna's wine", &CorinnaWine},
    {kStoryVampire, "StoryVampire", "vampire's cave", &Vampire},
    {kStoryMarkham, "StoryMarkham", "Sir Markham's talk", &Markham},
    {kStoryBridgeTrolls, "StoryBridgeTrolls", "trolls at the bridge", &BridgeTrolls},
    {kStoryFinnigan, "StoryFinnigan", "Finnigan's lock picks", &Finnigan},
    {kStoryHolyWeapons, "StoryHolyWeapons", "holy weapons", &HolyWeapons},
    {kStoryCybuGuards, "StoryCybuGuards", "Cybu's arrest", &CybuGuards},
    {kStoryNemrisStatue, "StoryNemrisStatue", "Nemris' statue", &NemrisStatue},
    {kStoryTalkingTree, "StoryTalkingTree", "talking tree's gifts", &TalkingTree},
    {kStoryBeesGarden, "StoryBeesGarden", "bees' garden", &BeesGarden},
    {kStoryWineMerchant, "StoryWineMerchant", "Anthrabert's wine", &WineMerchant},
    {kStoryRalphRoom, "StoryRalphRoom", "Ralph's private room", &RalphRoom},
    {kStoryMitoxPoison, "StoryMitoxPoison", "Mitox' poison", &MitoxPoison},
    {kStoryPedroNote, "StoryPedroNote", "Pedro's note", &PedroNote},
    {kStorySceneDeaths, "StorySceneDeaths", "scenes with a dead person", &SceneDeaths},
    {kStorySceneTalks, "StorySceneTalks", "talks inside a scene", &SceneTalks},
    {kStoryVarlatRing, "StoryVarlatRing", "Varlat's ring", &VarlatRing},
    {kStoryCellarGuard, "StoryCellarGuard", "dead cellar guard", &CellarGuard},
};

std::string NamesOf(unsigned fixes) {
    std::string names;
    for (const Fix& fix : kFixes) {
        if (!(fixes & fix.id)) continue;
        if (!names.empty()) names += ", ";
        names += fix.what;
    }
    return names;
}

// --- The game's load

using LoadFn = bool(__thiscall*)(void* osiris, const char* path);
LoadFn g_load = nullptr;
unsigned g_wanted = 0;

const std::wstring kCopyPrefix = std::wstring(paths::kFileStem) + L"-story-";

// Loads a corrected copy. `loaded` stays false if nothing is loaded: the game's own file is to be loaded then.
void LoadFixed(void* osiris, const char* path, bool& loaded) {
    const auto start = std::chrono::steady_clock::now();
    const std::vector<std::uint8_t> original = tempcopy::ReadAll(path);
    if (original.empty()) return;  // the game reports it
    const StoryResult result = FixStory(original, g_wanted);
    const std::string name = tempcopy::ForLog(path);
    if (!result.readable) {
        log::Warn("Story {}: not readable for the mod - loaded without fixes", name);
        return;
    }
    if (result.unknown) log::Warn("Story {}: rule not as expected, not fixed: {}", name, NamesOf(result.unknown));
    if (result.present) log::Debug("Story {}: already right: {}", name, NamesOf(result.present));
    if (result.data.empty()) return;
    const tempcopy::Copy copy(kCopyPrefix, result.data);
    if (!copy.GamePath()) {
        log::Warn("Story {}: no temporary copy possible - loaded without fixes", name);
        return;
    }
    const auto spent = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
    loaded = g_load(osiris, copy.GamePath());
    if (!loaded) {
        log::Warn("Story {}: the corrected copy was refused - loaded without fixes", name);
        return;
    }
    log::Info("Story {}: fixed: {} ({} ms)", name, NamesOf(result.applied), spent.count());
}

bool __fastcall LoadDetour(void* osiris, void* /*edx*/, const char* path) {
    bool loaded = false;
    try {
        if (path) LoadFixed(osiris, path, loaded);
    } catch (const std::exception&) {
        if (!loaded) log::Warn("Story: error in the mod - loaded without fixes");
    }
    return loaded || g_load(osiris, path);
}

}  // namespace

StoryResult FixStory(std::span<const std::uint8_t> data, unsigned wanted) {
    StoryResult result;
    const auto story = Story::Parse(data);
    if (!story) return result;
    result.readable = true;
    Changes changes(*story);
    for (const Fix& fix : kFixes) {
        if (!(wanted & fix.id)) continue;
        Changes planned = changes;  // nothing of a fix that gives up halfway
        switch (fix.plan(*story, planned)) {
            case State::Needed:
                result.applied |= fix.id;
                changes = std::move(planned);
                break;
            case State::Present:
                result.present |= fix.id;
                break;
            case State::Unknown:
                result.unknown |= fix.id;
                break;
        }
    }
    if (!result.applied) return result;

    // Read the result again: every fix must be in it, and nothing must be missing.
    auto fixed = Apply(data, changes.List());
    const auto check = fixed ? Story::Parse(*fixed) : std::nullopt;
    bool good = check.has_value();
    for (const Fix& fix : kFixes) {
        if (!good || !(result.applied & fix.id)) continue;
        Changes none(*check);
        good = fix.plan(*check, none) == State::Present;
    }
    good = good && check->Nodes().size() == story->Nodes().size() + changes.NodesAdded() &&
           check->Adaptors().size() == story->Adaptors().size() + changes.AdaptorsAdded();
    if (good) {
        result.data = std::move(*fixed);
    } else {
        result.unknown |= result.applied;
        result.applied = 0;
    }
    return result;
}

bool InstallStoryFixesAt(void* load, unsigned wanted) {
    if (!load) return false;
    g_wanted = wanted;
    return hooks::CreateRaw("StoryLoad", load, reinterpret_cast<void*>(&LoadDetour), reinterpret_cast<void**>(&g_load)) &&
           hooks::Enable("StoryLoad");
}

bool InstallStoryFixes() {
    unsigned wanted = 0;
    for (const Fix& fix : kFixes) {
        if (config::GetBool("Fixes", fix.key, true)) wanted |= fix.id;
        else log::Info("Story, {}: as in the original ([Fixes] {}=0)", fix.what, fix.key);
    }
    if (!wanted) return false;
    tempcopy::RemoveOld(kCopyPrefix);
    const HMODULE osiris = GetModuleHandleW(L"OsirisDLL.dll");
    void* load = osiris ? reinterpret_cast<void*>(GetProcAddress(osiris, kStoryLoadExport)) : nullptr;
    if (!InstallStoryFixesAt(load, wanted)) {
        log::Warn("Story: OsirisDLL.dll not found or different - as in the original");
        return false;
    }
    log::Info("Story: rules corrected on every load: {} ([Fixes] Story*=1)", NamesOf(wanted));
    return true;
}

}  // namespace ddmod::features
