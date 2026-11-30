#include "CowTermPermissions.h"

#include "Emulator/Debug.h"

#include <eacp/Core/App/App.h>

#include <algorithm>
#include <iterator>

namespace term::permissions
{
using pond::permissions::Info;
using pond::permissions::Kind;

const std::vector<Info>& getCowTermGrants()
{
    static const auto grants = std::vector<Info> {
        {Kind::accessibility,
         "Accessibility",
         "Commands that drive other apps: osascript keystrokes, cliclick, agents.",
         "Accessibility",
         true,
         true},
        {Kind::fullDiskAccess,
         "Full Disk Access",
         "Shells reading protected data: 1Password's op, ~/Library/Mail, Safari.",
         "Full Disk Access",
         true,
         false,
         true},
        {Kind::automation,
         "Automation",
         "osascript / Apple Events to other apps; macOS asks per target app.",
         "Automation",
         false,
         true},
        {Kind::filesAndFolders,
         "Desktop, Documents & Downloads",
         "Shells in those folders. Not needed once Full Disk Access is on.",
         "Files & Folders",
         false,
         true},
        {Kind::notifications,
         "Notifications",
         "Ring-back alerts when a session asks for you.",
         "Notifications",
         false,
         true},
    };

    return grants;
}

pond::PermissionsPanelSettings makePermissionsPanelSettings(const AppConfig& config)
{
    const auto theme = themeByName(config.theme);

    return {"CowTerm",
            getCowTermGrants(),
            {"Commands you run in CowTerm get CowTerm's macOS privacy grants, so agents",
             "and scripts can only drive apps or read ~/Library if CowTerm can."},
            "Relaunching keeps every shell running (the daemon holds them).",
            config.font,
            {toColor(theme.foreground),
             toColor(theme.background),
             toColor(theme.selection),
             toColor(theme.ansi[2]),
             toColor(theme.ansi[1]),
             toColor(theme.ansi[3]),
             toColor(theme.ansi[4]),
             toColor(theme.ansi[7]),
             toColor(theme.ansi[8])}};
}

std::vector<Kind> getRequiredGrantKinds()
{
    auto kinds = std::vector<Kind> {};

    for (const auto& grant: getCowTermGrants())
    {
        if (grant.required)
            kinds.push_back(grant.kind);
    }

    return kinds;
}

namespace
{
std::vector<std::string> describeFix(const Info& grant)
{
    if (!grant.dragToList)
        return {"  Fix: press Grant on its row below."};

    return {"  Fix: System Settings > Privacy & Security > " + grant.listName + ": select CowTerm, press -,",
            "  then drag CowTerm in again from its row below and turn it on."};
}
} // namespace

std::vector<std::string> describeMissingRequiredGrants(const std::set<Kind>& missing)
{
    auto lines = std::vector<std::string> {"CowTerm is locked: your shells lack a grant CowTerm cannot work without."};

    for (const auto& grant: getCowTermGrants())
    {
        if (!missing.contains(grant.kind))
            continue;

        lines.push_back(grant.name + " is missing. Without it: " + grant.why);
        std::ranges::copy(describeFix(grant), std::back_inserter(lines));
    }

    lines.insert(lines.end(),
                 {"macOS ties each grant to one exact CowTerm build, so installing a new build loses it.",
                  "CowTerm unlocks within a second of the grant working. Your shells keep running meanwhile.",
                  "Still locked with the row green? Another copy of CowTerm started the daemon:",
                  "tray > Kill everything & quit, then open CowTerm again. That ends every shell."});
    return lines;
}

void relaunchCowTerm()
{
    if (!pond::permissions::platform::startRelaunchAfterExit("cowterm-relaunch"))
        return;

    // The ordinary quit: the daemon keeps every shell, and the new process
    // re-adopts them on launch.
    noteQuit("permissions relaunch");
    eacp::Apps::quit();
}
} // namespace term::permissions
