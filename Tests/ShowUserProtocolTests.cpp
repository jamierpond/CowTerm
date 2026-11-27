#include "Multiplexer/NotifyUserProtocol.h"
#include "Multiplexer/ShowUserProtocol.h"

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace term;

auto tShowUserRequestRoundTrips = test("ShowUserProtocol/requestRoundTrips") = []
{
    auto request = ShowUserRequest {};
    request.paneId = "0123456789abcdef";
    request.title = "tamber-web · pick a layout";
    request.html = "<!doctype html>\n<p>first line</p>\n<script>cowterm.respond(1)</script>\n";

    const auto decoded = decodeShowUserRequest(encodeShowUserRequest(request));

    check(decoded.has_value());
    check(decoded->paneId == request.paneId);
    check(decoded->title == request.title);
    check(decoded->html == request.html, "multi-line html survives");
};

auto tPageKeepsNulBytes = test("ShowUserProtocol/pageKeepsNulBytes") = []
{
    auto request = ShowUserRequest {};
    request.paneId = "abc";
    request.html = std::string {"before\0after\0", 13};

    const auto decoded = decodeShowUserRequest(encodeShowUserRequest(request));

    check(decoded.has_value());
    check(decoded->title.empty());
    check(decoded->html == request.html, "a NUL in the page does not split it");
};

auto tEmptyPageRoundTrips = test("ShowUserProtocol/emptyPageRoundTrips") = []
{
    const auto decoded = decodeShowUserRequest(encodeShowUserRequest({"abc", "", ""}));

    check(decoded.has_value());
    check(decoded->html.empty());
};

auto tRejectsOtherRequests = test("ShowUserProtocol/rejectsOtherMessages") = []
{
    check(!decodeShowUserRequest("spawn abc 80 24").has_value());
    check(!decodeShowUserRequest("show-user").has_value(), "no fields at all");
    check(!decodeShowUserRequest(std::string {"show-user\nabc"}).has_value(), "no title field");

    auto notifyUser = NotifyUserRequest {};
    notifyUser.paneId = "abc";
    notifyUser.content = "done";
    check(!decodeShowUserRequest(encodeNotifyUserRequest(notifyUser)).has_value(),
          "a notify-user request is not a show-user one");
};
