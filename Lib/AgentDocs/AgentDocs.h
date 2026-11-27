#pragma once

namespace term::cli
{
// `ct docs`: prints docs/AgentDocs.md, the Markdown an agent reads to use ct,
// and returns ct's exit code, 0.
int printAgentDocs();
} // namespace term::cli
