#include "ClaudeSessions/PaneMatching.h"

#include <Multiplexer/PaneProcesses.h>
#include <Shell/ProcessTree.h>

#include <NanoTest/NanoTest.h>

// Which CowTerm pane a Claude session runs in: the daemon's pane-processes
// report, how it travels, and the match against a session row.

using namespace nano;
using namespace term;
using namespace term::claude;

namespace
{
constexpr auto shellProcessId = 100L;
constexpr auto claudeCppProcessId = 101L;
constexpr auto claudeProcessId = 102L;
constexpr auto tmuxClientProcessId = 201L;
constexpr auto unrelatedProcessId = 999L;

SessionRow makeRunningRow(std::optional<long> processId, const std::string& tmuxSession)
{
    auto row = SessionRow {};
    row.activity = SessionActivity::Idle;
    row.processId = processId;
    row.tmuxSession = tmuxSession;
    return row;
}

const auto panes = std::vector<PaneProcessReport> {
    {"pane-direct", {shellProcessId, claudeCppProcessId, claudeProcessId}, {}},
    {"pane-tmux", {200, tmuxClientProcessId}, {"spicy-CowTerm"}},
};
} // namespace

auto tReportRoundTrip = test("PaneProcesses/aReportSurvivesTheWire") = []
{
    const auto reports = std::vector<PaneProcessReport> {
        {"a", {1, 2, 3}, {"my session", "100%"}},
        {"b", {}, {}},
    };

    const auto parsed = parsePaneProcessReports(formatPaneProcessReports(reports));

    check(parsed.size() == 2u);
    check(parsed[0].paneId == "a");
    check(parsed[0].processIds == std::vector<long> {1, 2, 3});
    check(parsed[0].tmuxSessions == std::vector<std::string> {"my session", "100%"});
    check(parsed[1].processIds.empty());
};

auto tTmuxClients = test("PaneProcesses/tmuxClientsGiveTheirSessionsToThePaneTheyRunIn") = []
{
    auto reports = std::vector<PaneProcessReport> {{"pane", {200, tmuxClientProcessId}, {}}};
    const auto clients = parseTmuxClientList("201 spicy-CowTerm\n555 elsewhere\nnot a line\n");

    addTmuxSessionsOfClients(reports, clients);

    check(clients.size() == 2u);
    check(reports[0].tmuxSessions == std::vector<std::string> {"spicy-CowTerm"});
};

auto tDescendants = test("ProcessTree/aShellsProcessesAreEverythingUnderIt") = []
{
    const auto table = std::vector<ProcessTableEntry> {
        {1, 0, "launchd"},
        {shellProcessId, 1, "zsh"},
        {claudeCppProcessId, shellProcessId, "claude-cpp"},
        {claudeProcessId, claudeCppProcessId, "claude"},
        {unrelatedProcessId, 1, "other"},
    };

    const auto found = findProcessAndDescendants(table, shellProcessId);

    check(found.size() == 3u);
    check(found.back().name == "claude", "a grandchild, as claude-cpp runs it");
    check(findProcessAndDescendants(table, 12345).empty());
};

auto tMatchesGrandchild = test("PaneMatching/aClaudeUnderThePanesShellIsInThatPane") = []
{
    check(findPaneRunningSession(makeRunningRow(claudeProcessId, {}), panes) == std::string {"pane-direct"});
};

auto tMatchesTmux = test("PaneMatching/aClaudeInTmuxIsInThePaneShowingItsTmuxSession") = []
{
    check(findPaneRunningSession(makeRunningRow(unrelatedProcessId, "spicy-CowTerm"), panes)
          == std::string {"pane-tmux"});
};

auto tNoMatch = test("PaneMatching/aSessionOutsideEveryPaneHasNoPane") = []
{
    check(!findPaneRunningSession(makeRunningRow(unrelatedProcessId, "other"), panes));

    auto stopped = makeRunningRow(claudeProcessId, {});
    stopped.activity = SessionActivity::NotRunning;
    check(!findPaneRunningSession(stopped, panes), "a pid from a claude that has gone means nothing");
};
