// ct without the app: what a remote machine runs. `ssh host ct bridge`
// carries the session daemon to CowTerm on another machine.

#include "AgentDocs/AgentDocs.h"
#include "Multiplexer/Bridge.h"
#include "Multiplexer/CliParsing.h"
#include "Multiplexer/ClipboardCommand.h"
#include "Multiplexer/Config.h"
#include "Multiplexer/DefaultAskingPane.h"
#include "Multiplexer/DataDirectories.h"
#include "Multiplexer/NotifyUserProtocol.h"
#include "Multiplexer/PaneStateCommand.h"
#include "Multiplexer/Protocol.h"
#include <PondVersion.h>
#include "Multiplexer/RemoteCommands.h"
#include "Multiplexer/RemoteLocation.h"
#include "Multiplexer/RunningAppClient.h"
#include "Multiplexer/ShowUserCommand.h"
#include "PushRelay/PushRelayCommand.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

namespace
{
using Arguments = std::vector<std::string>;

constexpr int exitOk = 0;
constexpr int exitFail = 1;

constexpr auto usage = R"(usage: ct <command>    (headless: no CowTerm window on this machine)

  bridge                  relay this machine's session daemon over
                          stdin/stdout (CowTerm runs it through ssh)
  notify-user --content <text> [--options <a> <b> ...]
              [--title <text>] [--pane <id>]
                          ask the user in CowTerm, on the machine whose
                          window shows this pane (through ct bridge)
  show-user <file.html> [--title <text>] [--pane <id>]
                          show a self-contained HTML page (at most 2 MiB) in
                          a CowTerm window on the machine whose window shows
                          this pane, and wait; the page calls
                          cowterm.respond(value) and ct prints value as one
                          line of JSON. Exits 0 answered, 1 window closed,
                          2 usage error or unreadable page, 4 no CowTerm
  copy                    put all of stdin, byte for byte, on the clipboard
                          of the machine whose CowTerm window shows this
                          pane (at most 64 MiB), like pbcopy
  paste                   print that clipboard's text, byte for byte, like
                          pbpaste. Both exit 0 done, 1 the clipboard refused
                          the text or it is over 64 MiB, 2 usage error or
                          stdin over 64 MiB, 4 no CowTerm
  pane-state <working|waiting|finished> [--message <text>] [--pane <id>]
                          tell this machine's daemon what the pane's program
                          is doing (Claude Code's hooks), so the phone lists
                          waiting panes first and the daemon can ring it
  pane-state --claude-hook
                          the same, read from the JSON Claude Code gives
                          its hooks on stdin
  push-relay --listen <address> [--port <n>] [--devices <file>]
             [--topic <bundle id>] [--sound <name>]
                          send the daemons' notices to the phones through
                          Apple's push service; the key comes from
                          COWTERM_PUSH_KEY_ID, COWTERM_PUSH_TEAM_ID and
                          COWTERM_PUSH_PRIVATE_KEY (the .p8 text)
  docs                    print what an agent needs to know to use ct
                          (Markdown)
  install-remote <host>   build and install ct + cowtermd on host over ssh
  update-remotes          install-remote for every host in searchDirs
  version, --version      print ct's version and the commit it was built from
)";

int printUsage(const Arguments&)
{
    std::fputs(usage, stdout);
    return exitOk;
}

int printVersion(const Arguments&)
{
    std::printf("ct %s\n", pond::getVersionString().c_str());
    return exitOk;
}

int printDocs(const Arguments&)
{
    return term::cli::printAgentDocs();
}

int bridge(const Arguments&)
{
    return term::bridge::runBridge(pond::getVersionString());
}

constexpr int exitNotifyUserUsage = 2;

std::string readEnvironmentVariable(const char* name)
{
    const auto* value = std::getenv(name);

    if (value == nullptr)
        return {};

    return value;
}

term::DefaultAskingPane findDefaultPane()
{
    return term::findDefaultAskingPane({readEnvironmentVariable(term::proto::paneEnvironmentVariable),
                                        readEnvironmentVariable("TMUX"),
                                        readEnvironmentVariable("TMUX_PANE")});
}

int notifyUser(const Arguments& arguments)
{
    const auto parsed = term::cli::parseNotifyUserArguments(arguments, findDefaultPane());

    if (!parsed.request)
    {
        std::fprintf(stderr, "ct notify-user: %s (see ct help)\n", parsed.usageError.c_str());
        return exitNotifyUserUsage;
    }

    return term::askRunningAppAndPrintAnswer(
        term::encodeNotifyUserRequest(*parsed.request),
        "ct notify-user: no CowTerm is attached to this machine");
}

int showUser(const Arguments& arguments)
{
    return term::cli::runShowUserCommand(arguments, findDefaultPane());
}

int copyToClipboard(const Arguments& arguments)
{
    return term::cli::runCopyCommand(arguments);
}

int pasteFromClipboard(const Arguments& arguments)
{
    return term::cli::runPasteCommand(arguments);
}

int paneState(const Arguments& arguments)
{
    return term::cli::runPaneStateCommand(arguments, findDefaultPane().paneId);
}

int installRemote(const Arguments& arguments)
{
    return term::remote::runInstallRemoteCommand(arguments);
}

int updateRemotes(const Arguments&)
{
    return term::remote::runUpdateRemotesCommand(
        term::remote::collectRemoteHosts(term::loadConfig().searchDirs));
}

int pushRelay(const Arguments& arguments)
{
    constexpr auto devicesFileName = "push-relay-devices.json";
    auto parsed = term::push::parsePushRelayArguments(arguments);

    if (!parsed.options)
    {
        std::fprintf(stderr, "ct push-relay: %s (see ct help)\n", parsed.usageError.c_str());
        return exitFail;
    }

    if (parsed.options->deviceFile.empty())
        parsed.options->deviceFile = term::getDataDirectory() / devicesFileName;

    const auto signingKey = term::push::ApnsSigningKey {readEnvironmentVariable("COWTERM_PUSH_PRIVATE_KEY"),
                                                        readEnvironmentVariable("COWTERM_PUSH_KEY_ID"),
                                                        readEnvironmentVariable("COWTERM_PUSH_TEAM_ID")};
    return term::push::runPushRelay(*parsed.options, signingKey);
}

struct Command
{
    std::string_view verb;
    int (*run)(const Arguments& arguments);
};

constexpr auto commands = std::array {
    Command {"help", printUsage},
    Command {"--help", printUsage},
    Command {"-h", printUsage},
    Command {"version", printVersion},
    Command {"--version", printVersion},
    Command {"docs", printDocs},
    Command {"bridge", bridge},
    Command {"notify-user", notifyUser},
    Command {"show-user", showUser},
    Command {"copy", copyToClipboard},
    Command {"paste", pasteFromClipboard},
    Command {"pane-state", paneState},
    Command {"install-remote", installRemote},
    Command {"update-remotes", updateRemotes},
    Command {"push-relay", pushRelay},
};
} // namespace

int main(int argc, char** argv)
{
    const auto arguments = Arguments(argv + 1, argv + argc);

    if (arguments.empty())
        return printUsage(arguments);

    const auto found = std::ranges::find(commands, arguments.front(), &Command::verb);

    if (found == commands.end())
    {
        std::fprintf(stderr, "ct: unknown command: %s (see ct help)\n", arguments.front().c_str());
        return exitFail;
    }

    return found->run(Arguments(arguments.begin() + 1, arguments.end()));
}
