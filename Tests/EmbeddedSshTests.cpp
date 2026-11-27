#include "EmbeddedSshProbeArguments.h"

#include "Multiplexer/EmbeddedSshLink.h"

#include <eacp/Core/Threads/EventLoop.h>

#include <NanoTest/NanoTest.h>

#include <netinet/in.h>
#include <optional>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

using namespace nano;
using namespace term;
using namespace eacp;

namespace
{
constexpr auto failureWait = Time::MS {15000};
constexpr auto portNobodyListensOn = 1;

struct LinkOutcome
{
    std::optional<BridgeFailure> failure;
    bool wasReachedBySavedAddress = false;
};

LinkOutcome waitForTheLinkToFail(const std::string& destinationText)
{
    auto outcome = LinkOutcome {};
    auto link = EmbeddedSshLink {*parseSshDestination(destinationText), SshCredentials {}};
    link.onFailed = [&outcome](const BridgeFailure& reported) { outcome.failure = reported; };
    link.onReachedBySavedAddress = [&outcome] { outcome.wasReachedBySavedAddress = true; };
    Threads::runEventLoopUntil([&outcome] { return outcome.failure.has_value(); }, failureWait);
    return outcome;
}

// A port on 127.0.0.1 that takes one connection and closes it at once, so an
// ssh handshake there fails quickly: proof the link dialled this address.
class OneConnectionListener
{
public:
    OneConnectionListener()
    {
        auto address = sockaddr_in {};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        auto* generic = reinterpret_cast<sockaddr*>(&address);
        auto size = socklen_t {sizeof(address)};
        ::bind(listening, generic, size);
        ::listen(listening, 1);
        ::getsockname(listening, generic, &size);
        port = ntohs(address.sin_port);
        acceptor = std::thread([this] { ::close(::accept(listening, nullptr, nullptr)); });
    }

    ~OneConnectionListener()
    {
        ::shutdown(listening, SHUT_RDWR);
        ::close(listening);
        acceptor.join();
    }

    std::string getPortText() const { return std::to_string(port); }

private:
    int listening = ::socket(AF_INET, SOCK_STREAM, 0);
    int port = 0;
    std::thread acceptor;
};
} // namespace

auto nameThatDoesNotResolveFailsAsNameNotFound = test("EmbeddedSsh/nameThatDoesNotResolveFailsAsNameNotFound") = []
{
    const auto outcome = waitForTheLinkToFail("jamie@no-such-machine.invalid");

    check(outcome.failure.has_value());
    check(outcome.failure->kind == BridgeFailureKind::NameNotFound, "no saved address: nothing else is tried");
    check(outcome.failure->reason.find("no-such-machine.invalid") != std::string::npos, "the reason names the address");
    check(!outcome.wasReachedBySavedAddress);
};

auto refusedConnectionIsNotANameFailure = test("EmbeddedSsh/refusedConnectionIsNotANameFailure") = []
{
    const auto outcome = waitForTheLinkToFail("jamie@local=127.0.0.1:" + std::to_string(portNobodyListensOn));

    check(outcome.failure.has_value());
    check(outcome.failure->kind == BridgeFailureKind::Other);
};

auto nameThatDoesNotResolveDialsTheSavedAddress = test("EmbeddedSsh/nameThatDoesNotResolveDialsTheSavedAddress") = []
{
    auto listener = OneConnectionListener {};
    const auto outcome = waitForTheLinkToFail("jamie@no-such-machine.invalid:" + listener.getPortText() + "|127.0.0.1");

    check(outcome.wasReachedBySavedAddress, "the saved address took the connection");
    check(outcome.failure.has_value());
    check(outcome.failure->kind == BridgeFailureKind::Other, "it failed later, at the handshake, not by name");
};

auto nameThatResolvesNeverDialsTheSavedAddress = test("EmbeddedSsh/nameThatResolvesNeverDialsTheSavedAddress") = []
{
    auto listener = OneConnectionListener {};
    const auto outcome = waitForTheLinkToFail("jamie@localhost:" + listener.getPortText() + "|192.0.2.1");

    check(!outcome.wasReachedBySavedAddress);
    check(outcome.failure.has_value());
    check(outcome.failure->kind == BridgeFailureKind::Other);
};

