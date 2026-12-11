#pragma once

#include "AgentHostCommands.h"
#include "AgentHostLink.h"

#include <memory>
#include <string>

namespace ahp
{
class ChildProcessConnection;
}

namespace term::claude
{
// claude-agent-host run as a child process: the host itself on this machine,
// or ssh running it on another. Not on the phone, which cannot start processes.
class ChildProcessAgentHostLink final : public AgentHostLink
{
public:
    explicit ChildProcessAgentHostLink(AgentHostCommand commandToRun);
    ~ChildProcessAgentHostLink() override;

    void start() override;
    void send(const std::string& line) override;

private:
    AgentHostCommand command;
    std::unique_ptr<ahp::ChildProcessConnection> connection;
};

// ~/.local/bin/claude-agent-host, else the first on searchPath (PATH's
// value); empty when neither has one.
std::string findLocalAgentHostExecutable(const std::string& homeDirectory, const std::string& searchPath);

// CowTermRenderClaudeChat's AgentHostLinkFactory: localAgentHostExecutable for
// this machine (empty when none was found), ssh for every other host.
AgentHostLinkFactory makeChildProcessAgentHostLinkFactory(const std::string& localAgentHostExecutable);
} // namespace term::claude
