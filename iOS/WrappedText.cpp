#include "WrappedText.h"

#include "Multiplexer/TextLayout.h"

namespace cowterm::mobile
{
using namespace eacp;

void drawWrappedTextCentred(UI::Graphics& g, const std::string& text, UI::Rect area, float lineHeight)
{
    const auto measure = [&g](const std::string& line) { return g.measureText(line); };
    const auto lines = term::wrapTextToWidth(text, area.w, measure);
    const auto blockHeight = lineHeight * static_cast<float>(lines.size());
    auto lineBounds = area;
    lineBounds.removeFromTop((lineBounds.h - blockHeight) / 2.0f);

    for (const auto& line: lines)
        g.drawText(line, lineBounds.removeFromTop(lineHeight), UI::Justification::Centred);
}
} // namespace cowterm::mobile
