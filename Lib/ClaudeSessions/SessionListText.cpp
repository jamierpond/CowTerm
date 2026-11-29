#include "SessionListText.h"

#include <Multiplexer/AgeText.h>

#include <array>
#include <string_view>

namespace term::claude
{
namespace
{
constexpr auto homeParents = std::array {std::string_view {"/Users/"}, std::string_view {"/home/"}};
constexpr auto paneMark = "▣ in a pane";
constexpr auto separator = " · ";
constexpr auto untitled = "(no prompt yet)";

std::string chooseTitle(const SessionRow& row)
{
    if (!row.title.empty())
        return row.title;

    if (!row.lastPrompt.empty())
        return row.lastPrompt;

    return untitled;
}

std::string describePlace(const SessionRow& row)
{
    if (row.folder.empty())
        return row.machine;

    return row.machine + separator + shortenHomeFolder(row.folder);
}
} // namespace

std::string shortenHomeFolder(const std::string& folder)
{
    for (const auto parent: homeParents)
    {
        if (!folder.starts_with(parent))
            continue;

        const auto userEnd = folder.find('/', parent.size());

        if (userEnd == std::string::npos)
            return "~";

        return "~" + folder.substr(userEnd);
    }

    return folder;
}

SessionRowText describeSessionRow(const ListedSession& session, std::int64_t nowMilliseconds)
{
    const auto& row = session.row;
    const auto label = describeActivity(row.activity);
    auto text = SessionRowText {};
    text.status = std::string {label.glyph} + " " + std::string {label.words};
    text.title = chooseTitle(row);
    text.place = describePlace(row);

    if (row.lastActivityMilliseconds > 0)
        text.age = describeLastUseAge(nowMilliseconds - row.lastActivityMilliseconds);

    if (session.paneId)
        text.paneMark = paneMark;

    return text;
}
} // namespace term::claude
