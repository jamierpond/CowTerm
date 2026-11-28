#pragma once

#include "TextLayout.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

// Selecting and copying a message drawn as wrapped lines (the ct notify-user
// window's), by byte positions in the message, so a copy gives back the
// message's own text however it wrapped.
namespace term
{
// Bytes [begin, end) of a text.
struct ByteSpan
{
    std::size_t begin = 0;
    std::size_t end = 0;

    bool isEmpty() const;
    bool contains(std::size_t byteIndex) const;
};

// A drag's selection: anchor where the press landed, focus where the pointer
// is now, in either order.
struct TextSelection
{
    std::size_t anchor = 0;
    std::size_t focus = 0;

    ByteSpan getSpan() const;
};

std::string getTextOfSpan(const std::string& source, ByteSpan span);

// The part of span on line, counted from the line's first byte; empty when
// they do not overlap.
ByteSpan findSpanOnLine(ByteSpan span, WrappedLine line);

// The run of bytes around byteIndex holding no space or line break; empty
// when byteIndex is on one.
ByteSpan findWordAround(const std::string& source, std::size_t byteIndex);

// The codepoint boundary of lineText nearest x, x counted from the line's
// left edge.
std::size_t findBoundaryNearestX(const std::string& lineText,
                                 float x,
                                 const TextWidthMeasurer& measureWidth);

// The first byte of the codepoint drawn under x; empty left of the line or
// past its end.
std::optional<std::size_t> findCodepointUnderX(
    const std::string& lineText, float x, const TextWidthMeasurer& measureWidth);

// Where the pointer is over wrapped lines: which line, and how far right of
// the lines' left edge.
struct LinePosition
{
    long lineIndex = 0;
    float x = 0.0f;
};

// The byte of source nearest position over lines. A line above the first
// picks the first line's start, one below the last the last line's end.
std::size_t findSourceByteNearest(const std::string& source,
                                  const std::vector<WrappedLine>& lines,
                                  LinePosition position,
                                  const TextWidthMeasurer& measureWidth);
} // namespace term
