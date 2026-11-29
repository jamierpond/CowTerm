#include "ClaudeSessions/ClaudeChat.h"

#include <JsonRpc.h>

#include <NanoTest/NanoTest.h>

// The chat view's entries, built from a chat channel's state as
// claude-agent-host sends it.

using namespace nano;
using namespace term::claude;

namespace
{
constexpr auto chatJson = R"({
    "resource": "ahp-chat:/s", "title": "t", "status": 8, "modifiedAt": "2026-11-29T09:00:00.000Z",
    "interactivity": "read-only",
    "turns": [{
        "id": "turn-1", "state": "complete",
        "message": {"text": "run the tests", "origin": {"kind": "user"}},
        "responseParts": [
            {"kind": "reasoning", "id": "r1", "content": "Let me think."},
            {"kind": "markdown", "id": "m1", "content": "Running them now."},
            {"kind": "toolCall", "toolCall": {
                "status": "completed", "toolCallId": "tool-1", "toolName": "Bash", "displayName": "Bash",
                "invocationMessage": "Run: just test", "confirmed": "not-needed", "success": true,
                "pastTenseMessage": "Ran Bash", "toolInput": "{\"command\":\"just test\"}",
                "content": [{"type": "text", "text": "95 tests passed"}]}}]}],
    "activeTurn": {
        "id": "turn-2", "startedAt": "2026-11-29T09:00:00.000Z",
        "message": {"text": "now delete the build", "origin": {"kind": "user"}},
        "responseParts": [
            {"kind": "toolCall", "toolCall": {
                "status": "running", "toolCallId": "tool-2", "toolName": "Bash", "displayName": "Bash",
                "invocationMessage": "Run: rm -rf build", "confirmed": "not-needed"}}]}})";

ahp::ChatState readChat()
{
    return *ahp::readJsonAs<ahp::ChatState>(Miro::Json::parse(chatJson));
}

std::vector<ChatEntryKind> listKinds(const Chat& chat)
{
    auto kinds = std::vector<ChatEntryKind> {};

    for (const auto& entry: chat.entries)
        kinds.push_back(entry.kind);

    return kinds;
}
} // namespace

auto tEntriesInOrder = test("ClaudeChat/turnsBecomeEntriesInTheOrderTheyHappened") = []
{
    const auto chat = buildChat(readChat(), SessionActivity::Working);

    check(listKinds(chat)
          == std::vector {ChatEntryKind::UserPrompt,
                          ChatEntryKind::Thinking,
                          ChatEntryKind::AssistantText,
                          ChatEntryKind::ToolCall,
                          ChatEntryKind::UserPrompt,
                          ChatEntryKind::ToolCall});
    check(chat.entries[0].text == "run the tests");
    check(chat.isTurnActive);
    check(!chat.isWaitingOnPermission);
};

auto tToolCallResult = test("ClaudeChat/aFinishedToolCallKeepsItsInputAndResult") = []
{
    const auto tool = buildChat(readChat(), SessionActivity::Working).entries[3];

    check(tool.text == "Run: just test");
    check(tool.toolName == "Bash");
    check(tool.toolInput == "{\"command\":\"just test\"}");
    check(tool.toolResult == "95 tests passed");
    check(tool.toolProgress == ToolCallProgress::Succeeded);
};

auto tWaitingOnPermission = test("ClaudeChat/aSessionAtAPermissionPromptWaitsOnItsRunningToolCall") = []
{
    const auto chat = buildChat(readChat(), SessionActivity::WaitingOnPermission);

    check(chat.entries.back().toolProgress == ToolCallProgress::WaitingOnUser);
    check(chat.entries[3].toolProgress == ToolCallProgress::Succeeded, "a finished call is never the one asking");
    check(chat.isWaitingOnPermission);
};

auto tStableIds = test("ClaudeChat/entryIdsStayPutAsTheChatGrows") = []
{
    auto state = readChat();
    const auto before = buildChat(state, SessionActivity::Working);
    state.turns.push_back(state.turns.front());
    state.turns.back().id = "turn-3";
    const auto after = buildChat(state, SessionActivity::Working);

    for (auto index = std::size_t {0}; index < 4; ++index)
        check(before.entries[index].id == after.entries[index].id);
};
