// ct: CowTerm's command-line mode. `ct` is a symlink (or alias) to the CowTerm
// executable itself, so the CLI is the same binary as the app.

#include "Cli.h"
#include "AgentDocs/AgentDocs.h"
#include "Multiplexer/CliParsing.h"
#include "Multiplexer/ClipboardCommand.h"
#include "Multiplexer/DefaultAskingPane.h"
#include "CliPlatform.h"
#include <PondVersion.h>
#include "Multiplexer/NotifyUserProtocol.h"
#include "Multiplexer/PaneStateCommand.h"
#include "Multiplexer/RunningAppClient.h"
#include "Multiplexer/ShowUserCommand.h"
#include <PermissionsPanel/Permissions.h>
#include "Multiplexer/Protocol.h"
#include "Multiplexer/Bridge.h"
#include "Multiplexer/Config.h"
#include "Multiplexer/RemoteCommands.h"
#include "Multiplexer/RemoteLocation.h"

#include <eacp/Core/Platform/ScopedAutoReleasePool.h>

#include <algorithm>
#include <array>
#include <string_view>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace term::cli
{
namespace
{
// Exit codes agents can branch on.
constexpr int exitOk = 0;
constexpr int exitFail = 1;

constexpr int exitNotifyUserUsage = 2;

constexpr auto usage = R"(usage: ct <command>

  notify-user --content <text> [--options <a> <b> ...]
              [--title <text>] [--pane <id>]
                                  ask the user in a window over everything;
                                  prints the chosen option or typed answer
  show-user <file.html> [--title <text>] [--pane <id>]
                                  show a self-contained HTML page in a
                                  CowTerm window of its own and wait; the
                                  page calls cowterm.respond(value) and ct
                                  prints value as one line of JSON
  copy                            put all of stdin, byte for byte, on the
                                  clipboard of the machine whose CowTerm
                                  window shows this pane (at most 64 MiB),
                                  like pbcopy
  paste                           print that clipboard's text, byte for
                                  byte, like pbpaste

  pane-state <working|waiting|finished> [--message <text>] [--pane <id>]
                                  tell this machine's daemon what the pane's
                                  program is doing (Claude Code's hooks), so
                                  the phone lists waiting panes first and
                                  the daemon can ring it
  pane-state --claude-hook        the same, read from the JSON Claude Code
                                  gives its hooks on stdin

  bridge                          relay this machine's session daemon over
                                  stdin/stdout (CowTerm runs it through ssh)
  install-remote <host>           build and install ct + cowtermd on host
                                  over ssh, for remote sessions
  update-remotes                  install-remote for every host in searchDirs

  crashes list                    this machine's CowTerm and CowTermDaemon
                                  crash reports nobody has marked fixed,
                                  grouped by where they happened

  docs                            print what an agent needs to know to use
                                  ct (Markdown)
  version, --version              print ct's version and the commit it was
                                  built from, e.g. ct 0.1.0+f30059f
  --reset-permissions [service]   tccutil reset <service> (default All) for
                                  CowTerm's bundle id; runs from any shell

Exit codes: 0 ok, 1 error.
notify-user: 0 answered, 1 dismissed, 2 usage error, 4 CowTerm not running.
show-user: 0 answered, 1 window closed, 2 usage error or a page that cannot be
read or is over 2 MiB, 4 CowTerm not running.
copy and paste: 0 done, 1 the clipboard refused the text or it is over 64 MiB,
2 usage error or stdin over 64 MiB, 4 CowTerm not running.
pane-state: 0 ok, 2 usage error, 4 no session daemon running.
Their pane defaults to $COWTERM_PANE, which every CowTerm pane sets; inside
tmux, to the CowTerm pane showing ct's tmux session.
)";

int fail(const std::string& message)
{
    std::fprintf(stderr, "ct: %s\n", message.c_str());
    return exitFail;
}

int failNotifyUserUsage(const std::string& message)
{
    std::fprintf(stderr, "ct notify-user: %s (see ct help)\n", message.c_str());
    return exitNotifyUserUsage;
}

std::string readEnvironmentVariable(const char* name)
{
    const auto* value = std::getenv(name);
    return value != nullptr ? std::string {value} : std::string {};
}

DefaultAskingPane findDefaultPane()
{
    return findDefaultAskingPane({readEnvironmentVariable(proto::paneEnvironmentVariable),
                                  readEnvironmentVariable("TMUX"),
                                  readEnvironmentVariable("TMUX_PANE")});
}

int notifyUser(const std::vector<std::string>& args)
{
    const auto parsed = parseNotifyUserArguments(args, findDefaultPane());

    if (!parsed.request)
        return failNotifyUserUsage(parsed.usageError);

    return askRunningAppAndPrintAnswer(
        encodeNotifyUserRequest(*parsed.request),
        "ct notify-user: CowTerm is not running or went away before the user answered");
}

using Arguments = std::vector<std::string>;

Arguments dropFirst(const Arguments& args)
{
    return {args.begin() + 1, args.end()};
}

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

// Wipes CowTerm's own grants, which is the same from any terminal.
int resetPermissions(const Arguments& args)
{
    const auto service = args.size() > 1 ? args[1] : std::string {"All"};
    auto error = std::string {};

    if (!pond::permissions::platform::reset(service, error))
        return fail("reset failed: " + error);

    std::printf("reset %s for %s\n",
                service.c_str(),
                pond::permissions::platform::bundleIdentifier().c_str());
    return exitOk;
}

// Talks to the running app, not the OS; no grant involved, so it runs
// from any terminal.
int notifyUserCommand(const Arguments& args)
{
    return notifyUser(dropFirst(args));
}

int showUser(const Arguments& args)
{
    return runShowUserCommand(dropFirst(args), findDefaultPane());
}

int copyToClipboard(const Arguments& args)
{
    return runCopyCommand(dropFirst(args));
}

int pasteFromClipboard(const Arguments& args)
{
    return runPasteCommand(dropFirst(args));
}

int printDocs(const Arguments&)
{
    return cli::printAgentDocs();
}

int bridge(const Arguments&)
{
    return bridge::runBridge(pond::getVersionString());
}

int paneState(const Arguments& args)
{
    return runPaneStateCommand(dropFirst(args), findDefaultPane().paneId);
}

int installRemote(const Arguments& args)
{
    return remote::runInstallRemoteCommand(dropFirst(args));
}

int updateRemotes(const Arguments&)
{
    return remote::runUpdateRemotesCommand(remote::collectRemoteHosts(loadConfig().searchDirs));
}

struct Command
{
    std::string_view verb;
    int (*run)(const Arguments& args);
};

constexpr auto commandsRunAnywhere = std::array {
    Command {"help", printUsage},
    Command {"--help", printUsage},
    Command {"-h", printUsage},
    Command {"version", printVersion},
    Command {"--version", printVersion},
    Command {"--reset-permissions", resetPermissions},
    Command {"notify-user", notifyUserCommand},
    Command {"show-user", showUser},
    Command {"copy", copyToClipboard},
    Command {"paste", pasteFromClipboard},
    Command {"docs", printDocs},
    Command {"bridge", bridge},
    Command {"pane-state", paneState},
    Command {"install-remote", installRemote},
    Command {"update-remotes", updateRemotes},
};

int dispatch(const Arguments& args)
{
    if (args.empty())
        return printUsage(args);

    const auto found = std::ranges::find(commandsRunAnywhere, args[0], &Command::verb);

    if (found != commandsRunAnywhere.end())
        return found->run(args);

    return fail("unknown command: " + args[0] + " (see ct help)");
}
} // namespace
} // namespace term::cli

namespace term
{
// `ct` is the stem, so the name matches ct.exe (and ct.cmd's target) too.
bool isCliInvocation(int argc, char** argv)
{
    if (argc > 0 && fs::path {argv[0]}.stem() == "ct")
        return true;

    if (argc < 2)
        return false;

    const auto verb = std::string {argv[1]};
    for (const auto* known: {"notify-user",
                             "show-user",
                             "copy",
                             "paste",
                             "docs",
                             "help",
                             "--help",
                             "-h",
                             "version",
                             "--version",
                             "--reset-permissions",
                             "bridge",
                             "pane-state",
                             "install-remote",
                             "update-remotes"})
        if (verb == known)
            return true;

    return false;
}

int runCli(int argc, char** argv)
{
    auto pool = eacp::ScopedAutoReleasePool {};
    cli::platform::attachToTerminal();
    return cli::dispatch(std::vector<std::string>(argv + 1, argv + argc));
}
} // namespace term
