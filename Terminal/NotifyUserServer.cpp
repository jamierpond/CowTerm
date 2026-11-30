#include "NotifyUserServer.h"

#include "Command.h"
#include "NotifyUserPrompt.h"

#include <eacp/Graphics/Window/Window.h>

#include <cmath>

namespace term
{
using namespace eacp;

namespace
{
constexpr auto promptWindowWidth = 480;
constexpr auto promptWindowMinimumWidth = 320;
constexpr auto cascadeStep = 28.0f;
constexpr auto cascadeLength = 8;
} // namespace

struct NotifyUserServer::OpenPrompt
{
    OpenPrompt(const AppConfig& config, NotifyUserPromptText text)
        : prompt(config, std::move(text))
    {
        host.setBackgroundColour(toColor(themeByName(config.theme).background));
        host.setRootComponent(prompt);
    }

    void hide()
    {
        if (window != nullptr)
            window->setVisible(false);
    }

    NotifyUserPrompt prompt;
    UI::ComponentHost host;
    std::unique_ptr<Graphics::Window> window;
};

NotifyUserServer::NotifyUserServer(const AppConfig& configToUse)
    : config(configToUse)
{
    prompts.onAllClosed = [this] { promptsOpenedSinceAllClosed = 0; };
}

NotifyUserServer::~NotifyUserServer() = default;

void NotifyUserServer::closePromptFor(const void* identity)
{
    prompts.closeLater(identity);
}

void NotifyUserServer::showPromptForRequest(const Asker& asker, const NotifyUserRequest& request)
{
    const auto isAskingPaneOpen = isPaneOpen(request.paneId);
    const auto label =
        labelAskingPane(describePane(request.paneId), request.paneId, isAskingPaneOpen, request.title);

    auto text = NotifyUserPromptText {};
    text.canShowPane = isAskingPaneOpen;
    text.paneTitle = label.title;
    text.paneSubtitle = label.subtitle;
    text.content = request.content;
    text.options = request.options;
    text.allowsTypedResponse = request.allowsTypedResponse;

    auto& prompt = prompts.open(asker, std::make_unique<OpenPrompt>(config, std::move(text)));

    const auto paneId = request.paneId;
    prompt.prompt.onShowPane = [this, paneId] { onShowPane(paneId); };
    prompt.prompt.onAnswered = [this, &prompt](const std::string& answer)
    { prompts.answer(prompt, {answer}); };
    prompt.prompt.onDismissed = [this, &prompt] { prompts.answer(prompt, {}); };
    prompt.prompt.onOpenLink = [](const std::string& url) { openInBrowser(url); };

    const auto widthAsFloat = static_cast<float>(promptWindowWidth);
    const auto height = prompt.prompt.calculateHeightForWidth(widthAsFloat);

    auto options = Graphics::WindowOptions {};
    options.title = makeAskWindowTitle(label);
    options.width = promptWindowWidth;
    const auto heightInPoints = static_cast<int>(std::ceil(height));
    options.height = heightInPoints;
    options.minWidth = promptWindowMinimumWidth;
    options.minHeight = heightInPoints;
    options.isPrimary = false;
    options.alwaysOnTop = true;
    options.visibleOnAllWorkspaces = true;

    // Never steal the keyboard from whatever the user is typing into.
    options.showInactive = true;
    options.backgroundColor = toColor(themeByName(config.theme).background);
    options.onQuit = [this, &prompt] { prompts.answer(prompt, {}); };

    prompt.window = std::make_unique<Graphics::Window>(prompt.host, options);
    placeInCascade(prompt);
    prompt.prompt.grabKeyboardFocus();

    onPromptOpened(request, label.title);
}

void NotifyUserServer::placeInCascade(OpenPrompt& prompt)
{
    const auto cascadeIndex = promptsOpenedSinceAllClosed % cascadeLength;
    ++promptsOpenedSinceAllClosed;
    const auto cascadeIndexAsFloat = static_cast<float>(cascadeIndex);
    const auto cascadeOffset = cascadeStep * cascadeIndexAsFloat;
    const auto position = prompt.window->getPosition();
    prompt.window->setPosition({position.x + cascadeOffset, position.y + cascadeOffset});
}
} // namespace term
