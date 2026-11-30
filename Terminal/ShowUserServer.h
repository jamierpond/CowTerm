#pragma once

#include "AskerWindows.h"
#include "AskingPane.h"
#include "ShowUserPageWindow.h"
#include "Multiplexer/Config.h"
#include "Multiplexer/ShowUserProtocol.h"

#include <functional>
#include <optional>
#include <string>

namespace term
{
// The app's end of `ct show-user`: one page window per request, answering the
// ct that asked with what the page passed to cowterm.respond, or as closed
// when the user closes the window. A ct that goes away (Ctrl-C) takes its
// window with it. Main-thread object.
class ShowUserServer
{
public:
    explicit ShowUserServer(const AppConfig& configToUse);

    std::function<bool(const std::string& paneId)> isPaneOpen = [](const std::string&) { return false; };

    std::function<std::optional<AskingPaneLabel>(const std::string& paneId)> describePane =
        [](const std::string&) { return std::nullopt; };

    void showPageForRequest(const Asker& asker, const ShowUserRequest& request);

    // The asker went away (Ctrl-C, link lost): its window goes too.
    void closePageFor(const void* identity);

private:
    const AppConfig& config;
    AskerWindows<ShowUserPageWindow> pages;
};
} // namespace term
