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
} // namespace

RudderPublisher::RudderPublisher(const AppConfig& configToUse,
                                 SessionManager& managerToUse)
    : config(configToUse)
    , manager(managerToUse)
    , client(rudder::protocol::Hello {"CowTerm", "audio.pond.cowterm", 0, true},
             findRudderEndpoint())
{
    client.onActivate = [this](const std::string& contextId) { activate(contextId, true); };

    // A preview only switches to the pane: Rudder raises CowTerm itself while
    // the row is selected, and a raise from here would land late, over
    // wherever the user went next.
    client.onPreview = [this](const std::string& contextId) { activate(contextId, false); };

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

void RudderPublisher::activate(const std::string& contextId, bool raise)
{
    const auto target = parseRudderContextId(contextId);
    const auto shown = target.has_value() && showOrOpenTarget(*target, raise);

    logUsage("rudder.switch",
             {{"kind", target ? rudderTargetKindNames.at(target->kind) : "unknown"},
              {"context", contextId},
              {"raise", raise ? "yes" : "no"},
              {"shown", shown ? "yes" : "no"}});

    if (shown && raise)
        onBringToFront();
}

// Rudder never previews a place (it isn't open yet); opening one is Enter's
// alone. Exactly what choosing it in ctrl+a f does: the session already on
// that directory, or a new one.
bool RudderPublisher::showOrOpenTarget(const RudderTarget& target, bool raise)
{
    if (target.kind != RudderTarget::Kind::Place)
        return showTarget(target);

    if (!raise)
        return false;

    manager.openProject(target.value);
    return true;
}

// A pane, or a session from the rows Rudder lists from the ranking materials.
bool RudderPublisher::showTarget(const RudderTarget& target)
{
    if (target.kind == RudderTarget::Kind::Pane)
        return manager.showPane(target.value);

    auto* session = manager.find(target.value);

    if (session == nullptr)
        return false;

    manager.switchTo(*session);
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
