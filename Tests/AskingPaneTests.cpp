#include "AskingPane.h"

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace term;

// How a ct notify-user or ct show-user window names the pane that asked,
// including a pane CowTerm does not have open.

auto tOpenPaneUsesDescription = test("AskingPane/anOpenPaneIsLabelledAsTheAppDescribesIt") = []
{
    const auto label = labelAskingPane(AskingPaneLabel {"CowTerm", "main"}, "p1", true, "");
    check(label.title == "CowTerm");
    check(label.subtitle == "main");
};

auto tRequestedTitleOverPane = test("AskingPane/aRequestedTitleSitsOverThePanesLabel") = []
{
    const auto label = labelAskingPane(AskingPaneLabel {"CowTerm", "main"}, "p1", true, "Merge?");
    check(label.title == "Merge?");
    check(label.subtitle == "CowTerm · main");
};

auto tClosedPaneSaysSo = test("AskingPane/aPaneThatIsNotOpenSaysItCannotBeShown") = []
{
    const auto label = labelAskingPane(std::nullopt, "1553c48abdddd476", false, "");
    check(label.title == "pane 1553c48abdddd476");
    check(label.subtitle == "no open pane has this id");
};

auto tNoPaneSaysWhy = test("AskingPane/noPaneSaysTheTmuxSessionIsNotShown") = []
{
    const auto label = labelAskingPane(std::nullopt, "", false, "CowTerm · show pane");
    check(label.title == "CowTerm · show pane");
    check(label.subtitle == "No pane · asked from a tmux session no CowTerm pane shows");
};
