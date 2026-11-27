#pragma once

#include "Multiplexer/BridgeLink.h"

#include <string>
#include <vector>

// Why the phone could not find a machine by name, from what the phone can read
// about its own network, and the words the overview and the pane screen show.
namespace term::phone
{
struct PhoneNetworkFacts
{
    // iOS reports a network path it can send on (Wi-Fi, mobile data or wired).
    bool hasUsableNetworkPath = true;

    // An interface holds an address in Tailscale's ranges: its VPN is up.
    bool hasTailscaleAddress = true;
};

struct NameFailureSituation
{
    PhoneNetworkFacts facts;

    // Every host failed because its name did not resolve; otherwise at least
    // one answers, is still connecting or failed some other way.
    bool isEveryHostFailingByName = false;

    // A host's saved address was dialled after its name failed, and did not answer.
    bool hasSavedAddressFailedToo = false;
};

enum class NameFailureCause
{
    NoNetwork,
    TailscaleOff,
    TailscaleNotTurningNamesIntoAddresses,
    TailscaleNotReachingMachines,
    OnlySomeNamesNotFound
};

// The name did not resolve, whether or not a saved address was tried after.
bool isNameFailure(BridgeFailureKind kind);

// From each unreachable host's failure kind and how many hosts there are.
NameFailureSituation findNameFailureSituation(const PhoneNetworkFacts& facts,
                                              const std::vector<BridgeFailureKind>& unreachableHostKinds,
                                              int hostCount);

NameFailureCause findNameFailureCause(const NameFailureSituation& situation);

// The overview's message, in place of the list, when no machine's name resolves.
std::string describeEveryNameFailing(const NameFailureSituation& situation);

// One unreachable machine's line on the overview, which lists machines only
// while some answer, when its name did not resolve.
std::string describeOneNameFailing(BridgeFailureKind kind, const PhoneNetworkFacts& facts);

// A connected machine's line on the overview when the phone reached it by its
// saved address.
std::string describeReachedBySavedAddress();

// The pane screen's note when the shown machine's name did not resolve.
std::string describeShownHostNameFailing(const std::string& hostLabel,
                                         BridgeFailureKind kind,
                                         const NameFailureSituation& situation);
} // namespace term::phone
