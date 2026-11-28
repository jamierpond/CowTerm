#include "Multiplexer/TextSelection.h"

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace term;

namespace
{
constexpr auto oneUnitPerByte = [](const std::string& text)
{ return (float) text.size(); };
constexpr auto narrowWidth = 10.f;
} // namespace

auto tSelectionEitherWay =
    test("TextSelection/aSelectionSpansFromItsEarlierEnd") = []
{
    const auto forwards = TextSelection {2, 5}.getSpan();
    const auto backwards = TextSelection {5, 2}.getSpan();

    check(forwards.begin == 2 && forwards.end == 5);
    check(backwards.begin == 2 && backwards.end == 5);
    check(TextSelection {3, 3}.getSpan().isEmpty());
};

auto tCopyAcrossSoftWraps =
    test("TextSelection/aCopyAcrossWrappedLinesGivesBackTheOriginalText") = []
{
    const auto source = std::string {"the quick brown fox\njumps over the lazy dog"};
    const auto lines =
        wrapTextToWidthKeepingPositions(source, narrowWidth, oneUnitPerByte);
    constexpr auto columnInsideQuick = 2.f;
    constexpr auto columnInsideLazy = 2.f;
    constexpr auto lineOfQuick = 0L;
    constexpr auto lineOfLazy = 3L;

    check(getWrappedLineText(source, lines[lineOfLazy]) == "the lazy");

    const auto anchor = findSourceByteNearest(
        source, lines, {lineOfQuick, columnInsideQuick}, oneUnitPerByte);
    const auto focus = findSourceByteNearest(
        source, lines, {lineOfLazy, columnInsideLazy}, oneUnitPerByte);

    check(getTextOfSpan(source, TextSelection {anchor, focus}.getSpan())
              == "e quick brown fox\njumps over th",
          "a soft wrap adds nothing and the real line break stays");
};

auto tPastEitherEnd =
    test("TextSelection/aPointAboveOrBelowTheLinesPicksTheStartOrTheEnd") = []
{
    const auto source = std::string {"one two three"};
    const auto lines =
        wrapTextToWidthKeepingPositions(source, narrowWidth, oneUnitPerByte);
    constexpr auto lineAboveTheFirst = -1L;
    constexpr auto lineBelowTheLast = 9L;
    constexpr auto farRight = 100.f;

    check(findSourceByteNearest(
              source, lines, {lineAboveTheFirst, farRight}, oneUnitPerByte)
          == 0);
    check(
        findSourceByteNearest(source, lines, {lineBelowTheLast, 0.f}, oneUnitPerByte)
        == source.size());
    check(findSourceByteNearest(source, {}, {}, oneUnitPerByte) == 0);
};

auto tNearestBoundary =
    test("TextSelection/thePointerPicksTheNearerSideOfACharacter") = []
{
    const auto text = std::string {"ab"};
    constexpr auto leftHalfOfB = 1.4f;
    constexpr auto rightHalfOfB = 1.6f;

    check(findBoundaryNearestX(text, -3.f, oneUnitPerByte) == 0);
    check(findBoundaryNearestX(text, leftHalfOfB, oneUnitPerByte) == 1);
    check(findBoundaryNearestX(text, rightHalfOfB, oneUnitPerByte) == 2);
    check(findBoundaryNearestX(text, 50.f, oneUnitPerByte) == 2);

    // "é" is two bytes, so a boundary is never inside it.
    check(findBoundaryNearestX("é", 0.9f, oneUnitPerByte) == 0);
    check(findBoundaryNearestX("é", 1.1f, oneUnitPerByte) == 2);
};

auto tCodepointUnder =
    test("TextSelection/theCharacterUnderThePointerIsEmptyOffTheLine") = []
{
    const auto text = std::string {"aéb"};

    check(findCodepointUnderX(text, 0.5f, oneUnitPerByte) == std::size_t {0});
    check(findCodepointUnderX(text, 2.5f, oneUnitPerByte) == std::size_t {1});
    check(findCodepointUnderX(text, 3.5f, oneUnitPerByte) == std::size_t {3});
    check(!findCodepointUnderX(text, 4.f, oneUnitPerByte));
    check(!findCodepointUnderX(text, -1.f, oneUnitPerByte));
};

auto tWordAround = test("TextSelection/aWordRunsBetweenSpacesAndLineBreaks") = []
{
    const auto source = std::string {"open https://a.test/x now\nnext"};
    constexpr auto insideUrl = 9;
    constexpr auto onSpace = 4;
    constexpr auto insideNext = 27;

    check(getTextOfSpan(source, findWordAround(source, insideUrl))
          == "https://a.test/x");
    check(findWordAround(source, onSpace).isEmpty());
    check(getTextOfSpan(source, findWordAround(source, insideNext)) == "next");
    check(findWordAround(source, source.size()).isEmpty());
};

auto tSpanOnLine = test("TextSelection/aSpanIsCutToEachLineItCrosses") = []
{
    const auto span = ByteSpan {3, 12};
    const auto first = findSpanOnLine(span, {0, 5});
    const auto second = findSpanOnLine(span, {6, 4});
    const auto third = findSpanOnLine(span, {11, 5});

    check(first.begin == 3 && first.end == 5);
    check(second.begin == 0 && second.end == 4);
    check(third.begin == 0 && third.end == 1);
    check(findSpanOnLine(span, {12, 3}).isEmpty());
};
