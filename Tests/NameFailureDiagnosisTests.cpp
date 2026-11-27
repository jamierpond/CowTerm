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
constexpr auto everyNameFailing = true;
constexpr auto someNamesFailing = false;
constexpr auto twoHosts = 2;

const auto noNetwork = PhoneNetworkFacts {.hasUsableNetworkPath = false, .hasTailscaleAddress = false};
const auto noNetworkButTailscaleAddress = PhoneNetworkFacts {.hasUsableNetworkPath = false, .hasTailscaleAddress = true};
const auto tailscaleOff = PhoneNetworkFacts {.hasUsableNetworkPath = true, .hasTailscaleAddress = false};
const auto tailscaleOn = PhoneNetworkFacts {.hasUsableNetworkPath = true, .hasTailscaleAddress = true};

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
    check(findNameFailureCause({noNetwork, everyNameFailing}) == NameFailureCause::NoNetwork);
    check(findNameFailureCause({noNetwork, someNamesFailing}) == NameFailureCause::NoNetwork);
    check(findNameFailureCause({noNetworkButTailscaleAddress, everyNameFailing}) == NameFailureCause::NoNetwork,
          "a Tailscale address without a network path is still no network");
};

auto noTailscaleAddressMeansTailscaleIsOff = test("NameFailureDiagnosis/noTailscaleAddressMeansTailscaleIsOff") = []
{
    check(findNameFailureCause({tailscaleOff, everyNameFailing}) == NameFailureCause::TailscaleOff);
    check(findNameFailureCause({tailscaleOff, someNamesFailing}) == NameFailureCause::TailscaleOff);
};

auto tailscaleOnWithEveryNameFailingIsItsNameLookup = test("NameFailureDiagnosis/tailscaleOnWithEveryNameFailingIsItsNameLookup") = []
{
    check(findNameFailureCause({tailscaleOn, everyNameFailing}) == NameFailureCause::TailscaleNotTurningNamesIntoAddresses);
    check(findNameFailureCause({tailscaleOn, someNamesFailing}) == NameFailureCause::OnlySomeNamesNotFound);
};

auto everyHostFailingByNameNeedsEveryHost = test("NameFailureDiagnosis/everyHostFailingByNameNeedsEveryHost") = []
{
    constexpr auto name = BridgeFailureKind::NameNotFound;
    constexpr auto other = BridgeFailureKind::Other;

    check(isEveryHostFailingByName({name, name}, twoHosts));
    check(!isEveryHostFailingByName({name}, twoHosts), "one host still answers or is connecting");
    check(!isEveryHostFailingByName({name, other}, twoHosts), "one host failed some other way");
    check(!isEveryHostFailingByName({}, 0), "no hosts set up is not a name failure");
};

auto everyNameFailingSaysWhatWasFound = test("NameFailureDiagnosis/everyNameFailingSaysWhatWasFound") = []
{
    const auto opening = std::string {"None of your machines could be found by name.\n"};

    check(describeEveryNameFailing(noNetwork)
          == opening + "This phone is not connected to any network. Connect it to Wi-Fi or mobile data.");
    check(describeEveryNameFailing(tailscaleOff)
          == opening + "Tailscale is off on this phone. Open Tailscale and switch it on.");
    check(describeEveryNameFailing(tailscaleOn)
          == opening
                 + "Tailscale is on, but it is not turning machine names into addresses. Switching Tailscale off "
                   "and on again usually fixes this.");
};

auto oneNameFailingIsShort = test("NameFailureDiagnosis/oneNameFailingIsShort") = []
{
    check(describeOneNameFailing(tailscaleOn) == "Its name was not found.");
    check(describeOneNameFailing(tailscaleOff) == "Its name was not found; Tailscale is off.");
    check(describeOneNameFailing(noNetwork) == "Its name was not found; no network.");
};

auto shownHostNoteNamesTheHost = test("NameFailureDiagnosis/shownHostNoteNamesTheHost") = []
{
    check(describeShownHostNameFailing("tamby", {tailscaleOn, someNamesFailing}) == "tamby could not be found by name.");
    check(describeShownHostNameFailing("tamby", {tailscaleOff, someNamesFailing})
          == "tamby could not be found by name. Tailscale is off on this phone. Open Tailscale and switch it on.");
    check(contains(describeShownHostNameFailing("tamby", {tailscaleOn, everyNameFailing}),
                   "not turning machine names into addresses"));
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
