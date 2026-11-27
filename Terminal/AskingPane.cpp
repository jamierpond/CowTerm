#include "AskingPane.h"

namespace term
{
namespace
{
constexpr auto windowTitlePrefix = "CowTerm · ";
constexpr auto unknownPanePrefix = "pane ";
constexpr auto labelSeparator = " · ";
} // namespace

AskingPaneLabel labelAskingPane(const std::optional<AskingPaneLabel>& describedPane,
                                const std::string& paneId,
                                const std::string& requestedTitle)
{
    const auto pane = describedPane.value_or(AskingPaneLabel {unknownPanePrefix + paneId, {}});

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
