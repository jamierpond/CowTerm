#pragma once

#include "UserRequestServer.h"

#include "Multiplexer/UserReply.h"

#include <eacp/Core/Threads/EventLoop.h>

#include <algorithm>
#include <memory>
#include <vector>

namespace term
{
// The windows open for `ct notify-user` and `ct show-user` askers: one per
// asker, each answered at most once, and closed when answered or when its
// asker goes away. AskWindow has hide(). Main-thread object.
template <typename AskWindow>
class AskerWindows
{
public:
    ~AskerWindows() { *alive = false; }

    // Fires when the last open window has closed.
    std::function<void()> onAllClosed = [] {};

    // Replaces whatever window the same asker had open.
    AskWindow& open(const Asker& asker, std::unique_ptr<AskWindow> window)
    {
        closeNow(asker.identity);
        return *entries.emplace_back(Entry {asker, std::move(window), false}).window;
    }

    // Sends the reply unless the window already answered, then closes it.
    void answer(const AskWindow& window, const UserReply& reply)
    {
        const auto found = std::ranges::find_if(entries,
                                                [&](const Entry& entry)
                                                { return entry.window.get() == &window; });

        if (found == entries.end() || found->isAnswered)
            return;

        found->isAnswered = true;
        found->asker.sendReply(encodeUserReply(reply));
        closeLater(found->asker.identity);
    }

    // Deferred: the request to close arrives inside the window's own event
    // handler or its close, neither of which may destroy itself mid-call.
    void closeLater(const void* identity)
    {
        for (auto& entry: entries)
            if (entry.asker.identity == identity)
                entry.window->hide();

        eacp::Threads::callAsync(
            [this, identity, guard = std::weak_ptr<bool> {alive}]
            {
                if (!guard.expired())
                    closeNow(identity);
            });
    }

private:
    struct Entry
    {
        Asker asker;
        std::unique_ptr<AskWindow> window;
        bool isAnswered = false;
    };

    void closeNow(const void* identity)
    {
        std::erase_if(entries,
                      [&](const Entry& entry) { return entry.asker.identity == identity; });

        if (entries.empty())
            onAllClosed();
    }

    std::vector<Entry> entries;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
};
} // namespace term