auto savedAddressFailingTooSaysBothWereTried = test("EmbeddedSsh/savedAddressFailingTooSaysBothWereTried") = []
{
    const auto outcome =
        waitForTheLinkToFail("jamie@no-such-machine.invalid:" + std::to_string(portNobodyListensOn) + "|127.0.0.1");

    check(outcome.failure.has_value());
    check(outcome.failure->kind == BridgeFailureKind::NameNotFoundAndSavedAddressFailed);
    check(outcome.failure->reason.find("no-such-machine.invalid") != std::string::npos);
    check(outcome.failure->reason.find("127.0.0.1") != std::string::npos);
    check(!outcome.wasReachedBySavedAddress);
};

auto destinationTakesASavedAddress = test("EmbeddedSsh/destinationTakesASavedAddress") = []
{
    constexpr auto expectedPort = 2222;
    const auto saved = parseSshDestination("jamiepond@tamby=jamies-mac-mini.tail8acf23.ts.net:2222|100.101.7.9");

    check(saved.has_value());
    check(saved->host == "tamby");
    check(saved->address == "jamies-mac-mini.tail8acf23.ts.net");
    check(saved->port == expectedPort);
    check(saved->savedAddress == "100.101.7.9");

    const auto plain = parseSshDestination("jamiepond@macprorack");
    check(plain && plain->savedAddress.empty(), "a pairing from before saved addresses has none");
    check(!parseSshDestination("jamiepond@tamby|").has_value());
};

auto hostKeyIsCheckedUnderTheNameNeverTheSavedAddress = test("EmbeddedSsh/hostKeyIsCheckedUnderTheNameNeverTheSavedAddress") = []
{
    const auto renamed = parseSshDestination("jamiepond@tamby=jamies-mac-mini.tail8acf23.ts.net|100.101.7.9");
    const auto plain = parseSshDestination("jamiepond@macprorack|100.64.0.7");

    check(getKnownHostsName(*renamed) == "jamies-mac-mini.tail8acf23.ts.net");
    check(getKnownHostsName(*plain) == "macprorack");
};

auto destinationWithoutPortUsesTwentyTwo = test("EmbeddedSsh/destinationWithoutPortUsesTwentyTwo") = []
{
    const auto destination = parseSshDestination("jamiepond@macprorack");

    check(destination.has_value());
    check(destination->user == "jamiepond");
    check(destination->host == "macprorack");
    check(destination->port == defaultSshPort);
};

auto destinationTakesAPort = test("EmbeddedSsh/destinationTakesAPort") = []
{
    constexpr auto expectedPort = 2222;
    const auto destination = parseSshDestination("jamie@tamby:2222");

    check(destination.has_value());
    check(destination->host == "tamby");
    check(destination->port == expectedPort);
};

auto destinationNamesTheMachineAndDialsItsAddress = test("EmbeddedSsh/destinationNamesTheMachineAndDialsItsAddress") = []
{
    constexpr auto expectedPort = 2222;
    const auto renamed = parseSshDestination("jamiepond@tamby=jamies-mac-mini.tail8acf23.ts.net:2222");

    check(renamed.has_value());
    check(renamed->user == "jamiepond");
    check(renamed->host == "tamby", "sessions and colours keep the machine's name");
    check(renamed->address == "jamies-mac-mini.tail8acf23.ts.net");
    check(renamed->port == expectedPort);
    check(getAddressToDial(*renamed) == "jamies-mac-mini.tail8acf23.ts.net");

    const auto plain = parseSshDestination("jamiepond@macprorack");
    check(plain && getAddressToDial(*plain) == "macprorack", "a pairing from before addresses dials the name");

    check(!parseSshDestination("jamiepond@tamby=").has_value());
    check(!parseSshDestination("jamiepond@=jamies-mac-mini.tail8acf23.ts.net").has_value());
    check(!parseSshDestination("jamiepond@tamby=jamies-mac-mini:ssh").has_value());
};

auto destinationNeedsAUserAndAHost = test("EmbeddedSsh/destinationNeedsAUserAndAHost") = []
{
    check(!parseSshDestination("tamby").has_value());
    check(!parseSshDestination("@tamby").has_value());
    check(!parseSshDestination("jamie@").has_value());
};

auto destinationRefusesABadPort = test("EmbeddedSsh/destinationRefusesABadPort") = []
{
    check(!parseSshDestination("jamie@tamby:").has_value());
    check(!parseSshDestination("jamie@tamby:ssh").has_value());
    check(!parseSshDestination("jamie@tamby:70000").has_value());
};

