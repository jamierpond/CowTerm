#pragma once

#include <optional>
#include <string>

namespace term
{
// How a `ct notify-user` or `ct show-user` window names its pane: the pane's
// title and where it is.
struct AskingPaneLabel
{
    std::string title;
    std::string subtitle;
};

// The label a window shows: the pane as the app describes it ("pane <id>" when
// it has no description yet), or, when no open pane has paneId, why it cannot
// be shown; and when the asker gave a title, that title over the pane's label.
AskingPaneLabel labelAskingPane(const std::optional<AskingPaneLabel>& describedPane,
                                const std::string& paneId,
                                bool isPaneOpen,
                                const std::string& requestedTitle);

// "CowTerm · <label title>".
std::string makeAskWindowTitle(const AskingPaneLabel& label);
} // namespace term
