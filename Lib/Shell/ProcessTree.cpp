#include "ProcessTree.h"

#include <algorithm>
#include <optional>

namespace term
{
namespace
{
std::optional<ProcessTableEntry> findEntry(const std::vector<ProcessTableEntry>& table, long processId)
{
    const auto found = std::ranges::find(table, processId, &ProcessTableEntry::processId);

    if (found == table.end())
        return std::nullopt;

    return *found;
}

bool isListed(const std::vector<ProcessTableEntry>& processes, long processId)
{
    return std::ranges::find(processes, processId, &ProcessTableEntry::processId) != processes.end();
}
} // namespace

std::vector<ProcessTableEntry> findProcessAndDescendants(const std::vector<ProcessTableEntry>& table,
                                                   long rootProcessId)
{
    const auto root = findEntry(table, rootProcessId);

    if (!root)
        return {};

    auto found = std::vector<ProcessTableEntry> {*root};

    for (auto index = std::size_t {0}; index < found.size(); ++index)
    {
        const auto parent = found[index].processId;

        for (const auto& entry: table)
        {
            if (entry.parentProcessId == parent && !isListed(found, entry.processId))
                found.push_back(entry);
        }
    }

    return found;
}
} // namespace term
