#include "ShowUserProtocol.h"
#include "Protocol.h"

#include <string_view>

namespace term
{
namespace
{
constexpr auto requestVerb = std::string_view {"show-user"};

// The pane id and title come from argv, which cannot hold a NUL, so NUL ends
// each of them; the page is everything after the second, NULs included.
constexpr auto fieldSeparator = '\0';

std::optional<std::string> takeFieldBeforeSeparator(const std::string& payload,
                                                    std::size_t& start)
{
    const auto end = payload.find(fieldSeparator, start);

    if (end == std::string::npos)
        return std::nullopt;

    auto field = payload.substr(start, end - start);
    start = end + 1;
    return field;
}
} // namespace

std::string encodeShowUserRequest(const ShowUserRequest& request)
{
    auto payload = request.paneId;
    payload += fieldSeparator;
    payload += request.title;
    payload += fieldSeparator;
    payload += request.html;

    // An empty payload would be dropped by proto::make, so the verb line always
    // ends in a newline here.
    return std::string {requestVerb} + '\n' + payload;
}

std::optional<ShowUserRequest> decodeShowUserRequest(const std::string& message)
{
    const auto parsed = proto::parse(message);

    if (parsed.verb != requestVerb)
        return std::nullopt;

    auto start = std::size_t {0};
    auto paneId = takeFieldBeforeSeparator(parsed.payload, start);
    auto title = takeFieldBeforeSeparator(parsed.payload, start);

    if (!paneId || !title)
        return std::nullopt;

    return ShowUserRequest {std::move(*paneId), std::move(*title), parsed.payload.substr(start)};
}
} // namespace term
