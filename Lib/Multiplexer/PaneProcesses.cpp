#include "PaneProcesses.h"

#include "Protocol.h"
#include "TextLayout.h"

#include <eacp/Core/Utils/Strings.h>

#include <algorithm>

namespace term
{
namespace
{
constexpr auto fieldSeparator = '\t';
constexpr auto listSeparator = ' ';
constexpr auto paneIdField = std::size_t {0};
constexpr auto processIdsField = std::size_t {1};
constexpr auto tmuxSessionsField = std::size_t {2};

std::string joinProcessIds(const std::vector<long>& processIds)
{
    auto text = std::string {};

    for (const auto processId: processIds)
    {
        if (!text.empty())
            text += listSeparator;

        text += std::to_string(processId);
    }

    return text;
}

std::string joinSessionNames(const std::vector<std::string>& sessions)
{
    auto text = std::string {};

    for (const auto& session: sessions)
    {
        if (!text.empty())
            text += listSeparator;

        text += proto::encodeArgument(session);
    }

    return text;
}

std::vector<long> parseProcessIds(const std::string& text)
{
    auto processIds = std::vector<long> {};

    for (const auto& piece: splitAtSeparator(text, listSeparator))
    {
        if (!piece.empty())
            processIds.push_back(eacp::Strings::parseIntOr(piece));
    }

    return processIds;
}

std::vector<std::string> parseSessionNames(const std::string& text)
{
    auto sessions = std::vector<std::string> {};

    for (const auto& piece: splitAtSeparator(text, listSeparator))
    {
        if (!piece.empty())
            sessions.push_back(proto::decodeArgument(piece));
    }

    return sessions;
}

std::string getField(const std::vector<std::string>& fields, std::size_t index)
{
    if (index < fields.size())
        return fields[index];

    return {};
}

bool hasProcess(const PaneProcessReport& report, long processId)
{
    return std::ranges::find(report.processIds, processId) != report.processIds.end();
}
} // namespace

std::string formatPaneProcessReports(const std::vector<PaneProcessReport>& reports)
{
    auto payload = std::string {};

    for (const auto& report: reports)
    {
        payload += report.paneId + fieldSeparator + joinProcessIds(report.processIds) + fieldSeparator
                   + joinSessionNames(report.tmuxSessions) + "\n";
    }

    return payload;
}

std::vector<PaneProcessReport> parsePaneProcessReports(const std::string& payload)
{
    auto reports = std::vector<PaneProcessReport> {};

    for (const auto& line: splitAtSeparator(payload, '\n'))
    {
        const auto fields = splitAtSeparator(line, fieldSeparator);
        const auto paneId = getField(fields, paneIdField);

        if (paneId.empty())
            continue;

        reports.push_back({paneId,
                           parseProcessIds(getField(fields, processIdsField)),
                           parseSessionNames(getField(fields, tmuxSessionsField))});
    }

    return reports;
}

std::vector<TmuxClient> parseTmuxClientList(const std::string& output)
{
    auto clients = std::vector<TmuxClient> {};

    for (const auto& line: splitAtSeparator(output, '\n'))
    {
        const auto space = line.find(listSeparator);

        if (space == std::string::npos || space + 1 >= line.size())
            continue;

        const auto processId = eacp::Strings::parseIntOr(line.substr(0, space));

        if (processId > 0)
            clients.push_back({processId, line.substr(space + 1)});
    }

    return clients;
}

void addTmuxSessionsOfClients(std::vector<PaneProcessReport>& reports,
                              const std::vector<TmuxClient>& clients)
{
    for (auto& report: reports)
    {
        for (const auto& client: clients)
        {
            if (hasProcess(report, client.processId))
                report.tmuxSessions.push_back(client.sessionName);
        }
    }
}
} // namespace term
