#pragma once

#include "ClaudeSessionRow.h"

#include <Multiplexer/PaneProcesses.h>

#include <optional>
#include <string>
#include <vector>

namespace term::claude
{
// The CowTerm pane a session's claude runs in, from what that machine's daemon
// says its panes run: the pane whose processes include the claude, or, for a
// claude in tmux, the pane running a tmux client that shows its tmux session.
// Empty for a session that is not running, or runs outside every pane.
std::optional<std::string> findPaneRunningSession(const SessionRow& row,
                                                  const std::vector<PaneProcessReport>& panes);
} // namespace term::claude
