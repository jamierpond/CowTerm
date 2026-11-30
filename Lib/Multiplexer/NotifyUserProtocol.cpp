#include "NotifyUserProtocol.h"
#include "Protocol.h"
#include "TextLayout.h"

namespace term
{
namespace
{
constexpr auto requestVerb = std::string_view {"notify-user"};
// Every window has an answer field now. The field stays in the message, saying
// yes, so an app older than this ct shows one too.
constexpr auto typedResponseAllowed = std::string_view {"1"};

// Every field comes from argv, which cannot hold a NUL, so NUL separates them.
constexpr auto fieldSeparator = '\0';

constexpr auto paneIdField = std::size_t {0};
constexpr auto titleField = std::size_t {1};
// Field 2 is the answer-field flag above, which nothing reads any more.
constexpr auto contentField = std::size_t {3};
constexpr auto firstOptionField = std::size_t {4};
} // namespace

std::string encodeNotifyUserRequest(const NotifyUserRequest& request)
{
    auto payload = request.paneId;
    payload += fieldSeparator;
    payload += request.title;
    payload += fieldSeparator;
    payload += typedResponseAllowed;
    payload += fieldSeparator;
    payload += request.content;

    for (const auto& option: request.options)
    {
        payload += fieldSeparator;
        payload += option;
    }

    // An empty payload would be dropped by proto::make, so the verb line always
    // ends in a newline here.
    return std::string {requestVerb} + '\n' + payload;
}

std::optional<NotifyUserRequest> decodeNotifyUserRequest(const std::string& message)
{
    const auto parsed = proto::parse(message);

    if (parsed.verb != requestVerb)
        return std::nullopt;

    const auto fields = splitAtSeparator(parsed.payload, fieldSeparator);

    if (fields.size() < firstOptionField)
        return std::nullopt;

    auto request = NotifyUserRequest {};
    request.paneId = fields[paneIdField];
    request.title = fields[titleField];
    request.content = fields[contentField];

    for (auto index = firstOptionField; index < fields.size(); ++index)
        request.options.push_back(fields[index]);

    return request;
}
} // namespace term
