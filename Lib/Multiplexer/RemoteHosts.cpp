#include "RemoteHosts.h"

#include "HostColours.h"
#include "Protocol.h"
#include "RemoteLocation.h"
#include "UsageLog.h"

#include <eacp/Core/Utils/Strings.h>

#include <algorithm>

namespace term
{
using namespace eacp;

namespace
{
constexpr auto firstReconnectDelay = Time::MS {1000};
constexpr auto longestReconnectDelay = Time::MS {30000};
constexpr int backoffDoublingLimit = 5;

Time::MS calculateReconnectDelay(int failedAttempts)
{
    const auto doublings = std::min(failedAttempts, backoffDoublingLimit);
    const auto delay = firstReconnectDelay.count << doublings;
    return Time::MS {std::min<std::int64_t>(delay, longestReconnectDelay.count)};
}

std::map<std::string, std::unique_ptr<RemoteHost>>& getHosts()
{
    static auto hosts = std::map<std::string, std::unique_ptr<RemoteHost>> {};
    return hosts;
}
} // namespace

RemoteHost::RemoteHost(std::string hostToUse,
                       std::vector<std::string> searchPathsToUse,
                       BridgeLinkFactory makeLinkToUse)
    : host(std::move(hostToUse))
    , searchPaths(std::move(searchPathsToUse))
    , makeLink(std::move(makeLinkToUse))
    , daemon(std::make_unique<DaemonClient>(nullptr, true))
{
    daemon->onOtherMessage = [this](const std::string& verb, const std::string& body)
    { handleOtherMessage(verb, body); };

    connect();
}

RemoteHost::~RemoteHost()
{
    *alive = false;
}

void RemoteHost::connect()
{
    reconnectTimer.reset();
    status = Status::Connecting;
    reachedBySavedAddress = false;

    auto link = makeLink(host);
    link->onReachedBySavedAddress = [this] { reachedBySavedAddress = true; };
    link->onReady = [this] { handleConnected(); };
    link->onFailed = [this](const BridgeFailure& failure) { handleFailed(failure); };
    daemon->replaceLink(std::move(link));
}

void RemoteHost::reconnectNow()
{
    connect();
}

void RemoteHost::handleConnected()
{
    status = Status::Connected;
    failedAttempts = 0;
    failureReason.clear();
    const auto* dialled = reachedBySavedAddress ? "saved address" : "name";
    logUsage("remote.connected", {{"host", host}, {"dialled", dialled}});
    daemon->reattachPanes();
    requestScan();
    requestLayouts();
    onChanged();
}

void RemoteHost::handleFailed(const BridgeFailure& failure)
{
    const auto& reason = failure.reason;
    status = Status::Unreachable;
    failureReason = reason;
    failureKind = failure.kind;
    ++failedAttempts;
    logUsage("remote.unreachable", {{"host", host}, {"reason", reason}, {"attempt", failedAttempts}});
    daemon->reportLinkLost(getHostLabel(host) + ": " + reason + "; reconnecting…");
    onChanged();
    scheduleReconnect();
}

void RemoteHost::scheduleReconnect()
{
    reconnectTimer = std::make_unique<Threads::Timer>(
        [this, guard = std::weak_ptr<bool> {alive}]
        {
            if (!guard.expired())
                Threads::callAsync([this, guard]
                                   {
                                       if (!guard.expired())
                                           connect();
                                   });
        },
        calculateReconnectDelay(failedAttempts));
}

void RemoteHost::requestScan()
{
    auto payload = std::string {};

    for (const auto& path: searchPaths)
        payload += path + "\n";

    daemon->send(proto::make("scan", {}, payload));
}

void RemoteHost::requestLayouts()
{
    daemon->send(proto::make("layouts"));
}

void RemoteHost::handleOtherMessage(const std::string& verb, const std::string& body)
{
    const auto message = proto::parse(body);

    if (verb == "scan-result")
        readScanResult(message.payload);
    else if (verb == "layouts")
        readLayouts(message.payload);
    else if (verb == "nu-request" && !message.args.empty())
        onNotifyUserRequest(*this, message.args[0], message.payload);
    else if (verb == "nu-cancel" && !message.args.empty())
        onNotifyUserCancelled(*this, message.args[0]);
    else
        onUnhandledMessage(*this, verb, body);
}

void RemoteHost::sendNotifyUserReply(const std::string& requestId, const std::string& reply)
{
    daemon->send(proto::make("nu-reply", {requestId}, reply));
}

void RemoteHost::readScanResult(const std::string& payload)
{
    lastScan.clear();

    for (const auto& path: Strings::split(payload, '\n'))
    {
        if (path.empty())
            continue;

        lastScan.push_back({remote::makeRemoteProjectDir(host, path), sessionNameFor(path)});
    }

    logUsage("remote.scan", {{"host", host}, {"projects", lastScan.size()}});
    onChanged();
}

void RemoteHost::readLayouts(const std::string& payload)
{
    auto start = std::size_t {0};

    while (start < payload.size())
    {
        const auto end = std::min(payload.find('\0', start), payload.size());
        const auto entry = proto::parse(payload.substr(start, end - start));

        if (entry.verb == "layout" && !entry.args.empty())
            onLayout(*this, proto::decodeArgument(entry.args[0]), entry.payload);

        start = end + 1;
    }
}

namespace RemoteHosts
{
void configure(const AppConfig& config, const BridgeLinkFactory& makeLink)
{
    auto pathsByHost = std::map<std::string, std::vector<std::string>> {};

    for (const auto& entry: config.searchDirs)
    {
        if (const auto remote = remote::parseRemoteSearchDir(entry))
            pathsByHost[remote->host].push_back(remote->path);
    }

    for (auto& [host, paths]: pathsByHost)
        getHosts()[host] = std::make_unique<RemoteHost>(host, paths, makeLink);
}

void teardown()
{
    getHosts().clear();
}

RemoteHost* find(const std::string& host)
{
    auto& hosts = getHosts();

    if (auto found = hosts.find(host); found != hosts.end())
        return found->second.get();

    return nullptr;
}

DaemonClient* findDaemon(const std::string& host)
{
    auto* remote = find(host);
    return remote != nullptr ? &remote->getDaemon() : nullptr;
}

std::vector<RemoteHost*> all()
{
    auto result = std::vector<RemoteHost*> {};

    for (auto& [host, remote]: getHosts())
        result.push_back(remote.get());

    return result;
}
} // namespace RemoteHosts
} // namespace term
