#pragma once

#include "ClaudeScreen.h"
#include "PhoneLaunch.h"
#include "ScreenStack.h"

#include <ClaudeSessions/SessionDirectory.h>

#include <functional>
#include <optional>
#include <string>

namespace cowterm::mobile
{
// Every overview host's Claude sessions for the phone: claude-agent-host on
// each host over an ssh channel inside the app, and its daemon's
// pane-processes answer, so a session in a pane can open that pane.
class PhoneClaudeBinding
{
public:
    explicit PhoneClaudeBinding(PhoneLaunch& phoneToUse);

    ClaudeScreen& showOn(ScreenStack& screens);

    // Leaving the Claude screen for the overview.
    std::function<void()> onClosed = [] {};

    // Opening a session's pane: host as the overview names it.
    std::function<void(const std::string& host, const std::string& paneId)> onOpenPane =
        [](const std::string&, const std::string&) {};

private:
    void showWhatChanged();

    PhoneLaunch& phone;
    term::claude::SessionDirectory directory;
    std::optional<std::reference_wrapper<ScreenStack>> shownOn;
    bool hasStarted = false;
};
} // namespace cowterm::mobile
