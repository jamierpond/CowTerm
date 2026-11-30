#include "Multiplexer/ShowUserArguments.h"

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace term::cli;

auto showUserReadsEveryFlag = test("ShowUserArguments/showUserReadsEveryFlag") = []
{
    const auto parsed =
        parseShowUserArguments({"--title", "T", "page.html", "--pane", "p2"}, {"p1"});

    check(parsed.arguments.has_value());
    check(parsed.arguments->pagePath == "page.html");
    check(parsed.arguments->title == "T");
    check(parsed.arguments->paneId == "p2");
};

auto showUserPaneDefaultsToEnvironment = test("ShowUserArguments/showUserPaneDefaultsToEnvironment") = []
{
    const auto parsed = parseShowUserArguments({"page.html"}, {"p1"});

    check(parsed.arguments.has_value());
    check(parsed.arguments->paneId == "p1");
    check(parsed.arguments->title.empty());
};

auto showUserUsageErrors = test("ShowUserArguments/showUserUsageErrors") = []
{
    check(parseShowUserArguments({}, {"p"}).usageError
          == "no page: pass the HTML file to show, ct show-user <file.html>");
    check(parseShowUserArguments({"page.html"}, {""}).usageError
          == "no pane: run it inside a CowTerm pane or pass --pane <id>");
    check(parseShowUserArguments({"a.html", "b.html"}, {"p"}).usageError
          == "one page at a time: b.html is a second file");
    check(parseShowUserArguments({"page.html", "--bogus"}, {"p"}).usageError
          == "unknown option: --bogus");
    check(parseShowUserArguments({"page.html", "--title"}, {"p"}).usageError
          == "--title needs a value");
};

auto showUserRefusesLargePages = test("ShowUserArguments/showUserRefusesLargePages") = []
{
    constexpr auto twoMebibytes = std::uintmax_t {2} * 1024 * 1024;

    check(!findProblemWithPageSize("page.html", 0).has_value());
    check(!findProblemWithPageSize("page.html", twoMebibytes).has_value(), "the limit itself fits");

    const auto problem = findProblemWithPageSize("page.html", twoMebibytes + 1);
    check(problem.has_value());
    check(*problem
          == "page.html is 2097153 bytes, more than the 2097152 bytes (2 MiB) ct show-user "
             "sends: make the page smaller");
};

auto showUserInsideTmuxAsksWithoutPane = test("ShowUserArguments/showUserInsideTmuxAsksWithoutAPaneWhenNoneShowsTheSession") = []
{
    const auto parsed = parseShowUserArguments({"page.html"}, {"", true});

    check(parsed.arguments.has_value());
    check(parsed.arguments->paneId.empty());
};
