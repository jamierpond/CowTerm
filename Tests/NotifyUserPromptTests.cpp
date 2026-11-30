#include "NotifyUserPrompt.h"

#include <eacp/Core/Platform/Platform.h>
#include <eacp/UI/UI.h>

#include <NanoTest/NanoTest.h>

#include <cmath>

using namespace nano;
using namespace term;
using namespace eacp;

// The ct notify-user window's message as a person uses it: a click on a URL,
// a drag over the text, a double-click on a word and the copy shortcut, sent
// straight to the prompt laid out off screen.

namespace
{
constexpr auto promptWidth = 480.f;
constexpr auto searchStep = 4.f;
constexpr auto copyLetter = "c";
constexpr auto returnKeyCode = UI::KeyCode::Return;

const auto wrappedUrl =
    std::string {"https://example.test/"} + std::string(120, 'a') + "/end";

struct LaidOutPrompt
{
    explicit LaidOutPrompt(NotifyUserPromptText textToShow)
        : prompt(config, std::move(textToShow))
    {
        host.setRootComponent(prompt);
        host.setBounds(
            {0.f, 0.f, promptWidth, prompt.calculateHeightForWidth(promptWidth)});
        host.resized();
        prompt.setBounds(host.getBounds().withPosition(0.f, 0.f));
        prompt.onOpenLink = [this](const std::string& url)
        { opened.push_back(url); };
        prompt.onAnswered = [this](const std::string& answer)
        { answers.push_back(answer); };
        prompt.onShowPane = [this] { ++showPaneCount; };
    }

    void clickEverywhere()
    {
        const auto bounds = prompt.getLocalBounds();

        for (auto y = 0.f; y < bounds.h; y += searchStep)
        {
            for (auto x = 0.f; x < bounds.w; x += searchStep)
                click({x, y});
        }
    }

    // Every point the pointer can rest on, top to bottom, left to right, that
    // shows the cursor asked for.
    std::vector<UI::Point> findPointsShowing(Graphics::MouseCursor cursor)
    {
        auto points = std::vector<UI::Point> {};
        const auto bounds = prompt.getLocalBounds();

        for (auto y = 0.f; y < bounds.h; y += searchStep)
        {
            for (auto x = 0.f; x < bounds.w; x += searchStep)
            {
                prompt.mouseMove(makeMouseEvent({x, y}));

                if (prompt.getMouseCursor() == cursor)
                    points.push_back({x, y});
            }
        }

        return points;
    }

    void click(UI::Point position, int clickCount = 1)
    {
        auto event = makeMouseEvent(position);
        event.clickCount = clickCount;
        prompt.mouseDown(event);
        prompt.mouseUp(event);
    }

    void drag(UI::Point from, UI::Point to)
    {
        prompt.mouseDown(makeMouseEvent(from));
        prompt.mouseDrag(makeMouseEvent(to));
        prompt.mouseUp(makeMouseEvent(to));
    }

    static UI::MouseEvent makeMouseEvent(UI::Point position)
    {
        auto event = UI::MouseEvent {};
        event.position = position;
        event.downPosition = position;
        return event;
    }

    AppConfig config;
    NotifyUserPrompt prompt;
    UI::ComponentHost host;
    std::vector<std::string> opened;
    std::vector<std::string> answers;
    int showPaneCount = 0;
};

NotifyUserPromptText makeText(const std::string& content)
{
    auto text = NotifyUserPromptText {};
    text.paneTitle = "pane";
    text.content = content;
    text.options = {"merge", "wait"};
    return text;
}

UI::KeyEvent makeCopyShortcut()
{
    auto event = UI::KeyEvent {};
    event.characters = copyLetter;
    event.charactersIgnoringModifiers = copyLetter;

    if constexpr (Platform::isApple())
        event.modifiers.command = true;
    else
        event.modifiers.control = true;

    return event;
}
} // namespace

auto tClickOpensWrappedUrl =
    test("NotifyUserPrompt/aClickOnAWrappedUrlOpensTheWholeUrl") = []
{
    auto laidOut = LaidOutPrompt {makeText("see " + wrappedUrl + ". done")};
    const auto onLink =
        laidOut.findPointsShowing(Graphics::MouseCursor::PointingHand);

    check(!onLink.empty());
    check(onLink.front().y < onLink.back().y, "the URL wraps onto a later line");

    laidOut.prompt.mouseExit(LaidOutPrompt::makeMouseEvent(onLink.back()));
    check(laidOut.prompt.getMouseCursor() == Graphics::MouseCursor::Default,
          "the pointer is the normal one again after it leaves");

    laidOut.click(onLink.back());
    check(laidOut.opened == std::vector<std::string> {wrappedUrl},
          "the whole URL, without the full stop after it");
};

