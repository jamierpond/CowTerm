#include "TextSelection.h"

#include <algorithm>
#include <string_view>

namespace term
{
namespace
{
constexpr auto wordSeparators = " \t\r\n";

bool isWordSeparator(char byte)
{
    return std::string_view {wordSeparators}.find(byte) != std::string_view::npos;
}
} // namespace

bool ByteSpan::isEmpty() const
{
    return end <= begin;
}

bool ByteSpan::contains(std::size_t byteIndex) const
{
    return byteIndex >= begin && byteIndex < end;
}

ByteSpan TextSelection::getSpan() const
{
    return {std::min(anchor, focus), std::max(anchor, focus)};
}

std::string getTextOfSpan(const std::string& source, ByteSpan span)
{
    if (span.isEmpty() || span.begin >= source.size())
        return {};

    return source.substr(span.begin, span.end - span.begin);
}

ByteSpan findSpanOnLine(ByteSpan span, WrappedLine line)
{
    const auto lineEnd = line.start + line.length;
    const auto begin = std::max(span.begin, line.start);
    const auto end = std::min(span.end, lineEnd);

    if (end <= begin)
        return {};

    return {begin - line.start, end - line.start};
}

ByteSpan findWordAround(const std::string& source, std::size_t byteIndex)
{
    if (byteIndex >= source.size() || isWordSeparator(source[byteIndex]))
        return {byteIndex, byteIndex};

    auto begin = byteIndex;
    auto end = byteIndex;

    while (begin > 0 && !isWordSeparator(source[begin - 1]))
        --begin;

    while (end < source.size() && !isWordSeparator(source[end]))
        ++end;

    return {begin, end};
}

std::size_t findBoundaryNearestX(const std::string& lineText,
                                 float x,
                                 const TextWidthMeasurer& measureWidth)
{
    auto boundary = std::size_t {0};
    auto boundaryX = 0.0f;

    while (boundary < lineText.size())
    {
        const auto next = findNextCodepointEnd(lineText, boundary);
        const auto nextX = measureWidth(lineText.substr(0, next));
        const auto middleX = (boundaryX + nextX) / 2.0f;

        if (x < middleX)
            return boundary;

        boundary = next;
        boundaryX = nextX;
    }

    return boundary;
}

std::optional<std::size_t> findCodepointUnderX(const std::string& lineText,
                                               float x,
                                               const TextWidthMeasurer& measureWidth)
{
    if (x < 0.0f)
        return std::nullopt;

    auto start = std::size_t {0};

    while (start < lineText.size())
    {
        const auto next = findNextCodepointEnd(lineText, start);

        if (x < measureWidth(lineText.substr(0, next)))
            return start;

        start = next;
    }

    return std::nullopt;
}

std::size_t findSourceByteNearest(const std::string& source,
                                  const std::vector<WrappedLine>& lines,
                                  LinePosition position,
                                  const TextWidthMeasurer& measureWidth)
{
    if (lines.empty())
        return 0;

    if (position.lineIndex < 0)
        return lines.front().start;

    const auto lineCount = static_cast<long>(lines.size());

    if (position.lineIndex >= lineCount)
        return lines.back().start + lines.back().length;

    const auto line = lines[static_cast<std::size_t>(position.lineIndex)];
    return line.start
           + findBoundaryNearestX(
               getWrappedLineText(source, line), position.x, measureWidth);
}
} // namespace term
