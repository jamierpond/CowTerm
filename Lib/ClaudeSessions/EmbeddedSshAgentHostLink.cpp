#include "EmbeddedSshAgentHostLink.h"

#include "AgentHostCommands.h"

#include <algorithm>

namespace term::claude
{
EmbeddedSshAgentHostLink::EmbeddedSshAgentHostLink(const SshDestination& destination,
                                                   const SshCredentials& credentials)
    : command(destination, credentials, remoteAgentHostCommand)
{
}

void EmbeddedSshAgentHostLink::start()
{
    command.onOutput = [this](const std::string& bytes) { receiveOutput(bytes); };
    command.onEnded = [this](int exitCode, const std::string& errorOutput) { onEnded({false, exitCode, errorOutput}); };
    command.start();
}

void EmbeddedSshAgentHostLink::send(const std::string& line)
{
    command.write(line + "\n");
}

void EmbeddedSshAgentHostLink::receiveOutput(const std::string& bytes)
{
    partialLine += bytes;

    for (auto newline = partialLine.find('\n'); newline != std::string::npos; newline = partialLine.find('\n'))
    {
        auto line = partialLine.substr(0, newline);
        partialLine.erase(0, newline + 1);

        if (!line.empty() && line.back() == '\r')
            line.pop_back();

        if (!line.empty())
            onMessage(line);
    }
}

AgentHostLinkFactory makeEmbeddedSshAgentHostLinkFactory(const std::vector<EmbeddedSshMachine>& machines,
                                                         const SshCredentials& credentials)
{
    return [machines, credentials](const std::string& host) -> std::unique_ptr<AgentHostLink>
    {
        const auto found = std::ranges::find(machines, host, &EmbeddedSshMachine::host);

        if (found == machines.end())
            return std::make_unique<EmbeddedSshAgentHostLink>(SshDestination {}, credentials);

        return std::make_unique<EmbeddedSshAgentHostLink>(found->destination, credentials);
    };
}
} // namespace term::claude
