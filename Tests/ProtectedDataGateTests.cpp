#include <ProtectedDataGate.h>

#include <Multiplexer/Protocol.h>

#include <NanoTest/NanoTest.h>

#include <optional>
#include <string>
#include <vector>

using namespace nano;
using namespace term;

namespace
{
constexpr auto daemonThatAnswers = protectedDataAccessProtocolVersion;
constexpr auto daemonFromBeforeTheQuestion = protectedDataAccessProtocolVersion - 1;

// A gate over a pretend local daemon and a pretend check of this process.
struct GateOverPretendDaemon
{
    explicit GateOverPretendDaemon(std::optional<int> daemonProtocolVersion)
        : protocolVersion(daemonProtocolVersion)
    {
        gate.onLockChanged = [this](bool isLocked) { lockChanges.push_back(isLocked); };
    }

    ProtectedDataGate::Links makeLinks()
    {
        return {[this] { return protocolVersion; },
                [this](const std::string& message) { sentToDaemon.push_back(proto::parse(message).verb); },
                [this]
                {
                    ++checksOfThisProcess;
                    return thisProcessAccess;
                }};
    }

    void answerFromDaemon(ProtectedDataAccess access)
    {
        gate.takeDaemonAnswer(proto::make(protectedDataAccessVerb, {formatProtectedDataAccess(access)}));
    }

    std::optional<int> protocolVersion;
    ProtectedDataAccess thisProcessAccess = ProtectedDataAccess::granted;
    std::vector<std::string> sentToDaemon;
    std::vector<bool> lockChanges;
    int checksOfThisProcess = 0;
    ProtectedDataGate gate {makeLinks()};
};
} // namespace

auto tDaemonRefusalLocks = test("ProtectedDataGate/aRefusalFromTheDaemonLocksAndAGrantUnlocks") = []
{
    auto pretend = GateOverPretendDaemon {daemonThatAnswers};
    pretend.gate.askAgain();

    check(pretend.sentToDaemon == std::vector<std::string> {protectedDataAccessVerb});
    check(pretend.checksOfThisProcess == 0, "the daemon answers for the shells, not this process");

    pretend.answerFromDaemon(ProtectedDataAccess::refused);
    check(pretend.gate.isLocked());

    pretend.answerFromDaemon(ProtectedDataAccess::granted);
    check(!pretend.gate.isLocked());
    check(pretend.lockChanges == std::vector<bool> {true, false});
};

auto tOldDaemonLeavesItToThisProcess = test("ProtectedDataGate/aDaemonTooOldToAnswerLeavesTheQuestionToThisProcess") = []
{
    auto pretend = GateOverPretendDaemon {daemonFromBeforeTheQuestion};
    pretend.thisProcessAccess = ProtectedDataAccess::refused;
    pretend.gate.askAgain();

    check(pretend.sentToDaemon.empty());
    check(pretend.checksOfThisProcess == 1);
    check(pretend.gate.isLocked());
};

auto tNoDaemonLeavesItToThisProcess = test("ProtectedDataGate/withNoDaemonThisProcessAnswers") = []
{
    auto pretend = GateOverPretendDaemon {std::nullopt};
    pretend.gate.askAgain();

    check(pretend.sentToDaemon.empty());
    check(pretend.checksOfThisProcess == 1);
    check(!pretend.gate.isLocked());
};

auto tUndeterminedDoesNotLock = test("ProtectedDataGate/anAnswerThatSaysNothingEitherWayDoesNotLock") = []
{
    auto pretend = GateOverPretendDaemon {daemonThatAnswers};
    pretend.answerFromDaemon(ProtectedDataAccess::undetermined);

    check(!pretend.gate.isLocked());
    check(pretend.lockChanges.empty());
};

auto tRepeatedRefusalReportsOnce = test("ProtectedDataGate/theSameRefusalTwiceLocksOnce") = []
{
    auto pretend = GateOverPretendDaemon {daemonThatAnswers};
    pretend.answerFromDaemon(ProtectedDataAccess::refused);
    pretend.answerFromDaemon(ProtectedDataAccess::refused);

    check(pretend.lockChanges == std::vector<bool> {true});
};

auto tMalformedAnswerIgnored = test("ProtectedDataGate/anAnswerWithoutAKnownWordChangesNothing") = []
{
    auto pretend = GateOverPretendDaemon {daemonThatAnswers};
    pretend.answerFromDaemon(ProtectedDataAccess::refused);
    pretend.gate.takeDaemonAnswer(proto::make(protectedDataAccessVerb));
    pretend.gate.takeDaemonAnswer(proto::make(protectedDataAccessVerb, {"maybe"}));

    check(pretend.gate.isLocked());
    check(pretend.lockChanges == std::vector<bool> {true});
};
