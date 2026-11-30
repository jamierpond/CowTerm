#include "ProtectedDataGate.h"

#include "Multiplexer/Protocol.h"

namespace term
{
namespace
{
constexpr auto oneSecond = eacp::Time::MS {1000};
constexpr auto secondsBetweenAsksWhileUnlocked = 10;

bool doesDaemonAnswer(const std::optional<int>& protocolVersion)
{
    return protocolVersion.value_or(0) >= protectedDataAccessProtocolVersion;
}
} // namespace

ProtectedDataGate::ProtectedDataGate(Links linksToUse)
    : links(std::move(linksToUse))
{
}

void ProtectedDataGate::start()
{
    askAgain();
    askTimer = std::make_unique<eacp::Threads::Timer>([this] { askIfDue(); }, oneSecond);
}

void ProtectedDataGate::askIfDue()
{
    ++secondsSinceAsked;

    if (locked || secondsSinceAsked >= secondsBetweenAsksWhileUnlocked)
        askAgain();
}

void ProtectedDataGate::askAgain()
{
    secondsSinceAsked = 0;

    if (doesDaemonAnswer(links.getLocalDaemonProtocolVersion()))
    {
        links.sendToLocalDaemon(proto::make(protectedDataAccessVerb));
        return;
    }

    takeAccess(links.checkThisProcess());
}

void ProtectedDataGate::takeDaemonAnswer(const std::string& body)
{
    const auto message = proto::parse(body);

    if (message.args.empty())
        return;

    if (const auto access = parseProtectedDataAccess(message.args[0]))
        takeAccess(*access);
}

void ProtectedDataGate::takeAccess(ProtectedDataAccess access)
{
    const auto shouldLock = access == ProtectedDataAccess::refused;

    if (shouldLock == locked)
        return;

    locked = shouldLock;
    onLockChanged(locked);
}
} // namespace term
