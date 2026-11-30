#pragma once

#include "Multiplexer/ProtectedDataAccess.h"

#include <eacp/Core/Threads/Timer.h>

#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace term
{
// Keeps asking whether this Mac's shells may read files behind Full Disk
// Access, and says when CowTerm must lock its panes or may unlock them.
// The daemon answers for the shells it holds; a daemon too old to answer, or
// none, leaves the question to this process, which macOS judges as the same app.
class ProtectedDataGate
{
public:
    struct Links
    {
        // From the local daemon's hello; empty with no daemon or before it answers.
        std::function<std::optional<int>()> getLocalDaemonProtocolVersion;
        std::function<void(const std::string& message)> sendToLocalDaemon;
        std::function<ProtectedDataAccess()> checkThisProcess;
    };

    explicit ProtectedDataGate(Links linksToUse);

    // Asks now, then every ten seconds, and every second while locked so a
    // grant unlocks CowTerm within a second.
    void start();

    void askAgain();

    // The local daemon's protectedDataAccessVerb message.
    void takeDaemonAnswer(const std::string& body);

    bool isLocked() const { return locked; }

    std::function<void(bool isLocked)> onLockChanged = [](bool) {};

private:
    void takeAccess(ProtectedDataAccess access);
    void askIfDue();

    Links links;
    bool locked = false;
    int secondsSinceAsked = 0;
    std::unique_ptr<eacp::Threads::Timer> askTimer;
};
} // namespace term
