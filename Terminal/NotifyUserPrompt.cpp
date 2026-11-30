#include "NotifyUserPrompt.h"

#include <eacp/Core/App/Clipboard.h>
#include <eacp/Core/Platform/Platform.h>

#include "Multiplexer/TextLayout.h"
#include "TerminalView/LinkDetection.h"

#include <algorithm>
#include <cmath>
#include <string_view>

namespace term
{
using namespace eacp;
using UI::KeyEvent;
using UI::MouseEvent;
using UI::Point;
using UI::Rect;
namespace KeyCode = UI::KeyCode;

namespace
{
constexpr auto titleFontSize = 14.0f;
constexpr auto subtitleFontSize = 12.0f;
constexpr auto contentFontSize = 13.0f;
constexpr auto buttonFontSize = 13.0f;

constexpr auto outerPadding = 16.0f;
constexpr auto headerToContentGap = 14.0f;
constexpr auto contentToButtonsGap = 16.0f;
constexpr auto rowGap = 8.0f;
constexpr auto buttonGap = 8.0f;
constexpr auto buttonHeight = 30.0f;
constexpr auto buttonCaptionPadding = 14.0f;
constexpr auto minimumButtonWidth = 64.0f;
constexpr auto buttonCornerRadius = 6.0f;
constexpr auto typedResponseFieldPadding = 10.0f;
constexpr auto dividerThickness = 1.0f;
constexpr auto contentLineSpacing = 1.25f;
constexpr auto maximumPromptHeight = 640.0f;
constexpr auto backgroundBrightening = 0.04f;
constexpr auto hoverBrightening = 0.15f;
constexpr auto firstOptionShortcut = '1';
constexpr auto lastOptionShortcut = '9';

constexpr auto okCaption = "OK";
constexpr auto sendCaption = "Send";
constexpr auto showPaneCaption = "Show pane";
constexpr auto dismissCaption = "Dismiss";
constexpr auto showPaneHint = "show pane ↗";
constexpr auto ellipsis = "…";
constexpr auto minimumContentLineCount = 1.0f;
constexpr auto typingCursor = "▏";
constexpr auto copyShortcutLetter = "c";
constexpr auto linkColourIndex = 4;
constexpr auto linkUnderlineGap = 2.0f;

bool isOptionShortcut(const std::string& typed)
{
    if (typed.size() != 1)
        return false;

    return typed[0] >= firstOptionShortcut && typed[0] <= lastOptionShortcut;
}

std::string firstLineOf(const std::string& text)
{
    return text.substr(0, text.find_first_of("\r\n"));
}

bool isCopyShortcut(const KeyEvent& event)
{
    if (event.charactersIgnoringModifiers != copyShortcutLetter)
        return false;

    if constexpr (Platform::isApple())
        return event.modifiers.command;

    return event.modifiers.control;
}

std::vector<ByteSpan> findLinksIn(const std::string& content)
{
    auto links = std::vector<ByteSpan> {};

    for (const auto url: findEveryUrlIn(content))
        links.push_back({url.begin, url.end});

    return links;
}
} // namespace

NotifyUserPrompt::NotifyUserPrompt(const AppConfig& configToUse,
                                   NotifyUserPromptText textToShow)
    : theme(themeByName(configToUse.theme))
    , text(std::move(textToShow))
    , links(findLinksIn(text.content))
    , titleFont({configToUse.font, titleFontSize, UI::FontStyle::Bold})
    , subtitleFont({configToUse.font, subtitleFontSize})
    , contentFont({configToUse.font, contentFontSize})
    , buttonFont({configToUse.font, buttonFontSize})
{
    setInterceptsMouseClicks(true);
    setWantsKeyboardFocus(true);
}

std::vector<std::string> NotifyUserPrompt::answerChoices() const
{
    if (text.options.empty() && !text.allowsTypedResponse)
        return {okCaption};

    return text.options;
}

TextWidthMeasurer NotifyUserPrompt::createMeasurer(const UI::Font& font) const
{
    return [this, &font](const std::string& candidate) { return measureText(candidate, font); };
}

std::string NotifyUserPrompt::truncateTextToWidth(const std::string& source,
                                                  float width,
                                                  const UI::Font& font) const
{
    return term::truncateTextToWidth(source, width, createMeasurer(font));
}

float NotifyUserPrompt::calculateLineHeight(const UI::Font& font) const
{
    if (auto* promptHost = getHost())
        return promptHost->getLineHeight(font);

    return font.pointSize * contentLineSpacing;
}

float NotifyUserPrompt::calculateButtonWidth(const std::string& caption) const
{
    return std::max(minimumButtonWidth,
                    measureText(caption, buttonFont) + 2.0f * buttonCaptionPadding);
}

// Buttons flow left to right, wrapping onto new rows; their tops are relative
// to the first row until the content height is known.
NotifyUserPrompt::AnswerButtonFlow NotifyUserPrompt::layoutAnswerButtons(float left,
                                                                         float innerWidth) const
{
    auto flow = AnswerButtonFlow {};
    auto rowX = left;

    for (const auto& choice: answerChoices())
    {
        const auto caption = truncateTextToWidth(
            choice, innerWidth - 2.0f * buttonCaptionPadding, buttonFont);
        const auto buttonWidth = calculateButtonWidth(caption);

        if (flow.rowCount == 0.0f || rowX + buttonWidth > left + innerWidth)
        {
            rowX = left;
            flow.rowCount += 1.0f;
        }

        const auto rowTop = (flow.rowCount - 1.0f) * (buttonHeight + rowGap);
        flow.buttons.push_back({ButtonAction::AnswerWithOption,
                                caption,
                                choice,
                                {rowX, rowTop, buttonWidth, buttonHeight}});
        rowX += buttonWidth + buttonGap;
    }

    return flow;
}

void NotifyUserPrompt::fitContentLines(Layout& result,
                                       float innerWidth,
                                       float maximumLineCount) const
{
    const auto fittingLineCount = static_cast<std::size_t>(
        std::max(minimumContentLineCount, std::max(0.0f, maximumLineCount)));

    if (result.contentLines.size() <= fittingLineCount)
        return;

    result.contentLines.resize(fittingLineCount);
    result.isContentCut = true;

    auto& last = result.contentLines.back();
    const auto cut = truncateTextToWidth(
        getWrappedLineText(text.content, last) + ellipsis, innerWidth, contentFont);
    last.length = cut.size() - std::string_view {ellipsis}.size();
}

float NotifyUserPrompt::layoutTypedResponseRow(Layout& result,
                                               float left,
                                               float innerWidth,
                                               float y) const
{
    const auto sendWidth = calculateButtonWidth(sendCaption);

    result.typedResponseField =
        Rect {left, y, innerWidth - sendWidth - buttonGap, buttonHeight};
    result.buttons.push_back({ButtonAction::SendTypedResponse,
                              sendCaption,
                              {},
                              {left + innerWidth - sendWidth, y, sendWidth, buttonHeight}});
    return y + buttonHeight + rowGap;
}

float NotifyUserPrompt::layoutFooterButtons(Layout& result,
                                            float left,
                                            float innerWidth,
                                            float y) const
{
    const auto dismissWidth = calculateButtonWidth(dismissCaption);

    if (text.canShowPane)
    {
        const auto showPaneWidth = calculateButtonWidth(showPaneCaption);
        result.buttons.push_back(
            {ButtonAction::ShowPane, showPaneCaption, {}, {left, y, showPaneWidth, buttonHeight}});
    }

    result.buttons.push_back({ButtonAction::Dismiss,
                              dismissCaption,
                              {},
                              {left + innerWidth - dismissWidth, y, dismissWidth, buttonHeight}});
    return y + buttonHeight + outerPadding;
}

NotifyUserPrompt::Layout NotifyUserPrompt::calculateLayout(float width) const
{
    auto result = Layout {};
    const auto innerWidth = std::max(0.0f, width - 2.0f * outerPadding);
    const auto left = outerPadding;
    auto y = outerPadding;

    const auto headerHeight = calculateLineHeight(titleFont) + calculateLineHeight(subtitleFont);
    result.header = {left, y, innerWidth, headerHeight};
    y += headerHeight + headerToContentGap;

    const auto contentLineHeight = calculateLineHeight(contentFont) * contentLineSpacing;
    result.contentLineHeight = contentLineHeight;
    result.contentLines =
        wrapTextToWidthKeepingPositions(text.content, innerWidth, createMeasurer(contentFont));

    const auto flow = layoutAnswerButtons(left, innerWidth);
    const auto answerRowsHeight = flow.rowCount * (buttonHeight + rowGap);
    const auto typedResponseHeight =
        text.allowsTypedResponse ? buttonHeight + rowGap : 0.0f;
    const auto footerHeight = buttonHeight;
    const auto fixedHeight = y + contentToButtonsGap + answerRowsHeight
                             + typedResponseHeight + footerHeight + outerPadding;

    fitContentLines(result,
                    innerWidth,
                    std::floor((maximumPromptHeight - fixedHeight) / contentLineHeight));

    const auto contentLineCount = static_cast<float>(result.contentLines.size());
    result.content = {left, y, innerWidth, contentLineCount * contentLineHeight};
    y += result.content.h + contentToButtonsGap;

    for (auto button: flow.buttons)
    {
        button.bounds.y += y;
        result.buttons.push_back(button);
    }

    y += answerRowsHeight;

    if (text.allowsTypedResponse)
        y = layoutTypedResponseRow(result, left, innerWidth, y);

    result.height = layoutFooterButtons(result, left, innerWidth, y);
    return result;
}

float NotifyUserPrompt::calculateHeightForWidth(float width) const
{
    return calculateLayout(width).height;
}

void NotifyUserPrompt::resized()
{
    layout = calculateLayout(getLocalBounds().w);
    hoveredButton.reset();
    repaint();
}

std::optional<std::size_t> NotifyUserPrompt::findButtonAt(Point position) const
{
    for (auto index = std::size_t {0}; index < layout.buttons.size(); ++index)
        if (layout.buttons[index].bounds.contains(position))
            return index;

    return std::nullopt;
}

void NotifyUserPrompt::performButtonAction(const Button& button)
{
    switch (button.action)
    {
        case ButtonAction::AnswerWithOption:
            onAnswered(button.answer);
            return;
        case ButtonAction::SendTypedResponse:
            onAnswered(typedResponse);
            return;
        case ButtonAction::ShowPane:
            onShowPane();
            return;
        case ButtonAction::Dismiss:
            onDismissed();
            return;
    }
}

void NotifyUserPrompt::answerWithOptionNumber(std::size_t number)
{
    const auto choices = answerChoices();

    if (number >= 1 && number <= choices.size())
        onAnswered(choices[number - 1]);
}

void NotifyUserPrompt::pasteIntoTypedResponse()
{
    typedResponse += firstLineOf(Clipboard::getText());
    repaint();
}

void NotifyUserPrompt::deleteLastTypedCharacter()
{
    if (typedResponse.empty())
        return;

    typedResponse.erase(findPreviousCodepointStart(typedResponse, typedResponse.size()));
    repaint();
}

bool NotifyUserPrompt::keyDown(const KeyEvent& event)
{
    if (isCopyShortcut(event))
        copySelection();
    else if (event.keyCode == KeyCode::Escape)
        onDismissed();
    else if (event.keyCode == KeyCode::Return)
        answerWithReturnKey();
    else if (!text.allowsTypedResponse)
        answerWithOptionShortcut(event.charactersIgnoringModifiers);
    else
        editTypedResponse(event);

    return true;
}

void NotifyUserPrompt::answerWithReturnKey()
{
    if (text.allowsTypedResponse)
        onAnswered(typedResponse);
    else if (answerChoices().size() == 1)
        onAnswered(answerChoices().front());
}

void NotifyUserPrompt::answerWithOptionShortcut(const std::string& typed)
{
    if (!isOptionShortcut(typed))
        return;

    const auto shortcutOffset = typed[0] - firstOptionShortcut;
    answerWithOptionNumber(static_cast<std::size_t>(shortcutOffset) + 1);
}

void NotifyUserPrompt::editTypedResponse(const KeyEvent& event)
{
    if (event.modifiers.command && event.charactersIgnoringModifiers == "v")
        pasteIntoTypedResponse();
    else if (event.keyCode == KeyCode::Delete)
        deleteLastTypedCharacter();
    else if (event.modifiers.command || event.modifiers.control)
        return;
    else if (isPrintableTypedText(event.characters))
    {
        typedResponse += event.characters;
        repaint();
    }
}

std::string NotifyUserPrompt::getSelectedText() const
{
    return getTextOfSpan(text.content, selection.getSpan());
}

void NotifyUserPrompt::copySelection() const
{
    const auto selected = getSelectedText();

    if (!selected.empty())
        Clipboard::copyText(selected);
}

bool NotifyUserPrompt::hasLinkOpener() const
{
    return static_cast<bool>(onOpenLink);
}

std::string NotifyUserPrompt::getContentLineText(std::size_t lineIndex) const
{
    auto lineText = getWrappedLineText(text.content, layout.contentLines[lineIndex]);

    if (layout.isContentCut && lineIndex + 1 == layout.contentLines.size())
        lineText += ellipsis;

    return lineText;
}

long NotifyUserPrompt::findContentLineIndexAt(float y) const
{
    if (layout.contentLineHeight <= 0.0f)
        return 0;

    return static_cast<long>(std::floor((y - layout.content.y) / layout.contentLineHeight));
}

std::size_t NotifyUserPrompt::findContentByteNearest(Point position) const
{
    const auto pointer =
        LinePosition {findContentLineIndexAt(position.y), position.x - layout.content.x};
    return findSourceByteNearest(
        text.content, layout.contentLines, pointer, createMeasurer(contentFont));
}

std::optional<std::size_t> NotifyUserPrompt::findContentByteUnder(Point position) const
{
    if (!layout.content.contains(position))
        return std::nullopt;

    const auto lineIndex = static_cast<std::size_t>(findContentLineIndexAt(position.y));

    if (lineIndex >= layout.contentLines.size())
        return std::nullopt;

    const auto line = layout.contentLines[lineIndex];
    const auto byteOnLine = findCodepointUnderX(getWrappedLineText(text.content, line),
                                                position.x - layout.content.x,
                                                createMeasurer(contentFont));

    if (!byteOnLine)
        return std::nullopt;

    return line.start + *byteOnLine;
}

std::optional<std::size_t> NotifyUserPrompt::findLinkAt(Point position) const
{
    const auto byte = findContentByteUnder(position);

    if (!hasLinkOpener() || !byte)
        return std::nullopt;

    for (auto index = std::size_t {0}; index < links.size(); ++index)
        if (links[index].contains(*byte))
            return index;

    return std::nullopt;
}

void NotifyUserPrompt::startSelectionAt(const MouseEvent& event)
{
    const auto nearest = findContentByteNearest(event.position);
    pressedLink = findLinkAt(event.position);
    isSelecting = event.clickCount == 1;
    selection = {nearest, nearest};

    if (event.clickCount == 2)
    {
        const auto& lastLine = layout.contentLines.back();
        const auto shownEnd = lastLine.start + lastLine.length;
        const auto word =
            findWordAround(text.content, findContentByteUnder(event.position).value_or(nearest));
        selection = {word.begin, std::min(word.end, shownEnd)};
        pressedLink.reset();
    }

    repaint();
}

void NotifyUserPrompt::mouseDown(const MouseEvent& event)
{
    if (isOverPaneLink(event.position))
    {
        onShowPane();
        return;
    }

    if (const auto index = findButtonAt(event.position))
    {
        performButtonAction(layout.buttons[*index]);
        return;
    }

    if (layout.content.contains(event.position))
    {
        startSelectionAt(event);
        return;
    }

    selection = {};
    repaint();
}

void NotifyUserPrompt::mouseDrag(const MouseEvent& event)
{
    if (!isSelecting)
        return;

    selection.focus = findContentByteNearest(event.position);

    if (!selection.getSpan().isEmpty())
        pressedLink.reset();

    repaint();
}

void NotifyUserPrompt::mouseUp(const MouseEvent&)
{
    const auto linkToOpen = pressedLink;
    isSelecting = false;
    pressedLink.reset();

    if (linkToOpen && selection.getSpan().isEmpty())
        onOpenLink(getTextOfSpan(text.content, links[*linkToOpen]));
}

void NotifyUserPrompt::updateHoveredLink(Point position)
{
    const auto link = findLinkAt(position);
    const auto wantedCursor = [&]
    {
        if (link)
            return Graphics::MouseCursor::PointingHand;

        if (layout.content.contains(position))
            return Graphics::MouseCursor::IBeam;

        return Graphics::MouseCursor::Default;
    }();

    if (!(getMouseCursor() == wantedCursor))
        setMouseCursor(wantedCursor);

    if (link == hoveredLink)
        return;

    hoveredLink = link;
    repaint();
}

void NotifyUserPrompt::mouseMove(const MouseEvent& event)
{
    updateHoveredLink(event.position);

    const auto button = findButtonAt(event.position);
    const auto overHeader = isOverPaneLink(event.position);

    if (button == hoveredButton && overHeader == isHeaderHovered)
        return;

    hoveredButton = button;
    isHeaderHovered = overHeader;
    repaint();
}

void NotifyUserPrompt::mouseExit(const MouseEvent&)
{
    hoveredButton.reset();
    hoveredLink.reset();
    setMouseCursor(Graphics::MouseCursor::Default);
    isHeaderHovered = false;
    repaint();
}

bool NotifyUserPrompt::isOverPaneLink(Point position) const
{
    return text.canShowPane && layout.header.contains(position);
}

// Returns the width the hint takes from the title's line: none without a pane to show.
float NotifyUserPrompt::paintShowPaneHint(UI::Graphics& g, float titleLineHeight) const
{
    if (!text.canShowPane)
        return 0.0f;

    const auto& header = layout.header;
    g.setColour(toColor(isHeaderHovered ? theme.ansi[4] : theme.ansi[8]));
    g.drawText(showPaneHint,
               {header.x, header.y, header.w, titleLineHeight},
               UI::Justification::Right);
    return measureText(showPaneHint, subtitleFont) + buttonGap;
}

void NotifyUserPrompt::paintHeader(UI::Graphics& g) const
{
    const auto& header = layout.header;

    g.setFont(subtitleFont);
    const auto titleLineHeight = header.h - g.lineHeight();
    const auto hintWidth = paintShowPaneHint(g, titleLineHeight);

    g.setColour(toColor(theme.ansi[8]));
    g.drawText(truncateTextToWidth(text.paneSubtitle, header.w, subtitleFont),
               {header.x, header.y + titleLineHeight, header.w, g.lineHeight()});

    g.setFont(titleFont);
    g.setColour(toColor(theme.foreground));
    g.drawText(truncateTextToWidth(text.paneTitle, header.w - hintWidth, titleFont),
               {header.x, header.y, header.w, titleLineHeight});

    g.setColour(toColor(theme.selection));
    const auto dividerY = header.y + header.h + headerToContentGap / 2.0f;
    g.drawLine({header.x, dividerY}, {header.x + header.w, dividerY}, dividerThickness);
}

void NotifyUserPrompt::paintContentSelection(UI::Graphics& g,
                                             std::size_t lineIndex,
                                             float lineTop) const
{
    const auto line = layout.contentLines[lineIndex];
    const auto selectedOnLine = findSpanOnLine(selection.getSpan(), line);

    if (selectedOnLine.isEmpty())
        return;

    const auto lineText = getWrappedLineText(text.content, line);
    const auto startX = measureText(lineText.substr(0, selectedOnLine.begin), contentFont);
    const auto endX = measureText(lineText.substr(0, selectedOnLine.end), contentFont);

    g.setColour(toColor(theme.selection));
    g.fillRect({layout.content.x + startX, lineTop, endX - startX, layout.contentLineHeight});
}

void NotifyUserPrompt::paintLinkPiece(UI::Graphics& g,
                                      const std::string& piece,
                                      Point start,
                                      bool isHovered) const
{
    const auto linkColour = toColor(theme.ansi[linkColourIndex]);
    const auto underlineY = start.y + linkUnderlineGap;
    const auto pieceWidth = measureText(piece, contentFont);

    g.setColour(isHovered ? linkColour.brighter(hoverBrightening) : linkColour);
    g.drawText(piece, start);
    g.drawLine({start.x, underlineY}, {start.x + pieceWidth, underlineY}, dividerThickness);
}

void NotifyUserPrompt::paintContentText(UI::Graphics& g,
                                        std::size_t lineIndex,
                                        float baseline) const
{
    const auto line = layout.contentLines[lineIndex];
    const auto lineText = getContentLineText(lineIndex);
    const auto findPieceStart = [&](std::size_t byteOnLine) {
        return Point {layout.content.x + measureText(lineText.substr(0, byteOnLine), contentFont),
                      baseline};
    };
    auto drawnUpTo = std::size_t {0};

    for (auto linkIndex = std::size_t {0}; hasLinkOpener() && linkIndex < links.size(); ++linkIndex)
    {
        const auto linkOnLine = findSpanOnLine(links[linkIndex], line);

        if (linkOnLine.isEmpty())
            continue;

        g.setColour(toColor(theme.foreground));
        g.drawText(lineText.substr(drawnUpTo, linkOnLine.begin - drawnUpTo),
                   findPieceStart(drawnUpTo));
        paintLinkPiece(g,
                       lineText.substr(linkOnLine.begin, linkOnLine.end - linkOnLine.begin),
                       findPieceStart(linkOnLine.begin),
                       hoveredLink == linkIndex);
        drawnUpTo = linkOnLine.end;
    }

    g.setColour(toColor(theme.foreground));
    g.drawText(lineText.substr(drawnUpTo), findPieceStart(drawnUpTo));
}

void NotifyUserPrompt::paintContent(UI::Graphics& g) const
{
    g.setFont(contentFont);

    for (auto lineIndex = std::size_t {0}; lineIndex < layout.contentLines.size(); ++lineIndex)
    {
        const auto lineTop =
            layout.content.y + static_cast<float>(lineIndex) * layout.contentLineHeight;
        paintContentSelection(g, lineIndex, lineTop);
        paintContentText(g, lineIndex, lineTop + g.ascent());
    }
}

void NotifyUserPrompt::paintTypedResponseField(UI::Graphics& g) const
{
    if (!layout.typedResponseField)
        return;

    const auto& field = *layout.typedResponseField;

    g.setColour(toColor(theme.background));
    g.fillRoundedRect(field, buttonCornerRadius);
    g.setColour(toColor(theme.selection));
    g.drawRoundedRect(field, buttonCornerRadius, dividerThickness);

    const auto textArea = field.inset(typedResponseFieldPadding, 0.0f);
    const auto cursorWidth = measureText(typingCursor, contentFont);
    auto shown = typedResponse;

    // Keep the end of a long answer, where the typing is, in view.
    while (!shown.empty() && measureText(shown, contentFont) + cursorWidth > textArea.w)
        shown.erase(0, findNextCodepointEnd(shown, 0));

    g.setFont(contentFont);
    g.setColour(toColor(theme.foreground));
    g.drawText(shown + typingCursor, textArea);
}

void NotifyUserPrompt::paintButton(UI::Graphics& g,
                                   const Button& button,
                                   bool isHovered) const
{
    const auto fill = [&]
    {
        if (button.action == ButtonAction::AnswerWithOption
            || button.action == ButtonAction::SendTypedResponse)
            return toColor(theme.selection);

        return toColor(theme.background);
    }();

    g.setColour(isHovered ? fill.brighter(hoverBrightening) : fill);
    g.fillRoundedRect(button.bounds, buttonCornerRadius);
    g.setColour(toColor(theme.paneBorderActive));
    g.drawRoundedRect(button.bounds, buttonCornerRadius, dividerThickness);

    g.setFont(buttonFont);
    g.setColour(toColor(theme.foreground));
    g.drawText(button.caption, button.bounds, UI::Justification::Centred);
}

void NotifyUserPrompt::paint(UI::Graphics& g)
{
    g.fillAll(toColor(theme.background).brighter(backgroundBrightening));

    paintHeader(g);
    paintContent(g);
    paintTypedResponseField(g);

    for (auto index = std::size_t {0}; index < layout.buttons.size(); ++index)
        paintButton(g, layout.buttons[index], hoveredButton == index);
}
} // namespace term
