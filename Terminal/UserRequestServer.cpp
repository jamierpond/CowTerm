#include "UserRequestServer.h"

#include "Multiplexer/Protocol.h"

#include "Emulator/Debug.h"

#include <eacp/Network/IPC/Messenger.h>

namespace term
{
using namespace eacp;

UserRequestServer::UserRequestServer()
{
    try
    {
        server = std::make_unique<IPC::MessageServer>(proto::appServerName());
        server->onClient = [this](IPC::Messenger& messenger) { adoptClient(messenger); };
    }
    catch (const std::exception& error)
    {
        debugLog("[user-request] cannot serve %s: %s\n",
                 proto::appServerName().c_str(),
                 error.what());
    }
}

UserRequestServer::~UserRequestServer() = default;

void UserRequestServer::adoptClient(IPC::Messenger& messenger)
{
    messenger.onMessage = [this, &messenger](const std::string& body)
    {
        const auto asker =
            Asker {&messenger, [&messenger](const std::string& reply) { messenger.send(reply); }};
        onRequest(asker, body);
    };

    messenger.onDisconnected = [this, &messenger] { onAskerGone(&messenger); };
}
} // namespace term
