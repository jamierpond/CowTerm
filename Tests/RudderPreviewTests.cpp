#include "Session.h"

#include <NanoTest/NanoTest.h>

#include <chrono>
#include <filesystem>
#include <random>
#include <thread>

// What Rudder's previews and picks record in the session manager. Rudder
// previews every row its highlight passes over, so a preview must change
// what is shown and record nothing; a pick, or typing in what a preview left
// showing, records the switch. These drive the calls RudderPublisher makes.

using namespace nano;
using namespace term;

namespace term
{
// The app's version (DaemonClient.cpp) wires the daemon-backed shell factory.
// Tests run in-process shells instead, so they never touch a live daemon.
TerminalConfig
    terminalConfig(const AppConfig&, const std::string&, const std::string&)
{
    return {};
}
} // namespace term

namespace
{
// Recency stamps are in milliseconds; waiting this long makes a new stamp
// differ from the last.
constexpr auto longerThanOneStamp = std::chrono::milliseconds {5};

// A scratch directory, gone when the test is.
struct TempDir
{
    TempDir()
        : path(std::filesystem::temp_directory_path()
               / ("cowterm-rudder-preview-"
                  + std::to_string(std::random_device {}())))
    {
        std::filesystem::create_directories(path);
    }

    ~TempDir() { std::filesystem::remove_all(path); }

    std::filesystem::path path;
};

struct RecordedUse
{
    std::int64_t lastUsed = 0;
    double usageCount = 0;
    std::int64_t usageAt = 0;

    bool operator==(const RecordedUse&) const = default;
};

// Three open sessions with first in front, reached from second, so second is
// where closing first goes back to.
struct ThreeSessions
{
    ThreeSessions()
    {
        manager.switchTo(second);
        manager.switchTo(first);
    }

    TermSession& openSession(const std::string& name)
    {
        const auto dir = projects.path / name;
        std::filesystem::create_directories(dir);
        return manager.newSession(dir.string());
    }

    RecordedUse readRecordedUse(TermSession& session)
    {
        auto use = RecordedUse {manager.lastUsed(session.key())};
        const auto usage = manager.collectPaletteRankingMaterials({}).usageByKey;

        if (const auto found = usage.find(session.key()); found != usage.end())
        {
            use.usageCount = found->second.count;
            use.usageAt = found->second.at;
        }

        return use;
    }

    std::vector<RecordedUse> readEveryRecordedUse()
    {
        return {
            readRecordedUse(first), readRecordedUse(second), readRecordedUse(third)};
    }

    // What RudderPublisher does for a session row's preview.
    void previewInRudder(TermSession& session)
    {
        manager.peekTo(session);
        manager.endPeekIfBackAtOrigin();
    }

    // What RudderPublisher does for a pane row's preview.
    bool previewPaneInRudder(TermSession& session)
    {
        const auto shown = manager.peekToPane(getOnlyShellId(session));
        manager.endPeekIfBackAtOrigin();
        return shown;
    }

    // What RudderPublisher does for a pane row's pick.
    bool pickPaneInRudder(TermSession& session)
    {
        if (!manager.peekToPane(getOnlyShellId(session)))
            return false;

        manager.commitPick({}, *manager.active());
        return true;
    }

    static std::string getOnlyShellId(TermSession& session)
    {
        return session.view.panes().front()->shellId();
    }

    TempDir store;
    TempDir projects;
    AppConfig config;
    SessionManager manager {config, store.path};
    TermSession& first = openSession("first");
    TermSession& second = openSession("second");
    TermSession& third = openSession("third");
};

// Closing the session in front goes back to the one switched away from last,
// so which session it lands on shows what previousSession holds.
std::string closeActiveAndGetNextName(SessionManager& manager)
{
    manager.close(*manager.active());
    return manager.active()->name;
}
} // namespace

auto tPreviewShowsTheSessionAndRecordsNothing =
    test("RudderPreview/previewShowsTheSessionAndRecordsNothing") = []
{
    auto sessions = ThreeSessions {};
    const auto before = sessions.readEveryRecordedUse();

    sessions.previewInRudder(sessions.third);

    check(sessions.manager.active() == &sessions.third);
    check(sessions.readEveryRecordedUse() == before);
};

