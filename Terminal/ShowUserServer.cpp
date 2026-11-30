#include "ShowUserServer.h"

#include "Emulator/Debug.h"

namespace term
{
ShowUserServer::ShowUserServer(const AppConfig& configToUse)
    : config(configToUse)
{
}

void ShowUserServer::showPageForRequest(const Asker& asker, const ShowUserRequest& request)
{
    if (!isAbleToShowPages())
    {
        debugLog("[show-user] no web view on this machine; answering as closed\n");
        asker.sendReply(encodeUserReply({}));
        return;
    }

    const auto label = labelAskingPane(describePane(request.paneId), request.paneId, isPaneOpen(request.paneId), request.title);
    const auto page = ShowUserPage {makeAskWindowTitle(label),
                                    request.html,
                                    toColor(themeByName(config.theme).background)};

    auto& window = pages.open(asker, std::make_unique<ShowUserPageWindow>(page));
    window.onFinished = [this, &window](const UserReply& reply) { pages.answer(window, reply); };
}

void ShowUserServer::closePageFor(const void* identity)
{
    pages.closeLater(identity);
}
} // namespace term
