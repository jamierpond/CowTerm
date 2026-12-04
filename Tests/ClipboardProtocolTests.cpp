#include "Multiplexer/BridgeFraming.h"
#include "Multiplexer/ClipboardProtocol.h"
#include "Multiplexer/NotifyUserProtocol.h"
#include "Multiplexer/Protocol.h"

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace term;

namespace
{
constexpr auto remoteRequestId = "7";
constexpr auto largePayloadBytes = std::size_t {8} * 1024 * 1024;
constexpr auto sshChunkBytes = std::size_t {65536};

struct FakeClipboard
{
    SystemClipboard getSystemClipboard()
    {
        return {[this](std::string_view copied)
                {
                    text = copied;
                    return isTakingText;
                },
                [this] { return text; }};
    }

    std::string text;
    bool isTakingText = true;
};

std::string makeTextWithEveryByteValue()
{
    auto text = std::string {"line one\nnaïve café · 日本語 🐄\r\n\ttabbed\n"};
    constexpr auto byteValues = 256;

    for (auto value = 0; value < byteValues; ++value)
        text += static_cast<char>(value);

    return text + "\n\n";
}

std::string makeLargeText()
{
    const auto pattern = makeTextWithEveryByteValue();
    auto text = std::string {};

    while (text.size() < largePayloadBytes)
        text += pattern;

    return text;
}

// One message over the remote route: wrapped as the bridge wraps it, framed,
// and read back in ssh-sized chunks on the app's side.
std::string carryOverBridge(const std::string& message)
{
    const auto frame = bridge::encodeFrame(message);
    auto decoder = bridge::FrameDecoder {};
    auto received = std::vector<std::string> {};

    for (auto start = std::size_t {0}; start < frame.size(); start += sshChunkBytes)
    {
        const auto chunk = std::string_view {frame}.substr(start, sshChunkBytes);

        for (auto& whole: decoder.append(chunk))
            received.push_back(std::move(whole));
    }

    check(received.size() == 1, "one frame in, one message out");
    return received.empty() ? std::string {} : received.front();
}

// Request from a remote ct to the app and its reply back, as nu-request and
// nu-reply carry them.
std::optional<ClipboardReply> askOverRemoteRoute(const std::string& encodedRequest,
                                                 const SystemClipboard& clipboard)
{
    const auto arrived =
        proto::parse(carryOverBridge(proto::make("nu-request", {remoteRequestId}, encodedRequest)));
    const auto reply = answerClipboardRequest(arrived.payload, clipboard);

    if (!reply)
        return std::nullopt;

    const auto returned = proto::parse(carryOverBridge(proto::make("nu-reply", {remoteRequestId}, *reply)));
    return decodeClipboardReply(returned.payload);
}

void checkCopyThenPasteKeepsEveryByte(const std::string& text)
{
    auto clipboard = FakeClipboard {};

    const auto copied = askOverRemoteRoute(encodeCopyToClipboardRequest(text), clipboard.getSystemClipboard());
    check(copied.has_value() && !copied->failureReason);
    check(clipboard.text == text, "the clipboard holds the bytes ct copy read");

    const auto pasted = askOverRemoteRoute(encodePasteFromClipboardRequest(), clipboard.getSystemClipboard());
    check(pasted.has_value() && !pasted->failureReason);
    check(pasted->text == text, "ct paste gets the same bytes back");
}
} // namespace

auto tLocalCopyKeepsEveryByte = test("ClipboardProtocol/localCopyKeepsEveryByte") = []
{
    const auto text = makeTextWithEveryByteValue();
    auto clipboard = FakeClipboard {};

    const auto reply = answerClipboardRequest(encodeCopyToClipboardRequest(text), clipboard.getSystemClipboard());

    check(decodeClipboardReply(reply.value_or("")).has_value());
    check(clipboard.text == text);
};

auto tCopyThenPasteOverRemoteRoute = test("ClipboardProtocol/copyThenPasteOverRemoteRoute") = []
{
    checkCopyThenPasteKeepsEveryByte(makeTextWithEveryByteValue());
    checkCopyThenPasteKeepsEveryByte("hi\n");
    checkCopyThenPasteKeepsEveryByte("");
};

auto tLargeTextOverRemoteRoute = test("ClipboardProtocol/largeTextOverRemoteRoute") = []
{
    const auto text = makeLargeText();

    check(!isClipboardTextTooLarge(text.size()));
    checkCopyThenPasteKeepsEveryByte(text);
};

auto tEmptyClipboardPastesNothing = test("ClipboardProtocol/emptyClipboardPastesNothing") = []
{
    auto clipboard = FakeClipboard {};
    const auto pasted = askOverRemoteRoute(encodePasteFromClipboardRequest(), clipboard.getSystemClipboard());

    check(pasted.has_value() && !pasted->failureReason);
    check(pasted->text.empty());
};

auto tRefusedCopyFails = test("ClipboardProtocol/refusedCopyFails") = []
{
    auto clipboard = FakeClipboard {};
    clipboard.isTakingText = false;

    const auto copied = askOverRemoteRoute(encodeCopyToClipboardRequest("hi"), clipboard.getSystemClipboard());

    check(copied.has_value() && copied->failureReason.has_value());
};

auto tTooLargeClipboardFailsPaste = test("ClipboardProtocol/tooLargeClipboardFailsPaste") = []
{
    auto clipboard = FakeClipboard {};
    clipboard.text = std::string(getMaximumClipboardTextBytes() + 1, 'x');

    const auto reply = answerClipboardRequest(encodePasteFromClipboardRequest(), clipboard.getSystemClipboard());
    const auto pasted = decodeClipboardReply(reply.value_or(""));

    check(pasted.has_value() && pasted->failureReason.has_value());
    check(pasted->failureReason->find("64 MiB") != std::string::npos, "says what the limit is");
    check(pasted->text.empty(), "sends none of the text");
};

auto tSizeLimitIsInclusive = test("ClipboardProtocol/sizeLimitIsInclusive") = []
{
    check(!isClipboardTextTooLarge(getMaximumClipboardTextBytes()));
    check(isClipboardTextTooLarge(getMaximumClipboardTextBytes() + 1));
};

auto tIgnoresOtherRequests = test("ClipboardProtocol/ignoresOtherRequests") = []
{
    auto clipboard = FakeClipboard {};
    const auto notifyUser = encodeNotifyUserRequest({"abc", "", "hi", {}});

    check(!answerClipboardRequest(notifyUser, clipboard.getSystemClipboard()).has_value());
    check(!decodeClipboardReply("answered\nhi").has_value(), "a notify-user reply is not a clipboard one");
};
