// Not a test: the Claude session list and one session's chat rendered off
// screen to PNGs at four window shapes, from the real claude-agent-host on
// this machine and every searchDirs host, so the views can be looked at
// without a window. Run it under an isolated instance (COWTERM_INSTANCE) by
// scripts/render-claude-chat.sh.
// With --in-a-pane it also asks this instance's daemon what its panes run, so
// a session in one of them is marked, and reads that session's chat.
// usage: CowTermRenderClaudeChat <output folder> [session uri | --in-a-pane]

#include <ClaudeChatViews/ChatView.h>
#include <ClaudeChatViews/SessionListView.h>
#include <ClaudeSessions/ChildProcessAgentHostLink.h>
#include <ClaudeSessions/SessionDirectory.h>

#include <Multiplexer/Config.h>
#include <Multiplexer/DaemonClient.h>
#include <Multiplexer/PaneProcesses.h>
#include <Multiplexer/Protocol.h>
#include <Timestamps.h>

#include <eacp/Core/App/App.h>
#include <eacp/Core/Threads/EventLoop.h>
#include <eacp/Core/Utils/Environment.h>
#include <eacp/UI/UI.h>

#include <array>
#include <cstdio>
#include <functional>
#include <string>

using namespace eacp;
using namespace term::claude;

namespace
{
constexpr auto pictureScale = 2.0f;
constexpr auto waitForMachines = Time::MS {30000};
constexpr auto waitForChat = Time::MS {10000};
constexpr auto waitForDaemon = Time::MS {10000};
constexpr auto inAPaneOption = "--in-a-pane";

struct PictureShape
{
    std::string_view name;
    float width;
    float height;
};

constexpr auto shapes = std::array {
    PictureShape {"ultrawide", 2560.0f, 1080.0f},
    PictureShape {"default", 1400.0f, 900.0f},
    PictureShape {"tall-narrow", 640.0f, 1000.0f},
    PictureShape {"phone-portrait", 390.0f, 844.0f},
};

bool haveAllMachinesSettled(const SessionDirectory& directory)
{
    for (const auto& notice: directory.getSessionList().notices)
    {
        if (notice.availability == MachineAvailability::Connecting)
            return false;
    }

    return !directory.getSessionList().sessions.empty();
}

// Without a uri, the newest session whose claude is running; with
// --in-a-pane, the newest one in a pane.
bool isSessionToRead(const ListedSession& session, const std::string& wantedUri)
{
    if (wantedUri == inAPaneOption)
        return session.paneId.has_value();

    if (wantedUri.empty())
        return session.row.activity != SessionActivity::NotRunning;

    return session.row.sessionUri == wantedUri;
}

std::optional<ListedSession> chooseSessionToRead(const SessionList& list, const std::string& wantedUri)
{
    for (const auto& session: list.sessions)
    {
        if (isSessionToRead(session, wantedUri))
            return session;
    }

    return std::nullopt;
}

// prepare runs once the component is in a host of the shape's size, so text is measured for real.
bool saveRender(UI::Component& component,
                const PictureShape& shape,
                const std::string& path,
                const std::function<void()>& prepare)
{
    auto host = UI::ComponentHost {};
    host.setRootComponent(component);
    host.setBounds({0.0f, 0.0f, shape.width, shape.height});
    host.resized();
    prepare();

    const auto image = host.renderToImage(pictureScale);

    if (image.width() == 0)
        return false;

    image.save(FilePath {path});
    std::printf("%s\n", path.c_str());
    return true;
}

void readThisInstancesPanes(SessionDirectory& directory)
{
    auto hasAnswered = false;
    auto isReady = false;
    term::DaemonClient::initialize([&isReady] { isReady = true; });
    Threads::runEventLoopUntil([&isReady] { return isReady; }, waitForDaemon);
    auto* daemon = term::DaemonClient::get();

    if (daemon == nullptr)
        return;

    daemon->onOtherMessage = [&](const std::string& verb, const std::string& body)
    {
        if (verb != term::paneProcessesVerb)
            return;

        directory.takePaneProcessReports({}, term::proto::parse(body).payload);
        hasAnswered = true;
    };
    daemon->send(term::proto::make(term::paneProcessesVerb));
    Threads::runEventLoopUntil([&hasAnswered] { return hasAnswered; }, waitForDaemon);
}

int renderClaudeChat(const std::string& outputFolder, const std::string& wantedUri)
{
    const auto config = term::loadConfig();
    const auto agentHost = findLocalAgentHostExecutable(getEnvValue("HOME"), getEnvValue("PATH"));
    auto directory = SessionDirectory {term::claude::listMachinesToReach(config),
                                       makeChildProcessAgentHostLinkFactory(agentHost)};
    directory.start();
    Threads::runEventLoopUntil([&] { return haveAllMachinesSettled(directory); }, waitForMachines);

    if (wantedUri == inAPaneOption)
        readThisInstancesPanes(directory);

    const auto list = directory.getSessionList();
    const auto now = ahp::getCurrentTimeInMilliseconds();
    auto listView = SessionListView {config};
    listView.setKeyHint("Enter opens · Tab reads the chat · Esc closes");

    for (const auto& shape: shapes)
    {
        const auto prepareList = [&] { listView.setList(list, now); };

        if (!saveRender(listView, shape, outputFolder + "/list-" + std::string {shape.name} + ".png", prepareList))
        {
            std::fprintf(stderr, "no GPU device: nothing rendered\n");
            return 1;
        }
    }

    const auto session = chooseSessionToRead(list, wantedUri);

    if (!session)
    {
        std::fprintf(stderr, "no running session to read\n");
        return 1;
    }

    directory.watchChat(session->row.host, session->row.sessionUri);
    Threads::runEventLoopUntil(
        [&]
        {
            const auto watched = directory.getWatchedChat();
            return watched && watched->hasArrived;
        },
        waitForChat);

    auto chatView = ChatView {config};
    chatView.onOpenLink = [](const std::string&) {};

    for (const auto& shape: shapes)
    {
        const auto prepareChat = [&]
        {
            chatView.setChat(directory.getWatchedChat(), now);
            chatView.showFromTheEnd();
        };
        saveRender(chatView, shape, outputFolder + "/chat-" + std::string {shape.name} + ".png", prepareChat);
    }

    return 0;
}
} // namespace

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "usage: CowTermRenderClaudeChat <output folder> [session uri]\n");
        return 2;
    }

    const auto outputFolder = std::string {argv[1]};
    const auto wantedUri = argc > 2 ? std::string {argv[2]} : std::string {};
    return Apps::run([&] { Apps::quit(renderClaudeChat(outputFolder, wantedUri)); });
}
