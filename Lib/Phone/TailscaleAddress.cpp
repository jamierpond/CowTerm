#include "TailscaleAddress.h"

#include <algorithm>
#include <cstring>
#include <memory>

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>

namespace term::phone
{
namespace
{
constexpr auto tailscaleIpv4Network = std::uint32_t {0x64400000};
constexpr auto tailscaleIpv4PrefixMask = std::uint32_t {0xffc00000};
constexpr auto tailscaleIpv6Prefix = std::array<std::uint8_t, 6> {0xfd, 0x7a, 0x11, 0x5c, 0xa1, 0xe0};

struct InterfaceListDeleter
{
    void operator()(ifaddrs* first) const { ::freeifaddrs(first); }
};

bool isUpAndRunning(const ifaddrs& entry)
{
    const auto requiredFlags = static_cast<unsigned int>(IFF_UP | IFF_RUNNING);
    return (entry.ifa_flags & requiredFlags) == requiredFlags;
}

bool holdsTailscaleAddress(const sockaddr& address)
{
    if (address.sa_family == AF_INET)
    {
        auto ipv4 = sockaddr_in {};
        std::memcpy(&ipv4, &address, sizeof(ipv4));
        return isTailscaleIpv4Address(ntohl(ipv4.sin_addr.s_addr));
    }

    if (address.sa_family == AF_INET6)
    {
        auto ipv6 = sockaddr_in6 {};
        std::memcpy(&ipv6, &address, sizeof(ipv6));
        auto bytes = Ipv6AddressBytes {};
        std::memcpy(bytes.data(), &ipv6.sin6_addr, bytes.size());
        return isTailscaleIpv6Address(bytes);
    }

    return false;
}

bool isUpWithTailscaleAddress(const ifaddrs& entry)
{
    if (entry.ifa_addr == nullptr)
        return false;

    return isUpAndRunning(entry) && holdsTailscaleAddress(*entry.ifa_addr);
}
} // namespace

bool isTailscaleIpv4Address(std::uint32_t address)
{
    return (address & tailscaleIpv4PrefixMask) == tailscaleIpv4Network;
}

bool isTailscaleIpv6Address(const Ipv6AddressBytes& address)
{
    return std::equal(tailscaleIpv6Prefix.begin(), tailscaleIpv6Prefix.end(), address.begin());
}

bool hasInterfaceWithTailscaleAddress()
{
    ifaddrs* first = nullptr;

    if (::getifaddrs(&first) != 0)
        return false;

    const auto interfaces = std::unique_ptr<ifaddrs, InterfaceListDeleter> {first};

    for (const auto* entry = first; entry != nullptr; entry = entry->ifa_next)
    {
        if (isUpWithTailscaleAddress(*entry))
            return true;
    }

    return false;
}
} // namespace term::phone
