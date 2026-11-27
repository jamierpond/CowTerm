#pragma once

#include <array>
#include <cstdint>

// Whether Tailscale's VPN is up on this device: an interface holds an address
// from the ranges Tailscale hands out.
namespace term::phone
{
using Ipv6AddressBytes = std::array<std::uint8_t, 16>;

// 100.64.0.0/10; the address in host byte order.
bool isTailscaleIpv4Address(std::uint32_t address);

// fd7a:115c:a1e0::/48.
bool isTailscaleIpv6Address(const Ipv6AddressBytes& address);

// Reads the device's interfaces (getifaddrs): one that is up and running holds
// a Tailscale address.
bool hasInterfaceWithTailscaleAddress();
} // namespace term::phone
