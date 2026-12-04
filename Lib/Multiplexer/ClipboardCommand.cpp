#include "ClipboardCommand.h"

#include "ClipboardProtocol.h"
#include "RunningAppClient.h"
#include "StandardStreams.h"

#include <cstdio>
#include <optional>

namespace term::cli
{
namespace
{
constexpr int exitOk = 0;
constexpr int exitFail = 1;
constexpr int exitUsage = 2;

constexpr auto copyUnreachableMessage =
    "ct copy: CowTerm is not running here or attached to this machine, or it went away "
    "before answering";
constexpr auto pasteUnreachableMessage =
    "ct paste: CowTerm is not running here or attached to this machine, or it went away "
    "before answering";
constexpr auto standardInputTooLargePrefix = "standard input is more than ";

int failWithMessage(const std::string& command, const std::string& message, int exitCode)
{
    std::fprintf(stderr, "ct %s: %s\n", command.c_str(), message.c_str());
    return exitCode;
}

int failWithArgumentsGiven(const std::string& command, const std::string& hint)
{
    return failWithMessage(command, "takes no arguments; " + hint + " (see ct help)", exitUsage);
}

std::optional<int> finishCopyOnReply(const std::string& message)
{
    const auto reply = decodeClipboardReply(message);

    if (!reply)
        return std::nullopt;

    if (reply->failureReason)
        return failWithMessage("copy", *reply->failureReason, exitFail);

    return exitOk;
}

std::optional<int> writeTextOnReply(const std::string& message)
{
    const auto reply = decodeClipboardReply(message);

    if (!reply)
        return std::nullopt;

    if (reply->failureReason)
        return failWithMessage("paste", *reply->failureReason, exitFail);

    if (!bridge::writeAllToStandardOutput(reply->text))
        return exitFail;

    return exitOk;
}
} // namespace

int runCopyCommand(const std::vector<std::string>& args)
{
    if (!args.empty())
        return failWithArgumentsGiven("copy", "pipe the text in, e.g. echo hi | ct copy");

    bridge::prepareStandardStreams();
    const auto text = bridge::readStandardInputToEnd(getMaximumClipboardTextBytes());

    if (!text)
        return failWithMessage("copy", "cannot read standard input", exitFail);

    if (isClipboardTextTooLarge(text->size()))
        return failWithMessage("copy", standardInputTooLargePrefix + describeClipboardSizeLimit(), exitUsage);

    return sendToRunningAppAndWaitForReply(
        encodeCopyToClipboardRequest(*text), copyUnreachableMessage, finishCopyOnReply);
}

int runPasteCommand(const std::vector<std::string>& args)
{
    if (!args.empty())
        return failWithArgumentsGiven("paste", "redirect its output instead, e.g. ct paste > file");

    bridge::prepareStandardStreams();
    return sendToRunningAppAndWaitForReply(
        encodePasteFromClipboardRequest(), pasteUnreachableMessage, writeTextOnReply);
}
} // namespace term::cli
