#pragma once

#include "DefaultAskingPane.h"
#include "NotifyUserProtocol.h"

#include <optional>
#include <string>
#include <vector>

// The pure half of `ct notify-user`: turning arguments into a request.
// Cli.cpp does the I/O around it.
namespace term::cli
{
struct ParsedNotifyUserRequest
{
    std::optional<NotifyUserRequest> request;
    std::string usageError;
};

// --pane overrides defaultPane.
ParsedNotifyUserRequest parseNotifyUserArguments(const std::vector<std::string>& args,
                                                 const DefaultAskingPane& defaultPane);

} // namespace term::cli
