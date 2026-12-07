#include "RudderPublisher.h"

#include <map>
#include "Multiplexer/UsageLog.h"

#include "Multiplexer/Projects.h"

#include <Miro/Reflection/Serialize.h>
#include <eacp/Core/Threads/Async.h>
#include <eacp/Core/Utils/FilePath.h>

namespace term
{
namespace
{
const auto rudderTargetKindNames = std::map<RudderTarget::Kind, std::string> {
    {RudderTarget::Kind::Pane, "pane"},
    {RudderTarget::Kind::Place, "place"},
    {RudderTarget::Kind::Session, "session"},
};

// A directory under ~/projects being created is often a clone or an unpack:
// a burst of events. Rescan once it settles.
constexpr auto placesRescanDelay = eacp::Time::MS {500};

// Rudder's client is a silent stub on Linux and its protocol library defines no
// endpoint there, so CowTerm passes an empty one rather than link a missing symbol.
std::string findRudderEndpoint()
{
#if defined(__linux__)
    return {};
#else
    return rudder::protocol::endpoint();
#endif
}

struct RudderRequestLogLine
{
    std::string_view event;
    const std::string& contextId;
    const std::optional<RudderTarget>& target;
    bool shown = false;
};

void logRudderRequest(const RudderRequestLogLine& line)
{
    const auto& target = line.target;

    logUsage(line.event,
             {{"kind", target ? rudderTargetKindNames.at(target->kind) : "unknown"},
              {"context", line.contextId},
              {"shown", line.shown ? "yes" : "no"}});
}
} // namespace

RudderPublisher::RudderPublisher(const AppConfig& configToUse,
                                 SessionManager& managerToUse)
    : config(configToUse)
    , manager(managerToUse)
    , client(rudder::protocol::Hello {"CowTerm", "audio.pond.cowterm", 0, true},
             findRudderEndpoint())
{
    client.onActivate = [this](const std::string& contextId) { pick(contextId); };

    // A preview only switches to the pane: Rudder raises CowTerm itself while
    // the row is selected, and a raise from here would land late, over
    // wherever the user went next.
    client.onPreview = [this](const std::string& contextId) { preview(contextId); };

    client.onClose = [this](const std::string& contextId) { close(contextId); };

    client.onRankingMaterialsRequest = [this]
    {
        return std::optional {rudder::protocol::RankingMaterials {
            paletteRankingMaterialsName, Miro::toJSON(collectRankingMaterials())}};
    };

    placesWatcher.onChange = [this] { schedulePlacesRescan(); };

    auto roots = std::vector<std::string> {};

    for (const auto& dir: config.searchDirs)
        roots.push_back(expandHome(dir));

    placesWatcher.watch(roots);
    rescanPlaces();
}

RudderPublisher::~RudderPublisher()
{
    *alive = false;
}

// Clears pending and runs action, unless this publisher is gone by then.
std::function<void()> RudderPublisher::createPendingRun(bool RudderPublisher::*pending,
                                                        void (RudderPublisher::*action)())
{
    return [this, pending, action, guard = std::weak_ptr<bool> {alive}]
    {
        if (guard.expired())
            return;

        this->*pending = false;
        (this->*action)();
    };
}

void RudderPublisher::schedulePush()
{
    if (pushPending)
        return;

    pushPending = true;
    eacp::Threads::callAsync(createPendingRun(&RudderPublisher::pushPending, &RudderPublisher::push));
}

// A remote pane's directory is a path on another machine: looking for its git
// checkout here would stat paths like /home/x/.git on this Mac, where /home is
// an automount and every miss costs a directory-service lookup.
RudderPane RudderPublisher::describePane(TerminalView& pane, bool isOnThisMachine)
{
    auto cwd = pane.workingDirectory();
    auto branch = std::string {};
    auto repo = std::string {};

    if (isOnThisMachine)
    {
        branch = branches.of(cwd);
        repo = branches.repositoryRootOf(cwd);
    }

    return {pane.shellId(),
            pane.currentTitle(),
            pane.foregroundProcess(),
            std::move(cwd),
            std::move(branch),
            std::move(repo),
            false};
}

RudderTab RudderPublisher::describeSession(TermSession& session)
{
    auto tab = RudderTab {session.name, session.key(), {}};
    const auto* focused = findFocusedPane(session);

    for (auto* pane: session.view.panes())
    {
        auto description = describePane(*pane, !session.isRemote());
        description.focused = pane == focused;
        tab.panes.push_back(std::move(description));
    }

    return tab;
}

const TerminalView* RudderPublisher::findFocusedPane(TermSession& session)
{
    if (&session != manager.active())
        return nullptr;

    return session.view.activePane();
}

void RudderPublisher::push()
{
    auto tabs = std::vector<RudderTab> {};

    for (const auto& session: manager.all())
        tabs.push_back(describeSession(*session));

    auto placesWithBranches = std::vector<RudderPlace> {};

    for (const auto& path: places)
        placesWithBranches.emplace_back(
            path, branches.of(path), branches.repositoryRootOf(path));

    auto contexts = rudderContexts(
        tabs, placesWithBranches, eacp::FilePath::homeDirectory().str());

    if (contexts == pushed)
        return;

    pushed = contexts;
    client.pushContexts(std::move(contexts));
}

// Every row the highlight passes over is previewed, so a preview is a peek:
// nothing is recorded until a pick, or until the user types in what it left
// showing. Rudder undoes its previews by previewing the row CowTerm showed
// when the panel opened, which ends the peek.
void RudderPublisher::preview(const std::string& contextId)
{
    const auto target = parseRudderContextId(contextId);
    const auto shown = target.has_value() && peekAtTarget(*target);
    manager.endPeekIfBackAtOrigin();
    logRudderRequest({"rudder.preview", contextId, target, shown});
}

// Rudder never previews a place: it isn't open yet.
bool RudderPublisher::peekAtTarget(const RudderTarget& target)
{
    if (target.kind == RudderTarget::Kind::Pane)
        return manager.peekToPane(target.value);

    if (target.kind == RudderTarget::Kind::Place)
        return false;

    auto* session = manager.find(target.value);

    if (session == nullptr)
        return false;

    manager.peekTo(*session);
    return true;
}

void RudderPublisher::pick(const std::string& contextId)
{
    const auto target = parseRudderContextId(contextId);
    const auto shown = target.has_value() && pickTarget(*target);
    logRudderRequest({"rudder.pick", contextId, target, shown});

    if (shown)
        onBringToFront();
}

// Recorded exactly as a pick in CowTerm's palette, with no typed text: Rudder
// does not send what was typed.
bool RudderPublisher::pickTarget(const RudderTarget& target)
{
    const auto noQuery = std::string {};

    if (target.kind == RudderTarget::Kind::Pane)
    {
        if (!manager.peekToPane(target.value))
            return false;

        manager.commitPick(noQuery, *manager.active());
        return true;
    }

    if (target.kind == RudderTarget::Kind::Place)
    {
        manager.recordPalettePick(noQuery, target.value);
        manager.endPeek(false);
        manager.openProject(target.value);
        return true;
    }

    auto* session = manager.find(target.value);

    if (session == nullptr)
        return false;

    manager.commitPick(noQuery, *session);
    return true;
}

std::optional<rudder::protocol::Context>
    RudderPublisher::findPaneContext(const std::string& shellId) const
{
    const auto id = paneContextId(shellId);

    for (const auto& context: pushed)
        if (context.id == id)
            return context;

    return std::nullopt;
}

// Rudder's close on a pane: what ctrl+a x does to the active one. The
// session goes with its last pane, and the push that follows leaves the
// pane out. A place isn't open, so there is nothing to close.
void RudderPublisher::close(const std::string& contextId)
{
    const auto target = parseRudderContextId(contextId);

    if (!target || target->kind != RudderTarget::Kind::Pane)
        return;

    for (const auto& session: manager.all())
        for (auto* pane: session->view.panes())
            if (pane->shellId() == target->value)
            {
                session->view.closePane(pane);
                return;
            }
}

void RudderPublisher::schedulePlacesRescan()
{
    if (rescanPending)
        return;

    rescanPending = true;
    eacp::Threads::delay(placesRescanDelay)
        .then(createPendingRun(&RudderPublisher::rescanPending, &RudderPublisher::rescanPlaces));
}

void RudderPublisher::rescanPlaces()
{
    auto paths = std::vector<std::string> {};

    for (const auto& project: scanProjects(config))
        paths.push_back(project.path);

    places = std::move(paths);
    schedulePush();
}
} // namespace term
