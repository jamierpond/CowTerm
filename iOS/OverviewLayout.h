#pragma once

#include "Multiplexer/SessionOverview.h"
#include "Multiplexer/SessionOverviewSearch.h"
#include "Phone/NameFailureDiagnosis.h"

#include <eacp/Graphics/Primitives/Primitives.h>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

// What the overview shows and where, as plain maths the Mac's tests can check.
// The list is anchored at the bottom: item 0 sits nearest the thumb, by the
// search field, and later items stack upwards.
namespace cowterm::mobile
{
struct UnreachableHost
{
    std::string host;
    std::string reason;
    term::BridgeFailureKind kind = term::BridgeFailureKind::Other;
};

// A machine's row that opens nothing: its name and one line about it.
struct HostNote
{
    std::string host;
    std::string text;
};

enum class OverviewItemKind
{
    WaitingCard,
    SessionRow,
    HostNoteRow
};

struct OverviewItem
{
    OverviewItemKind kind = OverviewItemKind::SessionRow;
    term::overview::OverviewRow session;
    HostNote hostNote;

    // "2 min ago", "yesterday"; empty when nobody knows.
    std::string lastUse;
};

using SessionLastOpening = std::function<std::optional<std::int64_t>(const std::string& rowKey)>;

struct OverviewContent
{
    std::vector<OverviewItem> itemsFromTheBottom;

    // Shown alone, instead of the list, when no host is set up or none
    // answers; one line per '\n'.
    std::optional<std::string> banner;
};

struct OverviewInputs
{
    std::vector<term::overview::OverviewRow> sessions;
    std::vector<UnreachableHost> unreachableHosts;

    // Connected machines the phone reached by their saved address, their names
    // not resolving.
    std::vector<std::string> hostsReachedBySavedAddress;
    int hostCount = 0;

    // What the phone knows of its network, which says why names did not resolve.
    term::phone::PhoneNetworkFacts networkFacts;
    std::string query;
    std::int64_t nowMilliseconds = 0;

    // How often and how recently each session was opened on the phone; with
    // the last typing it orders the rows, searched or not.
    term::overview::SessionOpeningUsage openingUsage = [](const std::string&) { return 0.0; };

    // When each session was last opened on the phone: a row's last use when
    // its daemon does not report the last typing (protocol 4 does not).
    SessionLastOpening lastOpeningOnPhone = [](const std::string&) { return std::optional<std::int64_t> {}; };
};

// With no query: the waiting sessions as cards nearest the thumb, then the
// other sessions as rows in the overview's order (a waiting session is not
// shown twice), then one row per unreachable machine. A session's last use is
// its daemon's last typing, else its last opening on the phone, else unknown. With a query: only the matching sessions, in the Mac palette's
// order, then one row per machine reached by its saved address. When no host is set up, or every machine is unreachable: a banner
// saying so and nothing else, naming the likely cause when no machine's name
// resolved. An unreachable machine whose name did not resolve says that in
// place of ssh's words.
OverviewContent arrangeOverview(const OverviewInputs& inputs);

// Where the list, the search field and the button that lowers the keyboard
// go. The search field sits on top of the keyboard while it is up, else on the
// home indicator's inset, and the list ends just above it, so the best match is
// nearest the field. The button shows only while the keyboard is up.
struct OverviewAreas
{
    eacp::Graphics::Rect list;
    eacp::Graphics::Rect searchField;
    std::optional<eacp::Graphics::Rect> hideKeyboardButton;
};

OverviewAreas calculateOverviewAreas(eacp::Graphics::Rect screen,
                                     eacp::Graphics::Insets safeArea,
                                     float keyboardCoveredHeight);

float getOverviewItemHeight(OverviewItemKind kind);

std::vector<float> listOverviewItemHeights(const std::vector<OverviewItem>& items);

// How far the list can scroll: its content's height past the list's own.
float calculateMaximumOverviewScroll(const std::vector<float>& heights, float listHeight);

// Each item's place, the first at the bottom of the list. scrollOffset moves
// the content down, bringing later items into view from the top.
std::vector<eacp::Graphics::Rect> layOutFromTheBottom(const std::vector<float>& heights,
                                                      eacp::Graphics::Rect list,
                                                      float scrollOffset);

std::optional<std::size_t> findOverviewItemAt(const std::vector<eacp::Graphics::Rect>& itemBounds,
                                              eacp::Graphics::Point position);
} // namespace cowterm::mobile
