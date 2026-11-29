#include "ClaudeSessions/ClaudeSessionRow.h"
#include "ClaudeSessions/SessionList.h"

#include <JsonRpc.h>

#include <NanoTest/NanoTest.h>

// Reading claude-agent-host's session rows, and the list of every machine's
// sessions built from them.

using namespace nano;
using namespace term::claude;

namespace
{
constexpr auto thisMachine = "big-cow";
constexpr auto otherMachine = "tamby";

// A row as claude-agent-host listed it for a terminal claude on 2026-11-29.
constexpr auto terminalSessionJson = R"({
    "_meta": {"claudeCode": {"isRunning": true, "lastPrompt": "use the protocol", "pid": 28003,
              "processKind": "interactive", "runningIn": "terminal", "status": "waiting",
              "waitingFor": "permission prompt", "tmuxPane": "spicy-CowTerm:@9.%9"}},
    "createdAt": "2026-11-17T09:05:48.392Z",
    "defaultChat": "ahp-chat:/2a9069e6",
    "modifiedAt": "2026-11-29T09:01:38.654Z",
    "project": {"displayName": "CowTerm", "uri": "file:///Users/jamiepond/projects/CowTerm"},
    "provider": "claude-code",
    "resource": "ahp-session:/2a9069e6",
    "status": 24,
    "title": "iOS cowterm overnight build"})";

constexpr auto finishedSessionJson = R"({
    "_meta": {"claudeCode": {"isRunning": false}},
    "createdAt": "2026-11-01T09:00:00.000Z",
    "modifiedAt": "2026-11-02T09:00:00.000Z",
    "provider": "claude-code",
    "resource": "ahp-session:/old",
    "status": 1,
    "title": "an old one",
    "workingDirectories": ["file:///C:/Users/jamie/My%20Projects"]})";

ahp::SessionSummary readSummary(const char* json)
{
    return *ahp::readJsonAs<ahp::SessionSummary>(Miro::Json::parse(json));
}

SessionRow makeRow(const std::string& title, std::int64_t lastActivity)
{
    auto row = SessionRow {};
    row.title = title;
    row.lastActivityMilliseconds = lastActivity;
    return row;
}
} // namespace

auto tReadsTerminalRow = test("ClaudeSessionRow/readsATerminalSessionWaitingOnAPermission") = []
{
    const auto row = readSessionRow(readSummary(terminalSessionJson), thisMachine);

    check(row.machine == thisMachine);
    check(row.title == "iOS cowterm overnight build");
    check(row.folder == "/Users/jamiepond/projects/CowTerm");
    check(row.folderName == "CowTerm");
    check(row.chatUri == "ahp-chat:/2a9069e6");
    check(row.activity == SessionActivity::WaitingOnPermission);
    check(row.processId == 28003L);
    check(row.tmuxSession == "spicy-CowTerm");
    check(row.runningIn == "terminal");
    check(row.lastActivityMilliseconds > 0);
};

auto tReadsFinishedRow = test("ClaudeSessionRow/aSessionNoClaudeRunsIsNotRunning") = []
{
    const auto row = readSessionRow(readSummary(finishedSessionJson), otherMachine);

    check(row.activity == SessionActivity::NotRunning);
    check(!row.processId);
    check(row.folder == "C:/Users/jamie/My Projects", "a Windows file URI, percent escapes decoded");
};

auto tStatusWords = test("ClaudeSessionRow/everyActivityHasWordsAndAGlyph") = []
{
    for (const auto activity: {SessionActivity::Working,
                               SessionActivity::WaitingOnPermission,
                               SessionActivity::WaitingForInput,
                               SessionActivity::Idle,
                               SessionActivity::NotRunning})
    {
        check(!describeActivity(activity).words.empty());
        check(!describeActivity(activity).glyph.empty());
    }

    check(describeActivity(SessionActivity::WaitingOnPermission).words == "waiting on you");
};

auto tNewestFirst = test("SessionList/everyMachinesSessionsTogetherNewestFirst") = []
{
    auto here = MachineSessions {thisMachine, MachineAvailability::Available, {}, {makeRow("older", 100)}, {}};
    auto there = MachineSessions {otherMachine, MachineAvailability::Available, {}, {makeRow("newer", 200)}, {}};

    const auto list = buildSessionList({here, there});

    check(list.sessions.size() == 2u);
    check(list.sessions[0].row.title == "newer");
    check(list.sessions[1].row.title == "older");
    check(list.notices.empty());
};

auto tUnavailableMachine = test("SessionList/aMachineWithoutTheHostIsANoticeNotAnError") = []
{
    auto here = MachineSessions {thisMachine, MachineAvailability::Available, {}, {makeRow("mine", 100)}, {}};
    auto there = MachineSessions {
        otherMachine, MachineAvailability::NotAvailable, "claude-agent-host is not installed on tamby", {}, {}};

    const auto list = buildSessionList({here, there});

    check(list.sessions.size() == 1u);
    check(list.notices.size() == 1u);
    check(list.notices[0].text == "Not available on tamby: claude-agent-host is not installed on tamby");
};
