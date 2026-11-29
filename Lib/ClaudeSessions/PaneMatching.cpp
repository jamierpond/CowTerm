#include "PaneMatching.h"

#include <algorithm>

namespace term::claude
{
namespace
{
bool isProcessInPane(long processId, const PaneProcessReport& pane)
{
    return std::ranges::find(pane.processIds, processId) != pane.processIds.end();
}

bool isTmuxSessionShownInPane(const std::string& session, const PaneProcessReport& pane)
{
    return std::ranges::find(pane.tmuxSessions, session) != pane.tmuxSessions.end();
}

bool doesPaneRunSession(const SessionRow& row, const PaneProcessReport& pane)
{
    if (row.processId && isProcessInPane(*row.processId, pane))
        return true;

    return !row.tmuxSession.empty() && isTmuxSessionShownInPane(row.tmuxSession, pane);
}
} // namespace

std::optional<std::string> findPaneRunningSession(const SessionRow& row,
                                                  const std::vector<PaneProcessReport>& panes)
{
    if (row.activity == SessionActivity::NotRunning)
        return std::nullopt;

    const auto found =
        std::ranges::find_if(panes, [&row](const PaneProcessReport& pane) { return doesPaneRunSession(row, pane); });

    if (found == panes.end())
        return std::nullopt;

    return found->paneId;
}
} // namespace term::claude
