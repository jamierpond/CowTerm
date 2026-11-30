#pragma once

#include "PaneProcesses.h"

#include <optional>
#include <string>
#include <vector>

namespace term
{
// The clients attached to the tmux session that holds tmuxPane ($TMUX_PANE),
// asking the tmux server that $TMUX (tmuxServer) names. Nullopt when tmux
// cannot be asked, and always where there is no tmux (Windows, iOS).
std::optional<std::vector<TmuxClientActivity>> listClientsOfTmuxSession(const std::string& tmuxServer,
                                                                        const std::string& tmuxPane);
} // namespace term
