#pragma once

#include "Multiplexer/Config.h"
#include "Multiplexer/HostColours.h"
#include "Multiplexer/PaneViewing.h"
#include "Multiplexer/ActivityReports.h"
#include "NotifyUserServer.h"
#include "ShowUserServer.h"
#include "UserRequestServer.h"
#include "OutdatedPhoneNag.h"
#include "PasteConfirmation.h"
#include "ClaudePanel.h"
#include "Palette.h"
#include "RequiredGrantsGate.h"
#include "CowTermPermissions.h"
#include "GitHubPages.h"
#include "Popup.h"
#include "RudderPublisher.h"
#include "Session.h"
#include "TrayController.h"
#include "WindowChrome.h"

#include <ThisBuildsPhoneStamp.h>

#include <eacp/Core/Threads/Timer.h>
#include <eacp/UI/UI.h>

#include <functional>
#include <map>
#include <memory>
#include <set>
#include <span>
#include <string_view>

namespace term
{
class RemoteHost;

// An overlay a development run opens once the workspace is up, so a check
// can show it without anyone pressing keys ($COWTERM_OPEN_ON_LAUNCH).
enum class LaunchOverlay
{
    None,
    ClaudeSessions,
    ClaudeChatOfActivePane
};

// "claude-sessions" or "claude-chat-of-active-pane"; None for anything else.
LaunchOverlay parseLaunchOverlay(const std::string& name);

// Root content view: hosts the active session's terminal, the palette
// overlay, the Ctrl+A leader-key table and notification routing.
class AppShell final : public eacp::Graphics::View
{
public:
    AppShell();
    ~AppShell() override;

    // Call once the window is up: restores the saved workspace (or creates
    // the first session) and focuses it, then opens overlayToOpen.
    void start(LaunchOverlay overlayToOpen = LaunchOverlay::None);

    // Wire to WindowEvents::onActivationChanged: notifications for the
    // active session are suppressed only while the user is actually looking
    // at it, which needs the window's key state.
    void setWindowFocused(bool focused);

    std::function<void(const std::string&)> onWindowTitleChanged =
        [](const std::string&) {};
    eacp::Callback onBringToFront = [] {};

    // CowTerm > Permissions… (and Reset all permissions…, which opens it on
    // the confirmation). Only macOS has grants to show, so only its menus
    // offer it.
    void showPermissions(bool confirmReset = false);

    void resized() override;

private:
    struct KeyAction
    {
        std::string_view key;
        void (AppShell::*action)();
    };

