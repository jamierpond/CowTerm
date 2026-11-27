#include "Phone/NameFailureDiagnosis.h"
#include "Phone/TailscaleAddress.h"

#include <NanoTest/NanoTest.h>

#include <arpa/inet.h>
#include <cstring>

// Why the phone could not find machines by name, from the network facts it
// can read, and the words chosen for each case.

using namespace nano;
using namespace term;
using namespace term::phone;

namespace
{
constexpr auto twoHosts = 2;
constexpr auto name = BridgeFailureKind::NameNotFound;
constexpr auto nameAndSaved = BridgeFailureKind::NameNotFoundAndSavedAddressFailed;
constexpr auto other = BridgeFailureKind::Other;
const auto everyNameFailing = std::vector {name, name};
const auto everyNameAndSavedAddressFailing = std::vector {name, nameAndSaved};
const auto oneNameFailing = std::vector {name};

const auto noNetwork = PhoneNetworkFacts {.hasUsableNetworkPath = false, .hasTailscaleAddress = false};
const auto noNetworkButTailscaleAddress = PhoneNetworkFacts {.hasUsableNetworkPath = false, .hasTailscaleAddress = true};
const auto tailscaleOff = PhoneNetworkFacts {.hasUsableNetworkPath = true, .hasTailscaleAddress = false};
const auto tailscaleOn = PhoneNetworkFacts {.hasUsableNetworkPath = true, .hasTailscaleAddress = true};

NameFailureCause findCause(const PhoneNetworkFacts& facts, const std::vector<BridgeFailureKind>& kinds)
{
    return findNameFailureCause(findNameFailureSituation(facts, kinds, twoHosts));
}

std::string describeShownTamby(BridgeFailureKind kind,
                               const PhoneNetworkFacts& facts,
                               const std::vector<BridgeFailureKind>& kinds)
{
    return describeShownHostNameFailing("tamby", kind, findNameFailureSituation(facts, kinds, twoHosts));
}

bool contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

bool isTailscaleIpv4Text(const std::string& text)
{
    auto address = in_addr {};
    ::inet_pton(AF_INET, text.c_str(), &address);
    return isTailscaleIpv4Address(ntohl(address.s_addr));
}

bool isTailscaleIpv6Text(const std::string& text)
{
    auto address = in6_addr {};
    ::inet_pton(AF_INET6, text.c_str(), &address);
    auto bytes = Ipv6AddressBytes {};
    std::memcpy(bytes.data(), &address, bytes.size());
    return isTailscaleIpv6Address(bytes);
}
} // namespace

auto noNetworkComesFirst = test("NameFailureDiagnosis/noNetworkComesFirst") = []
{
    check(findCause(noNetwork, everyNameFailing) == NameFailureCause::NoNetwork);
    check(findCause(noNetwork, oneNameFailing) == NameFailureCause::NoNetwork);
    check(findCause(noNetworkButTailscaleAddress, everyNameFailing) == NameFailureCause::NoNetwork,
          "a Tailscale address without a network path is still no network");
};

auto noTailscaleAddressMeansTailscaleIsOff = test("NameFailureDiagnosis/noTailscaleAddressMeansTailscaleIsOff") = []
{
    check(findCause(tailscaleOff, everyNameFailing) == NameFailureCause::TailscaleOff);
    check(findCause(tailscaleOff, oneNameFailing) == NameFailureCause::TailscaleOff);
    check(findCause(tailscaleOff, everyNameAndSavedAddressFailing) == NameFailureCause::TailscaleOff);
};

auto tailscaleOnWithEveryNameFailingIsItsNameLookup = test("NameFailureDiagnosis/tailscaleOnWithEveryNameFailingIsItsNameLookup") = []
{
    check(findCause(tailscaleOn, everyNameFailing) == NameFailureCause::TailscaleNotTurningNamesIntoAddresses);
    check(findCause(tailscaleOn, oneNameFailing) == NameFailureCause::OnlySomeNamesNotFound);
};

auto savedAddressesFailingTooMeansTailscaleIsNotReachingThem = test("NameFailureDiagnosis/savedAddressesFailingTooMeansTailscaleIsNotReachingThem") = []
{
    check(findCause(tailscaleOn, everyNameAndSavedAddressFailing) == NameFailureCause::TailscaleNotReachingMachines,
          "the saved addresses were tried before blaming the name lookup");
};