auto tPreviewingBackToTheStartLeavesEverythingAsItWas =
    test("RudderPreview/previewingBackToTheStartLeavesEverythingAsItWas") = []
{
    auto sessions = ThreeSessions {};
    const auto before = sessions.readEveryRecordedUse();

    sessions.previewInRudder(sessions.third);
    sessions.previewInRudder(sessions.second);
    sessions.previewInRudder(sessions.first);

    check(!sessions.manager.isPeeking());
    check(sessions.manager.active() == &sessions.first);
    check(sessions.readEveryRecordedUse() == before);
    check(closeActiveAndGetNextName(sessions.manager) == sessions.second.name);
};

auto tPickAfterPreviewRecordsTheSwitch =
    test("RudderPreview/pickAfterPreviewRecordsTheSwitch") = []
{
    auto sessions = ThreeSessions {};
    sessions.previewInRudder(sessions.second);
    sessions.previewInRudder(sessions.third);
    const auto before = sessions.readRecordedUse(sessions.third);
    const auto secondBefore = sessions.readRecordedUse(sessions.second);

    std::this_thread::sleep_for(longerThanOneStamp);
    sessions.manager.commitPick({}, sessions.third);
    const auto after = sessions.readRecordedUse(sessions.third);

    check(!sessions.manager.isPeeking());
    check(after.lastUsed > before.lastUsed);
    check(after.usageCount > before.usageCount);
    check(sessions.readRecordedUse(sessions.second) == secondBefore);
    check(closeActiveAndGetNextName(sessions.manager) == sessions.first.name);
};

auto tPickWithNoPreviewRecordsTheSwitch =
    test("RudderPreview/pickWithNoPreviewRecordsTheSwitch") = []
{
    auto sessions = ThreeSessions {};
    const auto before = sessions.readRecordedUse(sessions.third);

    std::this_thread::sleep_for(longerThanOneStamp);
    sessions.manager.commitPick({}, sessions.third);
    const auto after = sessions.readRecordedUse(sessions.third);

    check(sessions.manager.active() == &sessions.third);
    check(after.lastUsed > before.lastUsed);
    check(after.usageCount > before.usageCount);
    check(closeActiveAndGetNextName(sessions.manager) == sessions.first.name);
};

auto tTypingInAPreviewedSessionCountsAsUsingIt =
    test("RudderPreview/typingInAPreviewedSessionCountsAsUsingIt") = []
{
    auto sessions = ThreeSessions {};
    sessions.previewInRudder(sessions.third);
    const auto before = sessions.readRecordedUse(sessions.third);

    std::this_thread::sleep_for(longerThanOneStamp);
    check(sessions.manager.commitPeekAsUse());
    const auto after = sessions.readRecordedUse(sessions.third);

    check(!sessions.manager.isPeeking());
    check(after.lastUsed > before.lastUsed);
    check(after.usageCount > before.usageCount);
    check(closeActiveAndGetNextName(sessions.manager) == sessions.first.name);
};

auto tTypingWithNoPreviewRecordsNothing =
    test("RudderPreview/typingWithNoPreviewRecordsNothing") = []
{
    auto sessions = ThreeSessions {};
    const auto before = sessions.readEveryRecordedUse();

    check(!sessions.manager.commitPeekAsUse());
    check(sessions.readEveryRecordedUse() == before);
};

auto tPanePreviewRecordsNothingUntilPicked =
    test("RudderPreview/panePreviewRecordsNothingUntilPicked") = []
{
    auto sessions = ThreeSessions {};
    const auto before = sessions.readEveryRecordedUse();
    const auto thirdBefore = sessions.readRecordedUse(sessions.third);

    check(sessions.previewPaneInRudder(sessions.third));
    check(sessions.manager.active() == &sessions.third);
    check(sessions.readEveryRecordedUse() == before);

    std::this_thread::sleep_for(longerThanOneStamp);
    check(sessions.pickPaneInRudder(sessions.third));

    check(sessions.readRecordedUse(sessions.third).lastUsed > thirdBefore.lastUsed);
    check(closeActiveAndGetNextName(sessions.manager) == sessions.first.name);
};

auto tPanePreviewBackToTheStartLeavesEverythingAsItWas =
    test("RudderPreview/panePreviewBackToTheStartLeavesEverythingAsItWas") = []
{
    auto sessions = ThreeSessions {};
    const auto before = sessions.readEveryRecordedUse();

    sessions.previewPaneInRudder(sessions.third);
    sessions.previewPaneInRudder(sessions.first);

    check(!sessions.manager.isPeeking());
    check(sessions.manager.active() == &sessions.first);
    check(sessions.readEveryRecordedUse() == before);
    check(closeActiveAndGetNextName(sessions.manager) == sessions.second.name);
};
