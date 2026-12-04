#include "RunningAppClient.h"

#include "Protocol.h"
#include "UserReply.h"

#include <eacp/Core/App/App.h>
#include <eacp/Network/IPC/Messenger.h>

#include <cstdio>
#include <memory>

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

int printAnswerAndGetExitCode(const UserReply& reply)
{
    if (!reply.answer)
        return exitClosedWithoutAnswer;

    std::printf("%s\n", reply.answer->c_str());
    std::fflush(stdout);
    return exitAnswered;
}

struct RunningAppDialer
{
    RunningAppDialer(std::string encodedRequestToSend,
                     std::string unreachableMessageToPrint,
                     RunningAppReplyHandler handleReplyWith)
        : encodedRequest(std::move(encodedRequestToSend))
        , unreachableMessage(std::move(unreachableMessageToPrint))
        , handleReply(std::move(handleReplyWith))
    {
        // ct shares the app's bundle, so without this it would get a Dock tile.
        Apps::setDockIconVisible(false);

        messenger->onConnected = [this] { messenger->send(encodedRequest); };

        messenger->onMessage = [this](const std::string& body)
        {
            if (finished)
                return;

            if (const auto exitCode = handleReply(body))
                finish(*exitCode);
        };

        messenger->onDisconnected = [this]
        {
            if (finished)
                return;

            std::fprintf(stderr, "%s\n", unreachableMessage.c_str());
            finish(exitAppUnreachable);
        };
    }

    void finish(int exitCode)
    {
        finished = true;
        Apps::quit(exitCode);
    }

    std::string encodedRequest;
    std::string unreachableMessage;
    RunningAppReplyHandler handleReply;
    bool finished = false;
    std::unique_ptr<IPC::Messenger> messenger =
        std::make_unique<IPC::Messenger>(proto::appServerName(), dialTimeout);
};
} // namespace

int sendToRunningAppAndWaitForReply(const std::string& encodedRequest,
                                    const std::string& unreachableMessage,
                                    const RunningAppReplyHandler& handleReply)
{
    return Apps::run<RunningAppDialer>(encodedRequest, unreachableMessage, handleReply);
}

int askRunningAppAndPrintAnswer(const std::string& encodedRequest,
                                const std::string& unreachableMessage)
{
    return sendToRunningAppAndWaitForReply(
        encodedRequest,
        unreachableMessage,
        [](const std::string& message) -> std::optional<int>
        {
            const auto reply = decodeUserReply(message);

            if (!reply)
                return std::nullopt;

            return printAnswerAndGetExitCode(*reply);
        });
}
} // namespace term
