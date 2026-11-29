#pragma once

#include "AgentHostMachine.h"
#include "ClaudeChat.h"
#include "SessionList.h"

#include <Multiplexer/Config.h>

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace term::claude
{
struct MachineToReach
{
    // Empty for this machine.
    std::string host;
    std::string machineName;
};

// This machine first, then every host searchDirs names, as CowTerm reaches them.
std::vector<MachineToReach> listMachinesToReach(const AppConfig& config);

// The session being read in the chat view, as it stands now.
struct WatchedChat
{
    ListedSession session;
    Chat chat;

    // The host has sent the conversation: an empty chat is really empty.
    bool hasArrived = false;

    // Why the host could not send it; empty while it is fine or on its way.
    std::string unavailableReason;
};

// Every machine's claude-agent-host together: the one session list the Mac
// and the phone show, and the conversation of the session being read. While
// refreshing is on it asks the hosts for their sessions, and the app for each
// machine's pane processes, every refreshInterval. Main-thread object.
class SessionDirectory
{
public:
    SessionDirectory(const std::vector<MachineToReach>& machines,
                     const AgentHostLinkFactory& makeLink,
                     AgentHostMachineTiming timing = {},
                     eacp::Time::MS refreshIntervalToUse = eacp::Time::MS {5000});
    ~SessionDirectory();

    void start();

    // On while the list or a chat is on screen.
    void setRefreshing(bool shouldRefresh);
    void refreshNow();

    SessionList getSessionList() const;

    // A "pane-processes" reply from the daemon of host (empty for this machine).
    void takePaneProcessReports(const std::string& host, const std::string& payload);

    void watchChat(const std::string& host, const std::string& sessionUri);
    void stopWatchingChat();
    std::optional<WatchedChat> getWatchedChat() const;

    // Asks the app to send "pane-processes" to that host's daemon.
    std::function<void(const std::string& host)> onPaneProcessesWanted = [](const std::string&) {};

    eacp::Callback onChanged = [] {};

private:
    std::optional<std::reference_wrapper<AgentHostMachine>> findMachine(const std::string& host) const;
    std::vector<MachineSessions> collectMachineSessions() const;
    std::optional<ListedSession> findWatchedSession() const;

    std::vector<std::unique_ptr<AgentHostMachine>> machines;
    std::map<std::string, std::vector<PaneProcessReport>> panesByHost;
    eacp::Time::MS refreshInterval;
    std::unique_ptr<eacp::Threads::Timer> refreshTimer;
    std::string watchedHost;
    std::string watchedSessionUri;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
};
} // namespace term::claude
