#include "ProcessTree.h"

#include <eacp/Core/Utils/Strings.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>

namespace term
{
namespace
{
bool isProcessDirectoryName(const std::string& name)
{
    return !name.empty() && std::ranges::all_of(name, [](char c) { return c >= '0' && c <= '9'; });
}

// procfs files report a size of zero, so they are read as a stream, not by size.
std::string readStatLine(const std::string& path)
{
    auto file = std::ifstream {path};
    auto line = std::string {};
    std::getline(file, line);
    return line;
}

bool isNameBetween(std::size_t nameStart, std::size_t nameEnd)
{
    return nameStart != std::string::npos && nameEnd != std::string::npos && nameEnd > nameStart;
}

// /proc/<pid>/stat is "pid (name) state ppid ...", and the name may hold
// spaces and brackets, so it runs to the last ')'.
std::optional<ProcessTableEntry> parseProcessStatLine(const std::string& line)
{
    const auto nameStart = line.find('(');
    const auto nameEnd = line.rfind(')');

    if (!isNameBetween(nameStart, nameEnd))
        return std::nullopt;

    const auto fields = eacp::Strings::split(line.substr(nameEnd + 1), ' ');
    constexpr auto parentFieldIndex = 2;

    if (fields.size() <= parentFieldIndex)
        return std::nullopt;

    auto entry = ProcessTableEntry {};
    entry.processId = eacp::Strings::parseIntOr(eacp::Strings::trim(line.substr(0, nameStart)));
    entry.name = line.substr(nameStart + 1, nameEnd - nameStart - 1);
    entry.parentProcessId = eacp::Strings::parseIntOr(fields[parentFieldIndex]);
    return entry;
}
} // namespace

std::vector<ProcessTableEntry> readProcessTable()
{
    auto table = std::vector<ProcessTableEntry> {};
    auto error = std::error_code {};

    for (const auto& directory: std::filesystem::directory_iterator("/proc", error))
    {
        const auto name = directory.path().filename().string();

        if (!isProcessDirectoryName(name))
            continue;

        const auto stat = readStatLine(directory.path().string() + "/stat");

        if (auto entry = parseProcessStatLine(stat))
            table.push_back(std::move(*entry));
    }

    return table;
}

std::string findExecutablePath(long processId)
{
    auto error = std::error_code {};
    const auto path = std::filesystem::read_symlink("/proc/" + std::to_string(processId) + "/exe", error);
    return error ? std::string {} : path.string();
}
} // namespace term