auto tDragSelectsOriginalText =
    test("NotifyUserPrompt/aDragOverWrappedLinesSelectsTheOriginalText") = []
{
    const auto content = std::string {
        "First paragraph that is long enough to wrap onto a second line in this window "
        "for sure.\nSecond paragraph after a real line break."};
    auto laidOut = LaidOutPrompt {makeText(content)};
    const auto overText = laidOut.findPointsShowing(Graphics::MouseCursor::IBeam);
    const auto belowTheText =
        UI::Point {promptWidth, overText.back().y + promptWidth};

    laidOut.drag(overText.front(), belowTheText);
    check(laidOut.prompt.getSelectedText() == content);
    check(laidOut.opened.empty());
};

auto tDragFromLinkSelects =
    test("NotifyUserPrompt/aDragThatStartsOnALinkSelectsAndOpensNothing") = []
{
    const auto content = "open https://example.test/page now";
    auto laidOut = LaidOutPrompt {makeText(content)};
    const auto onLink =
        laidOut.findPointsShowing(Graphics::MouseCursor::PointingHand);

    laidOut.drag(onLink.front(), {promptWidth, onLink.front().y});
    check(laidOut.opened.empty());
    check(laidOut.prompt.getSelectedText().ends_with("page now"));
};

auto tDoubleClickSelectsWord =
    test("NotifyUserPrompt/aDoubleClickSelectsTheWord") = []
{
    auto laidOut = LaidOutPrompt {makeText("hello world")};
    const auto overText = laidOut.findPointsShowing(Graphics::MouseCursor::IBeam);

    laidOut.click(overText.front(), 2);
    check(laidOut.prompt.getSelectedText() == "hello");
};

auto tCopyShortcutDoesNotAnswer =
    test("NotifyUserPrompt/theCopyShortcutAnswersNothingAndTypesNothing") = []
{
    auto withOptions = LaidOutPrompt {makeText("pick one")};
    withOptions.prompt.keyDown(makeCopyShortcut());
    check(withOptions.answers.empty());

    auto typedText = makeText("say something");
    typedText.options.clear();
    typedText.allowsTypedResponse = true;
    auto typing = LaidOutPrompt {typedText};
    auto returnKey = UI::KeyEvent {};
    returnKey.keyCode = returnKeyCode;

    typing.prompt.keyDown(makeCopyShortcut());
    typing.prompt.keyDown(returnKey);
    check(typing.answers == std::vector<std::string> {"OK"},
          "no c was typed into the answer, so Return sends the only choice");
};

auto tReturnSendsWhatWasTyped = test("NotifyUserPrompt/returnSendsTheTypedAnswerOverTheChoices") = []
{
    auto text = makeText("pick one");
    text.allowsTypedResponse = true;
    auto laidOut = LaidOutPrompt {text};
    auto returnKey = UI::KeyEvent {};
    returnKey.keyCode = returnKeyCode;

    laidOut.prompt.keyDown(returnKey);
    check(laidOut.answers.empty(), "nothing typed and two choices: Return picks neither");

    auto typedLetter = UI::KeyEvent {};
    typedLetter.characters = "n";
    laidOut.prompt.keyDown(typedLetter);
    laidOut.prompt.keyDown(returnKey);
    check(laidOut.answers == std::vector<std::string> {"n"});
};

auto tShowPaneFromHeaderAndButton =
    test("NotifyUserPrompt/theHeaderAndTheShowPaneButtonShowAnOpenPane") = []
{
    auto laidOut = LaidOutPrompt {makeText("Merge?")};
    laidOut.clickEverywhere();
    check(laidOut.showPaneCount > 0);
};

auto tNoShowPaneWithoutOpenPane =
    test("NotifyUserPrompt/nothingShowsAPaneThatIsNotOpen") = []
{
    auto text = makeText("Merge?");
    text.canShowPane = false;
    auto laidOut = LaidOutPrompt {text};
    laidOut.clickEverywhere();
    check(laidOut.showPaneCount == 0);
    check(!laidOut.answers.empty(), "the options still answer");
};
