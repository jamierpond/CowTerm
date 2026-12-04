#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

// `ct copy` and `ct paste`: requests that travel the same route as `ct
// notify-user` to the running app (or the ct bridge standing in for it on a
// remote machine), which reads or writes the clipboard of the machine showing
// CowTerm's window. Text travels byte for byte.
namespace term
{
std::string encodeCopyToClipboardRequest(std::string_view text);
std::string encodePasteFromClipboardRequest();

// What the app answers a copy or paste request: the clipboard's text for a
// paste (empty for a copy), or why it could not be done.
struct ClipboardReply
{
    std::string text;
    std::optional<std::string> failureReason;
};

std::string encodeClipboardReply(const ClipboardReply& reply);
std::optional<ClipboardReply> decodeClipboardReply(const std::string& message);

// Text larger than this is refused rather than sent: it travels whole in one
// message, over ssh for a remote pane, where it holds up the pane output
// sharing the link.
bool isClipboardTextTooLarge(std::size_t textBytes);

// "the 67108864 bytes (64 MiB) ct copy and ct paste carry", for saying what
// text is more than.
std::string describeClipboardSizeLimit();

// The most bytes of text ct copy and ct paste carry.
std::size_t getMaximumClipboardTextBytes();

// The clipboard of the machine the app runs on, passed in so tests can stand
// in for it.
struct SystemClipboard
{
    std::function<bool(std::string_view text)> copyText;
    std::function<std::string()> getText;
};

// The app's encoded reply to a copy or paste request, having copied to or read
// from clipboard; nothing when encodedRequest is neither.
std::optional<std::string> answerClipboardRequest(const std::string& encodedRequest,
                                                  const SystemClipboard& clipboard);
} // namespace term
