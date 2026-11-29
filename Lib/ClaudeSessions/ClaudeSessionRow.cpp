#include "ClaudeSessionRow.h"

#include <JsonFields.h>
#include <Timestamps.h>

#include <algorithm>
#include <array>
#include <charconv>

namespace term::claude
{
namespace
{
constexpr auto fileScheme = std::string_view {"file://"};
constexpr auto permissionPrompt = "permission prompt";
constexpr auto busyStatus = "busy";
constexpr auto waitingStatus = "waiting";
constexpr auto hexadecimal = 16;
constexpr auto percentEscapeLength = std::size_t {3};

struct ActivityLabelEntry
{
    SessionActivity activity;
    ActivityLabel label;
};

constexpr auto activityLabels = std::array {
    ActivityLabelEntry {SessionActivity::Working, {"working", "●"}},
    ActivityLabelEntry {SessionActivity::WaitingOnPermission, {"waiting on you", "▲"}},
    ActivityLabelEntry {SessionActivity::WaitingForInput, {"needs input", "◆"}},
    ActivityLabelEntry {SessionActivity::Idle, {"idle", "○"}},
    ActivityLabelEntry {SessionActivity::NotRunning, {"not running", "·"}},
};

std::optional<char> decodePercentEscape(std::string_view escape)
{
    auto value = 0;
    const auto digits = escape.substr(1);
    const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), value, hexadecimal);

    if (error != std::errc {} || end != digits.data() + digits.size())
        return std::nullopt;

    return static_cast<char>(value);
}

std::optional<char> decodePercentEscapeAt(std::string_view text, std::size_t index)
{
    const auto escape = text.substr(index, percentEscapeLength);

    if (text[index] != '%' || escape.size() != percentEscapeLength)
        return std::nullopt;

    return decodePercentEscape(escape);
}

std::string decodePercentEscapes(std::string_view text)
{
    auto decoded = std::string {};

    for (auto index = std::size_t {0}; index < text.size(); ++index)
    {
        if (const auto character = decodePercentEscapeAt(text, index))
        {
            decoded += *character;
            index += percentEscapeLength - 1;
        }
        else
        {
            decoded += text[index];
        }
    }

    return decoded;
}

bool startsWithWindowsDrive(std::string_view path)
{
    constexpr auto driveSpecLength = std::size_t {3};
    return path.size() >= driveSpecLength && path[0] == '/' && path[2] == ':';
}

SessionActivity readRunningActivity(const Miro::JSON& claude, std::uint32_t status)
{
    const auto claudeStatus = jsonfields::readStringField(claude, "status");

    if (claudeStatus == busyStatus)
        return SessionActivity::Working;

    if (claudeStatus == waitingStatus)
    {
        if (jsonfields::readStringField(claude, "waitingFor") == permissionPrompt)
            return SessionActivity::WaitingOnPermission;

        return SessionActivity::WaitingForInput;
    }

    const auto activityBits = status & ahp::SessionStatus::activityMask;

    if (activityBits == ahp::SessionStatus::inputNeeded)
        return SessionActivity::WaitingForInput;

    if (activityBits == ahp::SessionStatus::inProgress)
        return SessionActivity::Working;

    return SessionActivity::Idle;
}

SessionActivity readActivity(const Miro::JSON& claude, std::uint32_t status)
{
    const auto& isRunning = jsonfields::readField(claude, "isRunning");

    if (!isRunning.isBool() || !isRunning.asBool())
        return SessionActivity::NotRunning;

    return readRunningActivity(claude, status);
}

std::optional<long> readProcessId(const Miro::JSON& claude)
{
    const auto& processId = jsonfields::readField(claude, "pid");

    if (!processId.isNumber())
        return std::nullopt;

    return static_cast<long>(processId.asInteger());
}

const Miro::JSON& readClaudeCodeFields(const ahp::SessionSummary& summary)
{
    static const auto missing = Miro::JSON {};

    if (!summary.metadata)
        return missing;

    return jsonfields::readField(*summary.metadata, "claudeCode");
}

void readFolder(SessionRow& row, const ahp::SessionSummary& summary)
{
    if (summary.project)
    {
        row.folder = convertFileUriToPath(summary.project->uri);
        row.folderName = summary.project->displayName;
        return;
    }

    if (summary.workingDirectories && !summary.workingDirectories->empty())
        row.folder = convertFileUriToPath(summary.workingDirectories->front());
}
} // namespace

std::string convertFileUriToPath(const std::string& uri)
{
    if (!uri.starts_with(fileScheme))
        return uri;

    auto path = decodePercentEscapes(std::string_view {uri}.substr(fileScheme.size()));

    if (startsWithWindowsDrive(path))
        path.erase(0, 1);

    return path;
}

std::string readTmuxSessionName(const std::string& tmuxPane)
{
    return tmuxPane.substr(0, tmuxPane.rfind(':'));
}

SessionRow readSessionRow(const ahp::SessionSummary& summary, const std::string& machine)
{
    const auto& claude = readClaudeCodeFields(summary);
    auto row = SessionRow {};
    row.machine = machine;
    row.sessionUri = summary.resource;

    if (summary.defaultChat)
        row.chatUri = *summary.defaultChat;

    row.title = summary.title;
    row.lastPrompt = jsonfields::readStringField(claude, "lastPrompt");
    readFolder(row, summary);
    row.lastActivityMilliseconds = ahp::parseTimestamp(summary.modifiedAt).value_or(0);
    row.activity = readActivity(claude, summary.status);
    row.waitingFor = jsonfields::readStringField(claude, "waitingFor");
    row.processId = readProcessId(claude);
    row.tmuxSession = readTmuxSessionName(jsonfields::readStringField(claude, "tmuxPane"));
    row.runningIn = jsonfields::readStringField(claude, "runningIn");
    return row;
}

ActivityLabel describeActivity(SessionActivity activity)
{
    const auto found = std::ranges::find(activityLabels, activity, &ActivityLabelEntry::activity);
    return found->label;
}

bool isWaitingOnUser(SessionActivity activity)
{
    return activity == SessionActivity::WaitingOnPermission || activity == SessionActivity::WaitingForInput;
}
} // namespace term::claude
