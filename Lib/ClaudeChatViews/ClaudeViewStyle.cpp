#include "ClaudeViewStyle.h"

#include <algorithm>
#include <array>
#include <optional>

namespace term::claude
{
namespace
{
constexpr auto titleFontGrowth = 2.0f;
constexpr auto detailFontShrink = 2.0f;
constexpr auto smallestFontSize = 10.0f;
constexpr auto lineHeightEstimate = 1.3f;
constexpr auto raisedBrightening = 0.06f;
constexpr auto dimTextIndex = 8;
constexpr auto linkColourIndex = 4;

constexpr auto okabeItoOrange = Rgb {0xe69f00};
constexpr auto okabeItoSkyBlue = Rgb {0x56b4e9};
constexpr auto okabeItoBluishGreen = Rgb {0x009e73};
constexpr auto okabeItoYellow = Rgb {0xf0e442};
constexpr auto okabeItoVermillion = Rgb {0xd55e00};

struct ActivityColour
{
    SessionActivity activity;
    std::optional<Rgb> colour;
};

// No colour: the theme's dim text, for states that ask for nothing.
constexpr auto activityColours = std::array {
    ActivityColour {SessionActivity::Working, okabeItoSkyBlue},
    ActivityColour {SessionActivity::WaitingOnPermission, okabeItoOrange},
    ActivityColour {SessionActivity::WaitingForInput, okabeItoYellow},
    ActivityColour {SessionActivity::Idle, std::nullopt},
    ActivityColour {SessionActivity::NotRunning, std::nullopt},
};

struct ToolCallColour
{
    ToolCallProgress progress;
    std::optional<Rgb> colour;
};

constexpr auto toolCallColours = std::array {
    ToolCallColour {ToolCallProgress::Preparing, std::nullopt},
    ToolCallColour {ToolCallProgress::Running, okabeItoSkyBlue},
    ToolCallColour {ToolCallProgress::WaitingOnUser, okabeItoOrange},
    ToolCallColour {ToolCallProgress::Succeeded, okabeItoBluishGreen},
    ToolCallColour {ToolCallProgress::Failed, okabeItoVermillion},
    ToolCallColour {ToolCallProgress::Cancelled, std::nullopt},
};

float shrinkFontSize(float size)
{
    return std::max(smallestFontSize, size - detailFontShrink);
}

eacp::Graphics::Color chooseColour(std::optional<Rgb> colour, const ClaudeViewStyle& style)
{
    if (colour)
        return toColor(*colour);

    return style.getDimText();
}
} // namespace

ClaudeViewStyle::ClaudeViewStyle(const AppConfig& config)
    : theme(themeByName(config.theme))
    , titleFont({config.font, config.fontSize + titleFontGrowth, eacp::UI::FontStyle::Bold})
    , bodyFont({config.font, config.fontSize})
    , boldBodyFont({config.font, config.fontSize, eacp::UI::FontStyle::Bold})
    , detailFont({config.font, shrinkFontSize(config.fontSize)})
{
}

eacp::Graphics::Color ClaudeViewStyle::getBackground() const
{
    return toColor(theme.background);
}

eacp::Graphics::Color ClaudeViewStyle::getRaisedBackground() const
{
    return toColor(theme.background).brighter(raisedBrightening);
}

eacp::Graphics::Color ClaudeViewStyle::getText() const
{
    return toColor(theme.foreground);
}

eacp::Graphics::Color ClaudeViewStyle::getDimText() const
{
    return toColor(theme.ansi[dimTextIndex]);
}

eacp::Graphics::Color ClaudeViewStyle::getDivider() const
{
    return toColor(theme.selection);
}

eacp::Graphics::Color ClaudeViewStyle::getLinkColour() const
{
    return toColor(theme.ansi[linkColourIndex]);
}

eacp::Graphics::Color getActivityColour(SessionActivity activity, const ClaudeViewStyle& style)
{
    const auto found = std::ranges::find(activityColours, activity, &ActivityColour::activity);
    return chooseColour(found->colour, style);
}

eacp::Graphics::Color getToolCallProgressColour(ToolCallProgress progress, const ClaudeViewStyle& style)
{
    const auto found = std::ranges::find(toolCallColours, progress, &ToolCallColour::progress);
    return chooseColour(found->colour, style);
}

CodepointWidthCache::CodepointWidthCache(const eacp::UI::Component& componentToMeasureWith,
                                         const eacp::UI::Font& fontToMeasure)
    : component(componentToMeasureWith)
    , font(fontToMeasure)
{
}

float CodepointWidthCache::measure(const std::string& text)
{
    auto width = 0.0f;

    for (auto start = std::size_t {0}; start < text.size();)
    {
        const auto end = findNextCodepointEnd(text, start);
        const auto codepoint = std::string_view {text}.substr(start, end - start);
        width += measureCodepoint(codepoint);
        start = end;
    }

    return width;
}

// Before the component is in a host there is nothing to measure with, so
// nothing is kept.
float CodepointWidthCache::measureCodepoint(std::string_view codepoint)
{
    if (component.getHost() == nullptr)
        return component.measureText(codepoint, font);

    auto found = widths.find(codepoint);

    if (found == widths.end())
        found = widths.emplace(std::string {codepoint}, component.measureText(codepoint, font)).first;

    return found->second;
}

TextWidthMeasurer CodepointWidthCache::makeMeasurer()
{
    return [this](const std::string& text) { return measure(text); };
}

bool isTap(const eacp::UI::MouseEvent& event)
{
    constexpr auto largestTapMovement = 8.0f;
    const auto movedX = event.position.x - event.downPosition.x;
    const auto movedY = event.position.y - event.downPosition.y;
    return movedX * movedX + movedY * movedY <= largestTapMovement * largestTapMovement;
}

float findLineHeight(const eacp::UI::Component& component, const eacp::UI::Font& font)
{
    if (auto* host = component.getHost())
        return host->getLineHeight(font);

    return font.pointSize * lineHeightEstimate;
}
} // namespace term::claude
