#include "features/storyfixes.h"

#include <chrono>
#include <exception>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>

#include <windows.h>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/paths.h"
#include "game/story.h"

namespace ddmod::features {
namespace {

using namespace game::story;
namespace fs = std::filesystem;

enum class State {
    Unknown,  // not what is expected
    Needed,   // the faulty rule; the changes have been added
    Present,  // right already
};
using Changes = std::vector<Change>;

const Blob kAny;  // no fixed value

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

void Replace(Changes& changes, std::uint32_t at, const Blob& bytes) {
    changes.push_back({at, static_cast<std::uint32_t>(bytes.size()), bytes});
}

void Insert(Changes& changes, std::uint32_t at, const Blob& bytes) { changes.push_back({at, 0, bytes}); }

void Increase(const Story& story, Changes& changes, std::uint32_t at, std::uint32_t by = 1) {
    Replace(changes, at, Number(ValueAt(story, at) + by));
}

// Puts an action into a list before entry `position` (the number of entries = at the end).
void AddAction(const Story& story, Changes& changes, const List& list, std::size_t position, const Blob& action) {
    Increase(story, changes, list.count);
    Insert(changes, position < list.entries.size() ? list.entries[position].begin : list.end, action);
}

// What the story compiler notes in a rule for a value that may be anything.
Blob UnusedVariable(std::uint32_t type) {
    Blob bytes{1};
    Append(bytes, Object(type, ""));
    Append(bytes, {0, 0, 1, 0, 1, 0});
    return bytes;
}

// The last rule of the game wants the hero as the demon's killer. A summoned creature that strikes the
// last blow leaves the game without its end.
State DemonOfLies(const Story& story, Changes& changes) {
    const Goal* goal = story.FindGoal("FD Demon Of Lies");
    const std::uint32_t rule = goal ? story.RuleWith(*goal, Action("PlayCutscene", {Engine(), Integer(2)})) : 0;
    if (!rule) return State::Unknown;
    const auto conditions = story.ConditionsOf(rule);
    const Blob demon = Npc("NPC_Demon_Of_Lies_FD"), hero = Npc("NPC_Hero");
    if (conditions.size() == 2 && story.Matches(conditions[0], false, "NpcKilledBy", {demon, kAny})) return State::Present;
    if (!ConditionsAre(story, conditions, {{false, "NpcKilledBy", {demon, hero}}, {true, "Dead", {hero}}})) {
        return State::Unknown;
    }
    const Node& node = story.NodeAt(rule);
    if (node.variables != 0) return State::Unknown;
    const Adaptor& adaptor = story.AdaptorAt(conditions[0].adaptor);
    for (const Adaptor::Fixed& fixed : adaptor.fixed) {
        if (fixed.column == 1) changes.push_back({fixed.entry.begin, fixed.entry.end - fixed.entry.begin, {}});
    }
    Replace(changes, adaptor.fixedCount, {1});
    Replace(changes, node.variableCount, {1});
    Insert(changes, node.variablesEnd, UnusedVariable(kNpc));
    return State::Needed;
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
    changes.push_back({value.begin, value.end - value.begin, right});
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
    AddAction(story, changes, goal->exit, 0, stop);
    Increase(story, changes, function->calls);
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
    AddAction(story, changes, actions, actions.entries.size(), completed);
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
    AddAction(story, changes, actions, next, shift);
    Increase(story, changes, function->calls);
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
    const Node& events = story.NodeAt(two->node);
    const Node& marks = story.NodeAt(triggered->node);
    if (join.next != Connection{rule, 0, guild->id} || node.sourceWire != Connection{last, 2, guild->id} ||
        events.kind != kEvent || marks.kind != kFact) {
        return State::Unknown;
    }
    const auto nodes = static_cast<std::uint32_t>(story.Nodes().size());
    const auto adaptors = static_cast<std::uint32_t>(story.Adaptors().size());

    // "Not paid yet" goes between the last condition and the rule.
    const std::uint32_t condition = nodes + 1;
    Replace(changes, join.nextAt, Wire({condition, 1, guild->id}));
    Blob added{kAndNot};
    Append(added, Number(condition));
    Append(added, Number(0));
    Append(added, Name(""));
    Append(added, Wire({rule, 0, guild->id}));
    Append(added, Number(last));
    Append(added, Number(triggered->node));
    Append(added, Number(adaptors + 1));
    Append(added, Number(adaptors + 2));
    Append(added, Number(node.source));
    Append(added, Wire(node.sourceWire));
    added.push_back(node.sourceDepth);
    Append(added, Number(triggered->node));
    Append(added, Wire({condition, 2, guild->id}));
    added.push_back(1);
    Replace(changes, node.leftAt, Number(condition));
    Replace(changes, node.sourceAt, Number(triggered->node));
    Replace(changes, node.sourceAt + 4, Wire({condition, 2, guild->id}));
    AddAction(story, changes, node.actions, 0, paid);
    Increase(story, changes, marks.wireCount);
    Insert(changes, marks.wiresEnd, Wire({condition, 2, guild->id}));
    Increase(story, changes, triggered->wires);
    Increase(story, changes, triggered->calls);

    // The check of the gold, on the event with two values.
    const std::uint32_t checkRule = nodes + 2;
    added.push_back(kRule);
    Append(added, Number(checkRule));
    Append(added, Number(0));
    Append(added, Name(""));
    Append(added, Wire({}));
    Append(added, Number(two->node));
    Append(added, Number(adaptors + 3));
    Append(added, Number(0));
    Append(added, Wire({}));
    added.push_back(0);
    Append(added, Number(1));
    Append(added, checkMoney);
    added.push_back(1);
    Append(added, UnusedVariable(kDialog));
    Append(added, Number(story.NodeAt(oldCheck).line));
    Increase(story, changes, events.wireCount);
    Insert(changes, events.wiresEnd, Wire({checkRule, 0, malcolm->id}));
    Increase(story, changes, two->wires);
    Increase(story, changes, check->calls);

    Increase(story, changes, story.NodeCountAt(), 2);
    Insert(changes, story.NodesEnd(), added);

    Blob looks = Number(adaptors + 1);  // nothing fixed, no values
    Append(looks, {0, 0, 0});
    Append(looks, Number(adaptors + 2));
    Append(looks, {1, 0});
    Append(looks, paidName);
    Append(looks, {1, 0xFF, 0});
    Append(looks, Number(adaptors + 3));
    Append(looks, {1, 0});
    Append(looks, Npc("NPC_Malcolm"));
    Append(looks, {2, 0xFF, 0xFF, 0});
    Increase(story, changes, story.AdaptorCountAt(), 3);
    Insert(changes, story.AdaptorsEnd(), looks);
    return State::Needed;
}

struct Fix {
    StoryFix id;
    const char* key;
    const char* what;
    State (*plan)(const Story&, Changes&);
};
constexpr Fix kFixes[] = {
    {kStoryDemonOfLies, "StoryDemonOfLies", "Demon of Lies", &DemonOfLies},
    {kStoryBrokenWheel, "StoryBrokenWheel", "Broken wheel", &BrokenWheel},
    {kStoryWeather, "StoryWeather", "talking tree's storm", &Weather},
    {kStoryTownCrier, "StoryTownCrier", "town crier", &TownCrier},
    {kStoryRalphCamera, "StoryRalphCamera", "Ralph's camera", &RalphCamera},
    {kStoryMerchantsGuild, "StoryMerchantsGuild", "Merchants Guild for gold", &MerchantsGuild},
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

constexpr std::uintmax_t kMaxStorySize = 64u << 20;
const std::wstring kCopyPrefix = std::wstring(paths::kFileStem) + L"-story-";

// Where the copies go: the user's temporary folder, else the mod's own folder.
std::vector<fs::path> CopyDirs() {
    std::vector<fs::path> dirs;
    wchar_t temp[MAX_PATH + 1] = {};
    const DWORD length = GetTempPathW(static_cast<DWORD>(std::size(temp)), temp);
    if (length > 0 && length < std::size(temp)) dirs.emplace_back(temp);
    dirs.push_back(paths::ModDir() / paths::kFileStem);
    return dirs;
}

// Copies a crash has left behind.
void RemoveOldCopies() {
    for (const fs::path& dir : CopyDirs()) {
        WIN32_FIND_DATAW found{};
        const HANDLE search = FindFirstFileW((dir / (kCopyPrefix + L"*.tmp")).c_str(), &found);
        if (search == INVALID_HANDLE_VALUE) continue;
        do {
            std::error_code ignored;
            fs::remove(dir / found.cFileName, ignored);
        } while (FindNextFileW(search, &found));
        FindClose(search);
    }
}

// The game opens files by their name in the system's code page.
std::optional<std::string> GameName(const fs::path& path) {
    char name[MAX_PATH] = {};
    BOOL replaced = FALSE;
    const int length = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, path.c_str(), -1, name,
                                           static_cast<int>(std::size(name)), nullptr, &replaced);
    if (length <= 0 || replaced) return std::nullopt;
    return std::string(name);
}

// A file that exists as long as the object.
class Copy {
public:
    explicit Copy(const std::vector<std::uint8_t>& data) {
        for (const fs::path& dir : CopyDirs()) {
            const fs::path path = dir / (kCopyPrefix + std::to_wstring(GetCurrentProcessId()) + L".tmp");
            const auto name = GameName(path);
            if (!name) continue;
            path_ = path;
            std::ofstream file(path, std::ios::binary | std::ios::trunc);
            file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
            file.close();
            if (file) {
                name_ = *name;
                return;
            }
            Remove();
        }
    }
    ~Copy() { Remove(); }
    Copy(const Copy&) = delete;
    Copy& operator=(const Copy&) = delete;

