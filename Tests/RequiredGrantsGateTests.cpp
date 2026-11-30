#include <RequiredGrantsGate.h>

#include <Multiplexer/Protocol.h>

#include <NanoTest/NanoTest.h>

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

using namespace nano;
using namespace term;
using Kind = RequiredGrantsGate::Kind;

namespace
{
constexpr auto daemonThatAnswers = protectedDataAccessProtocolVersion;
constexpr auto daemonFromBeforeTheQuestion = protectedDataAccessProtocolVersion - 1;

// A gate over a pretend local daemon and pretend checks of this process.
struct GateOverPretendDaemon
{
    GateOverPretendDaemon(std::vector<Kind> required, std::optional<int> daemonProtocolVersion)
        : protocolVersion(daemonProtocolVersion)
        , gate(std::move(required), makeLinks())
    {
        gate.onMissingGrantsChanged = [this] { missingAfterEachChange.push_back(gate.getMissingGrants()); };
    }

    RequiredGrantsGate::Links makeLinks()
    {
        return {[this] { return protocolVersion; },
                [this](const std::string& message) { sentToDaemon.push_back(proto::parse(message).verb); },
                [this](Kind kind)
                {
                    checkedInThisProcess.push_back(kind);
                    return !refusedToThisProcess.contains(kind);
                }};
    }

    void answerFromDaemon(ProtectedDataAccess access)
    {
        gate.takeDaemonAnswer(proto::make(protectedDataAccessVerb, {formatProtectedDataAccess(access)}));
    }

    std::optional<int> protocolVersion;
    std::set<Kind> refusedToThisProcess;
    std::vector<std::string> sentToDaemon;
    std::vector<Kind> checkedInThisProcess;
    std::vector<std::set<Kind>> missingAfterEachChange;
    RequiredGrantsGate gate;
};

const auto onlyFullDiskAccess = std::vector<Kind> {Kind::fullDiskAccess};
} // namespace

auto tDaemonRefusalLocks = test("RequiredGrantsGate/aRefusalFromTheDaemonLocksAndAGrantUnlocks") = []
{
    auto pretend = GateOverPretendDaemon {onlyFullDiskAccess, daemonThatAnswers};
    pretend.gate.askAgain();

    check(pretend.sentToDaemon == std::vector<std::string> {protectedDataAccessVerb});
    check(pretend.checkedInThisProcess.empty(), "the daemon answers for the shells, not this process");

    pretend.answerFromDaemon(ProtectedDataAccess::refused);
    check(pretend.gate.isLocked());
    check(pretend.gate.getMissingGrants() == std::set<Kind> {Kind::fullDiskAccess});

    pretend.answerFromDaemon(ProtectedDataAccess::granted);
    check(!pretend.gate.isLocked());
    check(pretend.missingAfterEachChange.size() == 2u);
};

auto tOldDaemonLeavesItToThisProcess = test("RequiredGrantsGate/aDaemonTooOldToAnswerLeavesFullDiskAccessToThisProcess") = []
{
    auto pretend = GateOverPretendDaemon {onlyFullDiskAccess, daemonFromBeforeTheQuestion};
    pretend.refusedToThisProcess = {Kind::fullDiskAccess};
    pretend.gate.askAgain();

    check(pretend.sentToDaemon.empty());
    check(pretend.checkedInThisProcess == onlyFullDiskAccess);
    check(pretend.gate.isLocked());
};

auto tNoDaemonLeavesItToThisProcess = test("RequiredGrantsGate/withNoDaemonThisProcessAnswers") = []
{
    auto pretend = GateOverPretendDaemon {onlyFullDiskAccess, std::nullopt};
    pretend.gate.askAgain();

    check(pretend.sentToDaemon.empty());
    check(pretend.checkedInThisProcess == onlyFullDiskAccess);
    check(!pretend.gate.isLocked());
};

auto tOtherRequiredGrantsAreCheckedHere = test("RequiredGrantsGate/aRequiredGrantTheDaemonCannotAnswerIsCheckedInThisProcess") = []
{
    auto pretend = GateOverPretendDaemon {{Kind::fullDiskAccess, Kind::accessibility}, daemonThatAnswers};
    pretend.refusedToThisProcess = {Kind::accessibility};
    pretend.gate.askAgain();
    pretend.answerFromDaemon(ProtectedDataAccess::refused);

    check(pretend.checkedInThisProcess == std::vector<Kind> {Kind::accessibility});
    check(pretend.gate.getMissingGrants() == std::set<Kind> {Kind::fullDiskAccess, Kind::accessibility});
};

auto tOptionalGrantsNeverLock = test("RequiredGrantsGate/aDaemonRefusalOfAGrantNobodyRequiresDoesNotLock") = []
{
    auto pretend = GateOverPretendDaemon {{}, daemonThatAnswers};
    pretend.gate.askAgain();
    pretend.answerFromDaemon(ProtectedDataAccess::refused);

    check(pretend.sentToDaemon.empty());
    check(!pretend.gate.isLocked());
};

auto tUndeterminedDoesNotLock = test("RequiredGrantsGate/anAnswerThatSaysNothingEitherWayDoesNotLock") = []
{
    auto pretend = GateOverPretendDaemon {onlyFullDiskAccess, daemonThatAnswers};
    pretend.answerFromDaemon(ProtectedDataAccess::undetermined);

    check(!pretend.gate.isLocked());
    check(pretend.missingAfterEachChange.empty());
};

auto tRepeatedRefusalReportsOnce = test("RequiredGrantsGate/theSameRefusalTwiceReportsOneChange") = []
{
    auto pretend = GateOverPretendDaemon {onlyFullDiskAccess, daemonThatAnswers};
    pretend.answerFromDaemon(ProtectedDataAccess::refused);
    pretend.answerFromDaemon(ProtectedDataAccess::refused);

    check(pretend.missingAfterEachChange.size() == 1u);
};

auto tMalformedAnswerIgnored = test("RequiredGrantsGate/anAnswerWithoutAKnownWordChangesNothing") = []
{
    auto pretend = GateOverPretendDaemon {onlyFullDiskAccess, daemonThatAnswers};
    pretend.answerFromDaemon(ProtectedDataAccess::refused);
    pretend.gate.takeDaemonAnswer(proto::make(protectedDataAccessVerb));
    pretend.gate.takeDaemonAnswer(proto::make(protectedDataAccessVerb, {"maybe"}));

    check(pretend.gate.isLocked());
    check(pretend.missingAfterEachChange.size() == 1u);
};
