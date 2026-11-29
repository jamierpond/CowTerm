#pragma once

#include <ProtocolTypes.h>

#include <cstdint>
#include <optional>
#include <string>

// One Claude session as the session list shows it, read from the row
// claude-agent-host lists for it (its SessionSummary and the claudeCode
// fields under _meta).
namespace term::claude
{
enum class SessionActivity
{
    Working,
    WaitingOnPermission,
    WaitingForInput,
    Idle,
    NotRunning
};

struct SessionRow
{
    // The machine as CowTerm names it: this machine's name, or the host as
    // searchDirs writes it ("tamby").
    std::string machine;

    // The host to reach the machine through: empty for this machine.
    std::string host;

    std::string sessionUri;
    std::string chatUri;
    std::string title;
    std::string lastPrompt;

    // The working directory, as a path on that machine.
    std::string folder;
    std::string folderName;

    // When the transcript was last written; 0 when the host gave no time.
    std::int64_t lastActivityMilliseconds = 0;

    SessionActivity activity = SessionActivity::NotRunning;

    // What a waiting claude waits for, in claude's words ("permission prompt").
    std::string waitingFor;

    // The running claude's process id, on that machine.
    std::optional<long> processId;

    // The tmux session the claude runs in, when it runs in tmux.
    std::string tmuxSession;

    // "terminal", "headless", "background" or "host": what runs the claude.
    std::string runningIn;
};

SessionRow readSessionRow(const ahp::SessionSummary& summary, const std::string& machine);

// "/Users/jamie/projects/CowTerm" for "file:///Users/jamie/projects/CowTerm",
// "C:/Users/jamie" for "file:///C:/Users/jamie"; anything else unchanged.
std::string convertFileUriToPath(const std::string& uri);

// "spicy-CowTerm" for tmux's "spicy-CowTerm:@9.%9"; empty for empty.
std::string readTmuxSessionName(const std::string& tmuxPane);

// What the list and the chat say about an activity: a word or two, and a glyph
// that tells the states apart without colour.
struct ActivityLabel
{
    std::string_view words;
    std::string_view glyph;
};

ActivityLabel describeActivity(SessionActivity activity);

bool isWaitingOnUser(SessionActivity activity);
} // namespace term::claude
