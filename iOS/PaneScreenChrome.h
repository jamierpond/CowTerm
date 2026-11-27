#pragma once

#include "PaneScreenInputs.h"
#include "PaneScreenLayout.h"
#include "Typing.h"
#include "ClaudePrompt.h"

#include "Emulator/TermTypes.h"

#include <eacp/UI/UI.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

// The pane screen's chrome, drawn on the GPU by eacp UI components like the
// Mac's overlays: the top line, the bottom bar, the "↓ n new" pill and the
// menu that lists every action.
namespace cowterm::mobile
{
// "tamby/Grazer" in the host's colour on the left, the link state on the right.
class TopLine final : public eacp::UI::Component
{
public:
    explicit TopLine(const term::Theme& themeToUse);

    void paint(eacp::UI::Graphics& g) override;

    PaneDescription pane;
    LinkStatus link;
    term::Rgb hostColour = 0;

private:
    term::Theme theme;
};

// The link's explanation across the top of the pane, wrapped to its width,
// in the pane's own text colour: the words carry the meaning, not a colour.
class LinkNote final : public eacp::UI::Component
{
public:
    explicit LinkNote(const term::Theme& themeToUse);

    // Wraps text to the note's width and gives the height its lines need.
    float wrapTextAndMeasureHeight(const std::string& text, float width);

    void paint(eacp::UI::Graphics& g) override;

private:
    term::Theme theme;
    std::vector<std::string> lines;
};

struct BottomBarActions
{
    std::function<void()> onPreviousSession = [] {};
    std::function<void(int paneIndex)> onChoosePane = [](int) {};
    std::function<void()> onKeyboard = [] {};
    std::function<void()> onDiffView = [] {};
    std::function<void()> onOverview = [] {};
    std::function<void()> onOpenMenu = [] {};
};

// ‹ previous session, the pane dots, ⌨, diff and ☰. A tap presses a control,
// a sideways swipe moves between panes, a swipe up opens the overview and a
// long press opens the menu.
class BottomBar final : public eacp::UI::Component
{
public:
    explicit BottomBar(const term::Theme& themeToUse);
    ~BottomBar() override;

    void paint(eacp::UI::Graphics& g) override;
    void mouseDown(const eacp::UI::MouseEvent& event) override;
    void mouseDrag(const eacp::UI::MouseEvent& event) override;
    void mouseUp(const eacp::UI::MouseEvent& event) override;

    PaneDescription pane;
    BottomBarActions actions;

private:
    // The chip's width is measured when the bar paints, which is always before
    // a finger can land on it.
    BottomBarLayout calculateLayout() const;
    std::string describePreviousSession() const;
    void pressControlAt(eacp::UI::Point position);
    void waitForLongPress();
    bool isStillHeldSince(int generation) const;

    term::Theme theme;
    eacp::UI::Font font;
    float previousSessionWidth = 0.0f;
    bool isFingerDown = false;
    bool hasLongPressFired = false;
    int pressGeneration = 0;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
};

class NewLinesPill final : public eacp::UI::Component
{
public:
    explicit NewLinesPill(const term::Theme& themeToUse);

    void paint(eacp::UI::Graphics& g) override;
    void mouseUp(const eacp::UI::MouseEvent& event) override;

    std::uint64_t newLineCount = 0;
    std::function<void()> onReturnToBottom = [] {};

private:
    term::Theme theme;
};

// The key row above the keyboard: Esc, Tab, Ctrl and the arrows, the symbols
// on a second page with the key that puts the keyboard away. A latched Ctrl
// is lit. An arrow presses when the finger lands and repeats while it stays;
// other keys press when it lifts.
class KeyRow final : public eacp::UI::Component
{
public:
    explicit KeyRow(const term::Theme& themeToUse);

    void paint(eacp::UI::Graphics& g) override;
    void mouseDown(const eacp::UI::MouseEvent& event) override;
    void mouseUp(const eacp::UI::MouseEvent& event) override;
    void mouseCancel(const eacp::UI::MouseEvent& event) override;

    int page = 0;
    bool isControlLatched = false;
    std::function<void(KeyRowKey)> onKey = [](KeyRowKey) {};

private:
    bool isLit(KeyRowKey key) const;
    std::optional<KeyRowKey> findKeyAt(eacp::Graphics::Point position) const;
    void repeatAfter(eacp::Time::MS delay, KeyRowKey key, int generation);

    term::Theme theme;
    int pressGeneration = 0;
    bool isRepeating = false;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
};

// A Claude permission prompt's options as buttons, one row each, tied to the
// prompt they were drawn for.
class PromptButtons final : public eacp::UI::Component
{
public:
    explicit PromptButtons(const term::Theme& themeToUse);

    void paint(eacp::UI::Graphics& g) override;
    void mouseUp(const eacp::UI::MouseEvent& event) override;

    std::optional<PermissionPrompt> prompt;
    std::function<void(const PermissionPrompt& drawnFor, int optionNumber)> onChoose =
        [](const PermissionPrompt&, int) {};

private:
    term::Theme theme;
};

// One row of the menu: what it does, the gesture that does it too, and
// whether it is built yet. Rows that are not built are drawn greyed and do
// nothing.
struct MenuAction
{
    std::string name;
    std::string gesture;
    bool isBuilt = false;
    std::function<void()> perform = [] {};
};

// The long press menu: every action with its gesture beside it, so nothing is
// only a gesture. A tap on a row does it; a tap outside closes the menu.
class ActionMenu final : public eacp::UI::Component
{
public:
    explicit ActionMenu(const term::Theme& themeToUse);

    void paint(eacp::UI::Graphics& g) override;
    void mouseUp(const eacp::UI::MouseEvent& event) override;

    std::vector<MenuAction> actions;
    std::function<void()> onClose = [] {};

private:
    eacp::UI::Rect calculateCardBounds() const;
    float calculateRowHeight() const;

    term::Theme theme;
};
} // namespace cowterm::mobile
