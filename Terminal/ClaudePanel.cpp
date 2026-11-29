#include "ClaudePanel.h"

#include "Multiplexer/PaneProcesses.h"
#include "Multiplexer/Protocol.h"

#include <ClaudeChatViews/ChatView.h>
#include <ClaudeChatViews/SessionListView.h>
#include <ClaudeSessions/ChildProcessAgentHostLink.h>
#include <ClaudeSessions/SessionDirectory.h>
#include <Timestamps.h>

#include <eacp/Core/Threads/Async.h>
#include <eacp/Core/Threads/CallAfter.h>
#include <eacp/Core/Utils/Environment.h>

#include <algorithm>
#include <optional>

namespace term
{
using namespace eacp;
using namespace claude;

namespace
{
// Past this width a column of text is too long a line to read.
constexpr auto widestColumn = 1280.0f;
constexpr auto paneMatchWait = Time::MS {4000};
constexpr auto keyHint = "Enter opens (a session in a pane opens its pane) · Tab reads the chat · Esc closes";

struct PaneToMatch
{
    std::string host;
    std::string paneId;
};

bool isLeaderKey(const UI::KeyEvent& event)
{
    return event.modifiers.control && event.charactersIgnoringModifiers == "a" && !event.modifiers.command;
}

constexpr auto flipToTerminalKey = "v";
} // namespace

struct ClaudePanel::Native
{
    // Fills the session area; the list or the chat sits in a centred column.
    class Overlay final : public UI::Component
    {
    public:
        Overlay(Native& ownerToUse, const AppConfig& config)
            : owner(ownerToUse)
            , style(config)
            , list(config)
            , chat(config)
        {
            setWantsKeyboardFocus(true);
            setInterceptsMouseClicks(true);
            list.setKeyHint(keyHint);
            addAndMakeVisible(list);
            addChildComponent(chat);
            chat.setVisible(false);
        }

        void paint(UI::Graphics& g) override { g.fillAll(style.getBackground()); }

        void resized() override
        {
            const auto width = std::min(getWidth(), widestColumn);
            const auto column = UI::Rect {(getWidth() - width) / 2.0f, 0.0f, width, getHeight()};
            list.setBounds(column);
            chat.setBounds(column);
        }

        bool keyDown(const UI::KeyEvent& event) override
        {
            if (isLeaderArmed)
            {
                isLeaderArmed = false;

                if (event.charactersIgnoringModifiers == flipToTerminalKey)
                    owner.showTerminalOfWatchedChat();

                return true;
            }

            if (isLeaderKey(event))
            {
                isLeaderArmed = true;
                return true;
            }

            if (chat.isVisible())
                return chat.keyDown(event);

            return list.keyDown(event);
        }

        void showList()
        {
            chat.setVisible(false);
            list.setVisible(true);
            repaint();
        }

        void showChat()
        {
            list.setVisible(false);
            chat.setVisible(true);
            chat.showFromTheEnd();
            repaint();
        }

        Native& owner;
        ClaudeViewStyle style;
        SessionListView list;
        ChatView chat;
        bool isLeaderArmed = false;
    };

    Native(ClaudePanel& panelToUse, const AppConfig& config)
        : panel(panelToUse)
        , directory(listMachinesToReach(config),
                    makeChildProcessAgentHostLinkFactory(
                        findLocalAgentHostExecutable(getEnvValue("HOME"), getEnvValue("PATH"))))
        , overlay(*this, config)
    {
        directory.onChanged = [this] { showWhatChanged(); };
        directory.onPaneProcessesWanted = [this](const std::string& host)
        { panel.sendToDaemon(host, proto::make(paneProcessesVerb)); };

        overlay.list.onSessionChosen = [this](const ListedSession& session) { openSession(session); };
        overlay.list.onChatChosen = [this](const ListedSession& session) { openChat(session); };
        overlay.list.onDismissed = [this] { close(); };
        overlay.chat.onBack = [this] { showList(); };
        overlay.chat.onShowTerminal = [this] { showTerminalOfWatchedChat(); };
        overlay.chat.onOpenLink = [this](const std::string& url) { panel.onOpenLink(url); };
    }

    void startOnce()
    {
        if (hasStarted)
            return;

        hasStarted = true;
        directory.start();
    }

    void show()
    {
        startOnce();
        isShown = true;
        directory.setRefreshing(true);
        showWhatChanged();
    }

    void showList()
    {
        directory.stopWatchingChat();
        overlay.showList();
        show();
    }

    void openSession(const ListedSession& session)
    {
        if (session.paneId)
        {
            showPane(*session.paneId);
            return;
        }

        openChat(session);
    }

    void openChat(const ListedSession& session)
    {
        directory.watchChat(session.row.host, session.row.sessionUri);
        show();
        overlay.showChat();
    }

    void waitForPane(const PaneToMatch& pane)
    {
        startOnce();
        paneToMatch = pane;
        directory.refreshNow();

        Threads::callAfter(paneMatchWait,
                           [this, guard = std::weak_ptr<bool> {alive}]
                           {
                               if (guard.expired() || !paneToMatch)
                                   return;

                               paneToMatch.reset();
                               showList();
                               panel.onShown();
                           });
    }

    std::optional<ListedSession> findSessionInPane(const PaneToMatch& pane) const
    {
        for (const auto& session: directory.getSessionList().sessions)
        {
            if (session.row.host == pane.host && session.paneId == pane.paneId)
                return session;
        }

        return std::nullopt;
    }

    void openPendingPaneChat()
    {
        if (!paneToMatch)
            return;

        if (const auto session = findSessionInPane(*paneToMatch))
        {
            paneToMatch.reset();
            openChat(*session);
            panel.onShown();
        }
    }

    void showWhatChanged()
    {
        openPendingPaneChat();

        if (!isShown)
            return;

        const auto now = ahp::getCurrentTimeInMilliseconds();
        overlay.list.setList(directory.getSessionList(), now);

        if (overlay.chat.isVisible())
            overlay.chat.setChat(directory.getWatchedChat(), now);
    }

    void showTerminalOfWatchedChat()
    {
        const auto watched = directory.getWatchedChat();

        if (watched && watched->session.paneId)
            showPane(*watched->session.paneId);
    }

    void showPane(const std::string& paneId)
    {
        hide();
        panel.onShowPane(paneId);
    }

    void hide()
    {
        isShown = false;
        paneToMatch.reset();
        directory.setRefreshing(false);
        directory.stopWatchingChat();
    }

    void close()
    {
        hide();
        panel.onClosed();
    }

    ClaudePanel& panel;
    SessionDirectory directory;
    Overlay overlay;
    std::optional<PaneToMatch> paneToMatch;
    bool hasStarted = false;
    bool isShown = false;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
};

ClaudePanel::ClaudePanel(const AppConfig& config)
    : native(std::make_unique<Native>(*this, config))
{
}

ClaudePanel::~ClaudePanel()
{
    *native->alive = false;
}

UI::Component& ClaudePanel::getComponent()
{
    return native->overlay;
}

bool ClaudePanel::isShown() const
{
    return native->isShown;
}

void ClaudePanel::showSessionList()
{
    native->showList();
}

void ClaudePanel::showChatOfPane(const std::string& host, const std::string& paneId)
{
    native->waitForPane({host, paneId});
}

void ClaudePanel::hide()
{
    native->hide();
}

void ClaudePanel::takeDaemonMessage(const std::string& host, const std::string& verb, const std::string& body)
{
    if (verb == paneProcessesVerb)
        native->directory.takePaneProcessReports(host, proto::parse(body).payload);
}
} // namespace term
