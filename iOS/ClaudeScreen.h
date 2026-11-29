#pragma once

#include "Multiplexer/Config.h"

#include <ClaudeChatViews/ChatView.h>
#include <ClaudeChatViews/SessionListView.h>
#include <ClaudeSessions/SessionDirectory.h>

#include <eacp/UI/UI.h>

#include <functional>
#include <string>

// The phone's Claude screen: every machine's Claude sessions, then one
// session's chat, the same components the Mac shows (docs/iOSDesign.md).
namespace cowterm::mobile
{
class ClaudeScreen final : public eacp::Graphics::View
{
public:
    ClaudeScreen(term::claude::SessionDirectory& directoryToUse, const term::AppConfig& config);
    ~ClaudeScreen() override;

    void showList();
    void showChat(const term::claude::ListedSession& session);
    void showWhatChanged();

    // Opens the chat of the newest session whose claude runs, once one is
    // listed (--claude-chat, for a screenshot without a finger).
    void openNewestRunningSessionWhenListed();

    // Back from the list, to the screen the phone came from.
    std::function<void()> onClosed = [] {};

    // A session's pane, for a session in one of CowTerm's panes.
    std::function<void(const std::string& host, const std::string& paneId)> onOpenPane =
        [](const std::string&, const std::string&) {};

    void resized() override;
    void safeAreaInsetsChanged() override;

private:
    class Panel final : public eacp::UI::Component
    {
    public:
        explicit Panel(const term::AppConfig& config);
        void resized() override;

        term::claude::SessionListView list;
        term::claude::ChatView chat;
    };

    void openSession(const term::claude::ListedSession& session);
    void openPaneOfWatchedChat();
    void openNewestRunningSessionIfWanted();

    term::claude::SessionDirectory& directory;
    term::Theme theme;
    eacp::UI::ComponentHost host;
    Panel panel;
    bool opensNewestRunningSession = false;
};
} // namespace cowterm::mobile
