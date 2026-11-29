#include "ScreenStack.h"

#include "ViewsShownSometimes.h"

namespace cowterm::mobile
{
ScreenStack::ScreenStack(eacp::Graphics::View& paneScreenToUse)
    : paneScreen(paneScreenToUse)
{
    addSubview(paneScreen);
}

OverviewScreen& ScreenStack::showOverview()
{
    removeViewAndDestroyItSoon(*this, claude);
    return showCoverRemovingTheOtherCover(overview, diffView);
}

DiffViewScreen& ScreenStack::showDiffView()
{
    removeViewAndDestroyItSoon(*this, claude);
    return showCoverRemovingTheOtherCover(diffView, overview);
}

ClaudeScreen& ScreenStack::showClaude(term::claude::SessionDirectory& directory, const term::AppConfig& config)
{
    removeViewAndDestroyItSoon(*this, overview);
    removeViewAndDestroyItSoon(*this, diffView);

    if (claude == nullptr)
    {
        claude = std::make_unique<ClaudeScreen>(directory, config);
        coverPaneScreen(*claude);
    }

    return *claude;
}

template <typename Cover, typename OtherCover>
Cover& ScreenStack::showCoverRemovingTheOtherCover(std::unique_ptr<Cover>& cover,
                                                   std::unique_ptr<OtherCover>& otherCover)
{
    removeViewAndDestroyItSoon(*this, otherCover);

    if (cover == nullptr)
    {
        cover = std::make_unique<Cover>();
        coverPaneScreen(*cover);
    }

    return *cover;
}

// The pane screen stays alive under the cover, hidden, with nothing beneath it.
void ScreenStack::coverPaneScreen(eacp::Graphics::View& cover)
{
    addSubview(cover);
    cover.setBounds(getLocalBounds());
    showOrHideLettingTouchesThrough(paneScreen, false);
}

void ScreenStack::showPaneScreen()
{
    removeViewAndDestroyItSoon(*this, overview);
    removeViewAndDestroyItSoon(*this, diffView);
    removeViewAndDestroyItSoon(*this, claude);
    showOrHideLettingTouchesThrough(paneScreen, true);
}

std::optional<std::reference_wrapper<OverviewScreen>> ScreenStack::findOverview()
{
    if (overview == nullptr)
        return std::nullopt;

    return *overview;
}

std::optional<std::reference_wrapper<DiffViewScreen>> ScreenStack::findDiffView()
{
    if (diffView == nullptr)
        return std::nullopt;

    return *diffView;
}

std::optional<std::reference_wrapper<ClaudeScreen>> ScreenStack::findClaude()
{
    if (claude == nullptr)
        return std::nullopt;

    return *claude;
}

void ScreenStack::resized()
{
    for (auto* screen: getSubviews())
        screen->setBounds(getLocalBounds());
}
} // namespace cowterm::mobile
