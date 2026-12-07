#pragma once

#include "Multiplexer/Config.h"
#include "Multiplexer/MruStore.h"
#include <CowTermPalette/RankingMaterials.h>
#include "PaletteUsageStore.h"
#include "SessionView.h"

#include <Miro/Reflect.h>
#include <emberstore/Emberstore.h>

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace term
{
struct SavedState
{
    std::vector<SavedSession> sessions;
    int activeIndex = 0;

    MIRO_REFLECT(sessions, activeIndex)
};

// One named pane tree bound to a project directory.
class TermSession
{
public:
    TermSession(const AppConfig& config,
                std::string nameToUse,
                std::string projectDirToUse,
                const std::string& startCwd);

    // Stable identity for MRU stamps and notification routing.
    const std::string& key() const { return projectDir.empty() ? name : projectDir; }

    // True when a Claude Code conversation owns any pane of this session.
    bool isClaude() const { return view.isClaudeAnywhere(); }

    // The machine the shells run on; empty for this one.
    bool isRemote() const { return !host.empty(); }

    // The active pane's title / directory; empty when the session has no
    // panes (mid-teardown).
    std::string activeTitle() const;
    std::string activeWorkingDirectory() const;

    // Every pane's shell id, as its daemon names it.
    std::vector<std::string> listShellIds() const;

    // The active pane's directory as a project dir: "tamby:/x/y" for a
    // remote session, so a session opened from it lands on the same machine.
    std::string getActiveDirectoryAsProjectDir() const;

    std::string name;
    std::string projectDir;
    std::string host;
    std::string lastNotify;

    SessionView view;
};

// Owns every open session plus the recency store, and persists the open set
// (emberstore) so a relaunch brings the workspace back: shells respawn in
// their last cwd. Running processes don't survive a quit — that's the
// daemon's job, later.
class SessionManager
{
public:
    explicit SessionManager(const AppConfig& configToUse);

    // Keeps the open sessions, recency and palette usage in storeDirectory
    // rather than CowTerm's own, so a test never touches the user's.
    SessionManager(const AppConfig& configToUse,
                   const std::filesystem::path& storeDirectory);
    ~SessionManager();

    TermSession* active() { return activeSession; }
    const std::vector<std::unique_ptr<TermSession>>& all() const { return sessions; }

    TermSession* find(const std::string& key);

    // Switches to the session holding the pane with this shell id and focuses
    // that pane. False when no open pane has the id.
    bool showPane(const std::string& shellId);

    // Whether an open pane has this shell id, so showPane would find it.
    bool hasPane(const std::string& shellId) const;
    TermSession& openProject(const std::string& dir);

    // Always creates a fresh session (openProject dedupes by directory).
    TermSession& newSession(const std::string& dir);

    // A session another Mac opened on a remote host (its layout, as the
    // daemon there keeps it): opened here too, without switching to it.
    void adoptRemoteSession(const std::string& layout);
    void switchTo(TermSession& session);
    void switchToIndex(int index);

    // Live-peek support for the palette. The palette shows the terminal
    // underneath switching to whatever row is highlighted, so navigating the
    // list is itself the navigation and Enter merely dismisses. beginPeek
    // snapshots the active session; peekTo previews one (swaps active +
    // notifies, but records no recency and never persists — a peek isn't a
    // "use"); endPeek(true) commits the last peek as a real switch, endPeek(
    // false) restores the pre-peek session.
    void beginPeek();
    void peekTo(TermSession& session);
    void endPeek(bool commit);
    bool isPeeking() const { return peeking; }

    // Peeks at the session holding this pane and focuses the pane. False
    // when no open pane has the id.
    bool peekToPane(const std::string& shellId);

    // Ends a peek that is back on the session it started from, recording
    // nothing: how a switcher outside CowTerm (Rudder) undoes its previews.
    void endPeekIfBackAtOrigin();

    // A switcher's pick: records it as a palette pick for query, then
    // commits the peek onto the session as a real switch.
    void commitPick(const std::string& query, TermSession& session);

    // The user worked in a session a peek left showing: records it as used,
    // as switchTo would have, and ends the peek. False when no peek is open.
    bool commitPeekAsUse();
    void close(TermSession& session);
    void restoreOrCreateInitial();

    std::int64_t lastUsed(const std::string& key) { return mru.lastUsed(key); }

    PaletteUsage getPaletteUsage(const std::string& query);

    // Everything the palette's ordering reads besides `items`, the rows it
    // lists: what Rudder orders CowTerm's rows from.
    PaletteRankingMaterials collectPaletteRankingMaterials(std::vector<PaletteItem> items);
    void recordPalettePick(const std::string& query, const std::string& key);

    std::function<void(TermSession&)> onActiveChanged = [](TermSession&) {};
    std::function<void(TermSession&, const std::string&)> onNotify =
        [](TermSession&, const std::string&) {};
    eacp::Callback onSessionsChanged = [] {};

    // Any session's panes changed: one closed, focus moved, a cwd changed.
    eacp::Callback onPanesChanged = [] {};
    eacp::Callback onAllClosed = [] {};

    // Fired for every pane the session creates, so the app shell installs
    // per-pane hooks (interceptKey, title tracking).
    std::function<void(TermSession&, TerminalView&)> onPaneWired =
        [](TermSession&, TerminalView&) {};

    void persistNow();

private:
    struct OpenPane
    {
        TermSession& session;
        TerminalView& pane;
    };

    std::optional<OpenPane> findOpenPane(const std::string& shellId) const;

    TermSession& createSession(const std::string& name,
                               const std::string& projectDir,
                               const std::string& startCwd,
                               const std::vector<SavedPane>& panes);
    void wireSession(TermSession& session);
    void closeIfPresent(TermSession* session);
    std::string uniqueName(const std::string& base) const;

    // Marks the state dirty and schedules a single deferred write, so hot
    // paths (pane focus, cwd changes) never pay for disk IO. writeState is
    // the write itself.
    void persist();
    void writeState();
    void publishLayouts(const SavedState& state) const;

    const AppConfig& config;
    emberstore::Database db;
    MruStore mru;
    PaletteUsageStore paletteUsage;
    emberstore::Document<SavedState> saved;
    std::vector<std::unique_ptr<TermSession>> sessions;
    TermSession* activeSession = nullptr;
    TermSession* previousSession = nullptr;
    TermSession* peekOrigin = nullptr;
    bool peeking = false;
    bool persistPending = false;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
};
} // namespace term
