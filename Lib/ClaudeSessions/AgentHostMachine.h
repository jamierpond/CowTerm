#pragma once

#include "AgentHostLink.h"
#include "ClaudeSessionRow.h"

#include <Client.h>

#include <eacp/Core/Threads/Timer.h>
#include <eacp/Core/Utils/Common.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace term::claude
{
enum class MachineAvailability
{
    Connecting,
    Available,
    NotAvailable
};

struct AgentHostMachineTiming
{
    // How long the host has to answer initialize before the machine counts
    // as not available.
    eacp::Time::MS answerTimeout {15000};

    // How long a machine stays not available before it is tried again: soon
    // after the first failure, which is often a moment's network trouble,
    // then rarely, as a missing host stays missing.
    eacp::Time::MS firstRetryInterval {5000};
    eacp::Time::MS retryInterval {60000};
};

// One machine's claude-agent-host, reached through a link and spoken to with
// ahp::AgentHostClient: its session rows, and the conversation of the one
// session being watched, kept current by the host's actions. A host that is
// missing, unreachable or silent leaves the machine NotAvailable with a reason,
// and it is tried again after retryInterval. Main-thread object.
class AgentHostMachine
{
public:
    // host is empty for this machine; machineName is what the list calls it.
    AgentHostMachine(std::string hostToUse,
                     std::string machineNameToUse,
                     AgentHostLinkFactory makeLinkToUse,
                     AgentHostMachineTiming timingToUse = {});
    ~AgentHostMachine();

    AgentHostMachine(const AgentHostMachine&) = delete;
    AgentHostMachine& operator=(const AgentHostMachine&) = delete;

    void connect();

    // Asks the host for its sessions again; onChanged fires when they arrive.
    void refreshSessions();

    // Subscribes to a session and its chat, dropping the one watched before.
    void watchChat(const std::string& sessionUri, const std::string& chatUri);
    void stopWatchingChat();

    const std::string& getHost() const;
    const std::string& getMachineName() const;
    bool isRemote() const;
    MachineAvailability getAvailability() const;
    const std::string& getUnavailableReason() const;

    std::vector<SessionRow> listSessionRows() const;
    std::optional<SessionRow> findSessionRow(const std::string& sessionUri) const;
    std::optional<ahp::ChatState> findChatState(const std::string& chatUri) const;

    // Why the watched chat could not be subscribed to, in the host's words;
    // empty while it is fine or still on its way.
    const std::string& getWatchedChatError() const;

    // Sessions, availability or the watched chat moved.
    eacp::Callback onChanged = [] {};

private:
    void startClient();
    void handleInitialized();
    void handleSessionsListed(const ahp::ListSessionsResult& result);
    void handleNotification(std::string_view method, const Miro::JSON& params);
    void applySummaryChanges(const ahp::SessionSummaryChangedParams& changed);
    void handleLinkEnded(const AgentHostLinkEnding& ending);
    void becomeNotAvailable(const std::string& reason);
    void scheduleOnMainThread(eacp::Time::MS delay, std::unique_ptr<eacp::Threads::Timer>& timer, eacp::Callback action);
    void subscribeToWatchedChat();

    std::string host;
    std::string machineName;
    AgentHostLinkFactory makeLink;
    AgentHostMachineTiming timing;

    std::unique_ptr<AgentHostLink> link;
    int connectionCount = 0;
    int failuresInARow = 0;
    std::unique_ptr<ahp::AgentHostClient> client;
    MachineAvailability availability = MachineAvailability::Connecting;
    std::string unavailableReason;
    std::vector<ahp::SessionSummary> summaries;
    std::string watchedSessionUri;
    std::string watchedChatUri;
    std::string watchedChatError;
    std::unique_ptr<eacp::Threads::Timer> answerTimer;
    std::unique_ptr<eacp::Threads::Timer> retryTimer;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
};
} // namespace term::claude
