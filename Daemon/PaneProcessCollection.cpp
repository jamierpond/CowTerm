#include "PaneProcessCollection.h"

#include "Shell/ProcessTree.h"

#include <eacp/Core/Process/Process.h>

#include <optional>

namespace term
{
namespace
{
struct PaneProcesses
{
    std::vector<PaneProcessReport> reports;
    std::optional<long> tmuxClientProcessId;
};

PaneProcesses findPaneProcesses(const std::vector<PaneShell>& shells)
{
    const auto table = readProcessTable();
    auto found = PaneProcesses {};

    for (const auto& shell: shells)
    {
        auto report = PaneProcessReport {shell.paneId, {}, {}};

        for (const auto& process: findProcessAndDescendants(table, shell.shellProcessId))
        {
            report.processIds.push_back(process.processId);

            if (process.name == tmuxProgramName)
                found.tmuxClientProcessId = process.processId;
        }

        found.reports.push_back(std::move(report));
    }

    return found;
}

// The client's own tmux, so the daemon needs no PATH that has it.
std::vector<TmuxClient> listTmuxClients(long tmuxClientProcessId)
{
    const auto tmux = findExecutablePath(tmuxClientProcessId);

    if (tmux.empty())
        return {};

    auto process = eacp::Processes::Process {tmux, {"list-clients", "-F", tmuxClientListFormat}};

    if (!process.launched() || process.wait() != 0)
        return {};

    return parseTmuxClientList(process.output());
}
} // namespace

std::vector<PaneProcessReport> collectPaneProcessReports(const std::vector<PaneShell>& shells)
{
    auto found = findPaneProcesses(shells);

    if (found.tmuxClientProcessId)
        addTmuxSessionsOfClients(found.reports, listTmuxClients(*found.tmuxClientProcessId));

    return found.reports;
}
} // namespace term
