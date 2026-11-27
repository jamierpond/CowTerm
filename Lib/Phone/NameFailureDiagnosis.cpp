#include "NameFailureDiagnosis.h"

#include <algorithm>

namespace term::phone
{
namespace
{
struct CauseWords
{
    NameFailureCause cause;

    // After the sentence saying which name was not found; empty adds nothing.
    const char* explanation;

    // Appended to a machine's line on the overview.
    const char* shortExplanation;
};

constexpr CauseWords causeWords[] = {
    {NameFailureCause::NoNetwork,
     "This phone is not connected to any network. Connect it to Wi-Fi or mobile data.",
     "; no network"},
    {NameFailureCause::TailscaleOff, "Tailscale is off on this phone. Open Tailscale and switch it on.", "; Tailscale is off"},
    {NameFailureCause::TailscaleNotTurningNamesIntoAddresses,
     "Tailscale is on, but it is not turning machine names into addresses. Switching Tailscale off and on "
     "again usually fixes this.",
     ""},
    {NameFailureCause::OnlySomeNamesNotFound, "", ""},
};

const CauseWords& findCauseWords(NameFailureCause cause)
{
    const auto* found = std::ranges::find(causeWords, cause, &CauseWords::cause);
    return *found;
}
} // namespace

NameFailureCause findNameFailureCause(const NameFailureSituation& situation)
{
    if (!situation.facts.hasUsableNetworkPath)
        return NameFailureCause::NoNetwork;

    if (!situation.facts.hasTailscaleAddress)
        return NameFailureCause::TailscaleOff;

    if (situation.isEveryHostFailingByName)
        return NameFailureCause::TailscaleNotTurningNamesIntoAddresses;

    return NameFailureCause::OnlySomeNamesNotFound;
}

bool isEveryHostFailingByName(const std::vector<BridgeFailureKind>& failureKinds, int hostCount)
{
    const auto failingCount = static_cast<int>(failureKinds.size());

    if (hostCount == 0 || failingCount < hostCount)
        return false;

    return std::ranges::all_of(failureKinds,
                               [](BridgeFailureKind kind) { return kind == BridgeFailureKind::NameNotFound; });
}

std::string describeEveryNameFailing(const PhoneNetworkFacts& facts)
{
    const auto& words = findCauseWords(findNameFailureCause({facts, true}));
    return std::string {"None of your machines could be found by name.\n"} + words.explanation;
}

std::string describeOneNameFailing(const PhoneNetworkFacts& facts)
{
    const auto& words = findCauseWords(findNameFailureCause({facts, false}));
    return std::string {"Its name was not found"} + words.shortExplanation + ".";
}

std::string describeShownHostNameFailing(const std::string& hostLabel, const NameFailureSituation& situation)
{
    const auto explanation = std::string {findCauseWords(findNameFailureCause(situation)).explanation};
    auto text = hostLabel + " could not be found by name.";

    if (!explanation.empty())
        text += " " + explanation;

    return text;
}
} // namespace term::phone
