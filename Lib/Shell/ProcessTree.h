#pragma once

#include <string>
#include <vector>

namespace term
{
// One process on this machine and its parent, from the platform's process table.
struct ProcessTableEntry
{
    long processId = 0;
    long parentProcessId = 0;
    std::string name;
};

std::vector<ProcessTableEntry> readProcessTable();

// The file a running process was started from; empty when it cannot be read.
std::string findExecutablePath(long processId);

// The root and every process descended from it in table, root first. Empty
// when the root is not in the table.
std::vector<ProcessTableEntry> findProcessAndDescendants(const std::vector<ProcessTableEntry>& table,
                                                         long rootProcessId);
} // namespace term
