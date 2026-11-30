#include "TmuxClientList.h"

#include "TextLayout.h"

#include "Shell/ProcessTree.h"

#include <eacp/Core/Process/Process.h>
#include <eacp/Core/Utils/Strings.h>

namespace term
{
namespace
{
constexpr auto tmuxServerFieldSeparator = ',';
constexpr auto tmuxServerProcessIdField = std::size_t {1};

// $TMUX is "<socket>,<server process id>,<session index>". The server's own
// binary, so a hook's short PATH without tmux on it still finds one.
std::string findTmuxExecutable(const std::string& tmuxServer)
{
    const auto fields = splitAtSeparator(tmuxServer, tmuxServerFieldSeparator);

    if (fields.size() > tmuxServerProcessIdField)
    {
        const auto serverProcessId = eacp::Strings::parseIntOr(fields[tmuxServerProcessIdField]);
        auto path = findExecutablePath(serverProcessId);

        if (!path.empty())
            return path;
    }

    return tmuxProgramName;
}

eacp::Vector<std::string> makeListClientsArguments(const std::string& tmuxPane)
{
    auto arguments = eacp::Vector<std::string> {"list-clients", "-F", tmuxClientActivityFormat};

    if (!tmuxPane.empty())
    {
        arguments.push_back("-t");
        arguments.push_back(tmuxPane);
    }

    return arguments;
}
} // namespace

std::optional<std::vector<TmuxClientActivity>> listClientsOfTmuxSession(const std::string& tmuxServer,
                                                                        const std::string& tmuxPane)
{
    auto process = eacp::Processes::Process {findTmuxExecutable(tmuxServer), makeListClientsArguments(tmuxPane)};

    if (!process.launched() || process.wait() != 0)
        return std::nullopt;

    return parseTmuxClientActivity(process.output());
}
} // namespace term
