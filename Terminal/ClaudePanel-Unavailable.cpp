#include "ClaudePanel.h"

namespace term
{
struct ClaudePanel::Native
{
    eacp::UI::Component nothing;
};

ClaudePanel::ClaudePanel(const AppConfig&)
    : native(std::make_unique<Native>())
{
}

ClaudePanel::~ClaudePanel() = default;

eacp::UI::Component& ClaudePanel::getComponent()
{
    return native->nothing;
}

bool ClaudePanel::isShown() const
{
    return false;
}

void ClaudePanel::showSessionList()
{
}

void ClaudePanel::showChatOfPane(const std::string&, const std::string&)
{
}

void ClaudePanel::hide()
{
}

void ClaudePanel::takeDaemonMessage(const std::string&, const std::string&, const std::string&)
{
}
} // namespace term
