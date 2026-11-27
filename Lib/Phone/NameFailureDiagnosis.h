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

enum class NameFailureCause
{
    NoNetwork,
    TailscaleOff,
    TailscaleNotTurningNamesIntoAddresses,
    OnlySomeNamesNotFound
};

struct NameFailureSituation
{
    PhoneNetworkFacts facts;

    // Every host failed because its name did not resolve; otherwise at least
    // one answers, is still connecting or failed some other way.
    bool isEveryHostFailingByName = false;
};

NameFailureCause findNameFailureCause(const NameFailureSituation& situation);

// True when there are hosts and every one of them failed because its name
// did not resolve.
bool isEveryHostFailingByName(const std::vector<BridgeFailureKind>& failureKinds, int hostCount);

// The overview's message, in place of the list, when no machine's name resolves.
std::string describeEveryNameFailing(const PhoneNetworkFacts& facts);

// One unreachable machine's line on the overview, which lists machines only
// while some answer, when its name did not resolve.
std::string describeOneNameFailing(const PhoneNetworkFacts& facts);

// The pane screen's note when the shown machine's name did not resolve.
std::string describeShownHostNameFailing(const std::string& hostLabel, const NameFailureSituation& situation);
} // namespace term::phone
