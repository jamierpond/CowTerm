#include "AgentHostMachine.h"

#include "AgentHostCommands.h"

#include <ProtocolVersions.h>

#include <eacp/Core/Threads/Async.h>

#include <algorithm>
#include <random>

namespace term::claude
{
namespace
{
constexpr auto clientName = "CowTerm";

std::string makeClientId()
{
    constexpr auto idDigits = 16;
    constexpr auto hexadecimalDigits = std::string_view {"0123456789abcdef"};
    auto generator = std::random_device {};
    auto digit = std::uniform_int_distribution<std::size_t> {0, hexadecimalDigits.size() - 1};
    auto id = std::string {"cowterm-"};

    for (auto index = 0; index < idDigits; ++index)
        id += hexadecimalDigits[digit(generator)];

    return id;
}

ahp::InitializeParams makeInitializeParams()
{
    auto params = ahp::InitializeParams {};
    params.protocolVersions = ahp::getSupportedProtocolVersions();
    params.clientId = makeClientId();
    params.clientInfo = ahp::Implementation {clientName, {}, {}};
    params.initialSubscriptions = std::vector<ahp::Uri> {std::string {ahp::ChannelUris::root}};
    return params;
}

void applyChanges(ahp::SessionSummary& summary, const ahp::SessionSummaryChanges& changes)
{
    if (changes.title)
        summary.title = *changes.title;

    if (changes.status)
        summary.status = *changes.status;

    if (changes.modifiedAt)
        summary.modifiedAt = *changes.modifiedAt;

    if (changes.metadata)
        summary.metadata = *changes.metadata;
}
} // namespace

AgentHostMachine::AgentHostMachine(std::string hostToUse,
                                   std::string machineNameToUse,
                                   AgentHostLinkFactory makeLinkToUse,
                                   AgentHostMachineTiming timingToUse)
    : host(std::move(hostToUse))
    , machineName(std::move(machineNameToUse))
    , makeLink(std::move(makeLinkToUse))
    , timing(timingToUse)
{
}

AgentHostMachine::~AgentHostMachine()
{
    *alive = false;
    answerTimer.reset();
    retryTimer.reset();
}

void AgentHostMachine::connect()
{
    retryTimer.reset();
    client.reset();
    link = makeLink(host);
    availability = MachineAvailability::Connecting;
    unavailableReason.clear();

    link->onMessage = [this](const std::string& line)
    {
        if (client != nullptr)
            client->receiveMessage(line);
    };

    const auto connection = ++connectionCount;
    link->onEnded = [this, guard = std::weak_ptr<bool> {alive}, connection](const AgentHostLinkEnding& ending)
    {
        eacp::Threads::callAsync(
            [this, guard, connection, ending]
            {
                if (!guard.expired() && connection == connectionCount)
                    handleLinkEnded(ending);
            });
    };

    link->start();
    startClient();
    onChanged();
}

void AgentHostMachine::startClient()
{
    client = std::make_unique<ahp::AgentHostClient>([this](const std::string& text) { link->send(text); });
    client->onNotification = [this](std::string_view method, const Miro::JSON& params)
    { handleNotification(method, params); };
    client->onAction = [this](const ahp::ActionEnvelope&) { onChanged(); };

    client->initialize(
        makeInitializeParams(),
        [this](const ahp::InitializeResult&) { handleInitialized(); },
        [this](const ahp::RpcError& error) { becomeNotAvailable(describeRefusedHost(machineName, error.message)); });

    scheduleOnMainThread(timing.answerTimeout,
                         answerTimer,
                         [this]
                         {
                             if (availability == MachineAvailability::Connecting)
                                 becomeNotAvailable(describeUnansweredHost(machineName));
                         });
}

void AgentHostMachine::handleInitialized()
{
    answerTimer.reset();
    failuresInARow = 0;
    availability = MachineAvailability::Available;
    refreshSessions();
    subscribeToWatchedChat();
    onChanged();
}

void AgentHostMachine::refreshSessions()
{
    if (availability != MachineAvailability::Available)
        return;

    client->listSessions(
        ahp::ListSessionsParams {},
        [this](const ahp::ListSessionsResult& result) { handleSessionsListed(result); },
        [](const ahp::RpcError&) {});
}

void AgentHostMachine::handleSessionsListed(const ahp::ListSessionsResult& result)
{
    summaries = result.items;
    onChanged();
}

void AgentHostMachine::handleNotification(std::string_view method, const Miro::JSON& params)
{
    if (method == ahp::Methods::sessionSummaryChanged)
    {
        if (auto changed = ahp::readJsonAs<ahp::SessionSummaryChangedParams>(params))
            applySummaryChanges(*changed);
    }
    else if (method == ahp::Methods::sessionAdded || method == ahp::Methods::sessionRemoved)
    {
        refreshSessions();
    }
}

void AgentHostMachine::applySummaryChanges(const ahp::SessionSummaryChangedParams& changed)
{
    const auto found = std::ranges::find(summaries, changed.session, &ahp::SessionSummary::resource);

    if (found == summaries.end())
        return;

    applyChanges(*found, changed.changes);
    onChanged();
}

void AgentHostMachine::handleLinkEnded(const AgentHostLinkEnding& ending)
{
    if (availability == MachineAvailability::NotAvailable)
        return;

    becomeNotAvailable(describeLinkEnding(machineName, isRemote(), ending));
}

void AgentHostMachine::becomeNotAvailable(const std::string& reason)
{
    answerTimer.reset();
    availability = MachineAvailability::NotAvailable;
    unavailableReason = reason;
    summaries.clear();

    // The link may be the one calling: it goes on the next turn of the loop.
    eacp::Threads::callAsync([finished = std::shared_ptr<AgentHostLink> {std::move(link)},
                              finishedClient = std::shared_ptr<ahp::AgentHostClient> {std::move(client)}] {});

    ++failuresInARow;
    const auto retryDelay = failuresInARow == 1 ? timing.firstRetryInterval : timing.retryInterval;
    scheduleOnMainThread(retryDelay, retryTimer, [this] { connect(); });
    onChanged();
}

void AgentHostMachine::scheduleOnMainThread(eacp::Time::MS delay,
                                            std::unique_ptr<eacp::Threads::Timer>& timer,
                                            eacp::Callback action)
{
    auto* timerToStop = &timer;
    timer = std::make_unique<eacp::Threads::Timer>(
        [guard = std::weak_ptr<bool> {alive}, timerToStop, action]
        {
            eacp::Threads::callAsync(
                [guard, timerToStop, action]
                {
                    if (guard.expired() || *timerToStop == nullptr)
                        return;

                    timerToStop->reset();
                    action();
                });
        },
        delay);
}

void AgentHostMachine::watchChat(const std::string& sessionUri, const std::string& chatUri)
{
    stopWatchingChat();
    watchedSessionUri = sessionUri;
    watchedChatUri = chatUri;
    subscribeToWatchedChat();
}

void AgentHostMachine::subscribeToWatchedChat()
{
    if (availability != MachineAvailability::Available || watchedChatUri.empty())
        return;

    auto changed = [this] { onChanged(); };
    auto failed = [this](const ahp::RpcError& error)
    {
        watchedChatError = error.message;
        onChanged();
    };
    client->subscribe(watchedSessionUri, changed, [](const ahp::RpcError&) {});
    client->subscribe(watchedChatUri, changed, failed);
}

void AgentHostMachine::stopWatchingChat()
{
    if (availability == MachineAvailability::Available && !watchedChatUri.empty())
    {
        client->unsubscribe(watchedSessionUri);
        client->unsubscribe(watchedChatUri);
    }

    watchedSessionUri.clear();
    watchedChatUri.clear();
    watchedChatError.clear();
}

const std::string& AgentHostMachine::getWatchedChatError() const
{
    return watchedChatError;
}

const std::string& AgentHostMachine::getHost() const
{
    return host;
}

const std::string& AgentHostMachine::getMachineName() const
{
    return machineName;
}

bool AgentHostMachine::isRemote() const
{
    return !host.empty();
}

MachineAvailability AgentHostMachine::getAvailability() const
{
    return availability;
}

const std::string& AgentHostMachine::getUnavailableReason() const
{
    return unavailableReason;
}

std::vector<SessionRow> AgentHostMachine::listSessionRows() const
{
    auto rows = std::vector<SessionRow> {};

    for (const auto& summary: summaries)
    {
        auto row = readSessionRow(summary, machineName);
        row.host = host;
        rows.push_back(std::move(row));
    }

    return rows;
}

std::optional<SessionRow> AgentHostMachine::findSessionRow(const std::string& sessionUri) const
{
    const auto found = std::ranges::find(summaries, sessionUri, &ahp::SessionSummary::resource);

    if (found == summaries.end())
        return std::nullopt;

    auto row = readSessionRow(*found, machineName);
    row.host = host;
    return row;
}

std::optional<ahp::ChatState> AgentHostMachine::findChatState(const std::string& chatUri) const
{
    if (client == nullptr)
        return std::nullopt;

    return client->getMirror().findChatState(chatUri);
}
} // namespace term::claude
