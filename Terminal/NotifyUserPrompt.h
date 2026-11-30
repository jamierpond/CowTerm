#pragma once

#include "Multiplexer/Config.h"
#include "Multiplexer/TextLayout.h"
#include "Multiplexer/TextSelection.h"

#include <eacp/UI/UI.h>

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace term
{
// Everything the prompt shows: the pane it is about, the agent's message and
// the ways to answer.
struct NotifyUserPromptText
{
    std::string paneTitle;
    std::string paneSubtitle;
    std::string content;
    std::vector<std::string> options;
    bool allowsTypedResponse = false;

    // False when no open pane is the one that asked: no Show pane button, and
    // the header is not a link.
    bool canShowPane = true;
};

// The body of a `ct notify-user` window: a header naming the pane (click it to
// jump there), the message wrapped to the width (drag to select it, Cmd+C or
// Ctrl+C to copy, click a URL in it to open it), one button per option, an
// optional single-line answer field, and Show pane (when the pane is open) /
// Dismiss.
class NotifyUserPrompt final : public eacp::UI::Component
{
public:
    NotifyUserPrompt(const AppConfig& configToUse, NotifyUserPromptText textToShow);

    // Needs the component to be in a host already: measuring text asks it.
    float calculateHeightForWidth(float width) const;

    std::function<void(const std::string& answer)> onAnswered =
        [](const std::string&) {};
    eacp::Callback onDismissed = [] {};
    eacp::Callback onShowPane = [] {};

    // Unset, URLs in the message are plain text.
    std::function<void(const std::string& url)> onOpenLink;

    std::string getSelectedText() const;

    void paint(eacp::UI::Graphics& g) override;
    void resized() override;
    bool keyDown(const eacp::UI::KeyEvent& event) override;
    void mouseDown(const eacp::UI::MouseEvent& event) override;
    void mouseDrag(const eacp::UI::MouseEvent& event) override;
    void mouseUp(const eacp::UI::MouseEvent& event) override;
    void mouseMove(const eacp::UI::MouseEvent& event) override;
    void mouseExit(const eacp::UI::MouseEvent& event) override;

private:
    enum class ButtonAction
    {
        AnswerWithOption,
        SendTypedResponse,
        ShowPane,
        Dismiss
    };

    struct Button
    {
        ButtonAction action = ButtonAction::Dismiss;
        std::string caption;
        std::string answer;
        eacp::UI::Rect bounds;
    };

    struct Layout
    {
        eacp::UI::Rect header;
        std::vector<WrappedLine> contentLines;
        bool isContentCut = false;
        float contentLineHeight = 0.0f;
        eacp::UI::Rect content;
        std::vector<Button> buttons;
        std::optional<eacp::UI::Rect> typedResponseField;
        float height = 0.0f;
    };

    struct AnswerButtonFlow
    {
        std::vector<Button> buttons;
        float rowCount = 0.0f;
    };

    Layout calculateLayout(float width) const;
    AnswerButtonFlow layoutAnswerButtons(float left, float innerWidth) const;
    void fitContentLines(Layout& result, float innerWidth, float maximumLineCount) const;
    float layoutTypedResponseRow(Layout& result, float left, float innerWidth, float y) const;
    float layoutFooterButtons(Layout& result, float left, float innerWidth, float y) const;
    float calculateLineHeight(const eacp::UI::Font& font) const;
    float calculateButtonWidth(const std::string& caption) const;
    TextWidthMeasurer createMeasurer(const eacp::UI::Font& font) const;
    std::string truncateTextToWidth(const std::string& source,
                                    float width,
                                    const eacp::UI::Font& font) const;
    std::vector<std::string> answerChoices() const;
    std::optional<std::size_t> findButtonAt(eacp::UI::Point position) const;
    void performButtonAction(const Button& button);
    void answerWithOptionNumber(std::size_t number);
    void pasteIntoTypedResponse();
    void deleteLastTypedCharacter();
    void answerWithReturnKey();
    void answerWithOptionShortcut(const std::string& typed);
    void editTypedResponse(const eacp::UI::KeyEvent& event);
    void copySelection() const;

    bool hasLinkOpener() const;
    std::string getContentLineText(std::size_t lineIndex) const;
    long findContentLineIndexAt(float y) const;
    std::size_t findContentByteNearest(eacp::UI::Point position) const;
    std::optional<std::size_t> findContentByteUnder(eacp::UI::Point position) const;
    std::optional<std::size_t> findLinkAt(eacp::UI::Point position) const;
    void startSelectionAt(const eacp::UI::MouseEvent& event);
    void updateHoveredLink(eacp::UI::Point position);

    bool isOverPaneLink(eacp::UI::Point position) const;
    void paintHeader(eacp::UI::Graphics& g) const;
    float paintShowPaneHint(eacp::UI::Graphics& g, float titleLineHeight) const;
    void paintContent(eacp::UI::Graphics& g) const;
    void paintContentSelection(eacp::UI::Graphics& g, std::size_t lineIndex, float lineTop) const;
    void paintContentText(eacp::UI::Graphics& g, std::size_t lineIndex, float baseline) const;
    void paintLinkPiece(eacp::UI::Graphics& g,
                        const std::string& piece,
                        eacp::UI::Point start,
                        bool isHovered) const;
    void paintTypedResponseField(eacp::UI::Graphics& g) const;
    void paintButton(eacp::UI::Graphics& g, const Button& button, bool isHovered) const;

    Theme theme;
    NotifyUserPromptText text;
    std::string typedResponse;
    Layout layout;
    std::optional<std::size_t> hoveredButton;
    bool isHeaderHovered = false;

    std::vector<ByteSpan> links;
    std::optional<std::size_t> hoveredLink;
    std::optional<std::size_t> pressedLink;
    TextSelection selection;
    bool isSelecting = false;

    eacp::UI::Font titleFont;
    eacp::UI::Font subtitleFont;
    eacp::UI::Font contentFont;
    eacp::UI::Font buttonFont;
};
} // namespace term
