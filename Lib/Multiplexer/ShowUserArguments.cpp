#include "ShowUserArguments.h"

#include <algorithm>
#include <array>
#include <string_view>
#include <utility>

namespace term::cli
{
namespace
{
// Sent whole over IPC, and over ssh for a remote pane, where a larger page
// would hold up the pane output sharing the link.
constexpr auto maximumShowUserPageBytes = std::uintmax_t {2} * 1024 * 1024;
constexpr auto maximumShowUserPageSizeText = "2 MiB";

std::optional<std::string ShowUserArguments::*> findShowUserValueField(const std::string& name)
{
    static constexpr auto fields = std::array {
        std::pair {std::string_view {"--title"}, &ShowUserArguments::title},
        std::pair {std::string_view {"--pane"}, &ShowUserArguments::paneId},
    };

    const auto found = std::ranges::find(fields, name, &decltype(fields)::value_type::first);

    if (found == fields.end())
        return std::nullopt;

    return found->second;
}

// Reads the argument at index (and its value, advancing index past it) into
// arguments; returns the usage error, or nothing.
std::string readShowUserArgument(const std::vector<std::string>& args,
                                 std::size_t& index,
                                 ShowUserArguments& arguments)
{
    const auto& arg = args[index];

    if (!arg.starts_with("--"))
    {
        if (!arguments.pagePath.empty())
            return "one page at a time: " + arg + " is a second file";

        arguments.pagePath = arg;
        return {};
    }

    const auto field = findShowUserValueField(arg);

    if (!field)
        return "unknown option: " + arg;

    if (index + 1 >= args.size())
        return arg + " needs a value";

    arguments.*(*field) = args[++index];
    return {};
}
} // namespace

ParsedShowUserArguments parseShowUserArguments(const std::vector<std::string>& args,
                                               const DefaultAskingPane& defaultPane)
{
    auto arguments = ShowUserArguments {};
    arguments.paneId = defaultPane.paneId;

    for (auto i = std::size_t {0}; i < args.size(); ++i)
    {
        auto error = readShowUserArgument(args, i, arguments);

        if (!error.empty())
            return {std::nullopt, std::move(error)};
    }

    if (arguments.pagePath.empty())
        return {std::nullopt, "no page: pass the HTML file to show, ct show-user <file.html>"};

    if (arguments.paneId.empty() && !defaultPane.isAskingWithoutPaneAllowed)
        return {std::nullopt, "no pane: run it inside a CowTerm pane or pass --pane <id>"};

    return {arguments, {}};
}

std::optional<std::string> findProblemWithPageSize(const std::string& pagePath,
                                                   std::uintmax_t pageBytes)
{
    if (pageBytes <= maximumShowUserPageBytes)
        return std::nullopt;

    return pagePath + " is " + std::to_string(pageBytes) + " bytes, more than the "
           + std::to_string(maximumShowUserPageBytes) + " bytes ("
           + maximumShowUserPageSizeText + ") ct show-user sends: make the page smaller";
}
} // namespace term::cli
