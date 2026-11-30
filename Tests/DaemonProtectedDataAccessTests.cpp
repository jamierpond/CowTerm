#include "DaemonConversation.h"

#include <Multiplexer/ProtectedDataAccess.h>

#include <NanoTest/NanoTest.h>

// The daemon's protected-data-access answer over IPC. The daemon is this
// test's child, so macOS judges both as the same app and they must agree.

using namespace nano;
using namespace daemontest;

auto tDaemonAnswersForItself = test("DaemonProtectedDataAccess/theDaemonAnswersWithWhatItsOwnProcessMayRead") = []
{
    const auto instance = makeInstanceName("daemon-protected-data-access-test");
    auto daemon = launchDaemon(instance);
    auto client = DaemonConversation {instance};
    check(client.waitForConnection());

    client.messenger.send(term::proto::make(term::protectedDataAccessVerb));
    const auto answer = client.waitForMessage(term::protectedDataAccessVerb);

    check(answer.has_value(), client.listReceivedVerbs());
    check(!answer->args.empty());
    check(answer->args[0] == term::formatProtectedDataAccess(term::checkProtectedDataAccess()));

    client.quitDaemon();
    daemon.wait();
};
