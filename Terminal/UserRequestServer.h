#pragma once

#include <functional>
#include <memory>
#include <string>

namespace eacp::IPC
{
class Messenger;
class MessageServer;
} // namespace eacp::IPC

namespace term
{
// Whoever asked, identified by an address that stays unique while the request
// is open (a local ct's Messenger, a remote request's token), and how to send
// it the encoded reply.
struct Asker
{
    const void* identity = nullptr;
    std::function<void(const std::string& encodedReply)> sendReply;
};

// Serves proto::appServerName(), which a local `ct notify-user` or `ct
// show-user` dials, and hands on each request it sends undecoded. Main-thread
// object.
class UserRequestServer
{
public:
    UserRequestServer();
    ~UserRequestServer();

    std::function<void(const Asker& asker, const std::string& encodedRequest)> onRequest =
        [](const Asker&, const std::string&) {};

    // The ct went away (answered, Ctrl-C): whatever it asked for goes too.
    std::function<void(const void* identity)> onAskerGone = [](const void*) {};

private:
    void adoptClient(eacp::IPC::Messenger& messenger);

    std::unique_ptr<eacp::IPC::MessageServer> server;
};
} // namespace term
