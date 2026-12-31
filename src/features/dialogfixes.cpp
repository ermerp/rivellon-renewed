#include "features/dialogfixes.h"

#include <cstring>
#include <exception>
#include <optional>
#include <string>
#include <utility>

#include "core/config.h"
#include "core/hooks.h"
#include "core/imports.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/tempcopy.h"
#include "game/dialogs.h"

namespace ddmod::features {
namespace {

using namespace game::dialogs;

enum class Check {
    Unknown,  // not what is expected
    Needed,   // the fault; the changes have been added
    Present,  // right already
};
using Ids = std::vector<std::uint32_t>;
using Links = std::vector<Link>;
using Changes = std::vector<Change>;

// Dialogs and events by their number, the same in every language (dialogids.dat).
constexpr std::uint32_t kEleanalessa = 38, kFinn = 47, kGavanariel = 50, kMarcus = 94, kElean = 201;
constexpr std::uint32_t kMitox = 16, kAlix = 51, kHomer = 69, kMardaneus = 95, kTrevor = 148, kJoram = 159, kZaknadrix = 161;
constexpr std::uint32_t kMardaneusCouncil = 4025, kMalachias = 8006;
constexpr std::uint32_t kGeorgeWasAddict = 503, kGeorgeMurderSolved = 504, kMurdererReported = 518;
constexpr std::uint32_t kGoneToMagicPlace = 82, kKnowsMagicPlace = 4081;
constexpr std::uint32_t kTrevorAsksForProof = 104, kTrevorPaysReward = 357, kTingalfGuilty = 8441;
constexpr std::uint32_t kMardaneusCured = 33, kJoramTellsOfMardaneus = 6066;
constexpr std::uint32_t kKnowsOfTrolls = 241, kTrollsSolved = 368, kTrollsAccepted = 16002, kTrollsRejected = 16003;
constexpr std::uint32_t kHealersLeft = 32, kAlixMissionAccepted = 70, kEscortReady = 144;
constexpr std::uint32_t kHasExplosives = 237, kTrainDestroyed = 238, kTrainAccepted = 535;
constexpr std::uint32_t kKnowsCaravanFate = 292, kGotCaravanReward = 8058, kToldCaravanFate = 8099;
constexpr std::uint32_t kWarPrevented = 57, kToldOfPeace = 8450, kGivesPicture = 296;
constexpr std::uint32_t kNecklaceDone = 111, kNecklaceOrdered = 112, kLover = 295, kHasNecklace = 297;
constexpr std::uint32_t kAntheaSaved = 8272, kAttitudeUp50 = 462, kGivesBow = 8366;
constexpr std::uint32_t kCurseLifted = 263, kFinnToldOfAbbey = 496, kFinnPays = 531;
constexpr std::uint32_t kHasMoney = 8004, kGivesGold = 8005, kBoratusMet = 8080, kSecondGift = 8110, kToldOfGem = 8329;

Link To(LinkType type, std::uint32_t dialog, std::uint32_t node) { return {type, NodeId(dialog, node)}; }

game::story::Blob Bytes(const Ids& ids) {
    auto bytes = Number(static_cast<std::uint32_t>(ids.size()));
    for (const std::uint32_t id : ids) game::story::Append(bytes, Number(id));
    return bytes;
}
game::story::Blob Bytes(const Links& links) {
    auto bytes = Number(static_cast<std::uint32_t>(links.size()));
    for (const Link& link : links) {
        game::story::Append(bytes, Number(link.type));
        game::story::Append(bytes, Number(link.node));
    }
    return bytes;
}
template <typename T>
void Replace(Changes& changes, const List<T>& list, const std::vector<T>& entries) {
    if (list.entries != entries) changes.push_back({list.at, list.end - list.at, Bytes(entries)});
}

// A line and what it must say. It has no other conditions and effects than these.
struct Line {
    const Node* node = nullptr;
    bool Is(const Ids& show, const Ids& hide, const Ids& set, const Links& links) const {
        return node && !node->greeting && node->show.entries == show && node->hide.entries == hide &&
               node->set.entries == set && node->clear.entries.empty() && node->links.entries == links;
    }
};

// Mardaneus' quest to find George's murderer: the hero may report the murderer only if he also knows that
// George took drugs, which he learns only by working for George. Whoever finds the murderer without that
// can never report him. As in patch 1.34 the solved murder is enough.
Check Mardaneus(const std::vector<Node>& nodes, Changes& changes) {
    const auto line = [&](std::uint32_t node) { return Line{Find(nodes, NodeId(kMardaneus, node))}; };
    const auto to = [](LinkType type, std::uint32_t node) { return To(type, kMardaneus, node); };
    const Line report = line(66);
    if (!line(67).Is({}, {}, {}, {to(kOffer, 87)}) || !line(87).Is({}, {}, {}, {to(kAnswer, 88)}) ||
        !line(88).Is({}, {}, {kMurdererReported}, {to(kDisable, 66)})) {
        return Check::Unknown;
    }
    const Links next{to(kAnswer, 67)};
    if (report.Is({kGeorgeMurderSolved}, {}, {}, next)) return Check::Present;
    if (!report.Is({kGeorgeWasAddict, kGeorgeMurderSolved}, {}, {}, next)) return Check::Unknown;
    Replace(changes, report.node->show, Ids{kGeorgeMurderSolved});
    return Check::Needed;
}

// The same report in the council of the seven. It also needs that the hero has not reported already: he may
// have done it in Mardaneus' house, and this line would come once more.
Check MardaneusCouncil(const std::vector<Node>& nodes, Changes& changes) {
    const auto line = [&](std::uint32_t node) { return Line{Find(nodes, NodeId(kMardaneusCouncil, node))}; };
    const auto to = [](LinkType type, std::uint32_t node) { return To(type, kMardaneusCouncil, node); };
    const Line report = line(10);
    if (!line(11).Is({}, {}, {}, {to(kOffer, 12)}) || !line(12).Is({}, {}, {}, {to(kAnswer, 13)}) ||
        !line(13).Is({}, {}, {kMurdererReported}, {to(kDisable, 10)})) {
        return Check::Unknown;
    }
    const Links next{to(kAnswer, 11)};
    if (report.Is({kGeorgeMurderSolved}, {kMurdererReported}, {}, next)) return Check::Present;
    if (!report.Is({kGeorgeWasAddict, kGeorgeMurderSolved}, {}, {}, next)) return Check::Unknown;
    Replace(changes, report.node->show, Ids{kGeorgeMurderSolved});
    Replace(changes, report.node->hide, Ids{kMurdererReported});
    return Check::Needed;
}

// The hero asks Zaknadrix for the council (line 1) and hears of the magic sphere (13); then he may go there
// (14) or come back later (16, which opens the questions 3 and 4 for that). Line 1 is closed for good on
// the way: by 19, without the mark "knows the place" the later questions need, or by 11, long before 16
// opens them. After that he has nothing to say to the imp but "wrong room", or nothing at all, and the
// council cannot be gathered. Patch 1.34 closes line 1 and sets the mark at 13, but still closes at 11,
// and keeps the player from leaving the dialog's window. Here 13 does it all: it closes line 1, sets the
// mark and opens the later questions, so the window may be closed at any point.
Check Zaknadrix(const std::vector<Node>& nodes, Changes& changes) {
    const auto line = [&](std::uint32_t node) { return Line{Find(nodes, NodeId(kZaknadrix, node))}; };
    const auto to = [](LinkType type, std::uint32_t node) { return To(type, kZaknadrix, node); };
    const Links later{to(kEnable, 3), to(kEnable, 4), to(kTakeOff, 3), to(kTakeOff, 4)};
    const Links offers{to(kOffer, 14), to(kOffer, 15)};
    if (!line(1).Is({}, {}, {}, {to(kAnswer, 5)}) ||
        !line(3).Is({kKnowsMagicPlace}, {}, {}, {to(kAnswer, 17), to(kTakeOff, 4)}) ||
        !line(4).Is({kKnowsMagicPlace}, {}, {}, {to(kTakeOff, 3)}) || !line(12).Is({}, {}, {}, {to(kAnswer, 13)}) ||
        !line(14).Is({}, {}, {kGoneToMagicPlace}, {}) || !line(16).Is({}, {}, {}, later)) {
        return Check::Unknown;
    }
    const Line sphere = line(11), touch = line(13), understood = line(19);
    const Ids mark{kKnowsMagicPlace};
    const Links on{to(kOffer, 12)}, onClosing{to(kOffer, 12), to(kDisable, 1)};
    const Links skip{to(kAnswer, 13), to(kTakeOff, 10)};
    const Links skipClosing{to(kDisable, 1), to(kAnswer, 13), to(kTakeOff, 10)};
    Links offersClosing = offers;
    offersClosing.push_back(to(kDisable, 1));
    Links offersAll = offersClosing;
    offersAll.insert(offersAll.end(), later.begin(), later.end());

    const bool patch = sphere.Is({}, {}, {}, onClosing) && touch.Is({}, {}, mark, offersClosing);
    const bool ours = sphere.Is({}, {}, {}, on) && touch.Is({}, {}, mark, offersAll);
    if (understood.Is({}, {}, {}, skip) && (patch || ours)) return Check::Present;
    if (!sphere.Is({}, {}, mark, onClosing) || !touch.Is({}, {}, {}, offers) ||
        !understood.Is({}, {}, {}, skipClosing)) {
        return Check::Unknown;
    }
    Replace(changes, sphere.node->set, Ids{});
    Replace(changes, sphere.node->links, on);
    Replace(changes, touch.node->set, mark);
    Replace(changes, touch.node->links, offersAll);
    Replace(changes, understood.node->links, skip);
    return Check::Needed;
}

// Trevor's quest to expose Tingalf: the hero may report him (line 20) as soon as Tingalf is found guilty,
// also if Trevor has never asked for it (19) and he is not even a member of the guild, and gets the reward.
// Patch 1.34 closes line 20 at the start of a game, but nothing in the dialog opens it again, so there the
// report is missing after the quest as well. Here the line also needs Trevor's request; for a Tingalf
// exposed before it, line 40 follows the request at once.
Check Trevor(const std::vector<Node>& nodes, Changes& changes) {
    const auto line = [&](std::uint32_t node) { return Line{Find(nodes, NodeId(kTrevor, node))}; };
    const auto to = [](LinkType type, std::uint32_t node) { return To(type, kTrevor, node); };
    const Line report = line(20);
    const Ids reward{kTrevorPaysReward};
    if (!line(19).Is({}, {}, {kTrevorAsksForProof}, {to(kEnable, 27), to(kTakeOff, 27), to(kOffer, 40)}) ||
        !line(40).Is({kTingalfGuilty}, reward, {}, {to(kAnswer, 32), to(kDisable, 20)}) ||
        !line(34).Is({}, {}, reward, {})) {
        return Check::Unknown;
    }
    const Links next{to(kAnswer, 21),  to(kTakeOff, 27), to(kTakeOff, 16), to(kTakeOff, 12),
                     to(kTakeOff, 10), to(kTakeOff, 25), to(kTakeOff, 6)};
    const Ids asked{kTingalfGuilty, kTrevorAsksForProof};
    if (report.Is(asked, reward, {}, next)) return Check::Present;
    if (!report.Is({kTingalfGuilty}, reward, {}, next)) return Check::Unknown;
    Replace(changes, report.node->show, asked);
    return Check::Needed;
}

// The beggar Malachias thanks for a gold piece (line 2) with a tale (4), and for every later one with a word
// (8). The tale closes line 2 for good, so there is no later one. Now it closes the line for this talk only.
Check Malachias(const std::vector<Node>& nodes, Changes& changes) {
    const auto line = [&](std::uint32_t node) { return Line{Find(nodes, NodeId(kMalachias, node))}; };
    const auto to = [](LinkType type, std::uint32_t node) { return To(type, kMalachias, node); };
    const Line tale = line(4);
    if (!line(2).Is({kHasMoney}, {}, {kGivesGold}, {to(kAnswer, 8), to(kAnswer, 4)}) ||
        !line(8).Is({kSecondGift}, {}, {}, {}) || !line(5).Is({}, {}, {kSecondGift}, {to(kAnswer, 6)})) {
        return Check::Unknown;
    }
    const auto with = [&](LinkType closes) {
        return Links{to(kOffer, 5), to(kTakeOff, 3), to(kTakeOff, 1), to(closes, 2)};
    };
    const Ids once{kBoratusMet, kSecondGift};
    if (tale.Is({}, once, {kToldOfGem}, with(kTakeOff))) return Check::Present;
    if (!tale.Is({}, once, {kToldOfGem}, with(kDisable))) return Check::Unknown;
    Replace(changes, tale.node->links, with(kTakeOff));
    return Check::Needed;
}

// Joram tells of the sick Mardaneus (line 3) when asked about the troubles (27). Two ways to that question are
// closed after the cure, the one over "tell me about this village" (36, 37) is not.
Check Joram(const std::vector<Node>& nodes, Changes& changes) {
    const auto line = [&](std::uint32_t node) { return Line{Find(nodes, NodeId(kJoram, node))}; };
    const auto to = [](LinkType type, std::uint32_t node) { return To(type, kJoram, node); };
    const Line ask = line(27);
    if (!line(3).Is({}, {}, {kJoramTellsOfMardaneus}, {to(kOffer, 28)}) || !line(37).Is({}, {}, {}, {to(kOffer, 27)})) {
        return Check::Unknown;
    }
    const Links next{to(kAnswer, 3)};
    if (ask.Is({}, {kMardaneusCured}, {}, next)) return Check::Present;
    if (!ask.Is({}, {}, {}, next)) return Check::Unknown;
    Replace(changes, ask.node->hide, Ids{kMardaneusCured});
    return Check::Needed;
}

// Homer speaks of the trolls (line 7) when the hero asks about his farm (1), and the later question (16) opens there. The
// first question was hidden as soon as the hero knew of the trolls, but he can have that from Reginald: then there was
// no way to the quest. Now it is hidden by Homer's quest itself: accepted, refused or solved.
Check Homer(const std::vector<Node>& nodes, Changes& changes) {
    const auto line = [&](std::uint32_t node) { return Line{Find(nodes, NodeId(kHomer, node))}; };
    const auto to = [](LinkType type, std::uint32_t node) { return To(type, kHomer, node); };
    const Line ask = line(1);
    const Links trolls{to(kOffer, 8), to(kOffer, 25), to(kOffer, 10), to(kEnable, 16), to(kTakeOff, 16)};
    if (!line(4).Is({}, {}, {}, {to(kOffer, 6)}) || !line(6).Is({}, {}, {}, {to(kAnswer, 7)}) ||
        !line(7).Is({}, {}, {kKnowsOfTrolls}, trolls)) {
        return Check::Unknown;
    }
    const Links next{to(kAnswer, 4), to(kTakeOff, 12)};
    const Ids own{kTrollsSolved, kTrollsAccepted, kTrollsRejected};
    if (ask.Is({}, own, {}, next)) return Check::Present;
    if (!ask.Is({}, {kKnowsOfTrolls, kTrollsAccepted}, {}, next)) return Check::Unknown;
    Replace(changes, ask.node->hide, own);
    return Check::Needed;
}

// General Alix offers her mission in the talk about the healers: either the hero asks for an escort (line 32), or they
// have left by themselves (37). Only the first sets the mark for the question about her tasks (2), and both ways
// are closed after it. Whoever refused after 37 or closed the window could never ask again. Now 37 sets the mark too:
// she says there that all has been arranged.
Check Alix(const std::vector<Node>& nodes, Changes& changes) {
    const auto line = [&](std::uint32_t node) { return Line{Find(nodes, NodeId(kAlix, node))}; };
    const auto to = [](LinkType type, std::uint32_t node) { return To(type, kAlix, node); };
    const Line left = line(37);
    if (!line(2).Is({kEscortReady}, {kAlixMissionAccepted}, {}, {to(kAnswer, 6)}) ||
        !line(32).Is({}, {}, {kEscortReady}, {to(kDisable, 31), to(kOffer, 10), to(kOffer, 11), to(kTakeOff, 2)}) ||
        !line(34).Is({}, {}, {}, {to(kAnswer, 9), to(kAnswer, 37)})) {
        return Check::Unknown;
    }
    const Links next{to(kDisable, 34), to(kOffer, 10), to(kOffer, 11), to(kTakeOff, 2)};
    if (left.Is({kHealersLeft}, {}, {kEscortReady}, next)) return Check::Present;
    if (!left.Is({kHealersLeft}, {}, {}, next)) return Check::Unknown;
    Replace(changes, left.node->set, Ids{kEscortReady});
    return Check::Needed;
}

// Captain Mitox gives the explosives (line 33) when the hero takes the mission (34), and closes that line for good.
// If the barrel is lost, the talk about the mission ends without an answer. Now the line stays, but is offered only
// to a hero without the barrel; the game clears that mark when it leaves his inventory.
Check Mitox(const std::vector<Node>& nodes, Changes& changes) {
    const auto line = [&](std::uint32_t node) { return Line{Find(nodes, NodeId(kMitox, node))}; };
    const auto to = [](LinkType type, std::uint32_t node) { return To(type, kMitox, node); };
    const Line take = line(34), gives = line(33);
    if (!line(9).Is({}, {kTrainDestroyed}, {}, {to(kAnswer, 10)}) || !line(26).Is({}, {}, {}, {to(kOffer, 34)})) {
        return Check::Unknown;
    }
    const auto next = [&](LinkType closes) {
        return Links{to(kOffer, 27), to(kOffer, 28), to(kOffer, 29), to(closes, 34)};
    };
    const Links hands{to(kAnswer, 33)};
    if (take.Is({}, {kHasExplosives}, {kTrainAccepted}, hands) && gives.Is({}, {}, {kHasExplosives}, next(kTakeOff))) {
        return Check::Present;
    }
    if (!take.Is({}, {}, {kTrainAccepted}, hands) || !gives.Is({}, {}, {kHasExplosives}, next(kDisable))) return Check::Unknown;
    Replace(changes, take.node->hide, Ids{kHasExplosives});
    Replace(changes, gives.node->links, next(kTakeOff));
    return Check::Needed;
}

// Five persons give something at the end of a short talk, but its first question is closed for good before that. Whoever
// closed the window in between, or said goodbye, never got it. Now such a question is closed for this talk only, and for
// good where the reward is given.
//
// Marcus hears that the caravan was attacked (line 22) and pays for the attempt (25). His later talks about the clues,
// with the reward for the whole matter, need that line too. It hides the question already.
Check MarcusReward(const std::vector<Node>& nodes, Changes& changes) {
    const auto line = [&](std::uint32_t node) { return Line{Find(nodes, NodeId(kMarcus, node))}; };
    const auto to = [](LinkType type, std::uint32_t node) { return To(type, kMarcus, node); };
    const Line hears = line(23);
    const Ids paid{kGotCaravanReward, kToldCaravanFate};
    if (!line(22).Is({kKnowsCaravanFate}, paid, {}, {to(kAnswer, 23)}) || !line(24).Is({}, {}, {}, {to(kAnswer, 25)}) ||
        !line(25).Is({}, {}, paid, {to(kOffer, 26)})) {
        return Check::Unknown;
    }
    const auto next = [&](LinkType closes) {
        return Links{to(kOffer, 24), to(kTakeOff, 2), to(kTakeOff, 1), to(closes, 22)};
    };
    if (hears.Is({}, {}, {}, next(kTakeOff))) return Check::Present;
    if (!hears.Is({}, {}, {}, next(kDisable))) return Check::Unknown;
    Replace(changes, hears.node->links, next(kTakeOff));
    return Check::Needed;
}

// Eleanalessa, or Elean for a heroine, gives the picture of the necklace after five questions, each closed by its
// answer. `first` is the question about the peace, `later` the one about more clues. The picture goes to the jeweller,
// and with it its mark, so the first question is closed for good here.
Check LoverPicture(const std::vector<Node>& nodes, Changes& changes, std::uint32_t dialog, std::uint32_t first,
                   std::uint32_t later) {
    const auto line = [&](std::uint32_t node) { return Line{Find(nodes, NodeId(dialog, node))}; };
    const auto to = [&](LinkType type, std::uint32_t node) { return To(type, dialog, node); };
    int right = 0, wrong = 0;
    for (std::uint32_t question = first; question <= first + 8; question += 2) {
        const bool start = question == first, end = question == first + 8;
        const Line asks = line(question), answers = line(question + 1);
        if (!asks.Is(start ? Ids{kWarPrevented} : Ids{}, start ? Ids{kGivesPicture} : Ids{}, start ? Ids{kToldOfPeace} : Ids{},
                     {to(kAnswer, question + 1)})) {
            return Check::Unknown;
        }
        const Ids sets = end ? Ids{kGivesPicture} : Ids{};
        Links faulty{to(kOffer, question + 2)};
        if (question == first + 6) faulty.insert(faulty.end(), {to(kEnable, later), to(kTakeOff, later)});
        Links good = faulty;
        faulty.push_back(to(kDisable, question));
        good.push_back(to(end ? kDisable : kTakeOff, question));
        if (end) good.push_back(to(kDisable, first));
        if (answers.Is({}, {}, sets, good)) {
            ++right;
        } else if (answers.Is({}, {}, sets, faulty)) {
            ++wrong;
            Replace(changes, answers.node->links, good);
        } else {
            return Check::Unknown;
        }
    }
    if (right && wrong) return Check::Unknown;
    return wrong ? Check::Needed : Check::Present;
}
Check EleanalessaPicture(const std::vector<Node>& nodes, Changes& changes) {
    return LoverPicture(nodes, changes, kEleanalessa, 26, 60);
}
Check EleanPicture(const std::vector<Node>& nodes, Changes& changes) { return LoverPicture(nodes, changes, kElean, 24, 53); }

// Gavanariel gives the Bow of Hilfin (line 14) to the hero who saved Anthea and speaks of Boratus (10).
Check GavanarielBow(const std::vector<Node>& nodes, Changes& changes) {
    const auto line = [&](std::uint32_t node) { return Line{Find(nodes, NodeId(kGavanariel, node))}; };
    const auto to = [](LinkType type, std::uint32_t node) { return To(type, kGavanariel, node); };
    const Line asks = line(12), gives = line(14);
    if (!line(10).Is({kAntheaSaved}, {}, {}, {to(kAnswer, 12)}) || !line(13).Is({}, {}, {}, {to(kAnswer, 14)})) {
        return Check::Unknown;
    }
    const auto next = [&](LinkType closes) { return Links{to(kOffer, 13), to(closes, 10), to(kTakeOff, 9)}; };
    const Ids reward{kAttitudeUp50, kGivesBow};
    const Links thanks{to(kTakeOff, 13), to(kOffer, 16)}, thanksClosing{to(kTakeOff, 13), to(kOffer, 16), to(kDisable, 10)};
    if (asks.Is({}, {}, {}, next(kTakeOff)) && gives.Is({}, {}, reward, thanksClosing)) return Check::Present;
    if (!asks.Is({}, {}, {}, next(kDisable)) || !gives.Is({}, {}, reward, thanks)) return Check::Unknown;
    Replace(changes, asks.node->links, next(kTakeOff));
    Replace(changes, gives.node->links, thanksClosing);
    return Check::Needed;
}

// Finn pays 200 gold (line 25) for the lifted curse. The hero reports it with line 18, or 0 if they never spoke of it.
Check FinnGold(const std::vector<Node>& nodes, Changes& changes) {
    const auto line = [&](std::uint32_t node) { return Line{Find(nodes, NodeId(kFinn, node))}; };
    const auto to = [](LinkType type, std::uint32_t node) { return To(type, kFinn, node); };
    const Line hears = line(19), pays = line(25);
    if (!line(18).Is({kCurseLifted, kFinnToldOfAbbey}, {}, {}, {to(kAnswer, 19)}) ||
        !line(0).Is({kCurseLifted}, {kFinnToldOfAbbey}, {}, {to(kAnswer, 19)}) ||
        !line(22).Is({}, {}, {}, {to(kAnswer, 23)}) || !line(23).Is({}, {}, {}, {to(kOffer, 24)}) ||
        !line(24).Is({}, {}, {}, {to(kAnswer, 25)})) {
        return Check::Unknown;
    }
    const auto next = [&](LinkType closes) {
        return Links{to(closes, 18), to(kOffer, 22), to(kEnable, 28), to(kTakeOff, 28), to(closes, 0), to(kEnable, 5)};
    };
    const Links closing{to(kDisable, 18), to(kDisable, 0)};
    if (hears.Is({}, {}, {}, next(kTakeOff)) && pays.Is({}, {}, {kFinnPays}, closing)) return Check::Present;
    if (!hears.Is({}, {}, {}, next(kDisable)) || !pays.Is({}, {}, {kFinnPays}, {})) return Check::Unknown;
    Replace(changes, hears.node->links, next(kTakeOff));
    Replace(changes, pays.node->links, closing);
    return Check::Needed;
}

// --- A running game (dialogs.000 of a save)

using Places = std::vector<std::uint32_t>;  // lines to open: the places of their marks "may be offered"

// Stuck: he has not been in the magic place, the first question is closed, and the later ones either need
// a mark he does not have or have not been opened.
Check ZaknadrixState(const State& state, Places& open) {
    const State::Line* ask = state.Find(NodeId(kZaknadrix, 1));
    const State::Line* ready = state.Find(NodeId(kZaknadrix, 3));
    const State::Line* notYet = state.Find(NodeId(kZaknadrix, 4));
    if (!ask || !ready || !notYet) return Check::Unknown;
    const bool mark = state.Set(kKnowsMagicPlace);
    if (state.Set(kGoneToMagicPlace) || ask->enabled || (mark && (ready->enabled || notYet->enabled))) {
        return Check::Present;
    }
    if (mark) {
        open.push_back(ready->enabledAt);
        open.push_back(notYet->enabledAt);
    } else {
        open.push_back(ask->enabledAt);
    }
    return Check::Needed;
}

// The report is closed though the reward was never paid: a game begun with patch 1.34, or a talk ended
// between line 40 and the reward. The line's events decide when it is offered, so it may always be open.
Check TrevorState(const State& state, Places& open) {
    const State::Line* report = state.Find(NodeId(kTrevor, 20));
    if (!report) return Check::Unknown;
    if (report->enabled || state.Set(kTrevorPaysReward)) return Check::Present;
    open.push_back(report->enabledAt);
    return Check::Needed;
}

// Malachias has told his tale, which closed the gold piece for good.
Check MalachiasState(const State& state, Places& open) {
    const State::Line* gold = state.Find(NodeId(kMalachias, 2));
    if (!gold) return Check::Unknown;
    if (gold->enabled || !state.Set(kToldOfGem)) return Check::Present;
    open.push_back(gold->enabledAt);
    return Check::Needed;
}

// The one talk is over, the mission not taken, and the mark for the later question missing.
Check AlixState(const State& state, Places& open) {
    const State::Line* healers = state.Find(NodeId(kAlix, 34));
    if (!healers) return Check::Unknown;
    if (healers->enabled || !state.Set(kHealersLeft) || state.Set(kEscortReady) || state.Set(kAlixMissionAccepted)) {
        return Check::Present;
    }
    open.push_back(healers->enabledAt);
    return Check::Needed;
}

// The mission was taken and is not done yet. The line's events decide when it is offered.
Check MitoxState(const State& state, Places& open) {
    const State::Line* take = state.Find(NodeId(kMitox, 34));
    if (!take) return Check::Unknown;
    if (take->enabled || state.Set(kTrainDestroyed)) return Check::Present;
    open.push_back(take->enabledAt);
    return Check::Needed;
}

// A reward was missed: the questions that lead to it are closed, and nothing says that it was ever given.
Check MissedReward(const State& state, Places& open, std::uint32_t dialog, const Ids& questions, const Ids& given) {
    Places closed;
    for (const std::uint32_t question : questions) {
        const State::Line* line = state.Find(NodeId(dialog, question));
        if (!line) return Check::Unknown;
        if (!line->enabled) closed.push_back(line->enabledAt);
    }
    for (const std::uint32_t event : given) {
        if (state.Set(event)) return Check::Present;
    }
    if (closed.empty()) return Check::Present;
    open.insert(open.end(), closed.begin(), closed.end());
    return Check::Needed;
}
Check MarcusRewardState(const State& state, Places& open) {
    return MissedReward(state, open, kMarcus, {22}, {kGotCaravanReward, kToldCaravanFate});
}
// The jeweller takes the picture and its mark away; then the marks of the necklace tell that it was given.
const Ids kPictureGiven{kGivesPicture, kNecklaceOrdered, kNecklaceDone, kHasNecklace, kLover};
Check EleanalessaPictureState(const State& state, Places& open) {
    return MissedReward(state, open, kEleanalessa, {26, 28, 30, 32, 34}, kPictureGiven);
}
Check EleanPictureState(const State& state, Places& open) {
    return MissedReward(state, open, kElean, {24, 26, 28, 30, 32}, kPictureGiven);
}
Check GavanarielBowState(const State& state, Places& open) {
    return MissedReward(state, open, kGavanariel, {10}, {kGivesBow});
}
Check FinnGoldState(const State& state, Places& open) { return MissedReward(state, open, kFinn, {18, 0}, {kFinnPays}); }

struct Fix {
    DialogFix id;
    const char* key;
    const char* what;
    Check (*plan)(const std::vector<Node>&, Changes&);
    Check (*state)(const State&, Places&);  // nullptr: nothing to correct in a save
};
constexpr Fix kFixes[] = {
    {kDialogMardaneus, "DialogMardaneus", "Mardaneus", &Mardaneus, nullptr},
    {kDialogZaknadrix, "DialogZaknadrix", "Zaknadrix", &Zaknadrix, &ZaknadrixState},
    {kDialogTrevor, "DialogTrevor", "Trevor", &Trevor, &TrevorState},
    {kDialogMalachias, "DialogMalachias", "Malachias", &Malachias, &MalachiasState},
    {kDialogJoram, "DialogJoram", "Joram", &Joram, nullptr},
    {kDialogMardaneusCouncil, "DialogMardaneus", "Mardaneus in the council", &MardaneusCouncil, nullptr},
    {kDialogHomer, "DialogHomer", "Homer", &Homer, nullptr},
    {kDialogAlix, "DialogAlix", "General Alix", &Alix, &AlixState},
    {kDialogMitox, "DialogMitox", "Captain Mitox", &Mitox, &MitoxState},
    {kDialogMarcusReward, "DialogRewards", "Marcus' reward", &MarcusReward, &MarcusRewardState},
    {kDialogEleanalessaPicture, "DialogRewards", "Eleanalessa's picture", &EleanalessaPicture, &EleanalessaPictureState},
    {kDialogEleanPicture, "DialogRewards", "Elean's picture", &EleanPicture, &EleanPictureState},
    {kDialogGavanarielBow, "DialogRewards", "Gavanariel's bow", &GavanarielBow, &GavanarielBowState},
    {kDialogFinnGold, "DialogRewards", "Finn's gold", &FinnGold, &FinnGoldState},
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

// --- The game's reading

using ReadFn = void(__thiscall*)(void* dialogs, const char* folder, void* callback);
using StateFn = bool(__thiscall*)(void* dialogs, const char* path);
ReadFn g_read = nullptr;
StateFn g_state = nullptr;
decltype(&CreateFileA) g_createFile = &CreateFileA;
unsigned g_wanted = 0;
// The fixes in the dialogs the game holds now. Only these may open lines in a save: without its fix, a dialog
// expects them closed.
unsigned g_inDialogs = 0;

const std::wstring kDialogsPrefix = std::wstring(paths::kFileStem) + L"-dialogs-";
const std::wstring kStatePrefix = std::wstring(paths::kFileStem) + L"-dialogstate-";
constexpr std::string_view kDialogsFile = "dialogs.div";

// Set while the game reads the dialogs: the file it opens then is this one instead.
const char* g_copy = nullptr;
DWORD g_thread = 0;
bool g_opened = false;

bool IsDialogsFile(const char* path) {
    const std::string_view name = path ? path : "";
    return name.size() > kDialogsFile.size() &&
           _stricmp(name.data() + name.size() - kDialogsFile.size(), kDialogsFile.data()) == 0;
}

HANDLE WINAPI CreateFileDetour(LPCSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security,
                               DWORD disposition, DWORD flags, HANDLE pattern) {
    if (g_copy && GetCurrentThreadId() == g_thread && IsDialogsFile(path)) {
        const HANDLE file = g_createFile(g_copy, access, share, security, disposition, flags, pattern);
        if (file != INVALID_HANDLE_VALUE) {
            g_opened = true;
            return file;
        }
    }
    return g_createFile(path, access, share, security, disposition, flags, pattern);
}

// The corrected file for the folder the game is about to read; without data if there is nothing to correct.
DialogResult FixedDialogs(const std::string& path) {
    const std::vector<std::uint8_t> original = tempcopy::ReadAll(path.c_str());
    if (original.empty()) return {};  // the game's own concern
    DialogResult result = FixDialogs(original, g_wanted);
    const std::string name = tempcopy::ForLog(path.c_str());
    if (!result.readable) {
        log::Warn("Dialogs {}: not readable for the mod - read without fixes", name);
        return result;
    }
    if (result.unknown) log::Warn("Dialogs {}: not as expected, not fixed: {}", name, NamesOf(result.unknown));
    if (result.present) log::Debug("Dialogs {}: already right: {}", name, NamesOf(result.present));
    if (!result.data.empty()) log::Info("Dialogs {}: fixed: {}", name, NamesOf(result.applied));
    return result;
}

// Offers the copy to CreateFileDetour as long as it lives, also if the game's reading ends with an exception.
struct Offer {
    explicit Offer(const char* path) {
        g_opened = false;
        g_thread = GetCurrentThreadId();
        g_copy = path;
    }
    ~Offer() { g_copy = nullptr; }
    Offer(const Offer&) = delete;
    Offer& operator=(const Offer&) = delete;
};

void __fastcall ReadDetour(void* dialogs, void* /*edx*/, const char* folder, void* callback) {
    std::optional<tempcopy::Copy> copy;
    DialogResult result;
    g_inDialogs = 0;
    try {
        if (folder) {
            result = FixedDialogs(std::string(folder) + "\\" + std::string(kDialogsFile));
            if (!result.data.empty()) copy.emplace(kDialogsPrefix, result.data);
            if (copy && !copy->GamePath()) log::Warn("Dialogs: no temporary copy possible - read without fixes");
        }
    } catch (const std::exception&) {
        copy.reset();
        log::Warn("Dialogs: error in the mod - read without fixes");
    }
    const Offer offer(copy ? copy->GamePath() : nullptr);
    const bool offered = g_copy != nullptr;
    g_read(dialogs, folder, callback);
    if (offered && !g_opened) log::Warn("Dialogs: the game did not open the corrected copy - read without fixes");
    g_inDialogs = result.present | (g_opened ? result.applied : 0);
}

bool __fastcall StateDetour(void* dialogs, void* /*edx*/, const char* path) {
    bool loaded = false;  // an error after the reading must not have the game read a second time
    try {
        const auto original = path ? tempcopy::ReadAll(path) : std::vector<std::uint8_t>{};
        const DialogResult result = original.empty() ? DialogResult{} : FixDialogState(original, g_wanted & g_inDialogs);
        if (!result.data.empty()) {
            const tempcopy::Copy copy(kStatePrefix, result.data);
            loaded = copy.GamePath() && g_state(dialogs, copy.GamePath());
            if (loaded) log::Info("Dialogs {}: lines opened again: {}", tempcopy::ForLog(path), NamesOf(result.applied));
            else log::Warn("Dialogs {}: corrected copy not read - read without fixes", tempcopy::ForLog(path));
        }
    } catch (const std::exception&) {
        if (!loaded) log::Warn("Dialogs: error in the mod - state read without fixes");
    }
    return loaded || g_state(dialogs, path);
}

bool RedirectFileOpening(HMODULE module) {
    return imports::Redirect(module, "CreateFileA", reinterpret_cast<void*>(&CreateFileDetour),
                             reinterpret_cast<void**>(&g_createFile));
}

}  // namespace

DialogResult FixDialogs(std::span<const std::uint8_t> data, unsigned wanted) {
    DialogResult result;
    const auto nodes = ParseDialogs(data);
    if (!nodes) return result;
    result.readable = true;
    Changes changes;
    for (const Fix& fix : kFixes) {
        if (!(wanted & fix.id)) continue;
        switch (fix.plan(*nodes, changes)) {  // adds changes only if it is needed
            case Check::Needed: result.applied |= fix.id; break;
            case Check::Present: result.present |= fix.id; break;
            case Check::Unknown: result.unknown |= fix.id; break;
        }
    }
    if (!result.applied) return result;

    // Read the result again: every fix must be in it, and no line must be missing.
    auto fixed = game::story::Apply(data, std::move(changes));
    const auto check = fixed ? ParseDialogs(*fixed) : std::nullopt;
    bool good = check && check->size() == nodes->size();
    for (const Fix& fix : kFixes) {
        Changes none;
        if (good && (result.applied & fix.id)) good = fix.plan(*check, none) == Check::Present;
    }
    if (good) {
        result.data = std::move(*fixed);
    } else {
        result.unknown |= result.applied;
        result.applied = 0;
    }
    return result;
}

DialogResult FixDialogState(std::span<const std::uint8_t> data, unsigned wanted) {
    DialogResult result;
    const auto state = ParseState(data);
    if (!state) return result;
    result.readable = true;
    Places open;
    for (const Fix& fix : kFixes) {
        if (!(wanted & fix.id) || !fix.state) continue;
        switch (fix.state(*state, open)) {  // adds places only if it is needed
            case Check::Needed: result.applied |= fix.id; break;
            case Check::Present: result.present |= fix.id; break;
            case Check::Unknown: result.unknown |= fix.id; break;
        }
    }
    if (open.empty()) return result;
    result.data.assign(data.begin(), data.end());
    for (const std::uint32_t at : open) result.data[at] = 1;
    return result;
}

bool InstallDialogFixesAt(HMODULE module, void* read, void* state, unsigned wanted) {
    if (!module || !read || !state) return false;
    g_wanted = wanted;
    g_inDialogs = 0;
    return RedirectFileOpening(module) &&
           hooks::CreateRaw("DialogRead", read, reinterpret_cast<void*>(&ReadDetour), reinterpret_cast<void**>(&g_read)) &&
           hooks::CreateRaw("DialogState", state, reinterpret_cast<void*>(&StateDetour),
                            reinterpret_cast<void**>(&g_state)) &&
           hooks::EnableGroup({"DialogRead", "DialogState"});
}

bool InstallDialogFixes() {
    unsigned wanted = 0;
    for (const Fix& fix : kFixes) {
        if (config::GetBool("Fixes", fix.key, true)) wanted |= fix.id;
        else log::Info("Dialogs, {}: as in the original ([Fixes] {}=0)", fix.what, fix.key);
    }
    if (!wanted) return false;
    tempcopy::RemoveOld(kDialogsPrefix);
    tempcopy::RemoveOld(kStatePrefix);
    const HMODULE module = GetModuleHandleW(L"DivDialogSystem.dll");
    const auto find = [&](const char* name) {
        return module ? reinterpret_cast<void*>(GetProcAddress(module, name)) : nullptr;
    };
    if (!InstallDialogFixesAt(module, find(kDialogReadExport), find(kDialogStateExport), wanted)) {
        log::Warn("Dialogs: DivDialogSystem.dll not found or different - as in the original");
        return false;
    }
    log::Info("Dialogs: corrected on every load: {} ([Fixes] Dialog*=1)", NamesOf(wanted));
    return true;
}

}  // namespace ddmod::features
