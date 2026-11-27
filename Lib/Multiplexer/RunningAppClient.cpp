#include "RunningAppClient.h"

#include "Protocol.h"
#include "UserReply.h"

#include <eacp/Core/App/App.h>
#include <eacp/Network/IPC/Messenger.h>

#include <cstdio>
#include <memory>
#include <optional>

namespace term
{
using namespace eacp;

namespace
{
// The app is either up and serving or not; a long dial only delays the error.
constexpr auto dialTimeout = Time::MS {1500};

constexpr int exitAnswered = 0;
constexpr int exitClosedWithoutAnswer = 1;
constexpr int exitAppUnreachable = 4;

int printAnswerAndGetExitCode(const std::optional<UserReply>& reply,
                              const std::string& unreachableMessage)
{
    if (!reply)
    {
        std::fprintf(stderr, "%s\n", unreachableMessage.c_str());
        return exitAppUnreachable;
    }

    if (!reply->answer)
        return exitClosedWithoutAnswer;

    std::printf("%s\n", reply->answer->c_str());
    std::fflush(stdout);
    return exitAnswered;
}

struct RunningAppDialer
{
    RunningAppDialer(std::string encodedRequestToSend, std::string unreachableMessageToPrint)
        : encodedRequest(std::move(encodedRequestToSend))
        , unreachableMessage(std::move(unreachableMessageToPrint))
    {
        // ct shares the app's bundle, so without this it would get a Dock tile.
        Apps::setDockIconVisible(false);

        messenger->onConnected = [this] { messenger->send(encodedRequest); };

        messenger->onMessage = [this](const std::string& body)
        {
            if (const auto reply = decodeUserReply(body))
                finish(reply);
        };

        messenger->onDisconnected = [this] { finish(std::nullopt); };
    }

    void finish(const std::optional<UserReply>& reply)
    {
        if (finished)
            return;

        finished = true;
        Apps::quit(printAnswerAndGetExitCode(reply, unreachableMessage));
    }

    std::string encodedRequest;
    std::string unreachableMessage;
    bool finished = false;
    std::unique_ptr<IPC::Messenger> messenger =
        std::make_unique<IPC::Messenger>(proto::appServerName(), dialTimeout);
};
} // namespace

int askRunningAppAndPrintAnswer(const std::string& encodedRequest,
                                const std::string& unreachableMessage)
{
    return Apps::run<RunningAppDialer>(encodedRequest, unreachableMessage);
}
} // namespace term
