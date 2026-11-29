#include "ClaudeScreen.h"

#include <Timestamps.h>

namespace cowterm::mobile
{
using namespace term::claude;

namespace
{
constexpr auto backCaption = "‹ Back";
} // namespace

ClaudeScreen::Panel::Panel(const term::AppConfig& config)
    : list(config)
    , chat(config)
{
    addAndMakeVisible(list);
    addChildComponent(chat);
    chat.setVisible(false);
}

void ClaudeScreen::Panel::resized()
{
    list.setBounds(getLocalBounds());
    chat.setBounds(getLocalBounds());
}

ClaudeScreen::ClaudeScreen(SessionDirectory& directoryToUse, const term::AppConfig& config)
    : directory(directoryToUse)
    , theme(term::themeByName(config.theme))
    , panel(config)
{
    host.setBackgroundColour(term::toColor(theme.background));
    host.setRootComponent(panel);
    addChildren({host});

    panel.list.setBackCaption(backCaption);
    panel.list.onDismissed = [this] { onClosed(); };
    panel.list.onSessionChosen = [this](const ListedSession& session) { openSession(session); };
    panel.list.onChatChosen = [this](const ListedSession& session) { showChat(session); };
    panel.chat.onBack = [this] { showList(); };
    panel.chat.onShowTerminal = [this] { openPaneOfWatchedChat(); };

    directory.setRefreshing(true);
    showWhatChanged();
}

ClaudeScreen::~ClaudeScreen()
{
    directory.setRefreshing(false);
    directory.stopWatchingChat();
}

void ClaudeScreen::showList()
{
    directory.stopWatchingChat();
    panel.chat.setVisible(false);
    panel.list.setVisible(true);
    showWhatChanged();
}

// On the phone a row opens its chat: reading is what the phone is for, and
// the chat's Terminal button opens the pane.
void ClaudeScreen::openSession(const ListedSession& session)
{
    showChat(session);
}

void ClaudeScreen::showChat(const ListedSession& session)
{
    directory.watchChat(session.row.host, session.row.sessionUri);
    panel.list.setVisible(false);
    panel.chat.setVisible(true);
    showWhatChanged();
    panel.chat.showFromTheEnd();
}

void ClaudeScreen::openPaneOfWatchedChat()
{
    const auto watched = directory.getWatchedChat();

    if (watched && watched->session.paneId)
        onOpenPane(watched->session.row.host, *watched->session.paneId);
}

void ClaudeScreen::openNewestRunningSessionWhenListed()
{
    opensNewestRunningSession = true;
    showWhatChanged();
}

void ClaudeScreen::openNewestRunningSessionIfWanted()
{
    if (!opensNewestRunningSession)
        return;

    for (const auto& session: directory.getSessionList().sessions)
    {
        if (session.row.activity != SessionActivity::NotRunning)
        {
            opensNewestRunningSession = false;
            showChat(session);
            return;
        }
    }
}

void ClaudeScreen::showWhatChanged()
{
    openNewestRunningSessionIfWanted();

    const auto now = ahp::getCurrentTimeInMilliseconds();
    panel.list.setList(directory.getSessionList(), now);

    if (panel.chat.isVisible())
        panel.chat.setChat(directory.getWatchedChat(), now);
}

void ClaudeScreen::resized()
{
    host.setBounds(getLocalBounds().inset(getSafeAreaInsets()));
}

void ClaudeScreen::safeAreaInsetsChanged()
{
    resized();
}
} // namespace cowterm::mobile
