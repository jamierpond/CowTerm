#include "ChildProcessAgentHostLink.h"

#include <LineTransports.h>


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
        return onEnded({true, 0});

    connection = std::make_unique<ahp::ChildProcessConnection>(
        ahp::ChildProcessConnectionOptions {command.executable, command.arguments});
    connection->onMessage = [this](const std::string& line) { onMessage(line); };
    connection->onExit = [this](int exitCode) { onEnded({false, exitCode}); };

    if (!connection->start())
        onEnded({true, 0});
}

void ChildProcessAgentHostLink::send(const std::string& line)
{
    if (connection != nullptr)
        connection->send(line);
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
