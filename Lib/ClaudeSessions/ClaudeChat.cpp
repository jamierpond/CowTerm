#include "ClaudeChat.h"

#include <JsonFields.h>

#include <algorithm>
#include <array>

namespace term::claude
{
namespace
{
constexpr auto promptIdSuffix = ":prompt";
constexpr auto jsonIndent = 2;

struct ToolCallProgressLabelEntry
{
    ToolCallProgress progress;
    ToolCallProgressLabel label;
};

constexpr auto toolCallProgressLabels = std::array {
    ToolCallProgressLabelEntry {ToolCallProgress::Preparing, {"starting", "…"}},
    ToolCallProgressLabelEntry {ToolCallProgress::Running, {"running", "●"}},
    ToolCallProgressLabelEntry {ToolCallProgress::WaitingOnUser, {"waiting on you", "▲"}},
    ToolCallProgressLabelEntry {ToolCallProgress::Succeeded, {"done", "✓"}},
    ToolCallProgressLabelEntry {ToolCallProgress::Failed, {"failed", "✗"}},
    ToolCallProgressLabelEntry {ToolCallProgress::Cancelled, {"cancelled", "–"}},
};

template <typename... Handlers>
struct Overloaded : Handlers...
{
    using Handlers::operator()...;
};

std::string readStringOrMarkdown(const Miro::JSON& value)
{
    if (value.isString())
        return value.asString();

    for (const auto* key: {"markdown", "value"})
    {
        if (auto text = jsonfields::readStringField(value, key); !text.empty())
            return text;
    }

    return {};
}

std::string readOptionalStringOrMarkdown(const Miro::Omittable<Miro::JSON>& value)
{
    if (!value)
        return {};

    return readStringOrMarkdown(*value);
}

std::string readToolInput(const Miro::Omittable<Miro::JSON>& input)
{
    if (!input || input->isNull())
        return {};

    if (input->isString())
        return input->asString();

    return Miro::Json::print(*input, jsonIndent);
}

std::string joinContentText(const Miro::Omittable<std::vector<Miro::JSON>>& content)
{
    auto text = std::string {};

    if (!content)
        return text;

    for (const auto& item: *content)
    {
        auto piece = jsonfields::readStringField(item, "text");

        if (piece.empty())
            continue;

        if (!text.empty())
            text += "\n";

        text += piece;
    }

    return text;
}

ChatEntry makeToolCallEntry(const ahp::ToolCallIdentity& identity)
{
    auto entry = ChatEntry {};
    entry.kind = ChatEntryKind::ToolCall;
    entry.id = identity.toolCallId;
    entry.toolName = identity.displayName.empty() ? identity.toolName : identity.displayName;
    return entry;
}

std::string chooseToolCallLine(const std::string& invocation, const ChatEntry& entry)
{
    if (invocation.empty())
        return entry.toolName;

    return invocation;
}

ChatEntry readToolCall(const ahp::ToolCallStreamingState& state)
{
    auto entry = makeToolCallEntry(state);
    entry.text = chooseToolCallLine(readOptionalStringOrMarkdown(state.invocationMessage), entry);
    if (state.partialInput)
        entry.toolInput = *state.partialInput;

    entry.toolProgress = ToolCallProgress::Preparing;
    return entry;
}

ChatEntry readToolCall(const ahp::ToolCallPendingConfirmationState& state)
{
    auto entry = makeToolCallEntry(state);
    auto title = readOptionalStringOrMarkdown(state.confirmationTitle);

    if (title.empty())
        title = readStringOrMarkdown(state.invocationMessage);

    entry.text = chooseToolCallLine(title, entry);
    entry.toolInput = readToolInput(state.toolInput);
    entry.toolProgress = ToolCallProgress::WaitingOnUser;
    return entry;
}

ChatEntry readToolCall(const ahp::ToolCallRunningState& state)
{
    auto entry = makeToolCallEntry(state);
    entry.text = chooseToolCallLine(readStringOrMarkdown(state.invocationMessage), entry);
    entry.toolInput = readToolInput(state.toolInput);
    entry.toolResult = joinContentText(state.content);
    entry.toolProgress = ToolCallProgress::Running;
    return entry;
}

ChatEntry readToolCall(const ahp::ToolCallPendingResultConfirmationState& state)
{
    auto entry = makeToolCallEntry(state);
    entry.text = chooseToolCallLine(readStringOrMarkdown(state.invocationMessage), entry);
    entry.toolInput = readToolInput(state.toolInput);
    entry.toolResult = joinContentText(state.content);
    entry.toolProgress = ToolCallProgress::WaitingOnUser;
    return entry;
}

ChatEntry readToolCall(const ahp::ToolCallCompletedState& state)
{
    auto entry = makeToolCallEntry(state);
    entry.text = chooseToolCallLine(readStringOrMarkdown(state.invocationMessage), entry);
    entry.toolInput = readToolInput(state.toolInput);
    entry.toolResult = joinContentText(state.content);
    entry.toolProgress = state.success ? ToolCallProgress::Succeeded : ToolCallProgress::Failed;
    return entry;
}

ChatEntry readToolCall(const ahp::ToolCallCancelledState& state)
{
    auto entry = makeToolCallEntry(state);
    entry.text = chooseToolCallLine(readStringOrMarkdown(state.invocationMessage), entry);
    entry.toolInput = readToolInput(state.toolInput);
    entry.toolResult = readOptionalStringOrMarkdown(state.reasonMessage);
    entry.toolProgress = ToolCallProgress::Cancelled;
    return entry;
}

ChatEntry makeTextEntry(ChatEntryKind kind, std::string id, std::string text)
{
    auto entry = ChatEntry {};
    entry.kind = kind;
    entry.id = std::move(id);
    entry.text = std::move(text);
    return entry;
}

ChatEntry readResponsePart(const ahp::ResponsePart& part, const std::string& partIdPrefix)
{
    return std::visit(
        Overloaded {
            [](const ahp::MarkdownResponsePart& markdown)
            { return makeTextEntry(ChatEntryKind::AssistantText, markdown.id, markdown.content); },
            [](const ahp::ReasoningResponsePart& reasoning)
            { return makeTextEntry(ChatEntryKind::Thinking, reasoning.id, reasoning.content); },
            [](const ahp::ToolCallResponsePart& toolCall)
            { return std::visit([](const auto& state) { return readToolCall(state); }, toolCall.toolCall.value); },
            [&partIdPrefix](const ahp::ErrorResponsePart& error)
            { return makeTextEntry(ChatEntryKind::Error, partIdPrefix + ":error", error.error.message); },
            [&partIdPrefix](const ahp::SystemNotificationResponsePart& notice) {
                return makeTextEntry(ChatEntryKind::Notice, partIdPrefix + ":notice", readStringOrMarkdown(notice.content));
            }},
        part.value);
}

void addTurn(std::vector<ChatEntry>& entries,
             const std::string& turnId,
             const ahp::Message& message,
             const std::vector<ahp::ResponsePart>& parts)
{
    entries.push_back(makeTextEntry(ChatEntryKind::UserPrompt, turnId + promptIdSuffix, message.text));

    for (auto index = std::size_t {0}; index < parts.size(); ++index)
        entries.push_back(readResponsePart(parts[index], turnId + ":" + std::to_string(index)));
}

bool isUnfinishedToolCall(const ChatEntry& entry)
{
    return entry.kind == ChatEntryKind::ToolCall
           && (entry.toolProgress == ToolCallProgress::Running || entry.toolProgress == ToolCallProgress::Preparing);
}

void markLastUnfinishedToolCallAsWaiting(std::vector<ChatEntry>& entries)
{
    const auto found = std::ranges::find_if(entries.rbegin(), entries.rend(), isUnfinishedToolCall);

    if (found != entries.rend())
        found->toolProgress = ToolCallProgress::WaitingOnUser;
}

bool isWaitingToolCall(const ChatEntry& entry)
{
    return entry.kind == ChatEntryKind::ToolCall && entry.toolProgress == ToolCallProgress::WaitingOnUser;
}
} // namespace

Chat buildChat(const ahp::ChatState& state, SessionActivity sessionActivity)
{
    auto chat = Chat {};

    for (const auto& turn: state.turns)
        addTurn(chat.entries, turn.id, turn.message, turn.responseParts);

    if (state.activeTurn)
    {
        addTurn(chat.entries, state.activeTurn->id, state.activeTurn->message, state.activeTurn->responseParts);
        chat.isTurnActive = true;
    }

    if (sessionActivity == SessionActivity::WaitingOnPermission)
        markLastUnfinishedToolCallAsWaiting(chat.entries);

    chat.isWaitingOnPermission = std::ranges::any_of(chat.entries, isWaitingToolCall);
    return chat;
}

ToolCallProgressLabel describeToolCallProgress(ToolCallProgress progress)
{
    const auto found = std::ranges::find(toolCallProgressLabels, progress, &ToolCallProgressLabelEntry::progress);
    return found->label;
}
} // namespace term::claude
