#include "RequiredGrantsGate.h"

#include "Multiplexer/Protocol.h"

#include <algorithm>

namespace term
{
namespace
{
constexpr auto oneSecond = eacp::Time::MS {1000};
constexpr auto secondsBetweenAsksWhileUnlocked = 10;
} // namespace

RequiredGrantsGate::RequiredGrantsGate(std::vector<Kind> requiredGrantsToUse, Links linksToUse)
    : requiredGrants(std::move(requiredGrantsToUse))
    , links(std::move(linksToUse))
{
}

void RequiredGrantsGate::start()
{
    askAgain();
    askTimer = std::make_unique<eacp::Threads::Timer>([this] { askIfDue(); }, oneSecond);
}

void RequiredGrantsGate::askIfDue()
{
    ++secondsSinceAsked;

    if (isLocked() || secondsSinceAsked >= secondsBetweenAsksWhileUnlocked)
        askAgain();
}

bool RequiredGrantsGate::isRequired(Kind kind) const
{
    return std::ranges::find(requiredGrants, kind) != requiredGrants.end();
}

bool RequiredGrantsGate::isAnsweredByDaemon(Kind kind) const
{
    if (kind != Kind::fullDiskAccess)
        return false;

    return links.getLocalDaemonProtocolVersion().value_or(0) >= protectedDataAccessProtocolVersion;
}

void RequiredGrantsGate::askAgain()
{
    secondsSinceAsked = 0;

    for (const auto kind: requiredGrants)
    {
        if (isAnsweredByDaemon(kind))
            links.sendToLocalDaemon(proto::make(protectedDataAccessVerb));
        else
            noteGrant(kind, links.isGrantedToThisProcess(kind));
    }
}

void RequiredGrantsGate::takeDaemonAnswer(const std::string& body)
{
    const auto message = proto::parse(body);

    if (message.args.empty() || !isRequired(Kind::fullDiskAccess))
        return;

    if (const auto access = parseProtectedDataAccess(message.args[0]))
        noteGrant(Kind::fullDiskAccess, *access != ProtectedDataAccess::refused);
}

void RequiredGrantsGate::noteGrant(Kind kind, bool isGranted)
{
    const auto wasMissing = missingGrants.contains(kind);

    if (isGranted == !wasMissing)
        return;

    if (isGranted)
        missingGrants.erase(kind);
    else
        missingGrants.insert(kind);

    onMissingGrantsChanged();
}
} // namespace term
