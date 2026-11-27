#pragma once

#include "Multiplexer/UserReply.h"

#include <eacp/Graphics/Primitives/Primitives.h>

#include <functional>
#include <memory>
#include <string>

namespace term
{
struct ShowUserPage
{
    std::string windowTitle;
    std::string html;
    eacp::Graphics::Color backgroundColour;
};

// False where there is no web view to show a page in: on Linux, and on a
// Windows machine without the WebView2 runtime.
bool isAbleToShowPages();

// A `ct show-user` page in a window of its own that floats over everything
// without taking the keyboard until clicked. The page
// gets window.cowterm.respond(value); onFinished gets value as JSON, or no
// answer when the user closes the window. Per platform:
// ShowUserPageWindow-WebView.cpp on macOS and Windows,
// ShowUserPageWindow-Linux.cpp on Linux.
class ShowUserPageWindow
{
public:
    explicit ShowUserPageWindow(const ShowUserPage& page);
    ~ShowUserPageWindow();

    std::function<void(const UserReply& reply)> onFinished = [](const UserReply&) {};

    void hide();

private:
    struct Native;
    std::unique_ptr<Native> native;
};
} // namespace term
