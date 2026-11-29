#pragma once

#include "ClaudeChat.h"

#include <Multiplexer/TextLayout.h>

#include <cstddef>
#include <set>
#include <string>
#include <vector>

// Where every line of a chat goes at a given width: what the chat view draws,
// worked out without a window so it can be tested.
namespace term::claude
{
enum class ChatLineStyle
{
    SpeakerLabel,
    Prompt,
    Reply,
    FoldedHeader,
    Thinking,
    ToolInput,
    ToolResult,
    Error,
    Notice,
    LinesLeftOut
};

// Which of an entry's texts a line shows.
enum class ChatTextField
{
    None,
    Text,
    ToolInput,
    ToolResult
};

struct ChatLine
{
    ChatLineStyle style = ChatLineStyle::Reply;
    ChatTextField field = ChatTextField::None;

    // The bytes of the field this line shows; for a line with no field, its own text.
    WrappedLine source;
    std::string text;
};

struct ChatBlock
{
    std::size_t entryIndex = 0;

    // Tapping the block folds or unfolds it: thinking and tool calls.
    bool canFold = false;
    bool isUnfolded = false;

    float top = 0.0f;
    float height = 0.0f;
    std::vector<ChatLine> lines;
};

struct ChatLayoutSettings
{
    float width = 0.0f;
    float lineHeight = 0.0f;
    float gapBetweenBlocks = 0.0f;
    TextWidthMeasurer measureWidth;

    // Ids of the thinking and tool call entries the user unfolded.
    std::set<std::string> unfoldedEntryIds;
};

struct ChatLayout
{
    std::vector<ChatBlock> blocks;
    float height = 0.0f;
};

ChatLayout layOutChat(const Chat& chat, const ChatLayoutSettings& settings);

// The field's text of an entry, which a line's source bytes index.
const std::string& getFieldText(const ChatEntry& entry, ChatTextField field);

// A folded thinking or tool call entry's one line: "▸ ✓ done · Bash · Run: just test".
std::string describeFoldedEntry(const ChatEntry& entry, bool isUnfolded);
} // namespace term::claude
