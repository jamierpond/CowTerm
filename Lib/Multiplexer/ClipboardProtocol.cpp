#include "ClipboardProtocol.h"
#include "Protocol.h"

namespace term
{
namespace
{
constexpr auto copyRequestVerb = std::string_view {"clipboard-copy"};
constexpr auto pasteRequestVerb = std::string_view {"clipboard-paste"};
constexpr auto doneReplyVerb = std::string_view {"clipboard-done"};
constexpr auto failedReplyVerb = std::string_view {"clipboard-failed"};

constexpr auto maximumClipboardTextBytes = std::size_t {64} * 1024 * 1024;
constexpr auto maximumClipboardTextSizeText = "64 MiB";

constexpr auto copyRefusedReason = "the system clipboard did not take the text";
constexpr auto clipboardTooLargePrefix = "the clipboard's text is more than ";

// proto::make drops an empty payload, so the verb line always ends in a
// newline here and the payload after it is the text, whatever it holds.
std::string encodeVerbAndText(std::string_view verb, std::string_view text)
{
    auto message = std::string {verb};
    message += '\n';
    message += text;
    return message;
}

std::string answerCopyRequest(const proto::Message& request, const SystemClipboard& clipboard)
{
    if (!clipboard.copyText(request.payload))
        return encodeClipboardReply({{}, copyRefusedReason});

    return encodeClipboardReply({});
}

std::string answerPasteRequest(const SystemClipboard& clipboard)
{
    auto text = clipboard.getText();

    if (isClipboardTextTooLarge(text.size()))
        return encodeClipboardReply({{}, clipboardTooLargePrefix + describeClipboardSizeLimit()});

    return encodeClipboardReply({std::move(text), std::nullopt});
}
} // namespace

std::string encodeCopyToClipboardRequest(std::string_view text)
{
    return encodeVerbAndText(copyRequestVerb, text);
}

std::string encodePasteFromClipboardRequest()
{
    return std::string {pasteRequestVerb};
}

std::string encodeClipboardReply(const ClipboardReply& reply)
{
    if (reply.failureReason)
        return encodeVerbAndText(failedReplyVerb, *reply.failureReason);

    return encodeVerbAndText(doneReplyVerb, reply.text);
}

std::optional<ClipboardReply> decodeClipboardReply(const std::string& message)
{
    auto parsed = proto::parse(message);

    if (parsed.verb == doneReplyVerb)
        return ClipboardReply {std::move(parsed.payload), std::nullopt};

    if (parsed.verb == failedReplyVerb)
        return ClipboardReply {{}, std::move(parsed.payload)};

    return std::nullopt;
}

bool isClipboardTextTooLarge(std::size_t textBytes)
{
    return textBytes > maximumClipboardTextBytes;
}

std::string describeClipboardSizeLimit()
{
    return "the "
           + std::to_string(maximumClipboardTextBytes) + " bytes (" + maximumClipboardTextSizeText
           + ") ct copy and ct paste carry";
}

std::size_t getMaximumClipboardTextBytes()
{
    return maximumClipboardTextBytes;
}

std::optional<std::string> answerClipboardRequest(const std::string& encodedRequest,
                                                  const SystemClipboard& clipboard)
{
    const auto request = proto::parse(encodedRequest);

    if (request.verb == copyRequestVerb)
        return answerCopyRequest(request, clipboard);

    if (request.verb == pasteRequestVerb)
        return answerPasteRequest(clipboard);

    return std::nullopt;
}
} // namespace term
