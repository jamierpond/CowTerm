#pragma once

#include "Multiplexer/ProtectedDataAccess.h"

#include <PermissionsPanel/Permissions.h>

#include <eacp/Core/Threads/Timer.h>

#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace term
{
// Keeps asking whether CowTerm holds every grant it cannot work without, and
// says when the set of missing ones changes. Full Disk Access is answered by
// the daemon, since macOS judges the shells by it; a daemon too old to answer,
// or none, leaves it to this process, which macOS judges as the same app.
class RequiredGrantsGate
{
public:
    using Kind = pond::permissions::Kind;

    struct Links
    {
        // From the local daemon's hello; empty with no daemon or before it answers.
        std::function<std::optional<int>()> getLocalDaemonProtocolVersion;
        std::function<void(const std::string& message)> sendToLocalDaemon;
        std::function<bool(Kind kind)> isGrantedToThisProcess;
    };

    RequiredGrantsGate(std::vector<Kind> requiredGrantsToUse, Links linksToUse);

    // Asks now, then every ten seconds, and every second while locked so a
    // grant unlocks CowTerm within a second.
    void start();

    void askAgain();

    // The local daemon's protectedDataAccessVerb message.
    void takeDaemonAnswer(const std::string& body);

    bool isLocked() const { return !missingGrants.empty(); }
    const std::set<Kind>& getMissingGrants() const { return missingGrants; }

    eacp::Callback onMissingGrantsChanged = [] {};

private:
    bool isRequired(Kind kind) const;
    bool isAnsweredByDaemon(Kind kind) const;
    void noteGrant(Kind kind, bool isGranted);
    void askIfDue();

    std::vector<Kind> requiredGrants;
    Links links;
    std::set<Kind> missingGrants;
    int secondsSinceAsked = 0;
    std::unique_ptr<eacp::Threads::Timer> askTimer;
};
} // namespace term
