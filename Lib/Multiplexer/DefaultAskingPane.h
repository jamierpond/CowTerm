#pragma once

#include "PaneProcesses.h"

#include <optional>
#include <string>
#include <vector>

// Which pane `ct notify-user`, `ct show-user` and `ct pane-state` name when no
// --pane is given. Outside tmux that is $COWTERM_PANE. Inside tmux it is not:
// every session of a tmux server inherits the variable from whichever pane
// started the server, often days ago, so ct asks instead which CowTerm pane
// shows its tmux session now.
namespace term
{
// What ct reads from its environment, at its edge.
struct AskingPaneEnvironment
{
    // $COWTERM_PANE.
    std::string cowtermPaneId;

    // $TMUX, empty outside tmux.
    std::string tmuxServer;

    // $TMUX_PANE.
    std::string tmuxPane;
};

struct DefaultAskingPane
{
    std::string paneId;

    // Inside tmux with no CowTerm pane showing the session, ct still asks
    // (with no pane to show) since the question needs an answer.
    bool isAskingWithoutPaneAllowed = false;
};

// What tmux and this machine's daemon said, for a ct inside tmux.
struct TmuxSessionSighting
{
    std::vector<TmuxClientActivity> clientsOfSession;
    std::vector<PaneProcessReport> panes;
};

// The pure decision: $COWTERM_PANE when there is no sighting (outside tmux,
// or tmux or the daemon could not be asked), otherwise the pane whose tmux
// client had input last, or no pane.
DefaultAskingPane chooseDefaultAskingPane(const std::string& cowtermPaneId,
                                          const std::optional<TmuxSessionSighting>& sighting);

// Asks tmux and the daemon when environment is inside tmux, then decides.
DefaultAskingPane findDefaultAskingPane(const AskingPaneEnvironment& environment);
} // namespace term
