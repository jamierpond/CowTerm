#include "ProcessTree.h"

#include <libproc.h>
#include <sys/proc_info.h>

#include <algorithm>
#include <array>
#include <cstdint>

namespace term
{
namespace
{
// proc_listallpids can return more ids between the sizing call and the real one.
constexpr auto spareProcessSlots = 64;

std::vector<pid_t> listAllProcessIds()
{
    const auto count = proc_listallpids(nullptr, 0);

    if (count <= 0)
        return {};

    auto ids = std::vector<pid_t>(static_cast<std::size_t>(count + spareProcessSlots));
    const auto bufferBytes = static_cast<int>(ids.size() * sizeof(pid_t));
    const auto filled = proc_listallpids(ids.data(), bufferBytes);
    ids.resize(static_cast<std::size_t>(std::max(filled, 0)));
    return ids;
}
} // namespace

std::vector<ProcessTableEntry> readProcessTable()
{
    auto table = std::vector<ProcessTableEntry> {};

    for (const auto processId: listAllProcessIds())
    {
        auto info = proc_bsdinfo {};

        if (proc_pidinfo(processId, PROC_PIDTBSDINFO, 0, &info, sizeof(info)) != sizeof(info))
            continue;

        table.push_back({processId, static_cast<long>(info.pbi_ppid), info.pbi_comm});
    }

    return table;
}

std::string findExecutablePath(long processId)
{
    auto path = std::array<char, PROC_PIDPATHINFO_MAXSIZE> {};
    const auto length = proc_pidpath(static_cast<pid_t>(processId), path.data(), static_cast<std::uint32_t>(path.size()));

    if (length <= 0)
        return {};

    return std::string {path.data(), static_cast<std::size_t>(length)};
}
} // namespace term
