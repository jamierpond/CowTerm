#pragma once

#include "AgentHostMachine.h"
#include "ClaudeSessionRow.h"

#include <Multiplexer/PaneProcesses.h>

#include <optional>
#include <string>
#include <vector>

namespace term::claude
{
// What one machine has for the list: its rows, or why there are none, and
// what its daemon says its panes run.
struct MachineSessions
{
    std::string machine;
    MachineAvailability availability = MachineAvailability::Connecting;
    std::string unavailableReason;
    std::vector<SessionRow> rows;
    std::vector<PaneProcessReport> panes;
};

struct ListedSession
{
    SessionRow row;

    // The CowTerm pane the session's claude runs in.
    std::optional<std::string> paneId;
};

// A line about a machine with no rows: "Connecting to tamby…" or "Not
// available on tamby: claude-agent-host is not installed on tamby".
struct MachineNotice
{
    std::string machine;
    MachineAvailability availability = MachineAvailability::Connecting;
    std::string text;
};

struct SessionList
{
    // Every machine's sessions together, the most recently active first.
    std::vector<ListedSession> sessions;
    std::vector<MachineNotice> notices;
};

SessionList buildSessionList(const std::vector<MachineSessions>& machines);
} // namespace term::claude
