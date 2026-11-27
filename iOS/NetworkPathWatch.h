#pragma once

#include <functional>
#include <memory>

namespace cowterm::mobile
{
// Calls onPathChanged on the main thread whenever the phone's network path
// changes (Wi-Fi to cellular, a VPN coming up), through NWPathMonitor. eacp
// has no network-change event, so this is CowTerm's own glue.
class NetworkPathWatch
{
public:
    explicit NetworkPathWatch(std::function<void()> onPathChanged);
    ~NetworkPathWatch();

    // The last path iOS reported can send (nw_path_status_satisfied); true
    // until the first report arrives.
    bool isPathUsable() const;

    struct Monitor;

private:
    std::unique_ptr<Monitor> monitor;
    std::shared_ptr<bool> pathUsable = std::make_shared<bool>(true);
};
} // namespace cowterm::mobile
