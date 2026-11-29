#include "ChatView.h"

#include <ClaudeSessions/SessionListText.h>

#include <Multiplexer/AgeText.h>
#include <TerminalView/LinkDetection.h>

#include <eacp/Core/App/Clipboard.h>
#include <eacp/Core/Platform/Platform.h>

#include <algorithm>
#include <map>

namespace term::claude
{
using namespace eacp;
using UI::Point;
using UI::Rect;
namespace KeyCode = UI::KeyCode;

namespace
{
constexpr auto outerPadding = 16.0f;
constexpr auto blockGap = 12.0f;
constexpr auto cardPadding = 8.0f;
constexpr auto cornerRadius = 6.0f;
constexpr auto buttonPadding = 10.0f;
constexpr auto buttonGap = 8.0f;
constexpr auto dividerThickness = 1.0f;
constexpr auto bannerOutline = 1.5f;
constexpr auto linkUnderlineGap = 2.0f;
constexpr auto followingTolerance = 24.0f;
constexpr auto longestBannerLineCount = std::size_t {3};
constexpr auto backCaption = "‹ Sessions";
constexpr auto terminalCaption = "Terminal ⇄";
constexpr auto loadingText = "Loading the conversation…";
constexpr auto goneText = "This session is no longer listed on its machine.";
constexpr auto emptyChatText = "Nothing has been said in this session yet.";
constexpr auto copyShortcutLetter = "c";
constexpr auto separator = " · ";

bool isCopyShortcut(const UI::KeyEvent& event)
{
    if (event.charactersIgnoringModifiers != copyShortcutLetter)
        return false;

    if constexpr (Platform::isApple())
        return event.modifiers.command;

    return event.modifiers.control;
}

bool isWaitingOnUser(const WatchedChat& watched)
{
    return watched.chat.isWaitingOnPermission || claude::isWaitingOnUser(watched.session.row.activity);
}

std::string findWaitingToolCallLine(const Chat& chat)
{
    for (auto entry = chat.entries.rbegin(); entry != chat.entries.rend(); ++entry)
    {
        if (entry->kind == ChatEntryKind::ToolCall && entry->toolProgress == ToolCallProgress::WaitingOnUser)
            return entry->toolName + separator + entry->text.substr(0, entry->text.find('\n'));
    }

    return {};
}

std::vector<ByteSpan> findLinksInField(const std::string& text)
{
    auto links = std::vector<ByteSpan> {};

    for (const auto url: findEveryUrlIn(text))
        links.push_back({url.begin, url.end});

    return links;
}

std::vector<ByteSpan> findLinkPiecesOnLine(const std::vector<ByteSpan>& links, const ChatLine& line)
{
    auto pieces = std::vector<ByteSpan> {};

    for (const auto& link: links)
    {
        if (const auto piece = findSpanOnLine(link, line.source); !piece.isEmpty())
            pieces.push_back(piece);
    }

    return pieces;
}

// Each of the block's lines' URLs, as bytes of the line, found once per field.
std::vector<std::vector<ByteSpan>> findLinksOnBlockLines(const ChatBlock& block, const ChatEntry& entry)
{
    auto onLines = std::vector<std::vector<ByteSpan>>(block.lines.size());
    auto linksByField = std::map<ChatTextField, std::vector<ByteSpan>> {};

    for (auto index = std::size_t {0}; index < block.lines.size(); ++index)
    {
        const auto field = block.lines[index].field;

        if (field == ChatTextField::None)
            continue;

        if (!linksByField.contains(field))
            linksByField[field] = findLinksInField(getFieldText(entry, field));

        onLines[index] = findLinkPiecesOnLine(linksByField[field], block.lines[index]);
    }

    return onLines;
}

bool isInAField(const auto& place)
{
    return place && place->field != ChatTextField::None;
}

bool isSameField(const auto& first, const auto& second)
{
    return first.blockIndex == second.blockIndex && first.field == second.field;
}
} // namespace

ChatView::ChatView(const AppConfig& configToUse)
    : config(configToUse)
    , style(configToUse)
{
    setWantsKeyboardFocus(true);
    setInterceptsMouseClicks(true);
    viewport.setContent(conversation);
    viewport.setScrollbarsShown(false, true);
    addAndMakeVisible(viewport);
}

TextWidthMeasurer ChatView::createMeasurer(const UI::Font& font) const
{
    if (&font == &style.bodyFont || &font == &style.boldBodyFont)
        return bodyWidths.makeMeasurer();

    if (&font == &style.detailFont)
        return detailWidths.makeMeasurer();

    return [this, &font](const std::string& text) { return measureText(text, font); };
}

void ChatView::setChat(const std::optional<WatchedChat>& chatToShow, std::int64_t nowMilliseconds)
{
    const auto wasFollowing = isFollowingTheEnd();
    watched = chatToShow;
    ageText.clear();

    if (watched && watched->session.row.lastActivityMilliseconds > 0)
        ageText = describeLastUseAge(nowMilliseconds - watched->session.row.lastActivityMilliseconds);

    resized();

    if (wasFollowing)
        scrollToTheEnd();

    repaint();
}

void ChatView::showFromTheEnd()
{
    unfoldedEntryIds.clear();
    selectionAnchor.reset();
    selectionFocus.reset();
    layOutConversation();
    scrollToTheEnd();
}

bool ChatView::hasTerminal() const
{
    return watched && watched->session.paneId.has_value();
}

float ChatView::calculateHeaderHeight() const
{
    return findLineHeight(*this, style.titleFont) + findLineHeight(*this, style.detailFont) + 2.0f * outerPadding;
}

std::vector<std::string> ChatView::wrapWaitingBanner() const
{
    if (!watched || !isWaitingOnUser(*watched))
        return {};

    const auto textWidth = getWidth() - 2.0f * (outerPadding + cardPadding);
    auto lines = wrapTextToWidth(describeWaitingBanner(), textWidth, createMeasurer(style.bodyFont));
    lines.resize(std::min(lines.size(), longestBannerLineCount));
    return lines;
}

float ChatView::calculateFooterHeight() const
{
    const auto lineCount = static_cast<float>(wrapWaitingBanner().size());

    if (lineCount == 0.0f)
        return 0.0f;

    return lineCount * findLineHeight(*this, style.bodyFont) + 2.0f * cardPadding + outerPadding;
}

void ChatView::resized()
{
    const auto header = calculateHeaderHeight();
    const auto footer = calculateFooterHeight();
    viewport.setBounds({0.0f, header, getWidth(), std::max(0.0f, getHeight() - header - footer)});

    const auto titleLineHeight = findLineHeight(*this, style.titleFont);
    const auto buttonHeight = titleLineHeight;
    const auto backWidth = measureText(backCaption, style.bodyFont) + 2.0f * buttonPadding;
    backButton = {outerPadding, outerPadding, backWidth, buttonHeight};

    terminalButton = {};

    if (hasTerminal())
    {
        const auto terminalWidth = measureText(terminalCaption, style.bodyFont) + 2.0f * buttonPadding;
        terminalButton = {getWidth() - outerPadding - terminalWidth, outerPadding, terminalWidth, buttonHeight};
    }

    layOutConversation();
}

void ChatView::layOutConversation()
{
    auto settings = ChatLayoutSettings {};
    settings.width = std::max(0.0f, viewport.getWidth() - 2.0f * (outerPadding + cardPadding));
    settings.lineHeight = findLineHeight(*this, style.bodyFont);
    settings.gapBetweenBlocks = blockGap;
    settings.measureWidth = createMeasurer(style.bodyFont);
    settings.unfoldedEntryIds = unfoldedEntryIds;

    layout = {};

    if (watched)
        layout = layOutChat(watched->chat, settings);

    findLinksOnLines();
    viewport.setContentSize(viewport.getWidth(), layout.height + 2.0f * outerPadding);
    conversation.repaint();
}

void ChatView::findLinksOnLines()
{
    linksOnLines.clear();

    for (const auto& block: layout.blocks)
    {
        linksOnLines.emplace_back(block.lines.size());

        if (onOpenLink)
            linksOnLines.back() = findLinksOnBlockLines(block, watched->chat.entries[block.entryIndex]);
    }
}

bool ChatView::isFollowingTheEnd() const
{
    const auto view = viewport.getViewPosition();
    return view.y >= viewport.getMaximumViewPosition().y - followingTolerance;
}

void ChatView::scrollToTheEnd()
{
    viewport.setViewPosition({0.0f, viewport.getMaximumViewPosition().y});
}

void ChatView::toggleFolding(std::size_t blockIndex)
{
    const auto& id = watched->chat.entries[layout.blocks[blockIndex].entryIndex].id;

    if (!unfoldedEntryIds.erase(id))
        unfoldedEntryIds.insert(id);

    selectionAnchor.reset();
    selectionFocus.reset();
    layOutConversation();
}

bool ChatView::isSelectionIn(std::size_t blockIndex, ChatTextField field) const
{
    return hasSelection() && selectionAnchor->blockIndex == blockIndex && selectionAnchor->field == field;
}

bool ChatView::hasSelection() const
{
    return selectionAnchor.has_value() && selectionFocus.has_value() && watched.has_value();
}

std::string ChatView::getSelectedText() const
{
    if (!hasSelection())
        return {};

    const auto& entry = watched->chat.entries[layout.blocks[selectionAnchor->blockIndex].entryIndex];
    const auto selection = TextSelection {selectionAnchor->byteIndex, selectionFocus->byteIndex};
    return getTextOfSpan(getFieldText(entry, selectionAnchor->field), selection.getSpan());
}

void ChatView::copySelection() const
{
    if (const auto text = getSelectedText(); !text.empty())
        Clipboard::copyText(text);
}

bool ChatView::keyDown(const UI::KeyEvent& event)
{
    if (isCopyShortcut(event))
        copySelection();
    else if (event.keyCode == KeyCode::Escape)
        onBack();
    else if (event.keyCode == KeyCode::End)
        scrollToTheEnd();
    else
        return false;

    return true;
}

void ChatView::mouseUp(const UI::MouseEvent& event)
{
    if (!isTap(event))
        return;

    if (backButton.contains(event.position))
        onBack();
    else if (hasTerminal() && terminalButton.contains(event.position))
        onShowTerminal();
}

std::string ChatView::describeWaitingBanner() const
{
    const auto line = findWaitingToolCallLine(watched->chat);

    if (line.empty())
        return "▲ Claude is waiting on you. Answer in the terminal.";

    return "▲ Claude is waiting on you: " + line + ". Answer in the terminal.";
}

void ChatView::paintButton(UI::Graphics& g, Rect bounds, const std::string& caption) const
{
    g.setColour(style.getRaisedBackground());
    g.fillRoundedRect(bounds, cornerRadius);
    g.setColour(style.getDivider());
    g.drawRoundedRect(bounds, cornerRadius, dividerThickness);
    g.setFont(style.bodyFont);
    g.setColour(style.getText());
    g.drawText(caption, bounds, UI::Justification::Centred);
}

void ChatView::paintHeader(UI::Graphics& g) const
{
    paintButton(g, backButton, backCaption);

    if (hasTerminal())
        paintButton(g, terminalButton, terminalCaption);

    if (!watched)
        return;

    const auto& row = watched->session.row;
    const auto titleLeft = backButton.x + backButton.w + buttonGap;
    const auto titleRight = hasTerminal() ? terminalButton.x - buttonGap : getWidth() - outerPadding;
    const auto titleWidth = std::max(0.0f, titleRight - titleLeft);
    const auto text = describeSessionRow(watched->session, 0);

    g.setFont(style.titleFont);
    g.setColour(style.getText());
    g.drawText(truncateTextToWidth(text.title, titleWidth, createMeasurer(style.titleFont)),
               {titleLeft, outerPadding, titleWidth, g.lineHeight()});

    const auto detailTop = outerPadding + findLineHeight(*this, style.titleFont);
    const auto detailWidth = getWidth() - 2.0f * outerPadding;
    const auto statusWidth = measureText(text.status, style.detailFont);
    g.setFont(style.detailFont);
    g.setColour(getActivityColour(row.activity, style));
    g.drawText(text.status, {outerPadding, detailTop, statusWidth, g.lineHeight()});

    auto place = separator + text.place;

    if (!ageText.empty())
        place += separator + ageText;

    if (!text.paneMark.empty())
        place += separator + text.paneMark;

    const auto placeWidth = std::max(0.0f, detailWidth - statusWidth);
    g.setColour(style.getDimText());
    g.drawText(truncateTextToWidth(place, placeWidth, createMeasurer(style.detailFont)),
               {outerPadding + statusWidth, detailTop, placeWidth, g.lineHeight()});

    g.setColour(style.getDivider());
    g.drawLine({0.0f, viewport.getBounds().y}, {getWidth(), viewport.getBounds().y}, dividerThickness);
}

void ChatView::paintFooter(UI::Graphics& g) const
{
    const auto footer = calculateFooterHeight();

    if (footer <= 0.0f)
        return;

    const auto banner = Rect {outerPadding,
                              getHeight() - footer + outerPadding / 2.0f,
                              getWidth() - 2.0f * outerPadding,
                              footer - outerPadding};
    const auto waitingColour = getActivityColour(SessionActivity::WaitingOnPermission, style);

    g.setColour(style.getRaisedBackground());
    g.fillRoundedRect(banner, cornerRadius);
    g.setColour(waitingColour);
    g.drawRoundedRect(banner, cornerRadius, bannerOutline);

    const auto lineHeight = findLineHeight(*this, style.bodyFont);
    auto lineTop = banner.y + cardPadding;
    g.setFont(style.bodyFont);
    g.setColour(style.getText());

    for (const auto& line: wrapWaitingBanner())
    {
        g.drawText(line, {banner.x + cardPadding, lineTop, banner.w - 2.0f * cardPadding, lineHeight});
        lineTop += lineHeight;
    }
}

void ChatView::paint(UI::Graphics& g)
{
    g.fillAll(style.getBackground());
    paintHeader(g);
    paintFooter(g);
}

ChatView::Conversation::Conversation(ChatView& ownerToUse)
    : owner(ownerToUse)
{
    setInterceptsMouseClicks(true);
}

std::string ChatView::describeMissingConversation() const
{
    if (!watched)
        return goneText;

    if (watched->hasArrived)
        return emptyChatText;

    if (!watched->unavailableReason.empty())
        return "The host could not send this conversation: " + watched->unavailableReason;

    return loadingText;
}

bool ChatView::hasConversationToShow() const
{
    return watched && watched->hasArrived && !layout.blocks.empty();
}

void ChatView::Conversation::paint(UI::Graphics& g)
{
    const auto& style = owner.style;

    if (!owner.hasConversationToShow())
    {
        g.setFont(style.bodyFont);
        g.setColour(style.getDimText());
        g.drawText(owner.describeMissingConversation(),
                   {outerPadding, outerPadding, getWidth() - 2.0f * outerPadding, g.lineHeight()});
        return;
    }

    for (auto index = std::size_t {0}; index < owner.layout.blocks.size(); ++index)
        paintBlock(g, index);
}

void ChatView::Conversation::paintBlock(UI::Graphics& g, std::size_t blockIndex) const
{
    const auto& block = owner.layout.blocks[blockIndex];
    const auto top = outerPadding + block.top;
    const auto& entry = owner.watched->chat.entries[block.entryIndex];

    if (entry.kind == ChatEntryKind::UserPrompt || block.isUnfolded)
    {
        g.setColour(owner.style.getRaisedBackground());
        g.fillRoundedRect({outerPadding, top - cardPadding / 2.0f, getWidth() - 2.0f * outerPadding, block.height + cardPadding},
                          cornerRadius);
    }

    const auto lineHeight = findLineHeight(owner, owner.style.bodyFont);

    for (auto index = std::size_t {0}; index < block.lines.size(); ++index)
        paintLine(g, blockIndex, index, top + static_cast<float>(index) * lineHeight);
}

const UI::Font& ChatView::Conversation::chooseLineFont(const ChatLine& line) const
{
    if (line.style == ChatLineStyle::SpeakerLabel)
        return owner.style.boldBodyFont;

    return owner.style.bodyFont;
}

Graphics::Color ChatView::Conversation::chooseLineColour(const ChatBlock& block, const ChatLine& line) const
{
    const auto& style = owner.style;
    const auto& entry = owner.watched->chat.entries[block.entryIndex];

    switch (line.style)
    {
        case ChatLineStyle::FoldedHeader:
            if (entry.kind == ChatEntryKind::ToolCall)
                return getToolCallProgressColour(entry.toolProgress, style);

            return style.getDimText();
        case ChatLineStyle::Error:
            return getToolCallProgressColour(ToolCallProgress::Failed, style);
        case ChatLineStyle::Thinking:
        case ChatLineStyle::ToolInput:
        case ChatLineStyle::Notice:
        case ChatLineStyle::LinesLeftOut:
            return style.getDimText();
        default:
            return style.getText();
    }
}

void ChatView::Conversation::paintSelectionOnLine(UI::Graphics& g,
                                                  const ChatBlock& block,
                                                  const ChatLine& line,
                                                  float top) const
{
    const auto blockIndex = static_cast<std::size_t>(&block - owner.layout.blocks.data());

    if (!owner.isSelectionIn(blockIndex, line.field))
        return;

    const auto selection = TextSelection {owner.selectionAnchor->byteIndex, owner.selectionFocus->byteIndex};
    const auto selected = findSpanOnLine(selection.getSpan(), line.source);

    if (selected.isEmpty())
        return;

    const auto& font = chooseLineFont(line);
    const auto left = outerPadding + cardPadding;
    const auto measure = owner.createMeasurer(font);
    const auto startX = measure(line.text.substr(0, selected.begin));
    const auto endX = measure(line.text.substr(0, selected.end));
    g.setColour(owner.style.getDivider());
    g.fillRect({left + startX, top, endX - startX, findLineHeight(owner, font)});
}

void ChatView::Conversation::paintLinkPiece(UI::Graphics& g, const std::string& piece, Point start) const
{
    const auto width = owner.createMeasurer(owner.style.bodyFont)(piece);
    const auto underlineY = start.y + linkUnderlineGap;
    g.setColour(owner.style.getLinkColour());
    g.drawText(piece, start);
    g.drawLine({start.x, underlineY}, {start.x + width, underlineY}, dividerThickness);
}

void ChatView::Conversation::paintLine(UI::Graphics& g, std::size_t blockIndex, std::size_t lineIndex, float top) const
{
    const auto& block = owner.layout.blocks[blockIndex];
    const auto& line = block.lines[lineIndex];
    const auto left = outerPadding + cardPadding;
    const auto colour = chooseLineColour(block, line);

    paintSelectionOnLine(g, block, line, top);
    g.setFont(chooseLineFont(line));

    const auto baseline = top + g.ascent();
    const auto measure = owner.createMeasurer(chooseLineFont(line));
    const auto findPieceStart = [&](std::size_t byteOnLine)
    { return Point {left + measure(line.text.substr(0, byteOnLine)), baseline}; };
    auto drawnUpTo = std::size_t {0};

    for (const auto& link: owner.linksOnLines[blockIndex][lineIndex])
    {
        g.setColour(colour);
        g.drawText(line.text.substr(drawnUpTo, link.begin - drawnUpTo), findPieceStart(drawnUpTo));
        paintLinkPiece(g, line.text.substr(link.begin, link.end - link.begin), findPieceStart(link.begin));
        drawnUpTo = link.end;
    }

    g.setColour(colour);
    g.drawText(line.text.substr(drawnUpTo), findPieceStart(drawnUpTo));
}

namespace
{
bool isInBlock(const ChatBlock& block, float y)
{
    return y >= block.top && y < block.top + block.height;
}
} // namespace

std::optional<ChatView::SelectionPlace> ChatView::Conversation::findPlaceAt(Point position) const
{
    const auto lineHeight = findLineHeight(owner, owner.style.bodyFont);
    const auto y = position.y - outerPadding;

    for (auto index = std::size_t {0}; lineHeight > 0.0f && index < owner.layout.blocks.size(); ++index)
    {
        const auto& block = owner.layout.blocks[index];

        if (!isInBlock(block, y))
            continue;

        const auto lineIndex = std::min(static_cast<std::size_t>((y - block.top) / lineHeight), block.lines.size() - 1);
        const auto& line = block.lines[lineIndex];
        const auto x = position.x - outerPadding - cardPadding;
        const auto boundary = findBoundaryNearestX(line.text, x, owner.createMeasurer(chooseLineFont(line)));
        return SelectionPlace {index, line.field, line.source.start + boundary};
    }

    return std::nullopt;
}

std::optional<std::string> ChatView::Conversation::findLinkAt(Point position) const
{
    const auto place = findPlaceAt(position);

    if (!owner.onOpenLink || !isInAField(place))
        return std::nullopt;

    const auto& entry = owner.watched->chat.entries[owner.layout.blocks[place->blockIndex].entryIndex];
    const auto& text = getFieldText(entry, place->field);

    for (const auto& link: findLinksInField(text))
    {
        if (link.contains(place->byteIndex))
            return getTextOfSpan(text, link);
    }

    return std::nullopt;
}

void ChatView::Conversation::mouseDown(const UI::MouseEvent& event)
{
    owner.selectionAnchor.reset();
    owner.selectionFocus.reset();

    if (event.fromTouch)
        return;

    if (const auto place = findPlaceAt(event.position); isInAField(place))
    {
        owner.selectionAnchor = place;
        owner.selectionFocus = place;
    }

    repaint();
}

void ChatView::Conversation::mouseDrag(const UI::MouseEvent& event)
{
    if (!owner.selectionAnchor)
        return;

    if (const auto place = findPlaceAt(event.position); place && isSameField(*place, *owner.selectionAnchor))
    {
        owner.selectionFocus = place;
        repaint();
    }
}

void ChatView::Conversation::mouseUp(const UI::MouseEvent& event)
{
    if (!isTap(event))
        return;

    owner.selectionAnchor.reset();
    owner.selectionFocus.reset();

    if (const auto link = findLinkAt(event.position))
    {
        owner.onOpenLink(*link);
        return;
    }

    const auto place = findPlaceAt(event.position);

    if (place && owner.layout.blocks[place->blockIndex].canFold)
        owner.toggleFolding(place->blockIndex);

    repaint();
}
} // namespace term::claude
