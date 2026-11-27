#pragma once

#include <string>

namespace term
{
// Dials the running app (or the ct bridge standing in for it on a remote
// machine), sends an encoded `ct notify-user` or `ct show-user` request and
// runs an event loop until the user answers. Prints the answer as one line on
// stdout and returns 0; returns 1 when the user closed the window without
// answering; prints unreachableMessage on stderr and returns 4 when the app
// could not be reached or went away first.
int askRunningAppAndPrintAnswer(const std::string& encodedRequest,
                                const std::string& unreachableMessage);
} // namespace term
