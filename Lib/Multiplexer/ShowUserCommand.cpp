#include "ShowUserCommand.h"

#include "RunningAppClient.h"
#include "ShowUserArguments.h"
#include "ShowUserProtocol.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <system_error>

namespace term::cli
{
namespace
{
constexpr int exitUsage = 2;
constexpr auto unreachableMessage =
    "ct show-user: CowTerm is not running here or attached to this machine, or it "
    "went away before the page answered";

int failShowUser(const std::string& message)
{
    std::fprintf(stderr, "ct show-user: %s\n", message.c_str());
    return exitUsage;
}

std::optional<std::string> readWholeFile(const std::string& path)
{
    auto file = std::ifstream {path, std::ios::binary};

    if (!file)
        return std::nullopt;

    return std::string {std::istreambuf_iterator<char> {file}, std::istreambuf_iterator<char> {}};
}
} // namespace

int runShowUserCommand(const std::vector<std::string>& args, const DefaultAskingPane& defaultPane)
{
    const auto parsed = parseShowUserArguments(args, defaultPane);

    if (!parsed.arguments)
        return failShowUser(parsed.usageError + " (see ct help)");

    const auto& arguments = *parsed.arguments;
    auto sizeError = std::error_code {};
    const auto pageBytes = std::filesystem::file_size(arguments.pagePath, sizeError);

    if (sizeError)
        return failShowUser("cannot read " + arguments.pagePath + ": " + sizeError.message());

    if (const auto problem = findProblemWithPageSize(arguments.pagePath, pageBytes))
        return failShowUser(*problem);

    auto html = readWholeFile(arguments.pagePath);

    if (!html)
        return failShowUser("cannot read " + arguments.pagePath);

    const auto request = ShowUserRequest {arguments.paneId, arguments.title, std::move(*html)};
    return askRunningAppAndPrintAnswer(encodeShowUserRequest(request), unreachableMessage);
}
} // namespace term::cli
