#include "TextLayout.h"

#include <algorithm>

namespace term
{
namespace
{
constexpr auto utf8ContinuationMask = 0xc0;
constexpr auto utf8ContinuationBits = 0x80;
constexpr auto firstPrintableCharacter = 0x20;
constexpr auto deleteCharacter = 0x7f;
constexpr auto ellipsis = "…";

// A cut that keeps fewer characters than this, besides the ellipsis, says nothing.
constexpr auto fewestCharactersWorthKeeping = std::size_t {4};

struct ParagraphWrapper
{
    const std::string& source;
    float width = 0.0f;
    const TextWidthMeasurer& measureWidth;
    std::vector<WrappedLine>& lines;

    bool fits(WrappedLine candidate) const
    {
        return measureWidth(getWrappedLineText(source, candidate)) <= width;
    }

    // Takes the longest prefix of word that fits (at least one codepoint) off
    // the front of word and returns it.
    WrappedLine takeWidestFittingPrefix(WrappedLine& word) const
    {
        auto piece = WrappedLine {word.start, 0};

        while (piece.length < word.length)
        {
            const auto next = findNextCodepointEnd(source, word.start + piece.length) - word.start;

            if (piece.length > 0 && !fits({word.start, next}))
                break;

            piece.length = next;
        }

        word = {word.start + piece.length, word.length - piece.length};
        return piece;
    }

    // Each line is a run of the source: words joined by the single space
    // between them, or a piece of a word too wide for a line.
    void wrapParagraph(std::size_t paragraphStart, std::size_t paragraphEnd) const
    {
        auto line = WrappedLine {paragraphStart, 0};
        auto start = paragraphStart;

        while (start <= paragraphEnd)
        {
            const auto end = std::min(source.find(' ', start), paragraphEnd);
            auto word = WrappedLine {start, end - start};
            start = end + 1;

            const auto joined = line.length == 0 ? word : WrappedLine {line.start, end - line.start};

            if (fits(joined))
            {
                line = joined;
                continue;
            }

            if (line.length > 0)
                lines.push_back(line);

            // A width under one character (a view not laid out yet) still ends:
            // each line takes at least one codepoint.
            while (word.length > 0 && !fits(word))
                lines.push_back(takeWidestFittingPrefix(word));

            line = word;
        }

        lines.push_back(line);
    }
};
std::size_t countCodepoints(const std::string& text)
{
    return static_cast<std::size_t>(std::ranges::count_if(text, [](char byte) { return !isUtf8ContinuationByte(byte); }));
}
} // namespace

std::vector<std::string> splitAtSeparator(const std::string& text, char separator)
{
    auto pieces = std::vector<std::string> {};
    auto start = std::size_t {0};

    while (true)
    {
        const auto end = text.find(separator, start);

        if (end == std::string::npos)
        {
            pieces.push_back(text.substr(start));
            return pieces;
        }

        pieces.push_back(text.substr(start, end - start));
        start = end + 1;
    }
}

bool isUtf8ContinuationByte(char byte)
{
    const auto value = (unsigned char) byte;
    return (value & utf8ContinuationMask) == utf8ContinuationBits;
}

std::size_t findPreviousCodepointStart(const std::string& text, std::size_t end)
{
    auto start = end;

    while (start > 0)
    {
        --start;

        if (!isUtf8ContinuationByte(text[start]))
            return start;
    }

    return 0;
}

std::size_t findNextCodepointEnd(const std::string& text, std::size_t start)
{
    auto end = start + 1;

    while (end < text.size() && isUtf8ContinuationByte(text[end]))
        ++end;

    return end;
}

bool isPrintableTypedText(const std::string& characters)
{
    if (characters.empty())
        return false;

    const auto firstByte = (unsigned char) characters[0];
    return firstByte >= firstPrintableCharacter && firstByte != deleteCharacter;
}

std::string truncateWithEllipsis(const std::string& text, std::size_t maximumBytes)
{
    if (text.size() <= maximumBytes)
        return text;

    return text.substr(0, maximumBytes - 1) + ellipsis;
}

std::string truncateTextToWidth(const std::string& source,
                                float width,
                                const TextWidthMeasurer& measureWidth)
{
    if (measureWidth(source) <= width)
        return source;

    auto truncated = source;

    while (!truncated.empty() && measureWidth(truncated + ellipsis) > width)
        truncated.erase(findPreviousCodepointStart(truncated, truncated.size()));

    return truncated + ellipsis;
}

std::string truncateTextToWidthOrDrop(const std::string& source,
                                      float width,
                                      const TextWidthMeasurer& measureWidth)
{
    auto truncated = truncateTextToWidth(source, width, measureWidth);

    if (truncated != source && countCodepoints(truncated) <= fewestCharactersWorthKeeping)
        return {};

    return truncated;
}

std::string getWrappedLineText(const std::string& source, WrappedLine line)
{
    return source.substr(line.start, line.length);
}

std::vector<WrappedLine> wrapTextToWidthKeepingPositions(const std::string& source,
                                                         float width,
                                                         const TextWidthMeasurer& measureWidth)
{
    auto lines = std::vector<WrappedLine> {};
    const auto wrapper = ParagraphWrapper {source, width, measureWidth, lines};
    auto paragraphStart = std::size_t {0};

    while (true)
    {
        const auto paragraphEnd = std::min(source.find('\n', paragraphStart), source.size());
        wrapper.wrapParagraph(paragraphStart, paragraphEnd);

        if (paragraphEnd == source.size())
            return lines;

        paragraphStart = paragraphEnd + 1;
    }
}

std::vector<std::string> wrapTextToWidth(const std::string& source,
                                         float width,
                                         const TextWidthMeasurer& measureWidth)
{
    auto lines = std::vector<std::string> {};

    for (const auto line: wrapTextToWidthKeepingPositions(source, width, measureWidth))
        lines.push_back(getWrappedLineText(source, line));

    return lines;
}
} // namespace term
