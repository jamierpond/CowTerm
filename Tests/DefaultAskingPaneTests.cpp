#include "Multiplexer/DefaultAskingPane.h"

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace term;

// Which pane ct names when no --pane is given: $COWTERM_PANE outside tmux;
// inside tmux, the CowTerm pane showing ct's tmux session, whatever the
// variable the tmux server handed down says.

namespace
{
constexpr auto stalePaneId = "1553c48abdddd476";
constexpr auto clientInFirstPane = 101L;
constexpr auto clientInSecondPane = 202L;
constexpr auto clientInNoPane = 303L;
constexpr auto earlierInput = 1000L;
constexpr auto laterInput = 2000L;

std::vector<PaneProcessReport> makeTwoPanes()
{
    return {{"first", {10, clientInFirstPane}, {}}, {"second", {20, clientInSecondPane}, {}}};
}
} // namespace

auto tOutsideTmux = test("DefaultAskingPane/outsideTmuxItIsTheEnvironmentsPane") = []
{
    const auto pane = chooseDefaultAskingPane("p1", std::nullopt);
    check(pane.paneId == "p1");
    check(!pane.isAskingWithoutPaneAllowed);
};

auto tOutsideTmuxAsksNobody = test("DefaultAskingPane/outsideTmuxNeitherTmuxNorTheDaemonIsAsked") = []
{
    const auto pane = findDefaultAskingPane({"p1", "", ""});
    check(pane.paneId == "p1");
};

auto tOnePaneShowsSession = test("DefaultAskingPane/insideTmuxItIsThePaneShowingTheSession") = []
{
    const auto sighting = TmuxSessionSighting {{{clientInSecondPane, earlierInput}}, makeTwoPanes()};
    const auto pane = chooseDefaultAskingPane(stalePaneId, sighting);
    check(pane.paneId == "second");
};

auto tTwoPanesShowSession = test("DefaultAskingPane/twoPanesShowingTheSessionPickTheOneTypedInLast") = []
{
    const auto clients = std::vector<TmuxClientActivity> {{clientInFirstPane, earlierInput},
                                                          {clientInSecondPane, laterInput}};
    check(chooseDefaultAskingPane(stalePaneId, TmuxSessionSighting {clients, makeTwoPanes()}).paneId == "second");

    const auto tied = std::vector<TmuxClientActivity> {{clientInSecondPane, laterInput},
                                                       {clientInFirstPane, laterInput}};
    check(chooseDefaultAskingPane(stalePaneId, TmuxSessionSighting {tied, makeTwoPanes()}).paneId == "first",
          "a tie goes to the daemon's first pane");
};

auto tNoPaneShowsSession = test("DefaultAskingPane/insideTmuxWithNoPaneShowingTheSessionItAsksWithoutAPane") = []
{
    const auto detached = chooseDefaultAskingPane(stalePaneId, TmuxSessionSighting {{}, makeTwoPanes()});
    check(detached.paneId.empty());
    check(detached.isAskingWithoutPaneAllowed);

    const auto elsewhere = TmuxSessionSighting {{{clientInNoPane, laterInput}}, makeTwoPanes()};
    check(chooseDefaultAskingPane(stalePaneId, elsewhere).paneId.empty(),
          "attached only in a terminal that is not CowTerm");
};

auto tParsesClientActivity = test("DefaultAskingPane/readsTmuxClientsAndTheirLastInput") = []
{
    const auto clients = parseTmuxClientActivity("48055 1796025728\n69424 1796019538\nnonsense\n");
    check(clients.size() == 2u);
    check(clients[0].processId == 48055);
    check(clients[0].lastActivitySeconds == 1796025728);
    check(clients[1].processId == 69424);
};
