#pragma once

#include "ClaudeViewStyle.h"

#include <ClaudeSessions/SessionList.h>
#include <ClaudeSessions/SessionListText.h>

#include <Multiplexer/Config.h>

#include <eacp/UI/UI.h>

#include <functional>
#include <string>
#include <vector>

namespace term::claude
{
// Every Claude session on every machine, newest first, two lines a row: the
// status (glyph, words and colour), the title and how long ago, then the
// machine, the folder and whether it runs in one of CowTerm's panes. Machines
// that are connecting or have no host are a line each above the rows. The
// same component is the Mac's overlay and the phone's screen.
class SessionListView final : public eacp::UI::Component
{
public:
    explicit SessionListView(const AppConfig& configToUse);

    void setList(SessionList listToShow, std::int64_t nowMilliseconds);

    // The keys the Mac takes, under the title; empty on the phone.
    void setKeyHint(std::string hint);

    // A button at the top right that dismisses the list, where there is no
    // Escape key (the phone); empty for none.
    void setBackCaption(std::string caption);

    // Index of the row the keyboard is on; -1 for none.
    int getSelectedRow() const;

    void paint(eacp::UI::Graphics& g) override;
    void resized() override;
    bool keyDown(const eacp::UI::KeyEvent& event) override;
    void mouseUp(const eacp::UI::MouseEvent& event) override;

    // A tap, or Enter: open the session (its pane when it has one).
    std::function<void(const ListedSession&)> onSessionChosen = [](const ListedSession&) {};

    // Tab: read the session's chat even when it runs in a pane.
    std::function<void(const ListedSession&)> onChatChosen = [](const ListedSession&) {};
    eacp::Callback onDismissed = [] {};

private:
    class Rows final : public eacp::UI::Component
    {
    public:
        explicit Rows(SessionListView& ownerToUse);

        void paint(eacp::UI::Graphics& g) override;
        void mouseUp(const eacp::UI::MouseEvent& event) override;

    private:
        void paintRow(eacp::UI::Graphics& g, std::size_t index, eacp::UI::Rect bounds) const;

        SessionListView& owner;
    };

    float calculateRowHeight() const;
    float calculateHeaderHeight() const;
    void layOutRows();
    void moveSelection(int delta);
    void scrollSelectedRowIntoView();
    void chooseRow(std::size_t index);
    bool chooseSelectedRowForKey(const eacp::UI::KeyEvent& event);
    std::string describeHeading() const;
    std::vector<std::string> wrapNotices() const;
    bool isBackButtonTap(const eacp::UI::MouseEvent& event) const;

    const AppConfig& config;
    ClaudeViewStyle style;
    SessionList list;
    std::vector<SessionRowText> rowTexts;
    std::string keyHint;
    std::string backCaption;
    eacp::UI::Rect backButton;
    int selectedRow = -1;
    mutable CodepointWidthCache bodyWidths {*this, style.bodyFont};
    mutable CodepointWidthCache detailWidths {*this, style.detailFont};
    eacp::UI::Viewport viewport;
    Rows rows {*this};
};
} // namespace term::claude
