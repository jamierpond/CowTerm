#pragma once

#include "Multiplexer/PaneProcesses.h"

#include <string>
#include <vector>

namespace term
{
struct PaneShell
{
    std::string paneId;
    long shellProcessId = 0;
};

// What each pane runs, read from this machine's process table, with the
// sessions of any tmux clients among them from `tmux list-clients`.
std::vector<PaneProcessReport> collectPaneProcessReports(const std::vector<PaneShell>& shells);
} // namespace term
