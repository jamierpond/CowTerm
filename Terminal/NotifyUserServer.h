#pragma once

#include "AskerWindows.h"
#include "AskingPane.h"
#include "Multiplexer/Config.h"
#include "Multiplexer/NotifyUserProtocol.h"

#include <functional>
#include <memory>
#include <string>

namespace term
{
// The app's end of `ct notify-user`: one always-on-top prompt window per
// request, answering the ct that asked when the user picks. A ct that goes
// away (Ctrl-C) takes its window with it. Main-thread object.
class NotifyUserServer
{
public:
    explicit NotifyUserServer(const AppConfig& configToUse);
    ~NotifyUserServer();

    std::function<bool(const std::string& paneId)> isPaneOpen = [](const std::string&) { return false; };

    std::function<std::optional<AskingPaneLabel>(const std::string& paneId)> describePane =
        [](const std::string&) { return std::nullopt; };

    std::function<void(const std::string& paneId)> onShowPane =
        [](const std::string&) {};

    // A prompt just opened, titled as given; where the app rings back.
    std::function<void(const NotifyUserRequest& request, const std::string& title)>
        onPromptOpened = [](const NotifyUserRequest&, const std::string&) {};

    void showPromptForRequest(const Asker& asker, const NotifyUserRequest& request);

    // The asker went away (Ctrl-C, link lost): its window goes too.
    void closePromptFor(const void* identity);

private:
    struct OpenPrompt;

    void placeInCascade(OpenPrompt& prompt);

    const AppConfig& config;
    int promptsOpenedSinceAllClosed = 0;
    AskerWindows<OpenPrompt> prompts;
};
} // namespace term
