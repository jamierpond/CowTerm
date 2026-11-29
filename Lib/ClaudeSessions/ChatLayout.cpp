#include "ChatLayout.h"

#include <algorithm>
#include <limits>

namespace term::claude
{
namespace
{
// A prompt longer than this (claude's task notifications) shows its start.
constexpr auto longestPromptLineCount = std::size_t {8};
constexpr auto longestToolInputLineCount = std::size_t {6};
constexpr auto longestToolResultLineCount = std::size_t {20};
constexpr auto foldedMarker = "▸ ";
constexpr auto unfoldedMarker = "▾ ";
constexpr auto separator = " · ";
constexpr auto thinkingWords = "thinking";
constexpr auto youLabel = "you";
constexpr auto claudeLabel = "claude";

bool canFold(const ChatEntry& entry)
{
    return entry.kind == ChatEntryKind::Thinking || entry.kind == ChatEntryKind::ToolCall;
}

ChatLine makeLabelLine(ChatLineStyle style, std::string text)
{
    return {style, ChatTextField::None, {0, text.size()}, std::move(text)};
}

std::string describeLinesLeftOut(std::size_t count)
{
    if (count == 1)
        return "… 1 more line";

    return "… " + std::to_string(count) + " more lines";
}

// Wrapping measures every word, so a capped field wraps only the source lines
// it can show; the rest are counted, not wrapped.
struct ShownPart
{
    std::size_t length = 0;
    std::size_t sourceLinesLeftOut = 0;
};

std::size_t findEndOfFirstLines(const std::string& text, std::size_t lineCount)
{
    auto end = std::size_t {0};

    for (auto line = std::size_t {0}; line < lineCount && end < text.size(); ++line)
    {
        const auto newline = text.find('\n', end);
        end = newline == std::string::npos ? text.size() : newline + 1;
    }

    return end;
}

std::size_t countSourceLines(std::string_view text)
{
    const auto breaks = static_cast<std::size_t>(std::ranges::count(text, '\n'));
    const auto endsWithoutBreak = !text.empty() && text.back() != '\n';
    return breaks + static_cast<std::size_t>(endsWithoutBreak);
}

ShownPart findShownPart(const std::string& text, std::size_t longestLineCount)
{
    constexpr auto longestBytesPerShownLine = std::size_t {400};
    auto end = std::min(findEndOfFirstLines(text, longestLineCount), longestLineCount * longestBytesPerShownLine);
    const auto leftOut = countSourceLines(std::string_view {text}.substr(end));
    const auto endsOnABreak = end > 0 && text[end - 1] == '\n';

    // That line break would wrap to an empty line of its own.
    if (endsOnABreak && end < text.size())
        --end;

    return {end, leftOut};
}

struct FieldToWrap
{
    ChatTextField field = ChatTextField::Text;
    ChatLineStyle style = ChatLineStyle::Reply;
    std::size_t longestLineCount = std::numeric_limits<std::size_t>::max();
};

void addWrappedField(std::vector<ChatLine>& lines,
                     const ChatEntry& entry,
                     const FieldToWrap& toWrap,
                     const ChatLayoutSettings& settings)
{
    const auto& text = getFieldText(entry, toWrap.field);
    const auto shown = findShownPart(text, toWrap.longestLineCount);
    const auto wrapped = wrapTextToWidthKeepingPositions(text.substr(0, shown.length), settings.width, settings.measureWidth);
    const auto shownCount = std::min(wrapped.size(), toWrap.longestLineCount);

    for (auto index = std::size_t {0}; index < shownCount; ++index)
        lines.push_back({toWrap.style, toWrap.field, wrapped[index], getWrappedLineText(text, wrapped[index])});

    const auto leftOut = wrapped.size() - shownCount + shown.sourceLinesLeftOut;

    if (leftOut > 0)
        lines.push_back(makeLabelLine(ChatLineStyle::LinesLeftOut, describeLinesLeftOut(leftOut)));
}

void addFoldedHeader(std::vector<ChatLine>& lines,
                     const ChatEntry& entry,
                     bool isUnfolded,
                     const ChatLayoutSettings& settings)
{
    const auto header = describeFoldedEntry(entry, isUnfolded);
    lines.push_back(makeLabelLine(ChatLineStyle::FoldedHeader,
                                  truncateTextToWidth(header, settings.width, settings.measureWidth)));
}

void addToolCallLines(std::vector<ChatLine>& lines, const ChatEntry& entry, const ChatLayoutSettings& settings)
{
    if (!entry.toolInput.empty())
        addWrappedField(lines, entry, {ChatTextField::ToolInput, ChatLineStyle::ToolInput, longestToolInputLineCount}, settings);

    if (!entry.toolResult.empty())
        addWrappedField(lines, entry, {ChatTextField::ToolResult, ChatLineStyle::ToolResult, longestToolResultLineCount}, settings);
}

std::vector<ChatLine> layOutUnfoldableEntry(const ChatEntry& entry, const ChatLayoutSettings& settings)
{
    auto lines = std::vector<ChatLine> {};

    switch (entry.kind)
    {
        case ChatEntryKind::UserPrompt:
            lines.push_back(makeLabelLine(ChatLineStyle::SpeakerLabel, youLabel));
            addWrappedField(lines, entry, {ChatTextField::Text, ChatLineStyle::Prompt, longestPromptLineCount}, settings);
            break;
        case ChatEntryKind::AssistantText:
            lines.push_back(makeLabelLine(ChatLineStyle::SpeakerLabel, claudeLabel));
            addWrappedField(lines, entry, {ChatTextField::Text, ChatLineStyle::Reply}, settings);
            break;
        case ChatEntryKind::Error:
            addWrappedField(lines, entry, {ChatTextField::Text, ChatLineStyle::Error}, settings);
            break;
        default:
            addWrappedField(lines, entry, {ChatTextField::Text, ChatLineStyle::Notice}, settings);
            break;
    }

    return lines;
}

std::vector<ChatLine> layOutFoldableEntry(const ChatEntry& entry, bool isUnfolded, const ChatLayoutSettings& settings)
{
    auto lines = std::vector<ChatLine> {};
    addFoldedHeader(lines, entry, isUnfolded, settings);

    if (!isUnfolded)
        return lines;

    if (entry.kind == ChatEntryKind::Thinking)
        addWrappedField(lines, entry, {ChatTextField::Text, ChatLineStyle::Thinking}, settings);
    else
        addToolCallLines(lines, entry, settings);

    return lines;
}

std::vector<ChatLine> layOutEntry(const ChatEntry& entry, bool isUnfolded, const ChatLayoutSettings& settings)
{
    if (canFold(entry))
        return layOutFoldableEntry(entry, isUnfolded, settings);

    return layOutUnfoldableEntry(entry, settings);
}

std::string describeThinking(const ChatEntry& entry)
{
    const auto lineCount = std::ranges::count(entry.text, '\n') + 1;
    return std::string {thinkingWords} + separator + std::to_string(lineCount) + " lines";
}

std::string describeToolCall(const ChatEntry& entry)
{
    const auto progress = describeToolCallProgress(entry.toolProgress);
    auto line = std::string {progress.glyph} + " " + std::string {progress.words} + separator + entry.toolName;

    if (!entry.text.empty() && entry.text != entry.toolName)
        line += separator + entry.text.substr(0, entry.text.find('\n'));

    return line;
}
} // namespace

const std::string& getFieldText(const ChatEntry& entry, ChatTextField field)
{
    static const auto none = std::string {};

    switch (field)
    {
        case ChatTextField::Text:
            return entry.text;
        case ChatTextField::ToolInput:
            return entry.toolInput;
        case ChatTextField::ToolResult:
            return entry.toolResult;
        case ChatTextField::None:
            break;
    }

    return none;
}

std::string describeFoldedEntry(const ChatEntry& entry, bool isUnfolded)
{
    const auto* marker = isUnfolded ? unfoldedMarker : foldedMarker;

    if (entry.kind == ChatEntryKind::Thinking)
        return marker + describeThinking(entry);

    return marker + describeToolCall(entry);
}

ChatLayout layOutChat(const Chat& chat, const ChatLayoutSettings& settings)
{
    auto layout = ChatLayout {};

    for (auto index = std::size_t {0}; index < chat.entries.size(); ++index)
    {
        const auto& entry = chat.entries[index];
        auto block = ChatBlock {};
        block.entryIndex = index;
        block.canFold = canFold(entry);
        block.isUnfolded = block.canFold && settings.unfoldedEntryIds.contains(entry.id);
        block.lines = layOutEntry(entry, block.isUnfolded, settings);
        block.top = layout.height;
        block.height = static_cast<float>(block.lines.size()) * settings.lineHeight;
        layout.height += block.height + settings.gapBetweenBlocks;
        layout.blocks.push_back(std::move(block));
    }

    return layout;
}
} // namespace term::claude
