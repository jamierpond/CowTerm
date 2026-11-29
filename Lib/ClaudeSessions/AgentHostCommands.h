#pragma once

#include "AgentHostLink.h"

#include <string>
#include <vector>

namespace term::claude
{
// What runs claude-agent-host on another machine, through its login user's
// shell: the usual install in ~/.local/bin, else whatever PATH finds.
inline constexpr auto remoteAgentHostCommand =
    "h=\"$HOME/.local/bin/claude-agent-host\"; "
    "[ -x \"$h\" ] || [ -x \"$h.exe\" ] || h=claude-agent-host; "
    "exec \"$h\" --stdio";

struct AgentHostCommand
{
    std::string executable;
    std::vector<std::string> arguments;
};

AgentHostCommand makeLocalAgentHostCommand(const std::string& agentHostExecutable);

// ssh with key auth only, so a machine that wants a password ends the link
// instead of asking.
AgentHostCommand makeSshAgentHostCommand(const std::string& host);

// Why a machine has no session list, in a sentence for the list.
std::string describeLinkEnding(const std::string& machine, bool isRemote, const AgentHostLinkEnding& ending);
std::string describeUnansweredHost(const std::string& machine);
std::string describeRefusedHost(const std::string& machine, const std::string& message);
} // namespace term::claude
