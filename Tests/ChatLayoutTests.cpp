#include "ClaudeSessions/ChatLayout.h"
#include "ClaudeSessions/SessionListText.h"

#include <NanoTest/NanoTest.h>

// Where the chat view's lines go, and the words of a session list row, with
// text one unit wide per byte.

using namespace nano;
using namespace term::claude;

namespace
{
constexpr auto narrowWidth = 10.0f;
constexpr auto lineHeight = 2.0f;
constexpr auto now = std::int64_t {1'800'000'000'000};
constexpr auto twoMinutes = std::int64_t {120'000};

ChatEntry makeEntry(ChatEntryKind kind, std::string id, std::string text)
{
    auto entry = ChatEntry {};
    entry.kind = kind;
    entry.id = std::move(id);
    entry.text = std::move(text);
    return entry;
}

ChatLayoutSettings makeSettings(std::set<std::string> unfolded = {})
{
    auto settings = ChatLayoutSettings {};
    settings.width = narrowWidth;
    settings.lineHeight = lineHeight;
    settings.measureWidth = [](const std::string& text) { return static_cast<float>(text.size()); };
    settings.unfoldedEntryIds = std::move(unfolded);
    return settings;
}

Chat makeChat()
{
    auto tool = makeEntry(ChatEntryKind::ToolCall, "tool", "Run: ls");
    tool.toolName = "Bash";
    tool.toolResult = "a\nb\nc";
    tool.toolProgress = ToolCallProgress::Succeeded;
    return Chat {{makeEntry(ChatEntryKind::AssistantText, "reply", "one two three four"),
                  makeEntry(ChatEntryKind::Thinking, "thought", "hmm\nyes"),
                  tool},
                 false,
                 false};
}
} // namespace

auto tRepliesWrap = test("ChatLayout/aReplyWrapsToTheWidthUnderItsSpeaker") = []
{
    const auto layout = layOutChat(makeChat(), makeSettings());
    const auto& reply = layout.blocks[0];

    check(reply.lines[0].text == "claude");
    check(reply.lines.size() == 3u, "the label, then 'one two' and 'three four'");
    check(reply.height == 3.0f * lineHeight);
};

auto tFolded = test("ChatLayout/thinkingAndToolCallsAreOneLineUntilUnfolded") = []
{
    const auto folded = layOutChat(makeChat(), makeSettings());

    check(folded.blocks[1].lines.size() == 1u);
    check(folded.blocks[2].lines.size() == 1u);
    check(folded.blocks[2].canFold);

    const auto unfolded = layOutChat(makeChat(), makeSettings({"tool"}));

    check(unfolded.blocks[2].isUnfolded);
    check(unfolded.blocks[2].lines.size() == 4u, "the header, then the result's three lines");
    check(unfolded.blocks[2].lines[1].field == ChatTextField::ToolResult);
};

auto tFoldedWords = test("ChatLayout/aFoldedToolCallSaysWhatItDidAndHowItWent") = []
{
    check(describeFoldedEntry(makeChat().entries[2], false) == "▸ ✓ done · Bash · Run: ls");
    check(describeFoldedEntry(makeChat().entries[1], true) == "▾ thinking · 2 lines");
};

auto tLongPrompt = test("ChatLayout/aLongPromptShowsItsStartAndCountsTheRest") = []
{
    auto prompt = std::string {};

    for (auto line = 0; line < 12; ++line)
        prompt += "line\n";

    const auto chat = Chat {{makeEntry(ChatEntryKind::UserPrompt, "p", prompt)}, false, false};
    const auto layout = layOutChat(chat, makeSettings());

    check(layout.blocks[0].lines.back().style == ChatLineStyle::LinesLeftOut);
    check(layout.blocks[0].lines.back().text == "… 4 more lines");
};

auto tRowText = test("SessionListText/aRowSaysStatusPlaceAgeAndPane") = []
{
    auto session = ListedSession {};
    session.row.machine = "big-cow";
    session.row.folder = "/Users/jamie/projects/CowTerm";
    session.row.title = "fix the build";
    session.row.activity = SessionActivity::WaitingOnPermission;
    session.row.lastActivityMilliseconds = now - twoMinutes;
    session.paneId = "pane";

    const auto text = describeSessionRow(session, now);

    check(text.status == "▲ waiting on you");
    check(text.place == "big-cow · ~/projects/CowTerm");
    check(text.age == "2 min ago");
    check(text.paneMark == "▣ in a pane");
    check(shortenHomeFolder("/home/jamie") == "~");
    check(shortenHomeFolder("/opt/x") == "/opt/x");
};
