#include "ShowUserPageWindow.h"

#include "Command.h"

#include <eacp/Graphics/Window/Window.h>
#include <eacp/WebView/WebView.h>

#include <array>
#include <string>

namespace term
{
using namespace eacp;

namespace
{
constexpr auto pageWindowWidth = 720;
constexpr auto pageWindowHeight = 560;
constexpr auto pageWindowMinimumWidth = 320;
constexpr auto pageWindowMinimumHeight = 240;
constexpr auto respondMessageName = "cowtermRespond";
constexpr auto openLinkMessageName = "cowtermOpenLink";
constexpr auto schemesOpenedInTheBrowser = std::array {"http://", "https://", "mailto:"};

// Installed before the page's own scripts. JSON.stringify never writes a line
// break, so what ct prints is always one line.
constexpr auto cowtermObjectScript = R"JS((function () {
    if (window.cowterm) return;
    function respond(value) {
        var json = JSON.stringify(value === undefined ? null : value);
        window.webkit.messageHandlers.cowtermRespond.postMessage(json === undefined ? "null" : json);
    }
    Object.defineProperty(window, "cowterm", { value: Object.freeze({ respond: respond }) });
})();)JS";

// A link to a web page or an email address opens in the user's browser: the
// page window has no address bar or back button, and none of their logins.
constexpr auto openLinksInBrowserScript = R"JS((function () {
    function isOpenedInTheBrowser(url) {
        return /^(https?:\/\/|mailto:)/i.test(url);
    }
    function openInBrowser(url) {
        window.webkit.messageHandlers.cowtermOpenLink.postMessage(String(url));
    }
    document.addEventListener("click", function (event) {
        var link = event.target.closest ? event.target.closest("a[href]") : null;
        if (!link || !isOpenedInTheBrowser(link.href)) return;
        event.preventDefault();
        openInBrowser(link.href);
    }, true);
    var openInPage = window.open;
    window.open = function (url) {
        if (!isOpenedInTheBrowser(String(url))) return openInPage.apply(window, arguments);
        openInBrowser(url);
        return null;
    };
})();)JS";

bool isOpenedInTheBrowser(const std::string& url)
{
    for (const auto& scheme: schemesOpenedInTheBrowser)
        if (url.starts_with(scheme))
            return true;

    return false;
}

void openLinkInBrowser(const std::string& url)
{
    if (isOpenedInTheBrowser(url))
        openInBrowser(url);
}

Graphics::WebView::Options makeWebViewOptions()
{
    auto options = Graphics::WebView::Options {};

    // Nothing a page stores outlives its window, and WebKit's network process
    // goes with it rather than lingering for the app's lifetime.
    options.ephemeralSession = true;
    return options;
}
} // namespace

bool isAbleToShowPages()
{
    return Graphics::WebView::isRuntimeAvailable();
}

struct ShowUserPageWindow::Native
{
    Native(const ShowUserPage& page, ShowUserPageWindow& owner)
        : window(webView, makeWindowOptions(page, owner))
    {
        webView.addUserScript(cowtermObjectScript, true);
        webView.addScriptMessageHandler(respondMessageName,
                                        [&owner](const std::string& json)
                                        { owner.onFinished(UserReply {json}); });
        webView.addUserScript(openLinksInBrowserScript, true);
        webView.addScriptMessageHandler(openLinkMessageName, openLinkInBrowser);
        webView.loadHTML(page.html);
        webView.focusContent();
    }

    static Graphics::WindowOptions makeWindowOptions(const ShowUserPage& page,
                                                     ShowUserPageWindow& owner)
    {
        auto options = Graphics::WindowOptions {};
        options.title = page.windowTitle;
        options.width = pageWindowWidth;
        options.height = pageWindowHeight;
        options.minWidth = pageWindowMinimumWidth;
        options.minHeight = pageWindowMinimumHeight;
        options.isPrimary = false;
        options.alwaysOnTop = true;
        options.visibleOnAllWorkspaces = true;

        // Keys typed into another app must not land in the page and answer it.
        options.showInactive = true;
        options.backgroundColor = page.backgroundColour;
        options.onQuit = [&owner] { owner.onFinished(UserReply {}); };
        return options;
    }

    Graphics::WebView webView {makeWebViewOptions()};
    Graphics::Window window;
};

ShowUserPageWindow::ShowUserPageWindow(const ShowUserPage& page)
    : native(std::make_unique<Native>(page, *this))
{
}

ShowUserPageWindow::~ShowUserPageWindow() = default;

void ShowUserPageWindow::hide()
{
    native->window.setVisible(false);
}
} // namespace term
