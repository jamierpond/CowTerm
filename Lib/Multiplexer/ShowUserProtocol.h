#pragma once

#include <optional>
#include <string>

namespace term
{
// What `ct show-user` asks the running app to show: one self-contained HTML
// page, in a window of its own.
struct ShowUserRequest
{
    std::string paneId;
    std::string title;
    std::string html;
};

std::string encodeShowUserRequest(const ShowUserRequest& request);
std::optional<ShowUserRequest> decodeShowUserRequest(const std::string& message);
} // namespace term
