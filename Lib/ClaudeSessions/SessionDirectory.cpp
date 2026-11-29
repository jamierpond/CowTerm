#include "SessionDirectory.h"

#include "PaneMatching.h"

#include <Multiplexer/LocalHostName.h>
#include <Multiplexer/RemoteLocation.h>

#include <eacp/Core/Threads/Async.h>

#include <algorithm>

namespace term::claude
{
std::vector<MachineToReach> listMachinesToReach(const AppConfig& config)
{
    auto machines = std::vector<MachineToReach> {{{}, getThisMachineName(config)}};

    for (const auto& host: remote::collectRemoteHosts(config.searchDirs))
        machines.push_back({host, host});

    return machines;
}

SessionDirectory::SessionDirectory(const std::vector<MachineToReach>& machinesToReach,
                                   const AgentHostLinkFactory& makeLink,
                                   AgentHostMachineTiming timing,
                                   eacp::Time::MS refreshIntervalToUse)
    : refreshInterval(refreshIntervalToUse)
{
    for (const auto& machine: machinesToReach)
    {
        machines.push_back(std::make_unique<AgentHostMachine>(machine.host, machine.machineName, makeLink, timing));
        machines.back()->onChanged = [this] { onChanged(); };
    }
}

SessionDirectory::~SessionDirectory()
{
    *alive = false;
    refreshTimer.reset();
}

void SessionDirectory::start()
{
    for (auto& machine: machines)
        machine->connect();
}

void SessionDirectory::setRefreshing(bool shouldRefresh)
{
    if (!shouldRefresh)
    {
        refreshTimer.reset();
        return;
    }

    if (refreshTimer != nullptr)
        return;

    refreshNow();
    refreshTimer = std::make_unique<eacp::Threads::Timer>(
        [this, guard = std::weak_ptr<bool> {alive}]
        {
            eacp::Threads::callAsync(
                [this, guard]
                {
                    if (!guard.expired() && refreshTimer != nullptr)
                        refreshNow();
                });
        },
        refreshInterval);
}

void SessionDirectory::refreshNow()
{
    for (auto& machine: machines)
    {
        machine->refreshSessions();
        onPaneProcessesWanted(machine->getHost());
    }
}

void SessionDirectory::takePaneProcessReports(const std::string& host, const std::string& payload)
{
    panesByHost[host] = parsePaneProcessReports(payload);
    onChanged();
}

std::vector<MachineSessions> SessionDirectory::collectMachineSessions() const
{
    auto collected = std::vector<MachineSessions> {};

    for (const auto& machine: machines)
    {
        auto sessions = MachineSessions {};
        sessions.machine = machine->getMachineName();
        sessions.availability = machine->getAvailability();
        sessions.unavailableReason = machine->getUnavailableReason();
        sessions.rows = machine->listSessionRows();

        if (auto panes = panesByHost.find(machine->getHost()); panes != panesByHost.end())
            sessions.panes = panes->second;

        collected.push_back(std::move(sessions));
    }

    return collected;
}

SessionList SessionDirectory::getSessionList() const
{
    return buildSessionList(collectMachineSessions());
}

std::optional<std::reference_wrapper<AgentHostMachine>> SessionDirectory::findMachine(const std::string& host) const
{
    const auto found = std::ranges::find_if(machines, [&host](const auto& machine) { return machine->getHost() == host; });

    if (found == machines.end())
        return std::nullopt;

    return std::ref(**found);
}

void SessionDirectory::watchChat(const std::string& host, const std::string& sessionUri)
{
    stopWatchingChat();
    const auto machine = findMachine(host);

    if (!machine)
        return;

    const auto row = machine->get().findSessionRow(sessionUri);

    if (!row)
        return;

    watchedHost = host;
    watchedSessionUri = sessionUri;
    machine->get().watchChat(sessionUri, row->chatUri);
    onChanged();
}

void SessionDirectory::stopWatchingChat()
{
    if (const auto machine = findMachine(watchedHost); machine && !watchedSessionUri.empty())
        machine->get().stopWatchingChat();

    watchedHost.clear();
    watchedSessionUri.clear();
}

std::optional<ListedSession> SessionDirectory::findWatchedSession() const
{
    const auto machine = findMachine(watchedHost);

    if (!machine || watchedSessionUri.empty())
        return std::nullopt;

    const auto row = machine->get().findSessionRow(watchedSessionUri);

    if (!row)
        return std::nullopt;

    auto session = ListedSession {*row, {}};

    if (auto panes = panesByHost.find(watchedHost); panes != panesByHost.end())
        session.paneId = findPaneRunningSession(*row, panes->second);

    return session;
}

std::optional<WatchedChat> SessionDirectory::getWatchedChat() const
{
    auto session = findWatchedSession();

    if (!session)
        return std::nullopt;

    const auto& machine = findMachine(watchedHost)->get();
    auto watched = WatchedChat {*session, {}, false, machine.getWatchedChatError()};
    const auto state = machine.findChatState(session->row.chatUri);

    if (state)
    {
        watched.chat = buildChat(*state, session->row.activity);
        watched.hasArrived = true;
    }

    return watched;
}
} // namespace term::claude
