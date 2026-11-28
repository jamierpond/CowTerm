#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace term
{
using TextWidthMeasurer = std::function<float(const std::string& text)>;

// Every piece between separators, empty ones included; text without a
// separator is one piece.
std::vector<std::string> splitAtSeparator(const std::string& text, char separator);

bool isUtf8ContinuationByte(char byte);
std::size_t findPreviousCodepointStart(const std::string& text, std::size_t end);
std::size_t findNextCodepointEnd(const std::string& text, std::size_t start);

// Whether a key's characters are text to type rather than a control code.
bool isPrintableTypedText(const std::string& characters);

// Cuts by bytes, so the result can end mid-codepoint before the ellipsis.
std::string truncateWithEllipsis(const std::string& text, std::size_t maximumBytes);

std::string truncateTextToWidth(const std::string& source,
                                float width,
                                const TextWidthMeasurer& measureWidth);

// As truncateTextToWidth, but empty when the cut would keep fewer than four
// characters: "~/…" says nothing.
std::string truncateTextToWidthOrDrop(const std::string& source,
                                      float width,
                                      const TextWidthMeasurer& measureWidth);

// Where one wrapped line sits in the text it was wrapped from, in bytes.
struct WrappedLine
{
    std::size_t start = 0;
    std::size_t length = 0;
};

std::string getWrappedLineText(const std::string& source, WrappedLine line);

// Word-wraps each line of source to width; a word wider than a whole line
// breaks between codepoints. A soft wrap drops the one space it breaks at.
std::vector<WrappedLine> wrapTextToWidthKeepingPositions(const std::string& source,
                                                         float width,
                                                         const TextWidthMeasurer& measureWidth);

// The text of each line wrapTextToWidthKeepingPositions finds.
std::vector<std::string> wrapTextToWidth(const std::string& source,
                                         float width,
                                         const TextWidthMeasurer& measureWidth);
} // namespace term
