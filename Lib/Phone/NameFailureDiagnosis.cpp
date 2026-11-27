#include "NameFailureDiagnosis.h"

#include <algorithm>
#include <initializer_list>

namespace term::phone
{
namespace
{
constexpr auto pairAgainSentence = "Pairing again updates a changed address.";

struct CauseWords
{
    NameFailureCause cause;

    // After the sentence saying which name was not found; empty adds nothing.
    const char* explanation;

    // Ends a machine's line on the overview.
    const char* shortExplanation;
};

constexpr CauseWords causeWords[] = {
    {NameFailureCause::NoNetwork,
     "This phone is not connected to any network. Connect it to Wi-Fi or mobile data.",
     "; no network."},
    {NameFailureCause::TailscaleOff,
     "Tailscale is off on this phone. Open Tailscale and switch it on.",
     "; Tailscale is off."},
    {NameFailureCause::TailscaleNotTurningNamesIntoAddresses,
     "Tailscale is on, but it is not turning machine names into addresses. Switching Tailscale off and on "
     "again usually fixes this.",
     "."},
    {NameFailureCause::TailscaleNotReachingMachines,
     "Tailscale is on, but it is not reaching your machines. Switching Tailscale off and on again usually "
     "fixes this. Pairing again updates a changed address.",
     "."},
    {NameFailureCause::OnlySomeNamesNotFound, "", "."},
};

const CauseWords& findCauseWords(NameFailureCause cause)
{
    const auto* found = std::ranges::find(causeWords, cause, &CauseWords::cause);
    return *found;
}

bool isSavedAddressFailure(BridgeFailureKind kind)
{
    return kind == BridgeFailureKind::NameNotFoundAndSavedAddressFailed;
}

// The non-empty ones, a space between each.
std::string joinSentences(std::initializer_list<std::string> sentences)
{
    auto joined = std::string {};

    for (const auto& sentence: sentences)
    {
        if (sentence.empty())
            continue;

        if (!joined.empty())
            joined += " ";

        joined += sentence;
    }

    return joined;
}

// Said after the saved address failed too, when the cause itself says nothing more.
std::string findPairAgainAdvice(BridgeFailureKind kind, NameFailureCause cause)
{
    if (isSavedAddressFailure(kind) && cause == NameFailureCause::OnlySomeNamesNotFound)
        return pairAgainSentence;

    return {};
}
} // namespace

bool isNameFailure(BridgeFailureKind kind)
{
    return kind == BridgeFailureKind::NameNotFound || isSavedAddressFailure(kind);
}

NameFailureSituation findNameFailureSituation(const PhoneNetworkFacts& facts,
                                              const std::vector<BridgeFailureKind>& unreachableHostKinds,
                                              int hostCount)
{
    const auto failingCount = static_cast<int>(unreachableHostKinds.size());
    const auto isEveryHostUnreachable = hostCount > 0 && failingCount >= hostCount;
    auto situation = NameFailureSituation {};
    situation.facts = facts;
    situation.isEveryHostFailingByName = isEveryHostUnreachable && std::ranges::all_of(unreachableHostKinds, isNameFailure);
    situation.hasSavedAddressFailedToo = std::ranges::any_of(unreachableHostKinds, isSavedAddressFailure);
    return situation;
}

NameFailureCause findNameFailureCause(const NameFailureSituation& situation)
{
    if (!situation.facts.hasUsableNetworkPath)
        return NameFailureCause::NoNetwork;

    if (!situation.facts.hasTailscaleAddress)
        return NameFailureCause::TailscaleOff;

    if (!situation.isEveryHostFailingByName)
        return NameFailureCause::OnlySomeNamesNotFound;

    if (situation.hasSavedAddressFailedToo)
        return NameFailureCause::TailscaleNotReachingMachines;

    return NameFailureCause::TailscaleNotTurningNamesIntoAddresses;
}

std::string describeEveryNameFailing(const NameFailureSituation& situation)
{
    const auto& words = findCauseWords(findNameFailureCause(situation));
    auto opening = std::string {"None of your machines could be found by name."};

    if (situation.hasSavedAddressFailedToo)
        opening = "None of your machines could be found by name or at their saved addresses.";

    return opening + "\n" + words.explanation;
}

std::string describeOneNameFailing(BridgeFailureKind kind, const PhoneNetworkFacts& facts)
{
    auto situation = NameFailureSituation {};
    situation.facts = facts;
    const auto cause = findNameFailureCause(situation);
    const auto& words = findCauseWords(cause);

    if (!isSavedAddressFailure(kind))
        return std::string {"Its name was not found"} + words.shortExplanation;

    const auto opening = std::string {"Not found by name or at its saved address"} + words.shortExplanation;
    return joinSentences({opening, findPairAgainAdvice(kind, cause)});
}

std::string describeReachedBySavedAddress()
{
    return "Found by its saved address; Tailscale's name lookup is not answering.";
}

std::string describeShownHostNameFailing(const std::string& hostLabel,
                                         BridgeFailureKind kind,
                                         const NameFailureSituation& situation)
{
    const auto cause = findNameFailureCause(situation);
    auto opening = hostLabel + " could not be found by name.";

    if (isSavedAddressFailure(kind))
        opening = hostLabel + " could not be found by name or at its saved address.";

    return joinSentences({opening, findCauseWords(cause).explanation, findPairAgainAdvice(kind, cause)});
}
} // namespace term::phone