    bool interceptKey(const eacp::Graphics::KeyEvent& event);
    bool handlePrefixed(const eacp::Graphics::KeyEvent& event);
    bool runPrefixedKey(const eacp::Graphics::KeyEvent& event);
    static void logCommandKey(std::string_view event, const eacp::Graphics::KeyEvent& key);
    bool handleCommand(const eacp::Graphics::KeyEvent& event);
    bool popupKey(const eacp::Graphics::KeyEvent& event);
    static bool isLeaderPrefixKey(const eacp::Graphics::KeyEvent& event);
    bool doesKeyTogglePopup(const std::string& characters) const;
    bool runKeyAction(std::span<const KeyAction> actions, const std::string& characters);
    bool runArrowKey(const eacp::Graphics::KeyEvent& event);
    bool runPaneDirectionKey(const std::string& characters);
    bool runSessionDigitKey(const std::string& characters);
    void withActivePaneTree(const std::function<void(SessionView&)>& action);
    void withActivePane(const std::function<void(TerminalView&)>& action);
    void showDiffViewPopup();
    void showLazygitPopup();
    void splitActivePaneBelow();
    void splitActivePaneBeside();
    void toggleActivePaneZoom();
    void cycleActivePaneFocus();
    void closeActivePane();
    void enterCopyModeOnActivePane();
    void pasteIntoActivePane();
    void openSessionInActiveDirectory();
    void openGitHubRepositoryOfActivePane();
    void openGitHubPullRequestOfActivePane();
    void openGitHubPageOfActivePane(github::PageKind kind);
    void quitFromLeader();
    void increaseGlobalFontSize();
    void decreaseGlobalFontSize();
    // The overlays are UI components, not native views: one ComponentHost (a
    // GPUView) carries whichever is open, which is why they raise and lower as
    // a single subview rather than one apiece.
    void showOverlay(eacp::UI::Component& overlay);
    void hideOverlay();
    void hideOverlayAndRefocus();
    void focusAttachedPane();
    bool isSessionInFrontOfUser(TermSession& session);
    void wireSessionManager();
    void wireRemoteHosts();
    const void* findRemoteAskerIdentity(RemoteHost& host, const std::string& id);
    void takeRemoteUserRequest(RemoteHost& host, const std::string& id, const std::string& body);
    void takeUserRequest(const Asker& asker, const std::string& body);
    void closeWindowsOfAsker(const void* identity);
    void wireTray();
    void wireOverlays();
    void wireNotifications();
    void raiseOverlay();
    void raisePopup();
    void showPalette();
    void showClaudeSessions();
    void showClaudeChatOfActivePane();
    void wireClaudePanel();
    void showPopup(const std::string& command);
    void hidePopup(const TermSession& session);
    Popup* findAttachedPopup() const;
    bool isAttachedPopupShown() const;
    Popup& makePopupFor(const TermSession& session);
    void detachPopupOf(const TermSession* session);
    void closePopupsOfClosedSessions();
    bool anyOverlayShown() const;
    eacp::Graphics::Rect calculateSessionArea() const;
    void attachActive(TermSession& session);
    void setGlobalFontSize(float size);
    void updateTitle();
    void handleSessionNotify(TermSession& session, const std::string& text);
    void askDaemonsForUnread();
    static void sendToEveryDaemon(const std::string& message);
    void takeDaemonMessage(const std::string& host, const std::string& verb, const std::string& body);
    void takeUnreadReport(const std::string& host, const std::string& body);
    void startWatchingWhatIsViewed();
    void noteUserInput();
    void updateViewedPane();
    std::optional<ViewedPane> findFocusedPane();
    static void sendToDaemonOf(const std::string& host, const std::string& message);
    void rudderChanged();
    void showPaneAndBringToFront(const std::string& shellId);
    std::optional<AskingPaneLabel> describeAskingPane(const std::string& shellId) const;
    void wireRequiredGrantsGate();
    void updateLockForMissingGrants();
    void lockForMissingGrants();
    void unlockAfterGrantsReturned();
    static RequiredGrantsGate::Links makeRequiredGrantsLinks();
    void ringBackForNotifyUser(const NotifyUserRequest& request,
                               const std::string& title) const;

    AppConfig config = loadConfig();
    const HostRowColours thisMachineColours = getThisMachineColours(config);
    // Ahead of the manager, so it outlives the session teardown that still
    // reports pane changes. It only holds the reference until then.
    RudderPublisher rudder {config, manager};
    SessionManager manager {config};

    // What each daemon last said is unread, drawn by the palette.
    ActivityReports activityReports;
    Palette palette {config, thisMachineColours, manager, activityReports};

    // Every machine's Claude sessions and one session's chat (Ctrl+A c, Ctrl+A v).
    ClaudePanel claudePanel {config};

    // Tells the daemons which pane Jamie is looking at (PaneViewing.h).
    PaneViewingReporter paneViewing {&AppShell::sendToDaemonOf};

    // Tells Jamie when the phone on any of these daemons runs an older build.
    OutdatedPhoneNag outdatedPhoneNag {getThisBuildsPhoneStamp(), &AppShell::sendToEveryDaemon};
    std::int64_t lastInputMilliseconds = 0;
    std::unique_ptr<eacp::Threads::Timer> viewingTimer;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
    // Each session's own Ctrl+A i or p popup, kept while the session is switched
    // away from and shown again when it comes back.
    std::map<const TermSession*, std::unique_ptr<Popup>> popupsBySession;
    pond::PermissionsPanel permissions {permissions::makePermissionsPanelSettings(config)};

    // Locks the panes while a grant CowTerm cannot work without is missing.
    RequiredGrantsGate requiredGrantsGate {permissions::getRequiredGrantKinds(), makeRequiredGrantsLinks()};
    eacp::UI::ComponentHost overlayHost;
    WindowChrome windowChrome {config, thisMachineColours};
    eacp::UI::ComponentHost windowChromeHost;
    TrayController tray;
    NotifyUserServer notifyUserServer {config};
    ShowUserServer showUserServer {config};

    // After the servers above, so its clients go first and their windows with them.
    UserRequestServer userRequestServer;
    PasteConfirmation pasteConfirmation {config};
    std::set<std::string> remoteAskerIdentities;
    TermSession* attached = nullptr;
    bool prefixArmed = false;
    bool popupPrefixArmed = false;
    bool windowFocused = true;
};
} // namespace term
