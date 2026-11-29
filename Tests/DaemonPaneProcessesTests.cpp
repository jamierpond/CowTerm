#include "DaemonConversation.h"

#include <Multiplexer/PaneProcesses.h>
#include <Shell/ProcessTree.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <chrono>

// The daemon's pane-processes answer, over IPC: a pane lists its shell and
// what the shell started, which is how a Claude session is matched to its pane.

using namespace nano;
using namespace daemontest;

namespace
{
constexpr auto paneId = "processes-pane";
constexpr auto columns = 80;
constexpr auto rows = 24;
constexpr auto childrenStartWait = std::chrono::seconds {10};
constexpr auto betweenAsks = Time::MS {250};

// Two children under the pane's shell, as claude-cpp runs claude under itself.
constexpr auto twoSleepingChildren = "sleep 31 & sleep 32; wait";

bool isListedSleep(const term::ProcessTableEntry& entry, const term::PaneProcessReport& report)
{
    return entry.name == "sleep" && std::ranges::find(report.processIds, entry.processId) != report.processIds.end();
}
} // namespace

auto tPaneListsWhatItRuns = test("DaemonPaneProcesses/aPaneListsItsShellAndWhatTheShellStarted") = []
{
    const auto instance = makeInstanceName("daemon-pane-processes-test");
    auto daemon = launchDaemon(instance);
    auto client = DaemonConversation {instance};
    check(client.waitForConnection());

    client.messenger.send(term::proto::make("spawn",
                                            {paneId, std::to_string(columns), std::to_string(rows), "processes"},
                                            term::proto::makeSpawnPayload({"/tmp", twoSleepingChildren})));
    client.waitForMessage("output");

    // The shell starts its children a moment after its first output, more so
    // under a slow login shell, so the daemon is asked until both show.
    auto listedSleeps = std::ptrdiff_t {0};
    auto reports = std::vector<term::PaneProcessReport> {};
    const auto deadline = std::chrono::steady_clock::now() + childrenStartWait;

    while (listedSleeps < 2 && std::chrono::steady_clock::now() < deadline)
    {
        client.messenger.send(term::proto::make(term::paneProcessesVerb));
        const auto answer = client.waitForMessage(term::paneProcessesVerb);
        check(answer.has_value(), client.listReceivedVerbs());
        reports = term::parsePaneProcessReports(answer->payload);

        if (reports.size() == 1u)
        {
            const auto table = term::readProcessTable();
            listedSleeps = std::ranges::count_if(table, [&](const auto& entry) { return isListedSleep(entry, reports[0]); });
        }

        Threads::runEventLoopUntil([] { return false; }, betweenAsks);
    }

    check(reports.size() == 1u);
    check(reports[0].paneId == paneId);
    check(listedSleeps == 2, "both children of the pane's shell are in its report");

    client.quitDaemon();
    daemon.wait();
};