auto everyHostFailingByNameNeedsEveryHost = test("NameFailureDiagnosis/everyHostFailingByNameNeedsEveryHost") = []
{
    const auto isEveryHostFailing = [](const std::vector<BridgeFailureKind>& kinds, int hostCount)
    { return findNameFailureSituation(tailscaleOn, kinds, hostCount).isEveryHostFailingByName; };

    check(isEveryHostFailing({name, name}, twoHosts));
    check(isEveryHostFailing({name, nameAndSaved}, twoHosts), "a saved address failing too is still a name failure");
    check(!isEveryHostFailing({name}, twoHosts), "one host still answers or is connecting");
    check(!isEveryHostFailing({name, other}, twoHosts), "one host failed some other way");
    check(!isEveryHostFailing({}, 0), "no hosts set up is not a name failure");
};

auto everyNameFailingSaysWhatWasFound = test("NameFailureDiagnosis/everyNameFailingSaysWhatWasFound") = []
{
    const auto opening = std::string {"None of your machines could be found by name.\n"};
    const auto describe = [](const PhoneNetworkFacts& facts, const std::vector<BridgeFailureKind>& kinds)
    { return describeEveryNameFailing(findNameFailureSituation(facts, kinds, twoHosts)); };

    check(describe(noNetwork, everyNameFailing)
          == opening + "This phone is not connected to any network. Connect it to Wi-Fi or mobile data.");
    check(describe(tailscaleOff, everyNameFailing)
          == opening + "Tailscale is off on this phone. Open Tailscale and switch it on.");
    check(describe(tailscaleOn, everyNameFailing)
          == opening
                 + "Tailscale is on, but it is not turning machine names into addresses. Switching Tailscale off "
                   "and on again usually fixes this.");
    check(describe(tailscaleOn, everyNameAndSavedAddressFailing)
          == "None of your machines could be found by name or at their saved addresses.\nTailscale is on, but it "
             "is not reaching your machines. Switching Tailscale off and on again usually fixes this. Pairing "
             "again updates a changed address.");
};

auto oneNameFailingIsShort = test("NameFailureDiagnosis/oneNameFailingIsShort") = []
{
    check(describeOneNameFailing(name, tailscaleOn) == "Its name was not found.");
    check(describeOneNameFailing(name, tailscaleOff) == "Its name was not found; Tailscale is off.");
    check(describeOneNameFailing(name, noNetwork) == "Its name was not found; no network.");
    check(describeOneNameFailing(nameAndSaved, tailscaleOn)
          == "Not found by name or at its saved address. Pairing again updates a changed address.");
    check(describeOneNameFailing(nameAndSaved, tailscaleOff)
          == "Not found by name or at its saved address; Tailscale is off.");
};

auto shownHostNoteNamesTheHost = test("NameFailureDiagnosis/shownHostNoteNamesTheHost") = []
{
    check(describeShownTamby(name, tailscaleOn, oneNameFailing) == "tamby could not be found by name.");
    check(describeShownTamby(name, tailscaleOff, oneNameFailing)
          == "tamby could not be found by name. Tailscale is off on this phone. Open Tailscale and switch it on.");
    check(contains(describeShownTamby(name, tailscaleOn, everyNameFailing), "not turning machine names into addresses"));
    check(describeShownTamby(nameAndSaved, tailscaleOn, {nameAndSaved})
          == "tamby could not be found by name or at its saved address. Pairing again updates a changed address.");
};

auto tailscaleIpv4RangeIsOneHundredSixtyFourSlashTen = test("TailscaleAddress/ipv4RangeIs100_64Slash10") = []
{
    check(isTailscaleIpv4Text("100.64.0.1"));
    check(isTailscaleIpv4Text("100.101.7.9"));
    check(isTailscaleIpv4Text("100.127.255.254"));
    check(!isTailscaleIpv4Text("100.63.255.255"));
    check(!isTailscaleIpv4Text("100.128.0.1"));
    check(!isTailscaleIpv4Text("192.168.1.20"));
};

auto tailscaleIpv6RangeIsItsPrefix = test("TailscaleAddress/ipv6RangeIsFd7a115cA1e0Slash48") = []
{
    check(isTailscaleIpv6Text("fd7a:115c:a1e0::1"));
    check(isTailscaleIpv6Text("fd7a:115c:a1e0:ab12:4843:cd96:6258:b240"));
    check(!isTailscaleIpv6Text("fd7a:115c:a1e1::1"));
    check(!isTailscaleIpv6Text("fe80::1"));
};
