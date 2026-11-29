#include "SessionListView.h"

#include <Multiplexer/HostColours.h>
#include <Multiplexer/TextLayout.h>

#include <algorithm>
#include <limits>
#include <optional>

namespace term::claude
{
using namespace eacp;
using UI::Rect;
namespace KeyCode = UI::KeyCode;

namespace
{
constexpr auto outerPadding = 16.0f;
constexpr auto rowPadding = 8.0f;
constexpr auto rowGap = 2.0f;
constexpr auto stripeWidth = 4.0f;
constexpr auto stripeGap = 10.0f;
constexpr auto columnGap = 12.0f;
constexpr auto cornerRadius = 6.0f;
constexpr auto outlineThickness = 1.5f;
constexpr auto pageRowCount = 10;
constexpr auto buttonPadding = 10.0f;
constexpr auto buttonOutlineThickness = 1.0f;
constexpr auto heading = "Claude sessions";
constexpr auto emptyText = "No Claude sessions yet.";

bool isPreviousKey(const UI::KeyEvent& event)
{
    return event.keyCode == KeyCode::UpArrow || (event.modifiers.control && event.charactersIgnoringModifiers == "p");
}

bool isNextKey(const UI::KeyEvent& event)
{
    return event.keyCode == KeyCode::DownArrow || (event.modifiers.control && event.charactersIgnoringModifiers == "n");
}

// Past every row when y is above the first or no row has a height yet.
std::size_t findRowIndexAt(float y, float step)
{
    if (y < 0.0f || step <= 0.0f)
        return std::numeric_limits<std::size_t>::max();

    return static_cast<std::size_t>(y / step);
}

std::optional<int> findSelectionMove(const UI::KeyEvent& event)
{
    if (isPreviousKey(event))
        return -1;

    if (isNextKey(event))
        return 1;

    if (event.keyCode == KeyCode::PageUp)
        return -pageRowCount;

    if (event.keyCode == KeyCode::PageDown)
        return pageRowCount;

    return std::nullopt;
}

HostRowColours findHostColours(const AppConfig& config, const SessionRow& row)
{
    if (row.host.empty())
        return getThisMachineColours(config);

    return getColourBlindSafeHostRowColours(config, row.host);
}
} // namespace

SessionListView::SessionListView(const AppConfig& configToUse)
    : config(configToUse)
    , style(configToUse)
{
    setWantsKeyboardFocus(true);
    setInterceptsMouseClicks(true);
    viewport.setContent(rows);
    viewport.setScrollbarsShown(false, true);
    addAndMakeVisible(viewport);
}

void SessionListView::setList(SessionList listToShow, std::int64_t nowMilliseconds)
{
    list = std::move(listToShow);
    rowTexts.clear();

    for (const auto& session: list.sessions)
        rowTexts.push_back(describeSessionRow(session, nowMilliseconds));

    const auto rowCount = static_cast<int>(list.sessions.size());
    selectedRow = std::min(selectedRow, rowCount - 1);

    if (selectedRow < 0 && rowCount > 0)
        selectedRow = 0;

    resized();
    repaint();
    rows.repaint();
}

void SessionListView::setKeyHint(std::string hint)
{
    keyHint = std::move(hint);
    resized();
    repaint();
}

void SessionListView::setBackCaption(std::string caption)
{
    backCaption = std::move(caption);
    resized();
    repaint();
}

bool SessionListView::isBackButtonTap(const UI::MouseEvent& event) const
{
    return !backCaption.empty() && isTap(event) && backButton.contains(event.position);
}

void SessionListView::mouseUp(const UI::MouseEvent& event)
{
    if (isBackButtonTap(event))
        onDismissed();
}

int SessionListView::getSelectedRow() const
{
    return selectedRow;
}

float SessionListView::calculateRowHeight() const
{
    return findLineHeight(*this, style.bodyFont) + findLineHeight(*this, style.detailFont) + 2.0f * rowPadding;
}

float SessionListView::calculateHeaderHeight() const
{
    auto lineCount = 1.0f + static_cast<float>(wrapNotices().size());
    auto height = findLineHeight(*this, style.titleFont) + lineCount * findLineHeight(*this, style.detailFont);

    if (!keyHint.empty())
        height += findLineHeight(*this, style.detailFont);

    return height + 2.0f * outerPadding;
}

void SessionListView::resized()
{
    const auto header = calculateHeaderHeight();
    viewport.setBounds({0.0f, header, getWidth(), std::max(0.0f, getHeight() - header)});
    layOutRows();

    backButton = {};

    if (!backCaption.empty())
    {
        const auto width = measureText(backCaption, style.bodyFont) + 2.0f * buttonPadding;
        backButton = {getWidth() - outerPadding - width, outerPadding, width, findLineHeight(*this, style.titleFont)};
    }
}

void SessionListView::layOutRows()
{
    const auto rowCount = static_cast<float>(list.sessions.size());
    viewport.setContentSize(viewport.getWidth(), rowCount * (calculateRowHeight() + rowGap) + outerPadding);
}

// Each machine's notice wrapped to the width, so a phone shows the reason whole.
std::vector<std::string> SessionListView::wrapNotices() const
{
    const auto width = getWidth() - 2.0f * outerPadding;
    auto lines = std::vector<std::string> {};

    if (width <= 0.0f)
        return lines;

    for (const auto& notice: list.notices)
    {
        const auto glyph = notice.availability == MachineAvailability::Connecting ? "… " : "✗ ";

        for (auto& line: wrapTextToWidth(glyph + notice.text, width, detailWidths.makeMeasurer()))
            lines.push_back(std::move(line));
    }

    return lines;
}

std::string SessionListView::describeHeading() const
{
    return std::string {heading} + " · " + std::to_string(list.sessions.size());
}

void SessionListView::paint(UI::Graphics& g)
{
    g.fillAll(style.getBackground());

    auto y = outerPadding;
    const auto width = getWidth() - 2.0f * outerPadding;
    const auto measureDetail = detailWidths.makeMeasurer();

    g.setFont(style.titleFont);
    g.setColour(style.getText());
    g.drawText(describeHeading(), {outerPadding, y, width, g.lineHeight()});
    y += g.lineHeight();

    g.setFont(style.detailFont);
    g.setColour(style.getDimText());

    if (!keyHint.empty())
    {
        g.drawText(truncateTextToWidth(keyHint, width, measureDetail), {outerPadding, y, width, g.lineHeight()});
        y += g.lineHeight();
    }

    for (const auto& line: wrapNotices())
    {
        g.drawText(line, {outerPadding, y, width, g.lineHeight()});
        y += g.lineHeight();
    }

    if (list.sessions.empty() && list.notices.empty())
        g.drawText(emptyText, {outerPadding, y, width, g.lineHeight()});

    g.setColour(style.getDivider());
    g.drawLine({0.0f, viewport.getBounds().y}, {getWidth(), viewport.getBounds().y});

    if (!backCaption.empty())
    {
        g.setColour(style.getRaisedBackground());
        g.fillRoundedRect(backButton, cornerRadius);
        g.setColour(style.getDivider());
        g.drawRoundedRect(backButton, cornerRadius, buttonOutlineThickness);
        g.setFont(style.bodyFont);
        g.setColour(style.getText());
        g.drawText(backCaption, backButton, UI::Justification::Centred);
    }
}

bool SessionListView::keyDown(const UI::KeyEvent& event)
{
    if (const auto delta = findSelectionMove(event))
    {
        moveSelection(*delta);
        return true;
    }

    if (event.keyCode == KeyCode::Escape)
    {
        onDismissed();
        return true;
    }

    return chooseSelectedRowForKey(event);
}

bool SessionListView::chooseSelectedRowForKey(const UI::KeyEvent& event)
{
    if (selectedRow < 0)
        return false;

    const auto& session = list.sessions[static_cast<std::size_t>(selectedRow)];

    if (event.keyCode == KeyCode::Return)
        onSessionChosen(session);
    else if (event.keyCode == KeyCode::Tab)
        onChatChosen(session);
    else
        return false;

    return true;
}

void SessionListView::moveSelection(int delta)
{
    const auto rowCount = static_cast<int>(list.sessions.size());

    if (rowCount == 0)
        return;

    selectedRow = std::clamp(selectedRow + delta, 0, rowCount - 1);
    scrollSelectedRowIntoView();
    rows.repaint();
}

void SessionListView::scrollSelectedRowIntoView()
{
    const auto step = calculateRowHeight() + rowGap;
    const auto rowTop = static_cast<float>(selectedRow) * step;
    const auto view = viewport.getViewPosition();
    const auto visibleHeight = viewport.getViewArea().h;

    if (rowTop < view.y)
        viewport.setViewPosition({view.x, rowTop});
    else if (rowTop + step > view.y + visibleHeight)
        viewport.setViewPosition({view.x, rowTop + step - visibleHeight});
}

void SessionListView::chooseRow(std::size_t index)
{
    if (index < list.sessions.size())
        onSessionChosen(list.sessions[index]);
}

SessionListView::Rows::Rows(SessionListView& ownerToUse)
    : owner(ownerToUse)
{
    setInterceptsMouseClicks(true);
}

void SessionListView::Rows::paint(UI::Graphics& g)
{
    const auto step = owner.calculateRowHeight() + rowGap;

    for (auto index = std::size_t {0}; index < owner.list.sessions.size(); ++index)
    {
        const auto top = static_cast<float>(index) * step;
        paintRow(g, index, {outerPadding, top, getWidth() - 2.0f * outerPadding, step - rowGap});
    }
}

void SessionListView::Rows::paintRow(UI::Graphics& g, std::size_t index, Rect bounds) const
{
    const auto& session = owner.list.sessions[index];
    const auto& text = owner.rowTexts[index];
    const auto& style = owner.style;
    const auto colours = findHostColours(owner.config, session.row);
    const auto isSelected = static_cast<int>(index) == owner.selectedRow;

    g.setColour(style.getRaisedBackground());
    g.fillRoundedRect(bounds, cornerRadius);
    g.setColour(toColor(colours.stripe));
    g.fillRect({bounds.x, bounds.y, stripeWidth, bounds.h});

    if (isSelected)
    {
        g.setColour(style.getText());
        g.drawRoundedRect(bounds, cornerRadius, outlineThickness);
    }

    const auto left = bounds.x + stripeWidth + stripeGap;
    const auto right = bounds.x + bounds.w - stripeGap;
    const auto titleTop = bounds.y + rowPadding;

    g.setFont(style.bodyFont);
    const auto measureBody = owner.bodyWidths.makeMeasurer();
    const auto measureDetail = owner.detailWidths.makeMeasurer();
    const auto statusWidth = measureBody(text.status);
    const auto ageWidth = measureDetail(text.age);
    const auto titleLineHeight = g.lineHeight();
    g.setColour(getActivityColour(session.row.activity, style));
    g.drawText(text.status, {left, titleTop, statusWidth, titleLineHeight});

    const auto titleLeft = left + statusWidth + columnGap;
    const auto titleWidth = std::max(0.0f, right - ageWidth - columnGap - titleLeft);
    g.setColour(style.getText());
    g.drawText(truncateTextToWidth(text.title, titleWidth, measureBody), {titleLeft, titleTop, titleWidth, titleLineHeight});

    g.setFont(style.detailFont);
    g.setColour(style.getDimText());
    g.drawText(text.age, {right - ageWidth, titleTop, ageWidth, titleLineHeight});

    const auto detailTop = titleTop + titleLineHeight;
    const auto paneMarkWidth = measureDetail(text.paneMark);
    const auto placeWidth = std::max(0.0f, right - left - paneMarkWidth - columnGap);
    g.drawText(truncateTextToWidth(text.place, placeWidth, measureDetail), {left, detailTop, placeWidth, g.lineHeight()});

    g.setColour(style.getText());
    g.drawText(text.paneMark, {right - paneMarkWidth, detailTop, paneMarkWidth, g.lineHeight()});
}

void SessionListView::Rows::mouseUp(const UI::MouseEvent& event)
{
    const auto step = owner.calculateRowHeight() + rowGap;

    const auto index = findRowIndexAt(event.position.y, step);

    if (!isTap(event) || index >= owner.list.sessions.size())
        return;

    owner.selectedRow = static_cast<int>(index);
    repaint();
    owner.chooseRow(index);
}
} // namespace term::claude
