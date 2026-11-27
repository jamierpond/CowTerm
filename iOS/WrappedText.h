#pragma once

#include <eacp/UI/UI.h>

#include <string>

namespace cowterm::mobile
{
// Word-wraps text to the area's width, a line per '\n' at least, and draws
// each line centred, the block centred in the area's height. Font and colour
// are the graphics context's.
void drawWrappedTextCentred(eacp::UI::Graphics& g, const std::string& text, eacp::UI::Rect area, float lineHeight);
} // namespace cowterm::mobile
