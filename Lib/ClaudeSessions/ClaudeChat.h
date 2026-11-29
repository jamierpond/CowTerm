#pragma once

#include "ClaudeSessionRow.h"

#include <ProtocolTypes.h>

#include <string>
#include <vector>

// A Claude conversation as the chat view lays it out: one entry per thing
// said or done, built from the chat channel's state the host keeps current.
namespace term::claude
{
enum class ChatEntryKind
{
    UserPrompt,
    AssistantText,
    Thinking,
    ToolCall,
    Error,
    Notice
};

enum class ToolCallProgress
{
    Preparing,
    Running,
    WaitingOnUser,
    Succeeded,
    Failed,
    Cancelled
};

struct ChatEntry
{
    ChatEntryKind kind = ChatEntryKind::Notice;

    // Stable while the conversation grows, so a view keeps an entry's folding.
    std::string id;

    // What the entry says: the prompt, the reply, the thinking, or a tool
    // call's one-line description ("Run: just test").
    std::string text;

    // A tool call's name ("Bash"), its input and its result, shown unfolded.
    std::string toolName;
    std::string toolInput;
    std::string toolResult;
    ToolCallProgress toolProgress = ToolCallProgress::Running;
};

struct Chat
{
    std::vector<ChatEntry> entries;

    // A turn is under way: claude is answering the last prompt.
    bool isTurnActive = false;

    // An entry is a permission request claude is waiting on.
    bool isWaitingOnPermission = false;
};

// sessionActivity marks the running tool call of the active turn as waiting
// on the user when the session waits on a permission prompt: a terminal
// claude shows its prompt on screen, and the transcript only has the call.
Chat buildChat(const ahp::ChatState& state, SessionActivity sessionActivity);

struct ToolCallProgressLabel
{
    std::string_view words;
    std::string_view glyph;
};

ToolCallProgressLabel describeToolCallProgress(ToolCallProgress progress);
} // namespace term::claude
