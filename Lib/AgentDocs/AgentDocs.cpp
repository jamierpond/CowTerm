#include "AgentDocs.h"

#include <ResEmbed/ResEmbed.h>

#include <cstdio>

namespace term::cli
{
namespace
{
constexpr int exitOk = 0;
constexpr auto agentDocsResourceName = "AgentDocs.md";
constexpr auto agentDocsResourceCategory = "AgentDocs";
} // namespace

int printAgentDocs()
{
    const auto agentDocs = ResEmbed::get(agentDocsResourceName, agentDocsResourceCategory).toStringView();
    std::fwrite(agentDocs.data(), sizeof(char), agentDocs.size(), stdout);
    std::fflush(stdout);
    return exitOk;
}
} // namespace term::cli
