#pragma once

#include "BridgeLink.h"
#include "Config.h"
#include "DaemonClient.h"
#include "Projects.h"

#include <eacp/Core/Threads/Timer.h>

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace term
{
// One machine in searchDirs: its link (`ct bridge` over ssh), the daemon
// client riding on it, and the last project scan. Reconnects with backoff
// while anything is configured for it; main-thread object.
class RemoteHost
{
public:
    enum class Status
    {
        Connecting,
        Connected,
        Unreachable
    };

    RemoteHost(std::string hostToUse,
               std::vector<std::string> searchPathsToUse,
               BridgeLinkFactory makeLinkToUse);
    ~RemoteHost();

    const std::string& getHost() const { return host; }
    Status getStatus() const { return status; }
    const std::string& getFailureReason() const { return failureReason; }
    BridgeFailureKind getFailureKind() const { return failureKind; }

    // The link up now dialled the machine's saved address, its name not resolving.
    bool isReachedBySavedAddress() const { return reachedBySavedAddress; }
    DaemonClient& getDaemon() { return *daemon; }

    // The projects found the last time a scan came back; empty before.
    const std::vector<ProjectDir>& getLastScan() const { return lastScan; }

    // Asks the host to list its projects again; onChanged fires when it answers.
    void requestScan();

    // Drops the link and dials again now, skipping any reconnect delay.
    void reconnectNow();

    // Asks for the sessions every Mac attached to this host has open.
    void requestLayouts();

    // Status, scan or layouts moved: repaint whatever shows them.
    eacp::Callback onChanged = [] {};

    // A session layout another Mac (or an earlier run) published.
    std::function<void(RemoteHost& host, const std::string& name, const std::string& layout)>
        onLayout = [](RemoteHost&, const std::string&, const std::string&) {};

    // `ct notify-user` or `ct show-user` ran in one of this host's panes: the
    // encoded request, and its id to answer with sendNotifyUserReply.
    // Cancelled when that ct goes away.
    std::function<void(RemoteHost& host, const std::string& requestId, const std::string& request)>
        onNotifyUserRequest = [](RemoteHost&, const std::string&, const std::string&) {};
    std::function<void(RemoteHost& host, const std::string& requestId)> onNotifyUserCancelled =
        [](RemoteHost&, const std::string&) {};

    void sendNotifyUserReply(const std::string& requestId, const std::string& reply);

    // A message from the host's daemon that RemoteHost itself does not use.
    std::function<void(RemoteHost& host, const std::string& verb, const std::string& body)>
        onUnhandledMessage = [](RemoteHost&, const std::string&, const std::string&) {};

private:
    void connect();
    void handleConnected();
    void handleFailed(const BridgeFailure& failure);
    void scheduleReconnect();
    void handleOtherMessage(const std::string& verb, const std::string& body);
    void readScanResult(const std::string& payload);
    void readLayouts(const std::string& payload);

    std::string host;
    std::vector<std::string> searchPaths;
    BridgeLinkFactory makeLink;
    std::unique_ptr<DaemonClient> daemon;
    Status status = Status::Connecting;
    std::string failureReason;
    BridgeFailureKind failureKind = BridgeFailureKind::Other;
    bool reachedBySavedAddress = false;
    std::vector<ProjectDir> lastScan;
    int failedAttempts = 0;
    std::unique_ptr<eacp::Threads::Timer> reconnectTimer;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
};

// Every remote host named in the config, made once at startup, each reached
// through a link makeLink makes.
namespace RemoteHosts
{
void configure(const AppConfig& config, const BridgeLinkFactory& makeLink);
void teardown();

RemoteHost* find(const std::string& host);
DaemonClient* findDaemon(const std::string& host);
std::vector<RemoteHost*> all();
} // namespace RemoteHosts
} // namespace term