auto probeOpensAThrowawayPaneByDefault = test("EmbeddedSshProbe/opensAThrowawayPaneByDefault") = []
{
    const auto arguments = parseProbeArguments({"jamie@tamby"});

    check(arguments.has_value());
    check(arguments->mode == ProbeMode::ThrowawayPane);
};

auto probeAdoptsTheNamedPane = test("EmbeddedSshProbe/adoptsTheNamedPane") = []
{
    const auto arguments = parseProbeArguments({"jamie@tamby", "--adopt", "pane-7"});

    check(arguments.has_value());
    check(arguments->mode == ProbeMode::AdoptPane);
    check(arguments->paneId == "pane-7");
};

auto probeAdoptsTheFirstPaneWithoutAnId = test("EmbeddedSshProbe/adoptsTheFirstPaneWithoutAnId") = []
{
    const auto arguments = parseProbeArguments({"jamie@tamby", "--adopt"});

    check(arguments.has_value());
    check(arguments->mode == ProbeMode::AdoptPane);
    check(arguments->paneId.empty());
};

auto probeLeavesAndKillsANamedPane = test("EmbeddedSshProbe/leavesAndKillsANamedPane") = []
{
    const auto leave = parseProbeArguments({"jamie@tamby", "--leave-pane", "phone-test"});
    const auto kill = parseProbeArguments({"jamie@tamby", "--kill-pane", "phone-test"});

    check(leave.has_value());
    check(leave->mode == ProbeMode::LeavePaneRunning);
    check(leave->paneId == "phone-test");
    check(kill.has_value());
    check(kill->mode == ProbeMode::KillPane);
    check(!parseProbeArguments({"jamie@tamby", "--kill-pane"}).has_value());
};

auto probeLeavesAPaneInANamedSession = test("EmbeddedSshProbe/leavesAPaneInANamedSession") = []
{
    const auto leave = parseProbeArguments({"jamie@tamby", "--leave-pane", "phone-two-panes-a", "phone-two-panes"});

    check(leave.has_value());
    check(leave->sessionName == "phone-two-panes");
};

auto probeLeavesAPaneInAFolderAndListsPanes = test("EmbeddedSshProbe/leavesAPaneInAFolderAndListsPanes") = []
{
    const auto leave =
        parseProbeArguments({"jamie@tamby", "--leave-pane", "phone-dv-test", "phone-dv-test", "/tmp/cowterm-dv-test"});
    const auto list = parseProbeArguments({"jamie@tamby", "--list-panes"});

    check(leave.has_value() && leave->folder == "/tmp/cowterm-dv-test");
    check(list.has_value() && list->mode == ProbeMode::ListPanes);
    check(!parseProbeArguments({"jamie@tamby", "--kill-pane", "phone-dv-test", "session", "/tmp"}).has_value());
};

auto probeListsLayouts = test("EmbeddedSshProbe/listsLayouts") = []
{
    const auto layouts = parseProbeArguments({"jamie@tamby", "--list-layouts"});

    check(layouts.has_value() && layouts->mode == ProbeMode::ListLayouts);
};

auto probeListsUnread = test("EmbeddedSshProbe/listsUnread") = []
{
    const auto unread = parseProbeArguments({"jamie@tamby", "--list-unread"});

    check(unread.has_value() && unread->mode == ProbeMode::ListUnread);
};

auto probeWatchesAPaneAndQuitsADaemon = test("EmbeddedSshProbe/watchesAPaneAndQuitsADaemon") = []
{
    const auto watch = parseProbeArguments({"jamie@tamby", "--watch-pane", "phone-test"});
    const auto quit = parseProbeArguments({"jamie@tamby", "--quit-server"});

    check(watch.has_value());
    check(watch->mode == ProbeMode::WatchPane);
    check(quit.has_value());
    check(quit->mode == ProbeMode::QuitServer);
    check(!parseProbeArguments({"jamie@tamby", "--watch-pane"}).has_value());
};

auto probeRefusesOtherArguments = test("EmbeddedSshProbe/refusesOtherArguments") = []
{
    check(!parseProbeArguments({}).has_value());
    check(!parseProbeArguments({"tamby"}).has_value());
    check(!parseProbeArguments({"jamie@tamby", "pane-7"}).has_value());
    check(!parseProbeArguments({"jamie@tamby", "--adopt", "pane-7", "extra"}).has_value());
    check(!parseProbeArguments({"jamie@tamby", "--leave-pane", "a", "session", "/tmp", "extra"}).has_value());
};
