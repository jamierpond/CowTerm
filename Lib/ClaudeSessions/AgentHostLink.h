#pragma once

#include <functional>
#include <memory>
#include <string>

namespace term::claude
{
// How a link to claude-agent-host ended, in the terms describeLinkEnding reads.
struct AgentHostLinkEnding
{
    // The program never started: no ssh, or no claude-agent-host on this machine.
    bool didNotStart = false;
    int exitCode = 0;

    // What ssh said about a link that never came up; empty when it says nothing.
    std::string errorOutput;
};

// One line-delimited stream to `claude-agent-host --stdio` on a machine: a
// child process here, ssh to another machine, or an ssh channel inside the
// app on the phone. Main-thread object; set the callbacks, then start.
class AgentHostLink
{
public:
    virtual ~AgentHostLink() = default;

    virtual void start() = 0;
    virtual void send(const std::string& line) = 0;

    std::function<void(const std::string& line)> onMessage = [](const std::string&) {};
    std::function<void(const AgentHostLinkEnding& ending)> onEnded = [](const AgentHostLinkEnding&) {};
};

// Makes the link to one machine's host: an empty host is this machine.
using AgentHostLinkFactory = std::function<std::unique_ptr<AgentHostLink>(const std::string& host)>;
} // namespace term::claude
