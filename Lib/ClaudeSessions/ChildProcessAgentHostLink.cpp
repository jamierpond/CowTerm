#include "ChildProcessAgentHostLink.h"

#include <LineTransports.h>

#include <Multiplexer/TextLayout.h>

#include <filesystem>


namespace term::claude
{
ChildProcessAgentHostLink::ChildProcessAgentHostLink(AgentHostCommand commandToRun)
    : command(std::move(commandToRun))
{
}

ChildProcessAgentHostLink::~ChildProcessAgentHostLink() = default;

void ChildProcessAgentHostLink::start()
{
    if (command.executable.empty())
        return onEnded({true, 0, {}});

    connection = std::make_unique<ahp::ChildProcessConnection>(
        ahp::ChildProcessConnectionOptions {command.executable, command.arguments});
    connection->onMessage = [this](const std::string& line) { onMessage(line); };
    connection->onExit = [this](int exitCode) { onEnded({false, exitCode, {}}); };

    if (!connection->start())
        onEnded({true, 0, {}});
}

void ChildProcessAgentHostLink::send(const std::string& line)
{
    if (connection != nullptr)
        connection->send(line);
}

namespace
{
constexpr auto agentHostFileName = "claude-agent-host";
constexpr auto searchPathSeparator = ':';

bool isExecutableFile(const std::filesystem::path& path)
{
    auto error = std::error_code {};
    const auto status = std::filesystem::status(path, error);
    const auto executableBits = std::filesystem::perms::owner_exec | std::filesystem::perms::group_exec
                                | std::filesystem::perms::others_exec;
    return !error && std::filesystem::is_regular_file(status)
           && (status.permissions() & executableBits) != std::filesystem::perms::none;
}

std::vector<std::filesystem::path> listAgentHostCandidates(const std::string& homeDirectory,
                                                           const std::string& searchPath)
{
    auto candidates = std::vector<std::filesystem::path> {};

    if (!homeDirectory.empty())
        candidates.push_back(std::filesystem::path {homeDirectory} / ".local" / "bin" / agentHostFileName);

    for (const auto& directory: splitAtSeparator(searchPath, searchPathSeparator))
    {
        if (!directory.empty())
            candidates.push_back(std::filesystem::path {directory} / agentHostFileName);
    }

    return candidates;
}
} // namespace

std::string findLocalAgentHostExecutable(const std::string& homeDirectory, const std::string& searchPath)
{
    for (const auto& candidate: listAgentHostCandidates(homeDirectory, searchPath))
    {
        if (isExecutableFile(candidate))
            return candidate.string();
    }

    return {};
}

AgentHostLinkFactory makeChildProcessAgentHostLinkFactory(const std::string& localAgentHostExecutable)
{
    return [localAgentHostExecutable](const std::string& host) -> std::unique_ptr<AgentHostLink>
    {
        if (host.empty())
            return std::make_unique<ChildProcessAgentHostLink>(makeLocalAgentHostCommand(localAgentHostExecutable));

        return std::make_unique<ChildProcessAgentHostLink>(makeSshAgentHostCommand(host));
    };
}
} // namespace term::claude
