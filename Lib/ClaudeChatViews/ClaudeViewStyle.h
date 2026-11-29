#pragma once

#include <ClaudeSessions/ClaudeChat.h>
#include <ClaudeSessions/ClaudeSessionRow.h>

#include <Multiplexer/Config.h>

#include <Multiplexer/TextLayout.h>

#include <eacp/UI/UI.h>

#include <map>
#include <string>

// The fonts and colours the session list and the chat view share. Status
// colours come from the Okabe-Ito palette, which stays apart for protanopia
// and deuteranopia, and every status also carries a glyph and words.
namespace term::claude
{
struct ClaudeViewStyle
{
    explicit ClaudeViewStyle(const AppConfig& config);

    Theme theme;
    eacp::UI::Font titleFont;
    eacp::UI::Font bodyFont;
    eacp::UI::Font boldBodyFont;
    eacp::UI::Font detailFont;

    eacp::Graphics::Color getBackground() const;
    eacp::Graphics::Color getRaisedBackground() const;
    eacp::Graphics::Color getText() const;
    eacp::Graphics::Color getDimText() const;
    eacp::Graphics::Color getDivider() const;
    eacp::Graphics::Color getLinkColour() const;
};

eacp::Graphics::Color getActivityColour(SessionActivity activity, const ClaudeViewStyle& style);
eacp::Graphics::Color getToolCallProgressColour(ToolCallProgress progress, const ClaudeViewStyle& style);

// Measures text as the sum of its codepoints' widths, each measured once:
// wrapping a long reply measures thousands of pieces, and shaping each piece
// whole costs more than the frame. Exact for a monospaced font like
// JetBrains Mono, whose ligatures keep their width.
class CodepointWidthCache
{
public:
    CodepointWidthCache(const eacp::UI::Component& componentToMeasureWith, const eacp::UI::Font& fontToMeasure);

    float measure(const std::string& text);
    TextWidthMeasurer makeMeasurer();

private:
    float measureCodepoint(std::string_view codepoint);

    const eacp::UI::Component& component;
    eacp::UI::Font font;
    std::map<std::string, float, std::less<>> widths;
};

// A press released near where it went down: not a scroll or a drag.
bool isTap(const eacp::UI::MouseEvent& event);

// The line height the host draws font at, or an estimate before there is a host.
float findLineHeight(const eacp::UI::Component& component, const eacp::UI::Font& font);
} // namespace term::claude
