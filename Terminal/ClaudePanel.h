#pragma once

#include "Multiplexer/Config.h"

#include <eacp/UI/UI.h>

#include <functional>
#include <memory>
#include <string>

namespace term
{
// The Claude overlay: every machine's Claude sessions (Ctrl+A c) and one
// session's chat (Tab on a row, or Ctrl+A v over a pane running claude). In a
// build without the Claude chat (COWTERM_CLAUDE_CHAT off) it never shows.
class ClaudePanel
{
public:
    explicit ClaudePanel(const AppConfig& config);
    ~ClaudePanel();

    ClaudePanel(const ClaudePanel&) = delete;
    ClaudePanel& operator=(const ClaudePanel&) = delete;

    eacp::UI::Component& getComponent();
    bool isShown() const;

    void showSessionList();

    // The chat of the Claude session running in that pane; the session list
    // when none is found there in a few seconds.
    void showChatOfPane(const std::string& host, const std::string& paneId);
    void hide();

    // Every daemon message AppShell does not use itself.
    void takeDaemonMessage(const std::string& host, const std::string& verb, const std::string& body);

    // Sends a message to the daemon of host (empty for this machine).
    std::function<void(const std::string& host, const std::string& message)> sendToDaemon =
        [](const std::string&, const std::string&) {};

    // Shows a pane's terminal: the panel has hidden itself first.
    std::function<void(const std::string& paneId)> onShowPane = [](const std::string&) {};
    eacp::Callback onClosed = [] {};

    // A chat asked for by pane came up a moment later: put the panel on screen.
    eacp::Callback onShown = [] {};
    std::function<void(const std::string& url)> onOpenLink = [](const std::string&) {};

private:
    struct Native;
    std::unique_ptr<Native> native;
};
} // namespace term
