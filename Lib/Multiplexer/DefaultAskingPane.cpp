#include "DefaultAskingPane.h"

#include "Protocol.h"
#include "TmuxClientList.h"

#include <eacp/Core/App/App.h>
#include <eacp/Core/Threads/EventLoop.h>
#include <eacp/Network/IPC/Messenger.h>

namespace term
{
using namespace eacp;

namespace
{
// The daemon is either up or not; a long dial only delays the question.
constexpr auto daemonDialTimeout = Time::MS {1500};
constexpr auto daemonAnswerTimeout = Time::MS {3000};

std::optional<std::vector<PaneProcessReport>> askDaemonForPaneProcessesInsideEventLoop()
{
    auto messenger = IPC::Messenger {proto::serverName(), daemonDialTimeout};
    auto answer = std::optional<std::string> {};
    auto isFinished = false;

    messenger.onConnected = [&messenger] { messenger.send(proto::make(paneProcessesVerb)); };
    messenger.onMessage = [&answer, &isFinished](std::string body)
    {
        auto message = proto::parse(body);

        if (message.verb != paneProcessesVerb)
            return;

        answer = std::move(message.payload);
        isFinished = true;
    };
    messenger.onDisconnected = [&isFinished] { isFinished = true; };

    Threads::runEventLoopUntil([&isFinished] { return isFinished; }, daemonDialTimeout + daemonAnswerTimeout);

    if (!answer)
        return std::nullopt;

    return parsePaneProcessReports(*answer);
}

// ct asks the app in an event loop of its own afterwards, so this one ends first.
std::optional<std::vector<PaneProcessReport>> askDaemonForPaneProcesses()
{
    auto reports = std::optional<std::vector<PaneProcessReport>> {};
    Apps::run([&reports] { reports = askDaemonForPaneProcessesInsideEventLoop(); });
    return reports;
}

std::optional<TmuxSessionSighting> lookForTmuxSession(const AskingPaneEnvironment& environment)
{
    if (environment.tmuxServer.empty())
        return std::nullopt;

    auto clients = listClientsOfTmuxSession(environment.tmuxServer, environment.tmuxPane);

    if (!clients)
        return std::nullopt;

    auto panes = askDaemonForPaneProcesses();

    if (!panes)
        return std::nullopt;

    return TmuxSessionSighting {std::move(*clients), std::move(*panes)};
}
} // namespace

DefaultAskingPane chooseDefaultAskingPane(const std::string& cowtermPaneId,
                                          const std::optional<TmuxSessionSighting>& sighting)
{
    if (!sighting)
        return {cowtermPaneId, false};

    const auto pane = findPaneOfMostRecentTmuxClient(sighting->clientsOfSession, sighting->panes);
    return {pane.value_or(std::string {}), true};
}

DefaultAskingPane findDefaultAskingPane(const AskingPaneEnvironment& environment)
{
    return chooseDefaultAskingPane(environment.cowtermPaneId, lookForTmuxSession(environment));
}
} // namespace term
