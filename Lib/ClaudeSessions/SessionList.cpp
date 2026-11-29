#include "SessionList.h"

#include "PaneMatching.h"

#include <algorithm>

namespace term::claude
{
namespace
{
std::optional<MachineNotice> makeNotice(const MachineSessions& machine)
{
    if (machine.availability == MachineAvailability::Connecting)
        return MachineNotice {machine.machine, machine.availability, "Connecting to " + machine.machine + "…"};

    if (machine.availability == MachineAvailability::NotAvailable)
        return MachineNotice {machine.machine,
                              machine.availability,
                              "Not available on " + machine.machine + ": " + machine.unavailableReason};

    return std::nullopt;
}

bool isMoreRecentlyActive(const ListedSession& first, const ListedSession& second)
{
    return first.row.lastActivityMilliseconds > second.row.lastActivityMilliseconds;
}
} // namespace

SessionList buildSessionList(const std::vector<MachineSessions>& machines)
{
    auto list = SessionList {};

    for (const auto& machine: machines)
    {
        if (auto notice = makeNotice(machine))
            list.notices.push_back(std::move(*notice));

        for (const auto& row: machine.rows)
            list.sessions.push_back({row, findPaneRunningSession(row, machine.panes)});
    }

    std::ranges::stable_sort(list.sessions, isMoreRecentlyActive);
    return list;
}
} // namespace term::claude
