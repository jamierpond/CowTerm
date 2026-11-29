#pragma once

#include "AgentHostLink.h"

#include <Multiplexer/EmbeddedSshLink.h>

#include <memory>
#include <string>
#include <vector>

namespace term::claude
{
// claude-agent-host on another machine, run on an ssh channel inside this
// process: how the phone, which cannot start ssh, reaches each machine's host.
class EmbeddedSshAgentHostLink final : public AgentHostLink
{
public:
    EmbeddedSshAgentHostLink(const SshDestination& destination, const SshCredentials& credentials);

    void start() override;
    void send(const std::string& line) override;

private:
    void receiveOutput(const std::string& bytes);

    EmbeddedSshCommand command;
    std::string partialLine;
};

struct EmbeddedSshMachine
{
    // The host as the list and the daemons name it ("macprorack").
    std::string host;
    SshDestination destination;
};

// The phone's AgentHostLinkFactory: each host by its destination.
AgentHostLinkFactory makeEmbeddedSshAgentHostLinkFactory(const std::vector<EmbeddedSshMachine>& machines,
                                                         const SshCredentials& credentials);
} // namespace term::claude
