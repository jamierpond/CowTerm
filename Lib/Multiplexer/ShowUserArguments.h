#pragma once

#include "DefaultAskingPane.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// The pure half of `ct show-user <file.html> [--title <text>] [--pane <id>]`:
// turning arguments into what to read and send. ShowUserCommand.cpp does the
// I/O around it.
namespace term::cli
{
struct ShowUserArguments
{
    std::string pagePath;
    std::string title;
    std::string paneId;
};

struct ParsedShowUserArguments
{
    std::optional<ShowUserArguments> arguments;
    std::string usageError;
};

// --pane overrides defaultPane.
ParsedShowUserArguments parseShowUserArguments(const std::vector<std::string>& args,
                                               const DefaultAskingPane& defaultPane);

// The sentence ct prints when a page is larger than ct show-user sends, or
// nothing when it fits.
std::optional<std::string> findProblemWithPageSize(const std::string& pagePath,
                                                   std::uintmax_t pageBytes);
} // namespace term::cli
