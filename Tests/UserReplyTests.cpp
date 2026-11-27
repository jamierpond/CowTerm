#include "Multiplexer/UserReply.h"

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace term;

auto tAnsweredReplyRoundTrips = test("UserReply/answeredReplyRoundTrips") = []
{
    const auto decoded = decodeUserReply(encodeUserReply({std::string {"that one"}}));

    check(decoded.has_value());
    check(decoded->answer == std::optional<std::string> {"that one"});
};

auto tEmptyAnswerIsNotDismissal = test("UserReply/emptyAnswerIsNotDismissal") = []
{
    const auto decoded = decodeUserReply(encodeUserReply({std::string {}}));

    check(decoded.has_value());
    check(decoded->answer.has_value(), "an empty typed answer is still an answer");
};

auto tPageJsonRoundTrips = test("UserReply/pageJsonRoundTrips") = []
{
    const auto json = std::string {R"({"choice":"merge","notes":"line one\nline two"})"};
    const auto decoded = decodeUserReply(encodeUserReply({json}));

    check(decoded.has_value());
    check(decoded->answer == std::optional<std::string> {json});
};

auto tDismissedReplyRoundTrips = test("UserReply/dismissedReplyRoundTrips") = []
{
    const auto decoded = decodeUserReply(encodeUserReply({}));

    check(decoded.has_value());
    check(!decoded->answer.has_value());
};

auto tRejectsOtherReplies = test("UserReply/rejectsOtherMessages") = []
{
    check(!decodeUserReply("output abc\nhello").has_value());
};