    const char* GamePath() const { return name_.empty() ? nullptr : name_.c_str(); }

private:
    void Remove() {
        std::error_code ignored;
        if (!path_.empty()) fs::remove(path_, ignored);
        path_.clear();
    }
    fs::path path_;
    std::string name_;
};

std::vector<std::uint8_t> ReadAll(const char* path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) return {};
    const std::streamoff size = file.tellg();
    if (size <= 0 || static_cast<std::uintmax_t>(size) > kMaxStorySize) return {};
    std::vector<std::uint8_t> data(static_cast<std::size_t>(size));
    file.seekg(0);
    file.read(reinterpret_cast<char*>(data.data()), size);
    if (!file) return {};
    return data;
}

// The path as it may stand in the log (the game's code page may hold anything).
std::string ForLog(const char* path) {
    std::string text(path);
    for (char& c : text) {
        if (static_cast<unsigned char>(c) >= 0x80) c = '?';
    }
    return text;
}

// Loads a corrected copy; false = nothing loaded, the game's own file is to be loaded.
bool LoadFixed(void* osiris, const char* path) {
    const auto start = std::chrono::steady_clock::now();
    const std::vector<std::uint8_t> original = ReadAll(path);
    if (original.empty()) return false;  // the game reports it
    const StoryResult result = FixStory(original, g_wanted);
    const std::string name = ForLog(path);
    if (!result.readable) {
        log::Warn("Story {}: not readable for the mod - loaded without fixes", name);
        return false;
    }
    if (result.unknown) log::Warn("Story {}: rule not as expected, not fixed: {}", name, NamesOf(result.unknown));
    if (result.present) log::Debug("Story {}: already right: {}", name, NamesOf(result.present));
    if (result.data.empty()) return false;
    const Copy copy(result.data);
    if (!copy.GamePath()) {
        log::Warn("Story {}: no temporary copy possible - loaded without fixes", name);
        return false;
    }
    const auto spent = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
    if (!g_load(osiris, copy.GamePath())) {
        log::Warn("Story {}: the corrected copy was refused - loaded without fixes", name);
        return false;
    }
    log::Info("Story {}: fixed: {} ({} ms)", name, NamesOf(result.applied), spent.count());
    return true;
}

bool __fastcall LoadDetour(void* osiris, void* /*edx*/, const char* path) {
    try {
        if (path && LoadFixed(osiris, path)) return true;
    } catch (const std::exception&) {
        log::Warn("Story: error in the mod - loaded without fixes");
    }
    return g_load(osiris, path);
}

}  // namespace

StoryResult FixStory(std::span<const std::uint8_t> data, unsigned wanted) {
    StoryResult result;
    const auto story = Story::Parse(data);
    if (!story) return result;
    result.readable = true;
    Changes changes;
    for (const Fix& fix : kFixes) {
        if (!(wanted & fix.id)) continue;
        Changes planned;
        switch (fix.plan(*story, planned)) {
            case State::Needed:
                result.applied |= fix.id;
                changes.insert(changes.end(), planned.begin(), planned.end());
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
    auto fixed = Apply(data, std::move(changes));
    const auto check = fixed ? Story::Parse(*fixed) : std::nullopt;
    bool good = check.has_value();
    for (const Fix& fix : kFixes) {
        Changes none;
        if (good && (result.applied & fix.id)) good = fix.plan(*check, none) == State::Present;
    }
    const std::size_t added = result.applied & kStoryMerchantsGuild ? 1 : 0;
    good = good && check->Nodes().size() == story->Nodes().size() + 2 * added &&
           check->Adaptors().size() == story->Adaptors().size() + 3 * added;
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
    RemoveOldCopies();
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
