#include "UserReply.h"
#include "Protocol.h"

#include <string_view>

namespace term
{
namespace
{
constexpr auto answeredVerb = std::string_view {"answered"};
constexpr auto dismissedVerb = std::string_view {"dismissed"};
} // namespace

std::string encodeUserReply(const UserReply& reply)
{
    if (!reply.answer)
        return std::string {dismissedVerb};

    return std::string {answeredVerb} + '\n' + *reply.answer;
}

std::optional<UserReply> decodeUserReply(const std::string& message)
{
    const auto parsed = proto::parse(message);

    if (parsed.verb == dismissedVerb)
        return UserReply {};

    if (parsed.verb == answeredVerb)
        return UserReply {parsed.payload};

    return std::nullopt;
}
} // namespace term
