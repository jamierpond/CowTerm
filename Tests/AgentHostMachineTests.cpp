#include "ClaudeSessions/AgentHostMachine.h"
#include "ClaudeSessions/AgentHostCommands.h"

#include <eacp/Core/App/App.h>
#include <eacp/Core/Threads/Async.h>
#include <eacp/Core/Threads/EventLoop.h>

#include <NanoTest/NanoTest.h>

// One machine's claude-agent-host behind a scripted link: a host that answers,
// one that is not installed, and one that never answers. None of them may hang
// or raise anything but a reason in the list.

using namespace nano;
using namespace term::claude;

namespace
{
constexpr auto machineName = "tamby";
constexpr auto remoteHost = "jamiepond@tamby";
constexpr auto commandNotFound = 127;
constexpr auto sshFailed = 255;
constexpr auto quickTimeout = eacp::Time::MS {200};
constexpr auto noRetry = eacp::Time::MS {600000};
constexpr auto eventWait = eacp::Time::MS {3000};

constexpr auto listedSession = R"({"resource":"ahp-session:/one","provider":"claude-code","title":"first",)"
                               R"("status":1,"createdAt":"2026-11-29T09:00:00.000Z",)"
                               R"("modifiedAt":"2026-11-29T09:00:00.000Z","defaultChat":"ahp-chat:/one"})";

enum class HostBehaviour
{
    Answers,
    IsNotInstalled,
    NeverAnswers
};

// Answers initialize and listSessions as claude-agent-host would, ends as a
// missing one does, or says nothing.
class ScriptedLink final : public AgentHostLink
{
public:
    explicit ScriptedLink(HostBehaviour behaviourToUse)
        : behaviour(behaviourToUse)
    {
    }

    void start() override
    {
        if (behaviour == HostBehaviour::IsNotInstalled)
            eacp::Threads::callAsync([ended = onEnded] { ended({false, commandNotFound, {}}); });
    }

    void send(const std::string& line) override
    {
        if (behaviour != HostBehaviour::Answers)
            return;

        const auto request = Miro::Json::parse(line);
        const auto id = std::to_string(request["id"].asInteger());
        const auto method = request["method"].asString();
        auto result = std::string {"{}"};

        if (method == "initialize")
            result = R"({"protocolVersion":"1.1.0","serverSeq":0,"snapshots":[]})";
        else if (method == "listSessions")
            result = std::string {R"({"items":[)"} + listedSession + "]}";

        eacp::Threads::callAsync([message = onMessage, reply = R"({"jsonrpc":"2.0","id":)" + id
                                                              + R"(,"result":)" + result + "}"] { message(reply); });
    }

private:
    HostBehaviour behaviour;
};

AgentHostLinkFactory makeScriptedFactory(HostBehaviour behaviour)
{
    return [behaviour](const std::string&) { return std::make_unique<ScriptedLink>(behaviour); };
}

AgentHostMachineTiming makeQuickTiming()
{
    return {quickTimeout, noRetry, noRetry};
}

void waitFor(const AgentHostMachine& machine, MachineAvailability availability)
{
    eacp::Threads::runEventLoopUntil([&] { return machine.getAvailability() == availability; }, eventWait);
}
} // namespace

auto tAnsweringHost = test("AgentHostMachine/aHostThatAnswersListsItsSessions") = []
{
    auto machine = AgentHostMachine {remoteHost, machineName, makeScriptedFactory(HostBehaviour::Answers), makeQuickTiming()};
    machine.connect();
    eacp::Threads::runEventLoopUntil([&] { return !machine.listSessionRows().empty(); }, eventWait);

    check(machine.getAvailability() == MachineAvailability::Available);
    check(machine.listSessionRows().size() == 1u);
    check(machine.listSessionRows()[0].machine == machineName);
    check(machine.listSessionRows()[0].host == remoteHost);
};

auto tMissingHost = test("AgentHostMachine/aMachineWithoutTheHostIsNotAvailableWithAReason") = []
{
    auto machine =
        AgentHostMachine {remoteHost, machineName, makeScriptedFactory(HostBehaviour::IsNotInstalled), makeQuickTiming()};
    machine.connect();
    waitFor(machine, MachineAvailability::NotAvailable);

    check(machine.getAvailability() == MachineAvailability::NotAvailable);
    check(machine.getUnavailableReason() == "claude-agent-host is not installed on tamby");
    check(machine.listSessionRows().empty());
};

auto tSilentHost = test("AgentHostMachine/aHostThatNeverAnswersStopsWaiting") = []
{
    auto machine =
        AgentHostMachine {remoteHost, machineName, makeScriptedFactory(HostBehaviour::NeverAnswers), makeQuickTiming()};
    machine.connect();
    waitFor(machine, MachineAvailability::NotAvailable);

    check(machine.getUnavailableReason() == "claude-agent-host on tamby did not answer");
};

auto tEndingWords = test("AgentHostCommands/eachWayALinkEndsHasItsOwnSentence") = []
{
    check(describeLinkEnding(machineName, true, {false, sshFailed, {}}) == "could not reach tamby over ssh");
    check(describeLinkEnding("big-cow", false, {true, 0, {}}) == "claude-agent-host is not installed on big-cow");
    check(describeLinkEnding(machineName, true, {false, 1, {}}) == "claude-agent-host on tamby stopped (exit code 1)");
};
