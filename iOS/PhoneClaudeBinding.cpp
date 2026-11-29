#include "PhoneClaudeBinding.h"

#include "Multiplexer/PaneProcesses.h"
#include "Multiplexer/Protocol.h"

#include <ClaudeSessions/EmbeddedSshAgentHostLink.h>

#include <algorithm>

namespace cowterm::mobile
{
using namespace term::claude;

namespace
{
std::vector<term::SshDestination> listDestinations(const term::phone::PhoneSettings& settings)
{
    auto destinations = std::vector<term::SshDestination> {settings.destination};
    destinations.insert(destinations.end(), settings.overviewDestinations.begin(), settings.overviewDestinations.end());
    return destinations;
}

std::vector<EmbeddedSshMachine> listMachines(const term::phone::PhoneSettings& settings)
{
    auto machines = std::vector<EmbeddedSshMachine> {};

    for (const auto& destination: listDestinations(settings))
    {
        const auto host = term::phone::getHostName(destination);

        if (std::ranges::find(machines, host, &EmbeddedSshMachine::host) == machines.end())
            machines.push_back({host, destination});
    }

    return machines;
}

std::vector<MachineToReach> listMachinesToReach(const std::vector<EmbeddedSshMachine>& machines)
{
    auto toReach = std::vector<MachineToReach> {};

    for (const auto& machine: machines)
        toReach.push_back({machine.host, machine.host});

    return toReach;
}
} // namespace

PhoneClaudeBinding::PhoneClaudeBinding(PhoneLaunch& phoneToUse)
    : phone(phoneToUse)
    , directory(listMachinesToReach(listMachines(phoneToUse.getSettings())),
                makeEmbeddedSshAgentHostLinkFactory(listMachines(phoneToUse.getSettings()),
                                                    phoneToUse.getSettings().credentials))
{
    directory.onChanged = [this] { showWhatChanged(); };
    directory.onPaneProcessesWanted = [this](const std::string& host)
    { phone.getConnection().sendToDaemonOf(host, term::proto::make(term::paneProcessesVerb)); };

    phone.getConnection().onOtherDaemonMessage =
        [this](const std::string& host, const std::string& verb, const std::string& body)
    {
        if (verb == term::paneProcessesVerb)
            directory.takePaneProcessReports(host, term::proto::parse(body).payload);
    };
}

ClaudeScreen& PhoneClaudeBinding::showOn(ScreenStack& screens)
{
    if (!hasStarted)
    {
        hasStarted = true;
        directory.start();
    }

    auto& screen = screens.showClaude(directory, phone.getHostColourConfig());
    screen.onClosed = [this] { onClosed(); };
    screen.onOpenPane = [this](const std::string& host, const std::string& paneId) { onOpenPane(host, paneId); };
    shownOn = std::ref(screens);
    return screen;
}

void PhoneClaudeBinding::showWhatChanged()
{
    if (!shownOn)
        return;

    if (auto screen = shownOn->get().findClaude())
        screen->get().showWhatChanged();
}
} // namespace cowterm::mobile
