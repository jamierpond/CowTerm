#include "AgentHostCommands.h"

#include <Multiplexer/BridgeLink.h>

namespace term::claude
{
namespace
{
constexpr auto commandNotFoundExitCode = 127;
constexpr auto agentHostName = "claude-agent-host";
constexpr auto connectTimeout = "ConnectTimeout=10";
constexpr auto serverAliveInterval = "ServerAliveInterval=5";
constexpr auto serverAliveCountMax = "ServerAliveCountMax=3";

std::string describeUnreachableMachine(const std::string& machine, const std::string& errorOutput)
{
    const auto firstLine = errorOutput.substr(0, errorOutput.find('\n'));

    if (firstLine.empty())
        return "could not reach " + machine + " over ssh";

    return "could not reach " + machine + " over ssh: " + firstLine;
}

std::string describeMissingHost(const std::string& machine)
{
    return std::string {agentHostName} + " is not installed on " + machine;
}
} // namespace

AgentHostCommand makeLocalAgentHostCommand(const std::string& agentHostExecutable)
{
    return {agentHostExecutable, {"--stdio"}};
}

AgentHostCommand makeSshAgentHostCommand(const std::string& host)
{
    return {"ssh",
            {"-o", "BatchMode=yes", "-o", connectTimeout, "-o", serverAliveInterval, "-o", serverAliveCountMax, host,
             remoteAgentHostCommand}};
}

std::string describeLinkEnding(const std::string& machine, bool isRemote, const AgentHostLinkEnding& ending)
{
    if (ending.didNotStart && isRemote)
        return "could not run ssh to reach " + machine;

    if (ending.didNotStart || ending.exitCode == commandNotFoundExitCode)
        return describeMissingHost(machine);

    if (isRemote && ending.exitCode == sshFailedExitCode)
        return describeUnreachableMachine(machine, ending.errorOutput);

    return std::string {agentHostName} + " on " + machine + " stopped (exit code " + std::to_string(ending.exitCode)
           + ")";
}

std::string describeUnansweredHost(const std::string& machine)
{
    return std::string {agentHostName} + " on " + machine + " did not answer";
}

std::string describeRefusedHost(const std::string& machine, const std::string& message)
{
    return std::string {agentHostName} + " on " + machine + " refused CowTerm: " + message;
}
} // namespace term::claude
