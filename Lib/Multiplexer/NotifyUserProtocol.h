#pragma once

#include <optional>
#include <string>
#include <vector>

namespace term
{
// What `ct notify-user` asks the running app to show.
struct NotifyUserRequest
{
    std::string paneId;
    std::string title;
    std::string content;
    std::vector<std::string> options;
    bool allowsTypedResponse = false;
};

std::string encodeNotifyUserRequest(const NotifyUserRequest& request);
std::optional<NotifyUserRequest> decodeNotifyUserRequest(const std::string& message);
} // namespace term
