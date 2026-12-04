#pragma once

#include <functional>
#include <optional>
#include <string>

namespace term
{
// ct's exit code for a message from the running app, or nothing when the
// message is not the reply ct waits for.
using RunningAppReplyHandler = std::function<std::optional<int>(const std::string& message)>;

// Dials the running app (or the ct bridge standing in for it on a remote
// machine), sends an encoded request and runs an event loop until handleReply
// returns an exit code, which this returns. Prints unreachableMessage on
// stderr and returns 4 when the app could not be reached or went away first.
int sendToRunningAppAndWaitForReply(const std::string& encodedRequest,
                                    const std::string& unreachableMessage,
                                    const RunningAppReplyHandler& handleReply);

// sendToRunningAppAndWaitForReply for an encoded `ct notify-user` or `ct
// show-user` request, waiting until the user answers. Prints the answer as one
// line on stdout and returns 0; returns 1 when the user closed the window
// without answering.
int askRunningAppAndPrintAnswer(const std::string& encodedRequest,
                                const std::string& unreachableMessage);
} // namespace term
