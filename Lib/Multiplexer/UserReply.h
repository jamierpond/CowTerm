#pragma once

#include <optional>
#include <string>

namespace term
{
// What the running app answers `ct notify-user` and `ct show-user`: the
// chosen option, typed text or page's JSON, or nothing when the user closed
// the window without answering.
struct UserReply
{
    std::optional<std::string> answer;
};

std::string encodeUserReply(const UserReply& reply);
std::optional<UserReply> decodeUserReply(const std::string& message);
} // namespace term
