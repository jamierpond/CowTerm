#pragma once

#include <optional>
#include <string>
#include <vector>

// "pane-processes": what each of a daemon's panes is running, so a client can
// tell which pane a program on that machine (a Claude session) runs in.
namespace term
{
inline constexpr auto paneProcessesVerb = "pane-processes";

struct PaneProcessReport
{
    std::string paneId;

    // The pane's shell and every process under it.
    std::vector<long> processIds;

    // The tmux sessions that tmux clients under the shell are showing.
    std::vector<std::string> tmuxSessions;
};

// One line per pane: "<pane id>\t<process ids>\t<tmux sessions>", each list
// space-separated and each session name percent-encoded as an argument.
std::string formatPaneProcessReports(const std::vector<PaneProcessReport>& reports);
std::vector<PaneProcessReport> parsePaneProcessReports(const std::string& payload);

// One attached tmux client, as `tmux list-clients -F tmuxClientListFormat` prints it.
struct TmuxClient
{
    long processId = 0;
    std::string sessionName;
};

inline constexpr auto tmuxClientListFormat = "#{client_pid} #{session_name}";
inline constexpr auto tmuxProgramName = "tmux";

std::vector<TmuxClient> parseTmuxClientList(const std::string& output);

// Adds to each report the session of every client whose process runs in its pane.
void addTmuxSessionsOfClients(std::vector<PaneProcessReport>& reports,
                              const std::vector<TmuxClient>& clients);

// One tmux client and when it last had input (seconds since 1970), as
// `tmux list-clients -F tmuxClientActivityFormat` prints it.
struct TmuxClientActivity
{
    long processId = 0;
    long lastActivitySeconds = 0;
};

inline constexpr auto tmuxClientActivityFormat = "#{client_pid} #{client_activity}";

std::vector<TmuxClientActivity> parseTmuxClientActivity(const std::string& output);

// The pane running whichever of clients had input last, so a tmux session
// attached in two panes names the one the user typed in most recently; the
// earlier report wins a tie. Empty when no report runs any of the clients.
std::optional<std::string> findPaneOfMostRecentTmuxClient(const std::vector<TmuxClientActivity>& clients,
                                                          const std::vector<PaneProcessReport>& reports);
} // namespace term
