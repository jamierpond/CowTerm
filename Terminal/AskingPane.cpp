#include "AskingPane.h"

namespace term
{
namespace
{
constexpr auto windowTitlePrefix = "CowTerm · ";
constexpr auto unknownPanePrefix = "pane ";
constexpr auto labelSeparator = " · ";
constexpr auto noPaneTitle = "No pane";
constexpr auto noPaneReason = "asked from a tmux session no CowTerm pane shows";
constexpr auto closedPaneReason = "no open pane has this id";

AskingPaneLabel labelPaneThatIsNotOpen(const std::string& paneId)
{
    if (paneId.empty())
        return {noPaneTitle, noPaneReason};

    return {unknownPanePrefix + paneId, closedPaneReason};
}

AskingPaneLabel labelPane(const std::optional<AskingPaneLabel>& describedPane,
                          const std::string& paneId,
                          bool isPaneOpen)
{
    if (!isPaneOpen)
        return labelPaneThatIsNotOpen(paneId);

    return describedPane.value_or(AskingPaneLabel {unknownPanePrefix + paneId, {}});
}
} // namespace

AskingPaneLabel labelAskingPane(const std::optional<AskingPaneLabel>& describedPane,
                                const std::string& paneId,
                                bool isPaneOpen,
                                const std::string& requestedTitle)
{
    const auto pane = labelPane(describedPane, paneId, isPaneOpen);

    if (requestedTitle.empty())
        return pane;

    auto subtitle = pane.title;

    if (!pane.subtitle.empty())
        subtitle += labelSeparator + pane.subtitle;

    return {requestedTitle, subtitle};
}

std::string makeAskWindowTitle(const AskingPaneLabel& label)
{
    return windowTitlePrefix + label.title;
}
} // namespace term
